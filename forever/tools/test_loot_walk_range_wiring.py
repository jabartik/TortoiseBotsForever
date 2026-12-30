"""#1265, Uldaman's Baelog chest: the run's walk to a loot object ended its walk by the core's use rule
(GameObject::IsWithinDistInMap(player), which for a locked chest is the opening spell's range), while the loot
code opens only inside INTERACTION_DISTANCE (LootObject::IsInLootRange). Between the two nobody walked and the
open was refused too-far. The walk now ends only where the loot code will open."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
TASKS = (ROOT / "forever/src/host/run/TbRunTasks.cpp").read_text()
LOOT = (ROOT / "ai/playerbot/LootObjectStack.cpp").read_text()


# The two places of the rule, cut out of TbRunTasks.cpp and run against stand-in objects: a locked chest whose use rule
# answers out to its opening spell's range, and the task policy that walks or acts on what the look says.
RANGE_PROBE = r"""
#include "forever/src/host/run/TbRunTasksPure.h"
#include <cstdio>
namespace tk = TortoiseBots::run::tasks;
namespace RC = TortoiseBots::RemoteCommander;
constexpr float INTERACTION_DISTANCE = 5.0f;
constexpr float kCorpseRangeYd = 5.0f;
struct Player {};
struct GameObject
{
    float distance = 0.0f, useRange = 0.0f;
    bool IsWithinDistInMap(Player const*) const { return distance <= useRange; }
    bool IsWithinDistInMap(Player const*, float range, bool) const { return distance <= range; }
};
struct Creature
{
    bool IsWithinDistInMap(Player const*, float) const { return false; }
};
struct Task { tk::TaskRec rec; bool goTarget = true; };
struct Spec { float stayRangeYd = 0.0f; };
static tk::Obs Look(Task const& task, Player* bot, GameObject* go)
{
    struct { GameObject* go; Creature* npc; } target{ go, nullptr };
    tk::Obs o;
    o.distance = go->distance;
#include "look.inc"
    return o;
}
static float StayRange(Task const& task)
{
    Spec spec;
#include "stay.inc"
    return spec.stayRangeYd;
}
static int failed = 0;
#define CHECK(cond) do { if (!(cond)) { ++failed; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)
int main()
{
    Player bot;
    Task loot, door;
    loot.rec = tk::MakeRec(tk::Kind::Loot, true, false, 7740, 3.0f);
    door.rec = tk::MakeRec(tk::Kind::Loot, false, false, 0, 3.0f);
    GameObject far{ 11.0f, 30.0f }, near{ 4.0f, 30.0f }, short_{ 4.0f, 3.0f };
    CHECK(!Look(loot, &bot, &far).inRange);   // the use rule says yes, the loot code would refuse
    CHECK(Look(loot, &bot, &near).inRange);
    CHECK(Look(door, &bot, &far).inRange);    // not looted: the use rule alone
    CHECK(!Look(loot, &bot, &short_).inRange); // the use rule still counts
    // A chest answers 'busy' and the bot is 11 yd off before the retry: walked back, then asked again.
    tk::TaskRec r = loot.rec;
    CHECK(tk::Advance(r, Look(loot, &bot, &near), RC::kTaskTickMs).what == tk::Do::BeginAct);
    tk::NoteActStart(r, false, false, RC::kCodeBusy, "busy");
    CHECK(tk::Advance(r, Look(loot, &bot, &far), RC::kTaskTickMs).what == tk::Do::OrderWalk);
    CHECK(tk::Advance(r, Look(loot, &bot, &near), RC::kTaskTickMs).what == tk::Do::BeginAct);
    CHECK(StayRange(loot) == 1.0f);
    CHECK(StayRange(door) == 0.0f);
    door.rec.lootLike = true;
    door.goTarget = false;
    CHECK(StayRange(door) == 0.0f);
    return failed ? 1 : 0;
}
"""


def lines_from(text, first, last):
    start = text.index(first)
    return text[start:text.index(last, start) + len(last)]


class LootWalkEndsInLootRange(unittest.TestCase):
    def test_the_range_rule_run_on_a_locked_chest(self):
        compiler = shutil.which("g++")
        if not compiler:
            self.skipTest("no g++")
        with tempfile.TemporaryDirectory() as tmp:
            look = lines_from(TASKS, "            if (target.go)\n                o.inRange",
                              "                o.inRange = o.distance <= kCorpseRangeYd;\n")
            walk = TASKS.split("bool OrderWalk(", 1)[1]
            sets = walk.index("spec.stayRangeYd = 1.0f;\n")
            stay = walk[walk.rindex("\n    if (", 0, sets) + 1:sets] + "spec.stayRangeYd = 1.0f;\n"
            Path(tmp, "look.inc").write_text(look)
            Path(tmp, "stay.inc").write_text(stay)
            Path(tmp, "probe.cpp").write_text(RANGE_PROBE)
            exe = str(Path(tmp, "probe"))
            built = subprocess.run([compiler, "-std=c++17", "-O0", "-I", tmp, "-I", str(ROOT), "-I",
                                    str(ROOT / "forever/src"), str(Path(tmp, "probe.cpp")), "-o", exe],
                                   capture_output=True, text=True)
            self.assertEqual(built.returncode, 0, built.stderr)
            ran = subprocess.run([exe], capture_output=True, text=True)
        self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)

    def test_the_loot_code_opens_objects_inside_interaction_distance(self):
        body = LOOT.split("bool LootObject::IsInLootRange(", 1)[1].split("\n}", 1)[0]
        self.assertIn("wo->IsWithinDistInMap(bot, INTERACTION_DISTANCE, true)", body)

    def test_a_loot_object_is_in_reach_only_inside_the_loot_range_too(self):
        look = TASKS.split("else if (WorldObject* object = target.object())", 1)[1].split("else if (target.npc)", 1)[0]
        self.assertIn("o.inRange = target.go->IsWithinDistInMap(bot) &&", look)
        self.assertIn("(!task.rec.lootLike || target.go->IsWithinDistInMap(bot, INTERACTION_DISTANCE, true));", look)

    def test_the_walk_to_a_loot_object_does_not_stop_a_follow_range_short(self):
        walk = TASKS.split("bool OrderWalk(", 1)[1].split("h3::QueueOrder", 1)[0]
        self.assertIn("task.rec.lootLike && task.goTarget", walk)
        self.assertIn("spec.stayRangeYd = 1.0f;", walk)


if __name__ == "__main__":
    unittest.main()
