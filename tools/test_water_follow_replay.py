"""Replay water-follow decisions with a stubbed map and movement dispatch."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from test_water_reach_wiring import ACTIONS, FOLLOW, MOVE, ROOT, body


FIXTURE = r"""
#include "ai/playerbot/DungeonFollowStallPolicy.h"
#include "ai/playerbot/PlayerSwimFollowPolicy.h"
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
enum class BotState { BOT_STATE_COMBAT };
namespace VMAP { enum class ModelIgnoreFlags { Nothing }; }
struct TerrainInfo
{
    std::function<float(float, float)> floor;
    float Floor(float x, float y) const { return floor ? floor(x, y) : -80.0f; }
};
struct Map
{
    TerrainInfo terrain;
    bool clear = true, dungeon = true;
    bool unevenBottom = false;
    int id = 1;
    std::function<bool(float, float, float, float)> sight;
    mutable std::pair<float, float> staticSight, phasedSight;
    bool IsDungeon() const { return dungeon; }
    TerrainInfo const* GetTerrain() const { return &terrain; }
    bool ClearsBottom(float startZ, float endZ) const
    {
        return !unevenBottom || (startZ >= -53.5f && endZ >= -69.5f);
    }
    bool isInLineOfSight(int, float x1, float y1, float startZ, float x2, float y2, float endZ,
        int, VMAP::ModelIgnoreFlags) const
    {
        phasedSight = {startZ, endZ};
        return clear && ClearsBottom(startZ, endZ) && (!sight || sight(x1, y1, x2, y2));
    }
};
struct Spline { uint32 id = 0; uint32 GetId() const { return id; } };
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
    int GetMapId() const { return map->id; }
    bool IsAlive() const { return true; }
    bool IsInCombat() const { return fighting; }
    bool IsSitState() const { return false; }
    bool IsBeingTeleported() const { return false; }
    bool GetTransport() const { return false; }
    bool IsInFlight() const { return false; }
    bool IsFlying() const { return false; }
    float GetCollisionHeight() const { return 2.0f; }
    float GetCombatReach() const { return 0.0f; }
    float GetPositionX() const { return x; }
    float GetPositionY() const { return y; }
    float GetPositionZ() const { return z; }
    int GetPhaseShift() const { return 0; }
    Unit* GetVictim() const { return nullptr; }
};
using Player = Unit;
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
    float sqDistance(WorldPosition const& other) const { float const d = distance(other); return d * d; }
    static inline uint32 pathType = kPathTypeNormal;
    static uint32 LastPathStepType() { return pathType; }
    std::vector<WorldPosition> getPathStepFrom(WorldPosition const& start, Unit*, bool) const
    {
        return {start, *this};
    }
    bool isPathTo(std::vector<WorldPosition> const&, float, float) const { return true; }
};
struct PackHoldResult { bool hold = false; };
struct TravelPath
{
    void addPath(std::vector<WorldPosition>) {}
    void ClipPath(struct PlayerbotAI*, Unit*, bool, PackHoldResult*) {}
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
    bool stay = false;
    PlayerSwimTrail swimTrail;
    bool botLed = false;
    bool IsSafe(Unit* unit) const { return unit != nullptr; }
    bool IsStateActive(BotState) const { return combat; }
    BotState GetState() const { return BotState::BOT_STATE_COMBAT; }
    bool HasStrategy(char const*, BotState) const { return stay; }
    bool CanMove() const { return true; }
    float GetRange(char const*) const { return 3.0f; }
    PlayerSwimTrail* GetPlayerSwimTrail(Unit* unit)
    {
        return unit && unit == target && unit->map->IsDungeon() && !botLed ? &swimTrail : nullptr;
    }
    Player* PartyRaiseCompanyHealer() { return nullptr; }
    bool PartyReturnHoldsMovement(bool) const { return false; }
    uint32 GetAIInternalUpdateDelay() const { return 100; }
    void StopPartyRaiseMove() {}
    bool IsFollowDrinkHold() const { return false; }
    bool HasSeatedMeal(bool) const { return false; }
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
    bool StandLeashHoldsMember(PlayerbotAI*, Unit*) { return false; }
    bool FormationWalkRefused(PlayerbotAI*, Unit*, float, float, float) { return false; }
    bool PlayerDungeonHasShutDoor(PlayerbotAI*, Unit*) { return false; }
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

bool InWaterForApproach(Unit* unit) { return unit->wet && unit->z <= -50.0f; }
bool InSwimmableWater(Unit* unit, bool allowAboveSurface = false)
{
    return unit->wet && !unit->wading && unit->z <= (allowAboveSurface ? -49.0f : -50.0f);
}
std::vector<WorldPosition> RaiseCompanyLegFor(PlayerbotAI*, Unit*, Unit*) { return {}; }
bool BotLiquidRead(Unit* unit, float& level, float& floor, bool& hazard)
{
    level = unit->wading ? unit->z + 0.2f : -50.0f;
    floor = unit->wading ? unit->z : unit->map->terrain.Floor(unit->x, unit->y);
    hazard = false;
    return unit->wet;
}
bool SurfacingForBreath(PlayerbotAI* brain) { return brain->breathHold; }
bool SwimApproachWaterAt(TerrainInfo const* terrain, float x, float y, float z, float,
    bool allowAboveSurface = true, bool = false)
{
    return z >= terrain->Floor(x, y) && z <= (allowAboveSurface ? -49.0f : -50.0f);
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
    bool WaterMovementResult(bool moved, uint32, Unit*, bool = false) { return moved; }
    void SetDuration(uint32) {}
    bool MoveTo2(WorldPosition const& end, bool, bool, bool, bool, void*, char const*,
        std::vector<WorldPosition> const*, bool, bool, Unit*, bool = false, bool swim = false)
    {
        if (swim)
        {
            assert(!firstSwimMs);
            firstSwimMs = WorldTimer::now;
            ++bot->spline.id;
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
    bool holdGateOpen = false;
    unsigned steps = 0, rescueCalls = 0, followCalls = 0;
    bool observeStall = true, usualMoved = false;
    bool ObserveDungeonFollowStall(Unit*) { ++rescueCalls; return observeStall; }
    bool StepUpToLeaderInDungeon(Unit*, bool& moved)
    {
        ++steps;
        return moved = bot->wading;
    }
    bool StepDownOffLedge(Unit*) { return false; }
    Unit* GetMaster() { return leader; }
    bool RescueStalledDungeonFollow(Unit*, bool&);
    bool FollowPlayerSwim(Unit*, PlayerSwimTrail&, bool);
    bool WalkPartyRaiseLeg(std::vector<WorldPosition> const&) { return false; }
    bool Execute(Event&);
    bool ExecuteFollow(Unit* target)
    {
        bool moved = false;
        if (RescueStalledDungeonFollow(target, moved))
            return moved;
        ++followCalls;
        return usualMoved;
    }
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

    map.id = 48;
    map.clear = true;
    map.terrain.floor = [](float x, float) { return x <= -451.0f ? -56.09f : -80.0f; };
    WorldPosition::pathType = kPathTypeNoPath;
    Unit stranded{&map, -452.0f, 272.27f, -54.21f};
    Unit swimmer{&map, -411.8f, 330.7f, -70.4f};
    brain.target = &swimmer;
    brain.swimTrail.Record({-452.0f, 272.27f, -54.21f});
    brain.swimTrail.Record({-446.0f, 261.0f, -56.0f});
    brain.swimTrail.Record({-430.5f, 288.0f, -62.0f});
    brain.swimTrail.Record({-415.0f, 315.0f, -68.0f});
    brain.swimTrail.Record({swimmer.x, swimmer.y, swimmer.z});
    FollowAction strandedFollow(&brain, &stranded, &swimmer);
    strandedFollow.observeStall = false;
    brain.botLed = true;
    WorldTimer::now = 10;
    assert(!strandedFollow.Execute(event) && !brain.swimTrail.failedSince);
    brain.botLed = false;
    map.dungeon = false;
    assert(!strandedFollow.Execute(event) && !brain.swimTrail.failedSince);
    map.dungeon = true;
    brain.stay = true;
    assert(!strandedFollow.Execute(event) && !brain.swimTrail.failedSince);
    brain.stay = false;
    swimmer.fighting = true;
    assert(!strandedFollow.Execute(event) && !brain.swimTrail.failedSince);
    swimmer.fighting = false;
    stranded.wet = false;
    assert(!strandedFollow.Execute(event) && !brain.swimTrail.failedSince);
    stranded.wet = true;

    map.sight = [](float, float, float, float y2) { return y2 <= 272.27f; };
    WorldTimer::now = 100;
    assert(!strandedFollow.Execute(event));
    strandedFollow.usualMoved = true;
    WorldTimer::now = 200;
    assert(strandedFollow.Execute(event) && !brain.swimTrail.failedSince);
    strandedFollow.usualMoved = false;
    WorldTimer::now = 300;
    assert(!strandedFollow.Execute(event));
    WorldTimer::now = 5299;
    assert(!strandedFollow.Execute(event) && !strandedFollow.firstSwimMs);
    WorldTimer::now = 5300;
    assert(strandedFollow.Execute(event));
    assert(strandedFollow.swimEnd.distance(WorldPosition(48, -446.0f, 261.0f, -56.0f)) == 0.0f);
    assert(map.phasedSight == std::make_pair(stranded.z + 2.0f, -56.0f + 2.0f));

    strandedFollow.firstSwimMs.reset();
    map.unevenBottom = true;
    unsigned const oldRescues = strandedFollow.rescueCalls, oldFollows = strandedFollow.followCalls;
    WorldTimer::now = 20300;
    assert(!strandedFollow.Execute(event) && !strandedFollow.firstSwimMs);
    assert(strandedFollow.rescueCalls == oldRescues + 1 && strandedFollow.followCalls == oldFollows + 1);

    map.unevenBottom = false;
    map.sight = [](float, float, float, float y2) { return y2 >= 280.0f && y2 <= 315.0f; };
    stranded.z = -49.0f;
    brain.breathHold = true;
    WorldTimer::now = 20400;
    assert(!strandedFollow.Execute(event) && !strandedFollow.firstSwimMs);
    brain.breathHold = false;
    WorldTimer::now = 20500;
    assert(strandedFollow.Execute(event));
    assert(strandedFollow.swimEnd.distance(WorldPosition(48, -430.5f, 288.0f, -62.0f)) == 0.0f);

    strandedFollow.firstSwimMs.reset();
    stranded.x = -430.5f;
    stranded.y = 288.0f;
    stranded.z = -62.0f;
    map.sight = {};
    swimmer.x = -330.5f;
    swimmer.y = 288.0f;
    swimmer.z = -62.0f;
    WorldTimer::now = 20600;
    assert(strandedFollow.Execute(event));
    assert(strandedFollow.swimEnd.distance(WorldPosition(&stranded)) == 80.0f);
}
"""


class WaterFollowReplay(unittest.TestCase):
    def test_player_swim_fallback_is_on_the_follow_path(self):
        execute = body(FOLLOW, "bool FollowAction::Execute(")
        self.assertLess(execute.index("ExecuteFollow(followTarget)"), execute.index("FollowPlayerSwim("))
        usual = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        for move in ("RescueStalledDungeonFollow(", "Follow(followTarget", "SettleSwimZ("):
            self.assertIn(move, usual)
        self.assertNotIn("FollowPlayerSwim(", usual)
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        self.assertIn("TrySwimLeg", swim)
        self.assertNotIn("CatchUpAt", swim)
        self.assertNotIn("CanFreeMove", swim)
        self.assertNotIn("getPathStepFrom", swim)
        brain = (ACTIONS.parents[1] / "PlayerbotAI.cpp").read_text()
        self.assertIn("UpdatePlayerSwimTrail();", body(brain, "void PlayerbotAI::UpdateAI("))
        sample = body(brain, "void PlayerbotAI::UpdatePlayerSwimTrail(")
        self.assertIn("leader->IsBeingTeleported()", sample)
        self.assertIn("!ai::InSwimmableWater(leader)", sample)
        self.assertIn("!map->IsDungeon() || map->IsRaid()", sample)
        self.assertIn("!ai::InSwimmableWater(bot, true)", sample)

    def test_combat_window_and_rescue_fallbacks(self):
        header = (ACTIONS / "MovementActions.h").read_text()
        declarations = [
            header[header.index(declaration):].split(";", 1)[0] + ";"
            for declaration in ("std::optional<bool> TrySwimApproach(", "std::optional<bool> TrySwimLeg(",
                                "bool SwimLegClear(")
        ]
        definitions = []
        for source, signature in (
            (MOVE, "std::optional<bool> MovementAction::TrySwimApproach("),
            (MOVE, "std::optional<bool> MovementAction::TrySwimLeg("),
            (MOVE, "bool MovementAction::SwimLegClear("),
            (FOLLOW, "bool ReachLeaderFightAction::Execute("),
            (FOLLOW, "bool FollowAction::RescueStalledDungeonFollow("),
            (FOLLOW, "bool FollowAction::Execute(Event&"),
            (FOLLOW, "bool FollowAction::FollowPlayerSwim("),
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
