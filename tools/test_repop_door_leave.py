"""The group's shared repop door survives a member leaving, but must still be open.

Compiles the production door store and pick (ReviveFromCorpseAction.cpp), the
host's per-think watch (TbBotMgr.cpp) and the disband hook (TbScripts.cpp)
against core doubles and plays the group changes. Requires g++ (skipped when
unavailable).
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def func(text, signature):
    i = text.index(signature)
    depth = 0
    for k in range(text.index("{", i), len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[i:k + 1]
    raise AssertionError(signature)


DOUBLES = r'''
#include "ai/playerbot/CorpseEntrancePolicy.h"
#include <cstdio>
#include <ctime>
#include <map>
#include <mutex>
#include <string>
#include <vector>
using uint32 = std::uint32_t; using uint64 = std::uint64_t; using int64 = std::int64_t;
struct ObjectGuid { uint64 c = 0; uint64 GetCounter() const { return c; } };
enum GoState { GO_STATE_READY, GO_STATE_ACTIVE };
struct GameObject {
    GoState state = GO_STATE_ACTIVE;
    bool IsInWorld() const { return true; }
    bool isSpawned() const { return true; }
    uint32 GetEntry() const { return 124370; }
    GoState GetGoState() const { return state; }
};
static GameObject g_echomok;
struct Map {
    GameObject* door = &g_echomok;
    uint32 GetId() const { return 70; }
    bool IsDungeon() const { return true; }
    GameObject* GetGameObjectBySpawnId(uint64 id) const { return id == 30033223 ? door : nullptr; }
};
static Map g_uldaman;
struct MapManager {
    Map* FindMap(uint32 map, uint32 instance) { return map == 70 && instance == 7 ? &g_uldaman : nullptr; }
} g_mapManager;
static auto* sMapMgr = &g_mapManager;
struct Group {
    ObjectGuid guid, leader;
    ObjectGuid GetGUID() const { return guid; }
    ObjectGuid GetLeaderGUID() const { return leader; }
};
struct Corpse {
    float x = 0;
    uint32 GetMapId() const { return 70; }
    float GetPositionX() const { return x; } float GetPositionY() const { return 0; } float GetPositionZ() const { return 0; }
};
struct Player {
    ObjectGuid guid; Group* group = nullptr; float x = 0; bool alive = false; Corpse corpse;
    std::string GetName() const { return "bot"; }
    Group* GetGroup() const { return group; }
    Map* FindMap() const { return &g_uldaman; }
    Map* GetMap() const { return &g_uldaman; }
    bool IsInWorld() const { return true; }
    bool IsBeingTeleported() const { return false; }
    bool IsAlive() const { return alive; }
    bool IsInCombat() const { return false; }
    uint32 GetMapId() const { return 70; }
    uint32 GetInstanceId() const { return 7; }
    Corpse* GetCorpse() { return alive ? nullptr : &corpse; }
    float GetPositionX() const { return x; } float GetPositionY() const { return 0; } float GetPositionZ() const { return 0; }
};
static std::map<uint64, Player*> g_players;
namespace ObjectAccessor { static Player* FindPlayer(ObjectGuid g) { return g_players.count(g.c) ? g_players[g.c] : nullptr; } }
struct Log { template <class... A> void outDetail(A&&...) {} } sLog;
constexpr uint32 kFront = 1100286, kBack = 1100902; // landings (world_safe_locs), seen live: 'dungeon-revive entrance=1100902'
struct WorldPosition {
    uint32 map;
    float x, y, z;
    explicit WorldPosition(Player* p) : WorldPosition(p->GetMapId(), p->x, 0, 0) {}
    WorldPosition(uint32 map, float x, float y, float z) : map(map), x(x), y(y), z(z) {}
    uint32 GetMapId() const { return map; }
    float GetPositionX() const { return x; } float getX() const { return x; }
    float GetPositionY() const { return y; } float getY() const { return y; }
    float GetPositionZ() const { return z; } float getZ() const { return z; }
    float sqDistance2d(WorldPosition p) const { return (x - p.x) * (x - p.x) + (y - p.y) * (y - p.y); }
};
struct AreaTriggerEntry { uint32 ID, ContinentID; struct { float X, Y, Z; } Pos; };
struct AreaTriggerTeleport { uint32 ID; WorldPosition Loc; };
static AreaTriggerEntry const triggers[] = {{1, 0, {}}, {2, 0, {}}, {3, 0, {}}, {4, 0, {}}};
static AreaTriggerTeleport const teleports[] = {
    {kFront, {70, 0, 0, 0}}, {kBack, {70, 1000, 0, 0}}, {45, {189, 1687, 1050, 18}}, {614, {189, 254, -207, 18}}
};
struct AreaTriggerStore {
    uint32 GetNumRows() const { return 5; }
    AreaTriggerEntry const* LookupEntry(uint32 id) const { return id ? &triggers[id - 1] : nullptr; }
} sAreaTriggerStore;
struct ObjectMgr {
    AreaTriggerTeleport const* GetAreaTrigger(uint32 id) const { return &teleports[id - 1]; }
} g_objects;
static auto* sObjectMgr = &g_objects;
struct MapEntry { bool instanceable; int CorpseMapID = 0; bool Instanceable() const { return instanceable; } };
struct MapStore {
    MapEntry const* LookupEntry(uint32 map) const
    {
        static MapEntry const world{false}, dungeon{true};
        return map == 0 ? &world : &dungeon;
    }
} sMapStore;
namespace ai {
    uint32 PickRepopEntrance(Player*, uint32, float, float, float);
    void RepopDoorDrop(uint32, uint64);
    void RepopDoorDropGroup(uint64);
}
using namespace ai;
static constexpr uint32 ThinkIntervalMs = 500;
struct BotMgr {
    struct Bot { uint32 calmMs = 0; uint64 doorGroup = 0; };
    void RepopDoorWatch(Bot& bot, Player* me);
};
namespace TortoiseBots {
    struct HireLifecycle { static HireLifecycle& Instance() { static HireLifecycle h; return h; } void OnGroupDisband(Group*) {} };
    namespace cmd { static void NoteGroupDisband(Group*) {} }
    namespace h3 { static void ForgetLayout(Group*) {} }
}
namespace tbhost {
    namespace altbots { static void QueueGroupDisband(Group*) {} }
    namespace abandoned { static void NoteGroupDisband(Group*) {} }
}
'''

STORY = r'''
static int g_failed = 0;
#define CHECK(x, what) do { if (!(x)) { std::printf("FAIL %s: %s\n", what, #x); ++g_failed; } } while (0)

static uint32 Release(Player& p) { return ai::PickRepopEntrance(&p, 70, p.corpse.x, 0, 0); }

static Player Member(uint64 id, Group& g, float bodyX)
{
    Player p;
    p.guid.c = id; p.group = &g; p.x = bodyX; p.corpse.x = bodyX;
    return p;
}

int main()
{
    BotMgr mgr;
    // Five members wipe: the leader and the first releaser at the front, one member near the back.
    Group a; a.guid.c = 100; a.leader.c = 1;
    Player leader = Member(1, a, 0), first = Member(2, a, 10), back = Member(3, a, 1000), late = Member(4, a, 990),
        fifth = Member(5, a, 20);
    for (Player* p : {&leader, &first, &back, &late, &fifth})
        g_players[p->guid.c] = p;
    BotMgr::Bot leaderBot, fifthBot;
    mgr.RepopDoorWatch(leaderBot, &leader);
    CHECK(Release(first) == kFront, "first release");
    leader.group = nullptr;              // removed from the group, still online
    a.leader = back.guid;                // a dead member near the back leads now
    mgr.RepopDoorWatch(leaderBot, &leader);
    uint32 const lateDoor = Release(late);
    std::printf("late release after the leader left: door %u\n", lateDoor);
    CHECK(lateDoor == kFront, "a leaver does not end the group's door");

    // The leaver (body at the front) joins a group whose door is at the back: he takes that door.
    Group b; b.guid.c = 101; b.leader.c = 6;
    Player bLeader = Member(6, b, 1000);
    g_players[6] = &bLeader;
    CHECK(Release(bLeader) == kBack, "new group's door");
    leader.group = &b;
    CHECK(Release(leader) == kBack, "the leaver uses his new group's door");

    // A member alive and calm for 9.5 s in one group moves straight to another: that time does not count there.
    fifth.alive = true;
    for (int i = 0; i < 19; ++i)
        mgr.RepopDoorWatch(fifthBot, &fifth);
    fifth.group = &b;
    mgr.RepopDoorWatch(fifthBot, &fifth);
    bool bKept = false;
    for (auto const& m : g_repopDoorMemos)
        bKept = bKept || m.group == 101;
    CHECK(bKept, "the old group's calm time does not end the new group's door");

    // Disbanded groups leave nothing behind, with no member thinking afterwards.
    OnDisband(&a);
    OnDisband(&b);
    CHECK(g_repopDoorMemos.empty(), "disband drops the group's door");
    for (uint64 id = 200; id < 1200; ++id)
    {
        Group g; g.guid.c = id; g.leader.c = 1;
        Player p = Member(1, g, 0);
        g_players[1] = &p;
        Release(p);
        OnDisband(&g);
    }
    CHECK(g_repopDoorMemos.empty(), "no growing table");

    Player solo = Member(7, a, 990);
    solo.group = nullptr;
    g_echomok.state = GO_STATE_READY;
    CHECK(Release(solo) == kFront, "body near the back, shut door");
    g_echomok.state = GO_STATE_ACTIVE;
    CHECK(Release(solo) == kBack, "body near the back, open door");
    g_uldaman.door = nullptr;
    CHECK(Release(solo) == kFront, "body near the back, missing door");
    g_uldaman.door = &g_echomok;

    CHECK(Release(back) == kBack, "wipe memo made while the door is open");
    g_echomok.state = GO_STATE_READY;
    // A party of bots must also return in front of Uldaman's shut door.
    CHECK(Release(late) == kFront, "wipe memo's door has shut");
    CHECK(g_repopDoorMemos.size() == 1 && g_repopDoorMemos.front().door == kFront, "memo keeps the front entrance");

    AreaTriggerEntry const* trigger = nullptr;
    AreaTriggerTeleport const* teleport = nullptr;
    CHECK(FindInstanceEntranceTrigger(70, 0, {0, 0, 0, 0}, {70, 990, 0, 0}, false, trigger, teleport, 7) &&
        teleport->ID == kFront, "ghost outside walks to the front");
    CHECK(ai::PickRepopEntrance(&solo, 189, 179, -268, 19) == 614, "Scarlet Monastery still picks the Library");
    return g_failed ? 1 : 0;
}
'''


class RepopDoorMembershipTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_a_leaver_takes_only_his_own_link_to_the_group_door(self):
        action = (ROOT / "ai/playerbot/strategy/actions/ReviveFromCorpseAction.cpp").read_text()
        mgr = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        scripts = (ROOT / "forever/src/TbScripts.cpp").read_text()
        start = action.index("static bool RepopEntranceOpen(")
        end = action.index("// #1265: where the first managed bot stood", start)
        store = action[start:end]
        watch = func(mgr, "void BotMgr::RepopDoorWatch(")
        disband = func(scripts, "void OnDisband(Group* group) override").replace(" override", "", 1)
        source = DOUBLES + store + watch + "\n" + disband + STORY
        with tempfile.TemporaryDirectory() as tmp:
            cpp = pathlib.Path(tmp) / "repop_door.cpp"
            cpp.write_text(source)
            exe = pathlib.Path(tmp) / "repop_door"
            build = subprocess.run(["g++", "-std=c++17", "-DTORTOISEBOTS_SLICE1=1", "-I", str(ROOT),
                str(cpp), "-o", str(exe)], capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout)


if __name__ == "__main__":
    unittest.main()
