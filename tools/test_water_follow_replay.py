"""Replay water-follow decisions with a stubbed map and movement dispatch."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from test_water_reach_wiring import ACTIONS, FOLLOW, MOVE, ROOT, body


FIXTURE = r"""
#include "ai/playerbot/DungeonFollowStallPolicy.h"
#include "ai/playerbot/SwimPathPolicy.h"
#include "ai/playerbot/policy/combat/LeaderFightJoinPolicy.h"
#include <cassert>
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>

using namespace ai;
using uint32 = std::uint32_t;
struct Event {};
enum { LINEOFSIGHT_ALL_CHECKS, FOLLOW_MOTION_TYPE };
namespace VMAP { enum class ModelIgnoreFlags { Nothing }; }
struct TerrainInfo {};
struct Map
{
    TerrainInfo terrain;
    bool clear = true;
    bool unevenBottom = false;
    mutable std::pair<float, float> staticSight, phasedSight;
    TerrainInfo const* GetTerrain() const { return &terrain; }
    bool ClearsBottom(float startZ, float endZ) const
    {
        return !unevenBottom || (startZ >= -53.5f && endZ >= -69.5f);
    }
    bool isInLineOfSight(int, float, float, float startZ, float, float, float endZ, int, VMAP::ModelIgnoreFlags) const
    {
        phasedSight = {startZ, endZ};
        return clear && ClearsBottom(startZ, endZ);
    }
};
struct Spline { uint32 GetId() const { return 0; } };
struct Motion { int GetCurrentMovementGeneratorType() const { return FOLLOW_MOTION_TYPE; } };
struct Unit
{
    Map* map;
    float x, y, z;
    bool wet = true;
    bool fighting = false;
    bool wading = false;
    Spline spline;
    Spline* movespline = &spline;
    Motion motion;
    Motion* GetMotionMaster() { return &motion; }
    Map* GetMap() const { return map; }
    Map* FindMap() const { return map; }
    int GetMapId() const { return 1; }
    bool GetTransport() const { return false; }
    bool IsInFlight() const { return false; }
    bool IsFlying() const { return false; }
    float GetCollisionHeight() const { return 2.0f; }
    float GetPositionX() const { return x; }
    float GetPositionY() const { return y; }
    float GetPositionZ() const { return z; }
    int GetPhaseShift() const { return 0; }
    Unit* GetVictim() const { return nullptr; }
};
struct WorldPosition
{
    int mapId = -1;
    float x = 0, y = 0, z = 0;
    WorldPosition() = default;
    WorldPosition(int map, float x, float y, float z) : mapId(map), x(x), y(y), z(z) {}
    explicit WorldPosition(Unit* unit) : WorldPosition(unit->GetMapId(), unit->x, unit->y, unit->z) {}
    int GetMapId() const { return mapId; }
    float getX() const { return x; }
    float getY() const { return y; }
    float getZ() const { return z; }
    bool isValid() const { return mapId >= 0; }
    float distance(WorldPosition const& other) const { return std::hypot(x - other.x, y - other.y, z - other.z); }
    static uint32 LastPathStepType() { return kPathTypeNormal; }
    std::vector<WorldPosition> getPathStepFrom(WorldPosition const& start, Unit*, bool) const
    {
        return {start, *this};
    }
    bool isPathTo(std::vector<WorldPosition> const&, float, float) const { return true; }
};
enum class FormationSlotRead { Clear, Replaced, Waiting, NoSpot };
struct FormationStationMemory { FormationSlotRead slotRead = FormationSlotRead::Clear; int formation = 1; };
struct LastMovement { FormationStationMemory formationStation; };
struct Formation
{
    WorldPosition slot;
    WorldPosition GetLocation() const { return slot; }
    int GetSerial() const { return 1; }
    static bool IsNullLocation(WorldPosition const& point) { return !point.isValid(); }
};
struct PlayerbotAI
{
    Formation formation;
    LastMovement lastMove;
    Unit* target = nullptr;
    bool combat = false;
    bool breathHold = false;
    bool IsSafe(Unit* unit) const { return unit != nullptr; }
    bool CanMove() const { return true; }
    void StopMoving() {}
    void TellDebug(Unit*, char const*, char const*) {}
    template<class T> T value()
    {
        if constexpr (std::is_same_v<T, Formation*>)
            return &formation;
        else if constexpr (std::is_same_v<T, LastMovement&>)
            return lastMove;
        else
            return target;
    }
};
#define AI_VALUE(Type, Name) ai->value<Type>()
namespace ai
{
    bool ExitLatchBlocks(PlayerbotAI*, Unit*) { return false; }
    bool FollowShutDoorRoundHasPriority(PlayerbotAI*, Unit*) { return false; }
    bool FormationWalkRefused(PlayerbotAI*, Unit*, float, float, float) { return false; }
    void NoteFollowPlace(Unit*, Unit*, float, float, float, char const*) {}
    // A player's dungeon: what the door rules say about the follow spot (played by test_player_door_walk_play.py).
    FormationSlotRead doorSays = FormationSlotRead::Clear;
    std::optional<WorldPosition> doorSpot;
    FormationSlotRead PlayerDungeonFollowSpot(PlayerbotAI*, Unit*, WorldPosition& goal, bool station)
    {
        assert(!station);
        if (doorSpot)
            goal = *doorSpot;
        return doorSays;
    }
}
struct WorldTimer { static inline uint32 now = 0; static uint32 getMSTime() { return now; } };
struct ServerFacade { bool IsFriendlyTo(Unit*, Unit*) const { return true; } } sServerFacade;
struct Config { float reactDistance = 150.0f, targetPosRecalcDistance = 0.1f; uint32 reactDelay = 100; }
    sPlayerbotAIConfig;

bool InWaterForApproach(Unit* unit) { return unit->wet; }
bool BotLiquidRead(Unit* unit, float& level, float& floor, bool& hazard)
{
    level = unit->wading ? unit->z + 0.2f : -50.0f;
    floor = unit->wading ? unit->z : -80.0f;
    hazard = false;
    return unit->wet;
}
bool SurfacingForBreath(PlayerbotAI* brain) { return brain->breathHold; }
bool SwimApproachWaterAt(TerrainInfo const*, float, float, float z, float, bool = true)
{
    return z >= -80.0f && z <= -50.0f;
}
bool MapLineOfSight(Map const* map, float, float, float startZ, float, float, float endZ)
{
    map->staticSight = {startZ, endZ};
    return map->ClearsBottom(startZ, endZ);
}
bool RunLeadLineBlocked(PlayerbotAI*, Unit*, bool, WorldPosition const&, WorldPosition const&) { return false; }
bool FightTetherAllowsPoint(PlayerbotAI*, Unit*, float, float, float) { return true; }

enum class StandLeashSource { Follow };
struct LeashSourceScope { LeashSourceScope(class MovementAction&, StandLeashSource) {} };
struct MovementAction
{
    PlayerbotAI* ai;
    Unit* bot;
    Unit* leader;
    MovementAction(PlayerbotAI* brain, Unit* member, Unit* anchor) : ai(brain), bot(member), leader(anchor) {}
    StandLeashSource leashSource = StandLeashSource::Follow;
    std::optional<uint32> firstSwimMs;
    WorldPosition swimEnd, walkEnd;
    unsigned walks = 0;
    bool WaterMovementLive(Unit*, bool = false) { return firstSwimMs.has_value(); }
    bool WaterMovementResult(bool moved, uint32, Unit*) { return moved; }
    void SetDuration(uint32) {}
    bool MoveTo2(WorldPosition const& end, bool, bool, bool, bool, void*, char const*,
        std::vector<WorldPosition> const*, bool, bool, Unit*, bool = false, bool swim = false)
    {
        if (swim)
        {
            assert(!firstSwimMs);
            firstSwimMs = WorldTimer::now;
            swimEnd = end;
            return true;
        }
        walkEnd = end;
        ++walks;
        return false;
    }
    SWIM_DECLARATIONS
};
struct ReachLeaderFightAction : MovementAction
{
    using MovementAction::MovementAction;
    Unit* FindAnchor(bool hasTarget)
    {
        float const distance = WorldPosition(bot).distance(WorldPosition(leader));
        return LeaderFightApproachWanted(ai->combat, true, hasTarget, true, leader->fighting, true, distance,
            sPlayerbotAIConfig.reactDistance) ? leader : nullptr;
    }
    bool Execute(Event&);
};
struct FollowAction : MovementAction
{
    using MovementAction::MovementAction;
    DungeonFollowStallWatch followStallWatch;
    unsigned steps = 0;
    bool ObserveDungeonFollowStall(Unit*) { return true; }
    bool StepUpToLeaderInDungeon(Unit*, bool& moved)
    {
        ++steps;
        return moved = bot->wading;
    }
    bool StepDownOffLedge(Unit*) { return false; }
    Unit* GetMaster() { return leader; }
    bool RescueStalledDungeonFollow(Unit*, bool&);
};
"""

REPLAY = r"""
int main()
{
    Map map;
    PlayerbotAI brain;
    brain.combat = true;
    Unit bot{&map, 0.0f, 0.0f, -54.0f};
    Unit leader{&map, 60.0f, 0.0f, -70.0f};
    leader.fighting = true;
    Event event;
    ReachLeaderFightAction reach(&brain, &bot, &leader);
    for (WorldTimer::now = 0; WorldTimer::now < 26000; WorldTimer::now += 59)
        reach.Execute(event);
    assert(reach.firstSwimMs && *reach.firstSwimMs <= 2000);
    assert(reach.swimEnd.z < bot.z && reach.swimEnd.x > 50.0f);
    assert(reach.walks == 0);

    map.unevenBottom = true;
    MovementAction aboveBottom(&brain, &bot, &leader);
    assert(aboveBottom.TrySwimLeg(WorldPosition(&leader), "replay", true) == true);
    assert(map.staticSight == map.phasedSight);
    assert(map.phasedSight == std::make_pair(bot.z + 0.5f, leader.z + 0.5f));
    assert(aboveBottom.firstSwimMs && aboveBottom.walks == 0);
    map.unevenBottom = false;

    ReachLeaderFightAction outOfBreath(&brain, &bot, &leader);
    brain.breathHold = true;
    assert(!outOfBreath.Execute(event));
    assert(!outOfBreath.firstSwimMs && outOfBreath.walks == 0);
    brain.breathHold = false;

    // The phased sight line is blocked. The swim is shorter than the slot, but the walk must use the full slot.
    brain.combat = false;
    map.clear = false;
    brain.formation.slot = WorldPosition(1, 56.0f, 1.0f, -69.0f);
    FollowAction blocked(&brain, &bot, &leader);
    blocked.followStallWatch.rescuing = true;
    blocked.followStallWatch.failedWalks = 1;
    bool moved = true;
    assert(blocked.RescueStalledDungeonFollow(&leader, moved));
    assert(!moved && !blocked.firstSwimMs && blocked.walks == 1);
    assert(blocked.walkEnd.distance(brain.formation.slot) == 0.0f);
    assert(blocked.steps == 0);

    // A shut door: nothing is walked while the door rules say wait, and their spot is walked to when they give another.
    for (FormationSlotRead const held : {FormationSlotRead::Waiting, FormationSlotRead::NoSpot})
    {
        ai::doorSays = held;
        FollowAction shut(&brain, &bot, &leader);
        shut.followStallWatch.rescuing = true;
        shut.followStallWatch.failedWalks = 1;
        assert(!shut.RescueStalledDungeonFollow(&leader, moved));
        assert(shut.walks == 0 && !shut.firstSwimMs && shut.steps == 0);
    }
    ai::doorSays = FormationSlotRead::Replaced;
    ai::doorSpot = WorldPosition(1, 20.0f, 4.0f, -60.0f);
    FollowAction aside(&brain, &bot, &leader);
    aside.followStallWatch.rescuing = true;
    aside.followStallWatch.failedWalks = 1;
    assert(aside.RescueStalledDungeonFollow(&leader, moved));
    assert(aside.walks == 1 && aside.walkEnd.distance(*ai::doorSpot) == 0.0f);
    ai::doorSays = FormationSlotRead::Clear;
    ai::doorSpot.reset();

    bot.wading = true;
    leader.x = 5.0f;
    leader.z = -53.25f;
    FollowAction wading(&brain, &bot, &leader);
    wading.followStallWatch.rescuing = true;
    moved = false;
    assert(wading.RescueStalledDungeonFollow(&leader, moved));
    assert(moved && wading.steps == 1 && wading.walks == 0 && !wading.firstSwimMs);
}
"""


class WaterFollowReplay(unittest.TestCase):
    def test_combat_window_and_rescue_fallbacks(self):
        header = (ACTIONS / "MovementActions.h").read_text()
        declarations = [
            header[header.index(f"std::optional<bool> {method}("):].split(";", 1)[0] + ";"
            for method in ("TrySwimApproach", "TrySwimLeg")
        ]
        definitions = []
        for source, signature in (
            (MOVE, "std::optional<bool> MovementAction::TrySwimApproach("),
            (MOVE, "std::optional<bool> MovementAction::TrySwimLeg("),
            (FOLLOW, "bool ReachLeaderFightAction::Execute("),
            (FOLLOW, "bool FollowAction::RescueStalledDungeonFollow("),
        ):
            definition = source[source.index(signature):]
            implementation = body(definition, signature)
            definitions.append(definition[:definition.index("{")] + implementation)
        with tempfile.TemporaryDirectory() as folder:
            fixture = Path(folder) / "replay.cpp"
            executable = fixture.with_suffix("")
            fixture.write_text(FIXTURE.replace("SWIM_DECLARATIONS", "\n    ".join(declarations))
                               + "\n".join(definitions) + REPLAY)
            subprocess.run(
                [os.environ.get("CXX", "c++"), "-std=c++17", "-I", str(ROOT), str(fixture), "-o", str(executable)],
                check=True,
            )
            subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    unittest.main()
