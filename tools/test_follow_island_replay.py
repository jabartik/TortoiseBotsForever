"""Replay the checked follow decisions with a fake motion master and navmesh."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from test_follow_island_wiring import MOVE, ROOT, STATION, body


FIXTURE = r"""
#include "ai/playerbot/FormationStationPolicy.h"
#include <cassert>
#include <functional>
#include <string_view>

namespace G3D
{
struct Vector3
{
    float x, y, z;
    Vector3 operator-(Vector3 p) const { return {x - p.x, y - p.y, z - p.z}; }
    float length() const { return std::hypot(std::hypot(x, y), z); }
};
}
using G3D::Vector3;
using namespace ai;
namespace Movement { using PointsArray = std::vector<Vector3>; }
constexpr int FOLLOW_MOTION_TYPE = 1;

struct Player
{
    Vector3 feet{};
    std::vector<Vector3> route;
    float routeLength = 0;
    bool runGateShut = false;
    int takenReads = 0;
    unsigned int GetMapId() const { return 47; }
    int GetMap() const { return 47; }
    float GetPositionX() const { return feet.x; }
    float GetPositionY() const { return feet.y; }
    float GetPositionZ() const { return feet.z; }
    float GetOrientation() const { return 0; }
    Player* GetMotionMaster() { return this; }
    int GetCurrentMovementGeneratorType() const { return 0; }
    void UpdateAllowedPositionZ(float, float, float& z) { z -= 3; }
};
using Unit = Player;

struct PlayerbotAI
{
    bool playerGateShut = false, trail = false, pack = false;
    int packReads = 0;
    bool KeepTrackedShore() const { return false; }
    void StopMoving() { assert(false); }
};

struct PathGenerator
{
    Player* bot;
    explicit PathGenerator(Player* bot) : bot(bot) {}
    bool CalculatePath(float, float, float, float, float, float, bool) const { return !bot->route.empty(); }
    auto const& GetPath() const { return bot->route; }
    int GetPathType() const { return 1; }
};
constexpr int PATHFIND_NORMAL = 1;
float PathLengthCompat(PathGenerator const& path) { return path.bot->routeLength; }

struct WorldPosition
{
    unsigned int mapId;
    float x, y, z;
    WorldPosition(unsigned int map, float x, float y, float z) : mapId(map), x(x), y(y), z(z) {}
    explicit WorldPosition(Player* p) : WorldPosition(p->GetMapId(), p->feet.x, p->feet.y, p->feet.z) {}
    Vector3 getVector3() const { return {x, y, z}; }
    static void ExcludeSteepSlopes(PathGenerator&) {}
    std::vector<WorldPosition> fromPointsArray(std::vector<Vector3> const& points) const
    {
        std::vector<WorldPosition> route;
        for (auto const& p : points)
            route.emplace_back(mapId, p.x, p.y, p.z);
        return route;
    }
};

bool GateOnBend(std::vector<WorldPosition> const& route)
{
    return std::any_of(route.begin(), route.end(), [](auto const& p) { return p.y == 6; });
}
namespace ai
{
bool DungeonFollowFloorReaches(PlayerbotAI*, Player*, Vector3 const&, Player*, bool = false);
bool PlayerDungeonShutDoorOnWay(PlayerbotAI* ai, Player*, std::vector<WorldPosition> const& route, Player*)
{
    return ai->playerGateShut && GateOnBend(route);
}
bool RouteCrossesShutDoor(Player* bot, std::vector<WorldPosition> const& route, WorldPosition const&)
{
    return bot->runGateShut && GateOnBend(route);
}
bool DungeonFormationTrailSpot(PlayerbotAI* ai, Player*, Player*, float& x, float& y, float& z)
{
    x = 6; y = 0; z = 0;
    return ai->trail;
}
bool FormationWalkGuardOn(PlayerbotAI*, Player*) { return false; }
Player* DungeonFormationLeader(PlayerbotAI*, Player*, Unit* target) { return target; }
bool PlayerDungeonFormationSpot(PlayerbotAI*, Player*, Unit* target, WorldPosition& landing)
{
    return landing.z < target->feet.z;
}
}
RETURN_PROOF

void FormationIdlePacksRead(PlayerbotAI* ai, Player*, Player*, std::vector<StandPullIdlePack>& out)
{
    ++ai->packReads;
    if (ai->pack)
        out.push_back({6.0f, 0.0f, 5.0f, 0.0f});
}
void FormationTakenSpotsRead(Player* bot, std::vector<FormationStationSpot>&)
{
    ++bot->takenReads;
}
namespace ai { bool FormationPlayerLedApplies(PlayerbotAI*, Player*) { return false; } }
bool FormationPackSeen(Player*, float, float, float, StandPullIdlePack const&) { return true; }
bool RunFormationStationRouteClear(Player*, int, float, float, float, float, unsigned int&) { return false; }
bool FinalizeFollowSpot(Player*, int, float, float, float, float&, float&, float&) { return false; }
bool ExitRefusesSpot(Player*, int, float, float, float) { return false; }
bool HealSightWalkWakes(PlayerbotAI*, Player*, WorldPosition const&, void*) { return false; }
FormationSlotRead PlayerDungeonFollowSpot(PlayerbotAI*, Player*, WorldPosition&, bool) { return FormationSlotRead::Clear; }

struct Formation { int GetSerial() const { return 1; } };
struct { bool isMoving(Player*) const { return false; } } sServerFacade;

void StationTick(FormationStationMemory& memory, PlayerbotAI* ai, Player* bot, Player* followTarget,
    WorldPosition loc, bool checkedStation, unsigned int nowMs)
{
    Formation setup;
    auto const* formation = &setup;
    Player* floorLeader = followTarget;
    auto const [botX, botY, botZ] = bot->feet;
    auto const [leaderX, leaderY, leaderZ] = followTarget->feet;
    FormationStationLeader const leader{leaderX, leaderY, leaderZ, bot->GetMapId(), 1, 1};
    auto const floorGuide = leader;
    FormationStationShutDoors const shutDoors;
    bool const checkCurrent = FormationStationCheckCurrent(memory.checkedSlot, leader, shutDoors, nowMs);
    bool const proveAtFeet = !FormationStationSameFloor(leaderZ, botZ);
    bool const doorNearby = false;
    float const apartYd = 0;
    int const lastMove = 0;
    auto const before = memory.slotRead;
    STATION_TICK
}

struct MotionMaster
{
    bool followActive = true;
    bool finalized = true;
    unsigned int spline = 1;
    void Clear() { followActive = false; }
    void Clear(int) {}
    void MoveIdle() {}
    void Update(int) {}
    void OnLeaderMove() { if (followActive) ++spline; }
};
constexpr int MOTION_SLOT_DEFAULT = 0;

void StartLanding(PlayerbotAI* ai, MotionMaster& mm)
{
    bool const groundLeader = true, followLanding = true;
    assert(mm.finalized);
    LANDING_CLEAR
    mm.spline = 2;
    mm.finalized = false;
}

void StandLeashFollowDestination(Player*, Player*, float distance, float, float& x, float&, float&)
{
    x += 3 + distance;
}

struct Follow
{
    PlayerbotAI* ai;
    Player* bot;
    Vector3 sent{};
    std::function<bool(std::vector<Vector3> const&)> launchGuard;
    bool MoveTo2(WorldPosition spot, bool, bool, bool, bool, void*, char const*, void*, bool, bool, Unit*)
    {
        if (!launchGuard({spot.getVector3()}))
            return false;
        sent = spot.getVector3();
        return true;
    }
    bool Start(Unit* target, float distance, float angle)
    {
        ZERO_GUARD
        return false;
    }
};

int main(int argc, char** argv)
{
    assert(argc == 2);
    std::string_view const scenario(argv[1]);
    PlayerbotAI brain;
    Player bot, leader;
    FormationStationMemory memory;
    memory.formation = 1;
    if (scenario == "interrupted")
    {
        MotionMaster motion;
        StartLanding(&brain, motion);
        motion.OnLeaderMove();
        assert(motion.spline == 2);
    }
    if (scenario == "cached")
    {
        brain.trail = brain.pack = true;
        WorldPosition const slot(47, 8, 0, 0);
        memory.floorChecks.Refresh({0, 0, 0, 47, 1, 1}, {8, 0, 0});
        memory.floorChecks.Reaches({8, 0, 0}, {8, 0, 0}, 1000, [] { return false; });
        for (auto const now : {1500u, 1600u})
        {
            StationTick(memory, &brain, &bot, &leader, slot, true, now);
            assert(memory.checkedSlot->read == FormationSlotRead::NoSpot);
            assert(memory.slotRead == FormationSlotRead::NoSpot);
        }
        assert(brain.packReads == 2 && bot.takenReads == 2);
    }
    if (scenario == "shelf")
    {
        brain.trail = true;
        bot.feet = {4.8f, 0, -3};
        WorldPosition const slot(47, 4, 0, 0);
        memory.floorChecks.probeMs = 1000;
        StationTick(memory, &brain, &bot, &leader, slot, false, 1200);
        assert(memory.slotRead == FormationSlotRead::Waiting && !memory.settled);
        StationTick(memory, &brain, &bot, &leader, slot, false, 1600);
        assert(memory.slotRead == FormationSlotRead::NoSpot && !memory.settled);
        StationTick(memory, &brain, &bot, &leader, slot, false, 2200);
        assert(memory.slotRead == FormationSlotRead::Replaced && memory.slotX < 4);
    }
    if (scenario == "detour")
    {
        bot.feet = {2.5f, -1.3f, -3.7f};
        bot.route = {bot.feet, {2.5f, 6, 0}, leader.feet};
        bot.routeLength = 15;
        assert(DungeonFollowFloorReaches(&brain, &bot, bot.feet, &leader));
        assert(!DungeonFollowFloorReaches(&brain, &bot, bot.feet, &leader, true));
        bot.route = {bot.feet, leader.feet};
        bot.routeLength = 6;
        assert(DungeonFollowFloorReaches(&brain, &bot, bot.feet, &leader, true));
    }
    if (scenario == "gate")
    {
        bot.feet = {4, 0, 0};
        bot.route = {bot.feet, {2, 6, 0}, leader.feet};
        auto const reaches = [&] { return DungeonFollowFloorReaches(&brain, &bot, bot.feet, &leader, true); };
        FormationStationLeader guide{0, 0, 0, 47, 1, 1};
        LeaderFloorPoint const slot{4, 0, 0};
        auto& checks = memory.floorChecks;
        assert(checks.Refresh(guide, slot));
        assert(checks.Reaches(slot, slot, 1000, reaches) == true);
        brain.playerGateShut = true;
        ++guide.doorRevision;
        assert(checks.Refresh(guide, slot));
        assert(checks.Reaches(slot, slot, 1500, reaches) == false);
        brain.playerGateShut = false;
        bot.runGateShut = true;
        guide.shutDoors.emplace_back(1, 1);
        assert(checks.Refresh(guide, slot));
        assert(checks.Reaches(slot, slot, 2000, reaches) == false);
        bot.runGateShut = false;
        guide.shutDoors.clear();
        assert(checks.Refresh(guide, slot));
        assert(checks.Reaches(slot, slot, 2500, reaches) == true);
    }
    if (scenario == "zero")
    {
        leader.feet = {1, 0, 3};
        Follow follow{&brain, &bot};
        assert(follow.Start(&leader, 0, 0));
        assert(follow.sent.x == leader.feet.x && follow.sent.z == leader.feet.z);
    }
}
"""


class FollowIslandReplay(unittest.TestCase):
    def test_follow_regressions(self):
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        start = dispatch.index("if (groundLeader && !followLanding)\n            ai->StopMoving();")
        stop = dispatch.index("mm.Update(0); // Idle initialization", start)
        trigger_start = STATION.index("            std::vector<StandPullIdlePack> idle;\n", STATION.index(
            "// #1265: a slot an idle enemy would wake at is refused"))
        trigger_end = STATION.index("}, apartYd);", trigger_start) + len("}, apartYd);")
        follow = body(MOVE, "bool MovementAction::GuardedFollow(")
        fixtures = {
            "LANDING_CLEAR": dispatch[start:stop],
            "STATION_TICK": STATION[trigger_start:trigger_end],
            "RETURN_PROOF": body(MOVE, "bool ai::DungeonFollowFloorReaches(") + "\n}",
            "ZERO_GUARD": follow[follow.index("if (target && ai->KeepTrackedShore())"):
                                 follow.index("if (target && target->GetMap()")],
        }
        source = FIXTURE
        for key, value in fixtures.items():
            source = source.replace(key, value)
        with tempfile.TemporaryDirectory() as folder:
            fixture = Path(folder) / "follow.cpp"
            exe = fixture.with_suffix("")
            fixture.write_text(source)
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-I", str(ROOT),
                            str(fixture), "-o", str(exe)], check=True)
            for scenario in ("interrupted", "cached", "shelf", "detour", "gate", "zero"):
                with self.subTest(scenario=scenario):
                    subprocess.run([str(exe), scenario], check=True)


if __name__ == "__main__":
    unittest.main()
