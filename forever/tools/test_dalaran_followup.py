"""Check the Dalaran plan and host integration alongside the standalone policy and task tests."""
from pathlib import Path
import sqlite3
import subprocess
import tempfile
import unittest

SRC = Path(__file__).resolve().parents[1] / "src"


def read(path):
    return (SRC / path).read_text()


class Dalaran(unittest.TestCase):
    def test_necromancer_priority_migration(self):
        world = SRC.parent / "sql" / "world"
        base = world / "2026_12_15_66_tortoisebots_plan_city_of_dalaran.sql"
        insert = base.read_text().split("INSERT INTO `ai_dungeon_plan`", 1)[1].split(";", 1)[0]
        update = world / "2026_12_16_00_tortoisebots_plan_city_of_dalaran_necromancers.sql"
        self.assertGreater(update.name, base.name)
        db = sqlite3.connect(":memory:")
        self.addCleanup(db.close)
        db.executescript("CREATE TABLE ai_dungeon_plan (plan TEXT PRIMARY KEY, map INTEGER, cc_priority TEXT, "
                         "cc_always TEXT, kill_first TEXT, source TEXT, comment TEXT);"
                         "INSERT INTO ai_dungeon_plan" + insert + ";"
                         "INSERT INTO ai_dungeon_plan(plan,map,kill_first) VALUES ('other',2959,'123');")
        for _ in range(2):
            db.executescript(update.read_text())
            self.assertEqual(dict(db.execute("SELECT plan, kill_first FROM ai_dungeon_plan")),
                             {"city_of_dalaran": "269134", "other": "123"})
        db.execute("UPDATE ai_dungeon_plan SET kill_first = '255068' WHERE plan = 'city_of_dalaran'")
        db.executescript(update.read_text())
        self.assertEqual(db.execute("SELECT kill_first FROM ai_dungeon_plan WHERE plan = 'city_of_dalaran'").fetchone(),
                         ("255068",))

    def test_grate_resurrection_uses_inside_location(self):
        mgr = read("TbBotMgr.cpp").split("void BotMgr::EnsureEntrance(", 1)[1].split("uint32 BotMgr::InstanceEntrance", 1)[0]
        self.assertIn("{ 2959, 1104130 },", read("host/TbEntrancePure.h"))
        self.assertLess(mgr.index("entrance::SafeLocFor"), mgr.index("GetWorldSafeLoc(safeLocId)"))
        self.assertLess(mgr.index("loc->Loc.GetMapId() != mapId"), mgr.index("SetEntranceLocation(safeLocId)"))

    def test_lyn_done_without_live_sighting(self):
        facts = read("host/run/TbRunFacts.cpp")
        point = facts.split("ItemPointProof ReadItemPointProof(", 1)[1].split("bool UnitIsFleeing", 1)[0]
        self.assertIn("GetBossState(1) == DONE", point)
        self.assertIn("return { true, true };", point.split("GetBossState(1) == DONE", 1)[1].split("NOT_STARTED")[0])
        self.assertIn("f.bossOwnDead = true", facts)

    def test_three_square_encounters(self):
        facts = read("host/run/TbRunFacts.cpp")
        for encounter in (2, 3, 4):
            self.assertIn(f"GetBossState({encounter}) == DONE", facts)
        self.assertIn("step->entry == 555247", facts)

    def test_point_walk_reaches_inside_stay_deadband(self):
        task = read("host/run/TbRunTasks.cpp").split("bool OrderWalk(", 1)[1].split("h3::QueueOrder", 1)[0]
        self.assertIn("spec.precisePoint = true", task.split("if (task.useAtPoint)", 1)[1].split("else")[0])
        orders = read("host/TbOrders.cpp")
        self.assertIn("order.precisePoint = spec.precisePoint", orders)
        walk = orders.split("if (staying && o.fromRun && o.precisePoint", 1)[1].split('return staying ? "ok"', 1)[0]
        self.assertRegex(walk, r'if \(!ai::RunDoorPoint\(ai, bot, 0, o\.x, o\.y, o\.z, true, o\.verb\.c_str\(\)\)\)'
                               r'\s*return "fail:walk-refused";')
        self.assertEqual(walk.count("return "), 1)

    def test_grate_uses_the_script_key_even_when_omitted(self):
        h4 = read("host/TbH4.cpp")
        self.assertIn("OrderObjectEntry(order, leaderBot, keyId,", h4)
        self.assertIn("HasItemCount(enterpure::kSewerKey)", h4)
        mgr = read("TbBotMgr.cpp")
        self.assertIn("entry.keyHolder = members.back()->GetGUID()", mgr)
        click = mgr.split("ObjectAccessor::FindPlayer(e.keyHolder)", 1)[1].split("tbhost::UseGameObject", 1)[0]
        self.assertIn("holder->HasItemCount(enterpure::kSewerKey)", click)
        self.assertIn("me->GetExactDist(holder) > 40.0f", click)

    def test_portal_departure_and_click_guards(self):
        start = read("host/run/TbRun.cpp").split("StartOutcome StartRun(", 1)[1].split("startcheck::PointObs", 1)[0]
        self.assertIn("DungeonRun::StartDistanceStep(*plan, distanceStep", start)
        facts = read("host/run/TbRunFacts.cpp")
        self.assertIn("bot->GetGameObjectIfCanInteractWith(portal->GetGUID()) == portal", facts)
        use = read("host/run/TbRunTasks.cpp").split("OrderAnswer UsePortal(", 1)[1].split("OrderAnswer Begin(", 1)[0]
        self.assertIn("players != rec.run.portalPlayers", use)
        self.assertIn("bots.size() + rec.run.portalPlayers.size()", use)
        self.assertLess(use.index("players != rec.run.portalPlayers"), use.index("OrderWalk("))
        self.assertLess(use.index("if (gather)"), use.index("SendGameObjectUse("))
        self.assertEqual(use.count("SendGameObjectUse("), 1)
        self.assertIn("SendGameObjectUse(bot, object)", use)

    def test_portal_ack_fact(self):
        facts = read("host/run/TbRunFacts.cpp")
        self.assertIn("p.portalPending = bot->IsBeingTeleported()", facts)
        self.assertIn("p.portalGuid = GuidKeyCompat(order[i])", facts)

    def test_gather_release(self):
        tasks = read("host/run/TbRunTasks.cpp")
        self.assertIn("ReleasePortalWalks(leader);", tasks.split("void Cancel(ObjectGuid leader)", 1)[1])
        self.assertIn("tasks::ReleasePortalWalks(rec.leader);", read("host/run/TbRun.cpp"))
        self.assertIn("ReleaseItemWalk(walk);", tasks)

    def test_gather_baseline(self):
        tasks = read("host/run/TbRunTasks.cpp")
        self.assertIn("if (deferred)", tasks.split("bool OrderWalk(", 1)[1].split("++rt.queuedOrders;", 1)[0])
        self.assertIn("portal, code, detail, 0, false)", tasks.split("OrderAnswer UsePortal(", 1)[1])

    def test_late_gather_refusal_rolls_back_only_this_batch(self):
        # Run the host dispatch loop with a bounded queue and the real run cancellation filter.
        use = read("host/run/TbRunTasks.cpp").split("OrderAnswer UsePortal(", 1)[1]
        loop = use.split('return Refuse("unavailable", "Gather on the departure floor first.");', 1)[1]
        loop = loop.split("    auto identify", 1)[0]
        orders = read("host/TbOrders.cpp")
        cancel = orders[orders.index("uint32 CancelRunOrders("):orders.index("void HoldRunLead(")]
        tasks = read("host/run/TbRunTasks.cpp")
        release = tasks[tasks.index("void ReleasePortalWalks("):tasks.index("OrderAnswer UsePortal(")]
        walk = tasks[tasks.index("bool OrderWalk("):tasks.index("// ---- aggregate ritual task")]
        baseline = tasks[tasks.index("bool TakeQueuedOrders("):tasks.index("void Cancel(ObjectGuid leader)")]
        source = r"""
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <optional>
#include "host/TbOrderQueuePure.h"
#include <deque>
#include <map>
#include <string>
#include <utility>
#include <vector>
using uint32 = unsigned;
using ObjectGuid = int;
struct Order { uint32 seq; bool fromRun; std::string verb = "come"; };
struct Record { std::deque<Order> queue; uint32 seq = 0; std::string result; };
std::map<int, Record> records;
auto& Recs() { return records; }
auto& queue(int id) { return records[id].queue; }
std::map<uint32, std::string> outcomes;
void PushOrderOutcome(int, uint32 seq, std::string, std::string result) { outcomes[seq] = result; }
namespace h3 {
using TortoiseBots::h3::CancelFromRun;
""" + cancel + r"""
}
struct WorldObject;
struct Player {
    int id;
    int GetMapId() { return 2959; }
    int GetGUID() { return id; }
    WorldObject* GetGameObjectIfCanInteractWith(int);
};
enum class Verb { Come, Open };
constexpr uint32 kCarrierBrazierEntry = 174744;
struct Task { int bot; uint32 walkMap; bool useAtPoint; float walkX, walkY, walkZ; uint32 walkSeq; Verb verb{}; uint32 entry = 0; struct { bool lootLike = false; } rec{}; bool goTarget = false; };
struct Point { float x, y, z; } point, *stand = &point;
struct { int leader; } rec;
struct RunTasks { std::vector<Task> portalWalks; uint32 queuedOrders = 0; };
auto& Table() { static std::map<int, RunTasks> table; return table; }
int guid = 1;
// What OrderWalk asks for a lever beside a shut door. These walks pass no run record and end at no game object.
constexpr int GAMEOBJECT_TYPE_DOOR = 0;
constexpr float INTERACTION_DISTANCE = 5.0f;
namespace RC { constexpr float kInteractMargin = 0.5f; }
struct GameObject {
    int GetGoType() { return 0; }
    uint32 GetEntry() { return 0; }
    float GetPositionX() { return 0; }
    float GetPositionY() { return 0; }
    float GetPositionZ() { return 0; }
};
struct PlayerbotAI;
PlayerbotAI* AiOf(Player*) { return nullptr; }
namespace ai {
struct PlanStep { float x, y, z; };
bool RunTargetWalkCrossesShutDoor(PlayerbotAI*, Player*, float, float, float, char const*) { return false; }
}
struct RunRec { int run; };
namespace DungeonRun {
ai::PlanStep const* OpenPlanStand(int, uint32, uint32, float, float, float, float) { return nullptr; }
}
struct WorldObject { GameObject* go = nullptr; GameObject* ToGameObject() { return go; } } object, *portal = &object;
WorldObject* Player::GetGameObjectIfCanInteractWith(int) { return id == 3 ? portal : nullptr; }
int Accepted(const char*, uint32 n) { return n; }
int Refuse(std::string code, std::string) { return code == "queue-full" ? -1 : -2; }
bool StandPoint(Player*, WorldObject*, float&, float&, float&) { return false; }
namespace h3 {
struct OrderSpec { std::string verb; bool fromRun, precisePoint, placed; uint32 map; float x,y,z; std::uint64_t combatLootGuid; float stayRangeYd; };
bool QueueOrder(Player* bot, OrderSpec spec, std::string& code, std::string&, uint32& seq) {
    assert(spec.fromRun && spec.precisePoint);
    auto& q = queue(bot->id);
    if (q.size() >= 3) { code = "queue-full"; return false; }
    seq = records[bot->id].seq = 10 + bot->id;
    q.push_back({seq, true});
    return true;
}
}
std::vector<uint32> released;
void ReleaseItemWalk(Task const& walk) { released.push_back(walk.walkSeq); }
""" + release + walk + baseline + r"""
int gather(std::vector<Player*> bots) {
""" + loop + r"""
int main() {
    Player a{1}, b{2}, ready{3}, full{4}, later{5};
    queue(1) = {{1, true}, {2, false}};
    queue(4) = {{3, false}, {4, true}, {5, true}};
    assert(gather({&a, &ready, &b, &full, &later}) == -1);
    assert(queue(1).size() == 2 && queue(1)[0].seq == 1 && queue(1)[1].seq == 2);
    assert(queue(2).empty() && queue(3).empty() && queue(4).size() == 3 && queue(5).empty());
    assert(outcomes.size() == 2 && outcomes[11] == "fail:cancelled" && outcomes[12] == "fail:cancelled");
    assert(!TakeQueuedOrders(rec.leader));
    assert(gather({&a, &ready, &b}) == 2);
    assert(queue(1).size() == 3 && queue(2).size() == 1 && queue(3).empty());
    queue(2).clear(); // the engine ran this walk and installed its stay
    queue(2).push_back({20, false}); // manual command between world ticks
    assert(!TakeQueuedOrders(rec.leader));
    ReleasePortalWalks(rec.leader);
    ReleasePortalWalks(rec.leader);
    assert(queue(1).size() == 2 && released == std::vector<uint32>{12});
    assert(queue(2).size() == 1 && queue(2).front().seq == 20);
    // A walk to a point (an item used at a place) passes no object, also the run's own walk on an open task.
    RunTasks rt;
    RunRec run{};
    std::string code, detail;
    for (Verb verb : {Verb::Come, Verb::Open}) {
        for (RunRec const* runRec : {static_cast<RunRec const*>(nullptr), static_cast<RunRec const*>(&run)}) {
            queue(5).clear();
            Task atPoint{};
            atPoint.useAtPoint = true;
            atPoint.verb = verb;
            assert(OrderWalk(rt, atPoint, &later, nullptr, code, detail, 0, true, runRec));
            assert(queue(5).size() == 1 && atPoint.walkSeq == 15);
        }
    }
}
"""
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / "gather"
            subprocess.run(["g++", "-std=c++17", "-I", SRC, "-x", "c++", "-", "-o", exe],
                           input=source, text=True, check=True)
            subprocess.run([exe], check=True)

    def test_partial_dispatch_still_awaits_landing(self):
        use = read("host/run/TbRunTasks.cpp").split("OrderAnswer UsePortal(", 1)[1].split("OrderAnswer Begin(", 1)[0]
        self.assertIn("ClickPortalParty(rec.run.portalMembers", use)
        self.assertIn("if (!sent)", use)
        self.assertIn('Accepted("party", sent)', use)


if __name__ == "__main__":
    unittest.main()
