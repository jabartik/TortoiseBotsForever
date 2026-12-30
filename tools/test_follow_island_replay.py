"""Replay the checked follow decisions with a fake motion master and navmesh."""
import sys
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_follow_island_wiring import FOLLOW, MOVE, REACH, ROOT, STATION, body


FIXTURE = r"""
#include "ai/playerbot/FormationStationPolicy.h"
#include "ai/playerbot/MagmaHazardPolicy.h"
#include "ai/playerbot/RouteReplayPolicy.h"
#include "ai/playerbot/policy/dungeon/LedgeStepDownPolicy.h"
#include <cassert>
#include <functional>
#include <string_view>

namespace G3D
{
struct Vector3
{
    float x, y, z;
    Vector3() = default;
    Vector3(float x, float y, float z) : x(x), y(y), z(z) {}
    Vector3 operator+(Vector3 p) const { return {x + p.x, y + p.y, z + p.z}; }
    Vector3 operator-(Vector3 p) const { return {x - p.x, y - p.y, z - p.z}; }
    float length() const { return std::hypot(std::hypot(x, y), z); }
};
}
using G3D::Vector3;
using namespace ai;
using uint32 = std::uint32_t;
using int32 = std::int32_t;
namespace Movement { using PointsArray = std::vector<Vector3>; }
constexpr int FOLLOW_MOTION_TYPE = 1;

struct Guid
{
    int value = 0;
    bool IsEmpty() const { return value == 0; }
    int GetCounter() const { return value; }
    bool operator==(Guid other) const { return value == other.value; }
    bool operator!=(Guid other) const { return value != other.value; }
};

enum MoveFailReason
{
    MOVE_FAIL_NONE, MOVE_FAIL_SUPPORT_WALK_PACK, MOVE_FAIL_DISCONNECTED_LANDING, MOVE_FAIL_NO_LAND_PATH,
    MOVE_FAIL_EMPTY_ROUTE, MOVE_FAIL_DISPATCH_SHORT, MOVE_FAIL_SHORTCUT_EMPTY
};

struct LastMovement
{
    FormationStationMemory formationStation;
    FormationPlayerStand formationStand;
    FormationStationFloorChecks followReturn, followLandingReturn;
    Guid gapBlocked;
    unsigned int directFollowerSplineId = 0;
    bool gapFloorBlocked = false;
    MoveFailReason moveFailReason = MOVE_FAIL_SUPPORT_WALK_PACK;
    void BlockFollow(Guid guid, bool floor = false)
    {
        if (guid != gapBlocked)
            ClearFollowRefusal();
        gapBlocked = guid;
        gapFloorBlocked |= floor;
    }
    void ClearFollowRefusal() { gapBlocked = {}; gapFloorBlocked = false; }
};

struct MotionMaster
{
    bool followActive = true;
    bool finalized = true;
    unsigned int spline = 1;
    Vector3 destination{};
    bool Finalized() const { return finalized; }
    unsigned int GetId() const { return spline; }
    void Clear() { followActive = false; }
    void Clear(int) {}
    void MoveIdle() {}
    void Update(int) {}
    void OnLeaderMove() { if (followActive) ++spline; }
};

struct Player
{
    Vector3 feet{};
    MotionMaster motion;
    MotionMaster* movespline = &motion;
    std::vector<Vector3> route;
    float routeLength = 0;
    bool runGateShut = false;
    int takenReads = 0;
    int backSearches = 0;
    int slotSearches = 0;
    int pathType = 1;
    int pathSearches = 0;
    bool bridge = false, stairs = false, botLed = false, stationRouteClear = false;
    bool magma = false, unsupported = false, raid = false;
    std::optional<float> meshZ;
    std::optional<LedgePoint> landingArea;
    float landingRadius = 0.6f;
    float combatReach = 1.5f, groundDrop = 3.0f;
    unsigned int GetMapId() const { return 47; }
    unsigned int GetInstanceId() const { return 1; }
    int GetMap() const { return 47; }
    float GetPositionX() const { return feet.x; }
    float GetPositionY() const { return feet.y; }
    float GetPositionZ() const { return feet.z; }
    float GetOrientation() const { return 0; }
    bool IsInCombat() const { return false; }
    float GetExactDist(Player* other) const { return (feet - other->feet).length(); }
    Player* GetMotionMaster() { return this; }
    int GetCurrentMovementGeneratorType() const { return 0; }
    Guid GetGUID() const { return {1}; }
    int GetPhaseShift() const { return 0; }
    bool InSamePhase(Player*) const { return true; }
    void UpdateAllowedPositionZ(float, float, float& z) { z -= groundDrop; }
};
using Unit = Player;
using WorldObject = Player;

namespace ai
{
struct OwnerTrail // the player's recorded steps, as far as the rise rule reads them
{
    struct Step { float x, y, z; bool jump = false; };
    std::vector<Step> steps;
};
}
struct PlayerbotAI
{
    LastMovement lastMove;
    ai::OwnerTrail trail;
    uint32 now = 1000;
    bool playerGateShut = false, pack = false;
    int packReads = 0;
    unsigned int GetTransitionGeneration() const { return 0; }
    bool KeepTrackedShore() const { return false; }
    void StopMoving(bool = true) { assert(false); }
};

struct PathGenerator
{
    Player* bot;
    std::vector<Vector3> route;
    explicit PathGenerator(Player* bot) : bot(bot) {}
    bool CalculatePath(float, float, float)
    {
        ++bot->pathSearches;
        route = bot->route;
        return !route.empty();
    }
    bool CalculatePath(float x, float y, float z, float gx, float gy, float gz, bool)
    {
        ++bot->pathSearches;
        route = bot->stairs ? std::vector<Vector3>{{x, y, z}, {gx, gy, gz}} : bot->route;
        return !route.empty();
    }
    auto const& GetPath() const { return route; }
    int GetPathType() const { return bot->pathType; }
};
constexpr int PATHFIND_NORMAL = 1;
float PathLengthCompat(PathGenerator const& path) { return path.bot->routeLength; }

struct WorldPosition
{
    unsigned int mapId;
    float x, y, z;
    WorldPosition() = default;
    WorldPosition(unsigned int map, float x, float y, float z) : mapId(map), x(x), y(y), z(z) {}
    explicit WorldPosition(Player* p) : WorldPosition(p->GetMapId(), p->feet.x, p->feet.y, p->feet.z) {}
    unsigned int GetMapId() const { return mapId; }
    Vector3 getVector3() const { return {x, y, z}; }
    float distance(WorldPosition const& other) const { return (getVector3() - other.getVector3()).length(); }
    static void ExcludeSteepSlopes(PathGenerator&) {}
    std::vector<WorldPosition> fromPointsArray(std::vector<Vector3> const& points) const
    {
        std::vector<WorldPosition> route;
        for (auto const& p : points)
            route.emplace_back(mapId, p.x, p.y, p.z);
        return route;
    }
};

using TravelPath = std::vector<WorldPosition>;
bool RouteEntersMagma(Player* bot, WorldPosition const& start, TravelPath& path, WorldPosition&)
{
    std::vector<MagmaPoint> route;
    for (auto const& point : path)
        route.push_back({point.x, point.y, point.z});
    return CutPathBeforeMagma({start.x, start.y, start.z}, route, [&](MagmaPoint const& point) {
        return bot->magma && point.x >= 3.0f && point.x <= 5.0f && std::fabs(point.y) < 0.15f && point.z <= 0.1f;
    }).cut;
}

bool GateOnBend(std::vector<WorldPosition> const& route)
{
    return std::any_of(route.begin(), route.end(), [](auto const& p) { return p.y == 6; });
}
bool PathTurnPointOnMesh(Player* bot, Vector3& point)
{
    if (bot->landingArea)
    {
        auto const& floor = *bot->landingArea;
        float const distance = LedgeHorizontalDistance({point.x, point.y, point.z}, floor);
        if (distance - bot->landingRadius > 0.2f || std::fabs(floor.z - point.z) > 0.8f)
            return false;
        if (distance > bot->landingRadius)
        {
            float const scale = bot->landingRadius / distance;
            point.x = floor.x + (point.x - floor.x) * scale;
            point.y = floor.y + (point.y - floor.y) * scale;
        }
        point.z = floor.z;
    }
    if (bot->meshZ && std::fabs(*bot->meshZ - point.z) > 0.8f)
        return false;
    return !bot->bridge || point.x >= 35.0f;
}
namespace ai
{
bool DungeonFollowFloorReaches(PlayerbotAI*, Player*, Vector3 const&, Player*, bool = false, bool = true);
bool GroundStopOnFoot(Player*, bool = false) { return true; }
bool FollowLedgeWading(Player*) { return false; }
OwnerTrail const* FollowWalkTrail(PlayerbotAI* ai, Player*, Player*) { return &ai->trail; }
TRACK_PROOF
bool PlayerDungeonShutDoorOnWay(PlayerbotAI* ai, Player*, std::vector<WorldPosition> const& route, Player*)
{
    return ai->playerGateShut && GateOnBend(route);
}
bool RouteCrossesShutDoor(Player* bot, std::vector<WorldPosition> const& route, WorldPosition const&)
{
    return bot->runGateShut && GateOnBend(route);
}
void NoteFollowPlace(Player*, Player*, float, float, float, char const*) {}
bool FormationWalkGuardOn(PlayerbotAI*, Player*) { return false; }
using TrailStep = LedgePoint;
template <class At>
int32 GroundWalkBlockedAt(Player* bot, std::nullptr_t, int32 first, int32 end, At, TrailStep const*)
{
    return bot->unsupported ? first : end;
}
Player* GroundFollowLeader(PlayerbotAI*, Player* bot, Unit* target) { return bot->botLed ? nullptr : target; }
Player* DungeonFormationLeader(PlayerbotAI* ai, Player* bot, Unit* target)
{
    return bot->raid ? nullptr : GroundFollowLeader(ai, bot, target);
}
Player* DungeonFollowGuardLeader(PlayerbotAI* ai, Player* bot, Unit* target)
{
    return FormationStationSameFloor(bot->feet.z, target->feet.z) ? DungeonFormationLeader(ai, bot, target) : nullptr;
}
float LeaderFloorApartYd(PlayerbotAI*, Player*, Unit*) { return 0.0f; }
FormationSlotRead PlayerDungeonFormationSpot(PlayerbotAI*, Player*, Unit*, WorldPosition&, bool = false);
void PlayerDungeonHasShutDoor(PlayerbotAI*, Player*, uint32*, Player*) {}
FormationStationShutDoors RunFormationStationShutDoors(Player*) { return {}; }
}
RETURN_PROOF
FOLLOW_SPOT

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
bool RunFormationStationRouteClear(Player* bot, LastMovement const&, float, float, float, float, unsigned int& left)
{
    ++bot->slotSearches;
    --left;
    return bot->stationRouteClear;
}
bool FinalizeFollowSpot(Player* bot, int, float, float, float, float&, float&, float&)
{
    ++bot->backSearches;
    return false;
}
bool ExitRefusesSpot(Player*, int, float, float, float) { return false; }
bool HealSightWalkWakes(PlayerbotAI*, Player*, WorldPosition const&, void*, bool = false) { return false; }
FormationSlotRead PlayerDungeonFollowSpot(PlayerbotAI*, Player*, WorldPosition&, bool) { return FormationSlotRead::Clear; }

struct Formation { int GetSerial() const { return 1; } };
struct { bool isMoving(Player*) const { return false; } } sServerFacade;
struct WorldTimer { static inline uint32 now = 0; static uint32 getMSTime() { return now; } };

bool StationTick(FormationStationMemory& memory, LastMovement& lastMove, PlayerbotAI* ai, Player* bot, Player* followTarget,
    WorldPosition loc, bool checkedStation, unsigned int nowMs)
{
    WorldTimer::now = nowMs;
    STATION_ENTRY
    Formation setup;
    auto const* formation = &setup;
    Player* const floorLeader = DungeonFormationLeader(ai, bot, followTarget);
    auto const [botX, botY, botZ] = bot->feet;
    auto const [leaderX, leaderY, leaderZ] = followTarget->feet;
    STATION_REST
    FormationStationLeader const leader{leaderX, leaderY, leaderZ, bot->GetMapId(), 1, 1};
    auto const floorGuide = leader;
    FormationStationShutDoors const shutDoors;
    bool const doorNearby = false;
    STATION_CURRENT
    STATION_FEET
    auto const before = memory.slotRead;
    STATION_TICK
    if (FormationStationDropsSlot(before, memory.slotRead) &&
        FormationWalkInFlight(memory, !bot->motion.finalized, bot->motion.destination.x, bot->motion.destination.y))
        bot->motion.finalized = true;
    STATION_STAY
    return memory.wantWalk;
}

constexpr int MOTION_SLOT_DEFAULT = 0;

void StartLanding(PlayerbotAI* ai, MotionMaster& mm)
{
    bool const groundLeader = true, followLanding = true;
    assert(mm.finalized);
    LANDING_CLEAR
    mm.spline = 2;
    mm.finalized = false;
}

void StandLeashFollowDestination(Player* leader, Player* bot, float distance, float, float& x, float&, float&)
{
    x += leader->combatReach + bot->combatReach + distance;
}

struct Follow
{
    PlayerbotAI* ai;
    Player* bot;
    Vector3 sent{};
    std::optional<Vector3> adjustedEnd;
    std::vector<Vector3> attempted;
    std::function<bool(std::vector<Vector3> const&)> launchGuard;
    bool MoveTo2(WorldPosition spot, bool, bool, bool, bool, void*, char const*, void*, bool, bool, Unit*)
    {
        attempted.push_back(spot.getVector3());
        auto const end = adjustedEnd.value_or(spot.getVector3());
        if (!launchGuard({end}))
        {
            ai->lastMove.moveFailReason = MOVE_FAIL_SUPPORT_WALK_PACK;
            return false;
        }
        sent = end;
        return true;
    }
    bool Start(Unit* target, float distance, float angle)
    {
        auto& movement = ai->lastMove;
        ZERO_GUARD
        return false;
    }
};

struct StationRecovery
{
    LastMovement lastMove;
    FormationStationMemory& memory = lastMove.formationStation;
    LedgeStepDownClock clock;
    unsigned int now = 1000;
    Player* bot;

    void FinishLanding()
    {
        auto& movement = lastMove;
        LANDING_RESET
    }

    std::optional<bool> RecoverPlayerFollow(Player* leader, WorldPosition const* retryDestination = nullptr)
    {
        if (bot->botLed)
            return std::nullopt;
        auto& movement = lastMove;
        RECOVERY_REFUSAL
        return TryFollowFromOffMesh(leader, true);
    }

    bool TryFollowFromOffMesh(Player* target, bool)
    {
        PlayerbotAI aiForRecovery;
        auto* ai = &aiForRecovery;
        RECOVERY_LEADER
        return leader && clock.Due(now, bot->feet.x, bot->feet.y, leader->GetGUID().value);
    }

    bool StalledTick(Player* followTarget)
    {
        auto const& movement = lastMove;
        bool const ground = false;
        auto const StepDownOffLedge = [&](Player*) {
            return UseLedgeStepDown(true, bot->pathType == kLandPathIncomplete, 1.0f, false);
        };
        bool moved = false;
        STALLED_STEP
        return false;
    }

    void UpdateOwnerSteps(Player* owner)
    {
        bool const gapTrail = true, ownerUsable = true;
        float const gap = (bot->feet - owner->feet).length();
        auto const GetRange = [](char const*) { return 5.0f; };
        OWNER_PROXIMITY
    }

    bool Finish(PlayerbotAI* ai, Player* leader, WorldPosition slot, std::vector<Vector3> const& route)
    {
        auto* const floorLeader = DungeonFormationLeader(ai, bot, leader);
        std::optional<bool> floorReaches;
        std::optional<Vector3> checkedLanding;
        std::optional<bool> const swim;
        memory.floorSlot = {slot.x, slot.y, slot.z};
        STATION_CHECK
        bool const moved = !route.empty() && (!floorLeader || checkFloor(route.back()));
        STATION_OUTCOME
    }
};

bool DeckLeg(PlayerbotAI* ai, Player* bot, Player* leader, Vector3 landing, Vector3 actual, bool needsMesh)
{
    bool const checkLanding = true;
    unsigned int searchesLeft = 24;
    std::vector<Vector3> const points{bot->feet, actual};
    bool const allowed = [&] {
        DECK_LANDING_PROOF
    }();
    if (!allowed)
        return false;
    bot->feet = actual;
    return true;
}

namespace ai
{
TrailStep GroundFollowPoint(Player const* player) { return {player->feet.x, player->feet.y, player->feet.z}; }
bool GroundDropLeader(PlayerbotAI*, Player*) { return true; }
template <class... Args>
bool GroundDropLine(Player* bot, Player const* leader, Vector3 end, Args... args)
{
    return GroundDropAllowed(GroundFollowPoint(bot), {end.x, end.y, end.z}, GroundFollowPoint(leader),
        0, 0, true, true, args...);
}
template <class Hazard>
bool GroundCrossingLineClear(Player*, Vector3, Vector3, Hazard, bool) { return true; }
DROP_ROUTE
}

template <class Point>
bool GroundWalkSupported(Player*, void*, int, int, Point) { return false; }
enum class CloudWalk { Allow };
CloudWalk CloudWalkVerdict(void*, float, float, float) { return CloudWalk::Allow; }
struct { float targetPosRecalcDistance = 0.1f; } sPlayerbotAIConfig;
constexpr int LINEOFSIGHT_ALL_CHECKS = 0;
namespace VMAP { enum class ModelIgnoreFlags { Nothing }; }
constexpr float INVALID_HEIGHT = -100000.0f;

namespace ai { bool FollowFindClosedDoorOnSegment(Player*, Vector3, Vector3, Vector3&) { return false; } }

bool IslandDescent(PlayerbotAI* ai, Player* bot, Player* leader, LedgePoint landing, bool rim)
{
    bot->landingArea = landing;
    bot->stairs = true;
    struct Map
    {
        float floor;
        float GetHeight(int, float, float, float, bool, float) const { return floor; }

        bool isInLineOfSight(int, float, float, float, float, float, float, int, VMAP::ModelIgnoreFlags) const
        {
            return true;
        }
    } const terrain{landing.z};
    auto const* map = &terrain;
    bool const stalled = true;
    float const range = 15;
    auto const from = bot->feet;
    auto const goal = GroundFollowPoint(leader);
    void* clouds = nullptr;
    auto const unsafe = [](Vector3, bool) { return false; };
    auto const safeRoute = [](Movement::PointsArray const&) { return true; };
    auto const clearLeg = [&](Vector3 a, Vector3 b, bool) {
        return !rim || a.z != from.z || (a.x == b.x && a.y == b.y);
    };
    // No recorded steps of the player here: the walk in his steps has its own replay.
    bool const checkLowLanding = false;
    struct { bool falling; std::vector<int> steps; } const* trail = nullptr;
    auto const FollowFallbackTooLow = [](auto&&...) { return false; };
    auto const CanTryPlayerGroundTrail = [](auto&&...) { return false; };
    auto const connectedFromStart = [] { return false; };
    ISLAND_LANDING_CHECKS
    bool const connected = DungeonFollowFloorReaches(ai, bot, from, leader);
    ISLAND_FLOOR
    auto const score = [](LedgePoint const&) { return 0.0f; };
    auto const walk = [&](Vector3 end, bool) {
        bool blocked = false;
        Movement::PointsArray hop;
        return (safe(end, blocked) || (blocked && rimPath(end, hop))) &&
            DungeonFollowFloorReaches(ai, bot, end, leader);
    };
    ISLAND_LANDING_SEARCH
    return moved;
}

bool DispatchesDrop(Player* bot, Player* dropTarget, bool stalled, bool finalCheck)
{
    bool const followIsland = stalled, approachingDoor = false;
    Movement::PointsArray line{bot->feet, dropTarget->feet}, pointPath = line;
    return finalCheck ? (FINAL_DROP_CHECK) : (FIRST_DROP_CHECK);
}

int main(int argc, char** argv)
{
    assert(argc == 2);
    std::string_view const scenario(argv[1]);
    PlayerbotAI brain;
    Player bot, leader;
    FormationStationMemory memory;
    LastMovement lastMove;
    memory.formation = 1;
    if (scenario == "rubble-return" || scenario == "shallow-stair-return")
    {
        leader.feet = {3482.4f, -3396.7f, 138.2f};
        Vector3 const rubble{3481.2f, -3398.6f, 139.4f};
        WorldPosition slot(47, rubble.x, rubble.y, rubble.z);
        bot.route = {rubble, leader.feet};
        bot.unsupported = scenario == "rubble-return";
        if (!bot.unsupported) // he came down these stairs, so his own steps are up there; on the rubble he never was
            brain.trail.steps.push_back({rubble.x, rubble.y, rubble.z});
        int const searches = bot.unsupported ? 0 : 1;
        auto const expected = bot.unsupported ? FormationSlotRead::Replaced : FormationSlotRead::Clear;
        for (unsigned int tick = 0; tick < 60; ++tick)
        {
            slot = WorldPosition(47, rubble.x, rubble.y, rubble.z);
            brain.now = 1000 + tick * 1000;
            assert(PlayerDungeonFormationSpot(&brain, &bot, &leader, slot) == expected);
        }
        assert(bot.pathSearches == searches);
        for (auto const outsideScope : {0, 1})
        {
            bot.botLed = outsideScope == 0;
            bot.raid = outsideScope == 1;
            slot = WorldPosition(47, rubble.x, rubble.y, rubble.z);
            assert(PlayerDungeonFormationSpot(&brain, &bot, &leader, slot) == FormationSlotRead::Clear);
        }
        assert(bot.pathSearches == searches);
    }
    if (scenario == "refused-floor")
    {
        bot.feet = {3481.2f, -3398.6f, 139.4f};
        leader.feet = {3515.2f, -3406.4f, 135.0f};
        brain.lastMove.BlockFollow(leader.GetGUID(), true);
        bot.groundDrop = 0;
        Follow follow{&brain, &bot};
        follow.adjustedEnd = Vector3{3481.3f, -3400.3f, 140.5f};
        assert(!follow.Start(&leader, 0, 0));
        assert(!follow.attempted.empty());
    }
    if (scenario == "one-station-place")
    {
        bot.feet = {0, 1, 0};
        bot.stairs = true;
        StationRecovery recovery;
        recovery.bot = &bot;
        auto& movement = recovery.lastMove;
        auto& stand = movement.formationStand;
        auto const tick = [&](unsigned int now, WorldPosition slot) {
            recovery.now = now;
            FormationPlayerStandTick(stand, leader.feet.x, leader.feet.y, false, now, 1.5f);
            return StationTick(recovery.memory, movement, &brain, &bot, &leader, slot, false, now);
        };
        FormationPlayerStandTick(stand, 0, 0, false, 1, 1.5f);
        WorldPosition const slot(47, 4, 0, 0);
        assert(tick(1001, slot));
        assert(recovery.Finish(&brain, &leader, slot, {bot.feet, slot.getVector3()}));
        bot.feet = slot.getVector3();
        for (unsigned int now = 2001; now <= 61001; now += 1000)
            assert(!tick(now, WorldPosition(47, -4, 0, 0)));
        assert(bot.pathSearches == 1);
        leader.feet.x = 1.6f;
        assert(tick(62001, WorldPosition(47, 5.6f, 0, 0)));
    }
    if (scenario == "stay-once-placed")
    {
        bot.feet = {4, 0, 0};
        auto& stand = lastMove.formationStand;
        auto const tick = [&](uint32 now, float slotX) {
            if (FormationPlayerStandTick(stand, leader.feet.x, leader.feet.y, false, now, 1.5f))
                memory.settled = false;
            return StationTick(memory, lastMove, &brain, &bot, &leader, WorldPosition(47, slotX, 0, 0), false, now);
        };
        uint32 const stoodAt = 1000 + kFormationPlayerStillMs;
        assert(!tick(1000, 4));
        assert(!tick(stoodAt, 4));
        assert(stand.stands && stand.placed && memory.settled);

        bot.feet.y = 2;
        assert(!tick(stoodAt + 1000, 4));
        assert(stand.placed && !memory.slotFresh && !memory.wantWalk);

        leader.feet.x = 2;
        assert(tick(stoodAt + 2000, 6));
        assert(!stand.placed && memory.slotFresh && memory.wantWalk && memory.slotX == 6);
    }
    if (scenario == "kraul-island-descent" || scenario == "blackfathom-island-descent")
    {
        bool const kraul = scenario == "kraul-island-descent";
        bot.feet = kraul ? Vector3{1984.3f, 1597.2f, 83.0f} : Vector3{-304.6f, 87.2f, -52.2f};
        leader.feet = kraul ? Vector3{1994.0f, 1615.0f, 83.8f} : Vector3{-304.6f, 87.2f, -49.0f};
        LedgePoint landing = kraul ? LedgePoint{1984.0f, 1598.4f, 80.25f} : LedgePoint{-306.7f, 88.3f, -57.9f};
        assert(!GroundDropAllowed(GroundFollowPoint(&bot), landing, GroundFollowPoint(&leader), 0, 0, true, true));
        bot.landingRadius = 0.0f;
        assert(!IslandDescent(&brain, &bot, &leader, landing, false));
        bot.landingRadius = 0.6f;
        for (bool rim : {false, true})
        {
            assert(IslandDescent(&brain, &bot, &leader, landing, rim));
            bot.pathType = kLandPathNoPath;
            assert(!IslandDescent(&brain, &bot, &leader, landing, rim));
            bot.pathType = PATHFIND_NORMAL;
        }
        for (float depth : {8.0f, 9.0f})
        {
            landing.z = bot.feet.z - depth;
            assert(GroundDropAllowed(GroundFollowPoint(&bot), landing, landing, 0, 0, true, true) == (depth == 8.0f));
            for (bool rim : {false, true})
                assert(IslandDescent(&brain, &bot, &leader, landing, rim) == (depth == 8.0f));
        }
    }
    if (scenario == "unstalled-nopath-drop")
    {
        bot.feet = {0, 0, 3};
        leader.feet = {2, 0, 0};
        bot.route = {bot.feet, leader.feet};
        for (bool finalCheck : {false, true})
        {
            bot.pathType = kLandPathNoPath;
            assert(!DispatchesDrop(&bot, &leader, false, finalCheck));
            assert(DispatchesDrop(&bot, &leader, true, finalCheck));
            bot.pathType = PATHFIND_NORMAL;
            assert(DispatchesDrop(&bot, &leader, false, finalCheck));
        }
        assert(bot.pathSearches == 4);
    }
    if (scenario == "interrupted")
    {
        MotionMaster motion;
        StartLanding(&brain, motion);
        motion.OnLeaderMove();
        assert(motion.spline == 2);
    }
    if (scenario == "station-during-rim-descent")
    {
        bot.feet = {0, 0, 5};
        leader.feet = {6, 0, 0};
        LedgePoint const landing{2, 0, 2};
        brain.trail.steps.push_back({landing.x, landing.y, landing.z});
        assert(IslandDescent(&brain, &bot, &leader, landing, true));
        StationRecovery recovery;
        recovery.bot = &bot;
        auto& station = recovery.memory;
        station.formation = 1;
        station.slotX = landing.x;
        FormationStationAimed(station, bot.feet.x, bot.feet.y, 1000, true);
        StartLanding(&brain, bot.motion);
        bot.motion.destination = {landing.x, landing.y, landing.z};
        recovery.FinishLanding();
        WorldPosition const slot(47, landing.x, landing.y, landing.z);
        bot.feet = {landing.x, landing.y, 3.5f};
        StationTick(station, recovery.lastMove, &brain, &bot, &leader, slot, false, 1600);
        assert(!station.floorChecks.probeMs && !recovery.lastMove.gapFloorBlocked);
        assert(station.slotRead == FormationSlotRead::Clear && !bot.motion.finalized);
        bot.motion.finalized = true;
        bot.feet = bot.motion.destination;
        StationTick(station, recovery.lastMove, &brain, &bot, &leader, slot, false, 2200);
        assert(station.floorChecks.feet && station.floorChecks.feet->reaches);
        ++bot.motion.spline;
        bot.motion.finalized = false;
        bot.feet.z = 3.5f;
        StationTick(station, recovery.lastMove, &brain, &bot, &leader, slot, false, 2800);
        assert(station.slotRead == FormationSlotRead::NoSpot && bot.motion.finalized);
    }
    if (scenario == "magma-onward")
    {
        bot.feet = {2, 0, 0};
        leader.feet = {6, 0, 0};
        bot.meshZ = 0;
        bot.stairs = true;
        assert(DungeonFollowFloorReaches(&brain, &bot, bot.feet, &leader));
        bot.magma = true;
        LedgePoint chosen;
        unsigned int tried = 0;
        assert(TryFollowIslandLanding({0, 0, 3}, GroundFollowPoint(&leader), false, [&](LedgePoint& p) {
            p.z = 0;
            return LedgeHorizontalDistance(p, {2, 0, 0}) < 0.1f || LedgeHorizontalDistance(p, {0, 2, 0}) < 0.1f;
        }, [&](LedgePoint const& p) {
            return (Vector3{p.x, p.y, p.z} - leader.feet).length();
        }, [&](LedgePoint const& p) {
            ++tried;
            if (!DungeonFollowFloorReaches(&brain, &bot, {p.x, p.y, p.z}, &leader))
                return false;
            chosen = p;
            return true;
        }));
        assert(tried == 2 && LedgeHorizontalDistance(chosen, {0, 2, 0}) < 0.1f);
        assert(!DungeonFollowFloorReaches(&brain, &bot, bot.feet, &leader));
    }
    if (scenario == "cached-no-second-search")
    {
        brain.pack = true;
        bot.botLed = true;
        WorldPosition const slot(47, 8, 0, 0);
        // The first tick only waits: its sight rays ran out. The next one searches, and its answer is kept.
        StationTick(memory, lastMove, &brain, &bot, &leader, slot, true, 1500);
        assert(!memory.checkedSlot && memory.slotRead == FormationSlotRead::Waiting && bot.slotSearches == 0);
        StationTick(memory, lastMove, &brain, &bot, &leader, slot, true, 1600);
        int const searches = bot.slotSearches;
        assert(searches > 0 && searches <= 3);
        assert(brain.packReads == 2 && bot.takenReads == 2);
        for (auto const now : {1700u, 1800u, 3500u})
        {
            StationTick(memory, lastMove, &brain, &bot, &leader, slot, true, now);
            assert(memory.checkedSlot && memory.checkedSlot->read == FormationSlotRead::NoSpot);
            assert(memory.slotRead == FormationSlotRead::Replaced && memory.slotX == leader.feet.x);
        }
        assert(brain.packReads == 2 && bot.takenReads == 2 && bot.backSearches == 0 && bot.slotSearches == searches);
    }
    if (scenario == "kraul-stationary-perch")
    {
        leader.feet = {1985.1f, 1603.0f, 80.3f};
        bot.feet = {1984.3f, 1597.2f, 83.0f};
        WorldPosition const slot(47, 1983.0f, 1597.4f, 80.9f);
        StationTick(lastMove.formationStation, lastMove, &brain, &bot, &leader, slot, false, 1000);
        assert(lastMove.formationStation.leaderStands && !lastMove.formationStation.wantWalk);
        assert(lastMove.formationStation.slotRead == FormationSlotRead::NoSpot);
        assert(lastMove.gapFloorBlocked && lastMove.gapBlocked == leader.GetGUID());
    }
    if (scenario == "bot-led-base-parity")
    {
        WorldPosition const slot(47, 4, 0, 0);
        bot.botLed = true;
        bot.stationRouteClear = true;
        bot.pathType = kLandPathNoPath;
        StationTick(memory, lastMove, &brain, &bot, &leader, slot, true, 1500);
        assert(memory.slotRead == FormationSlotRead::Clear && memory.wantWalk);
        assert(!memory.floorChecks.leader && bot.pathSearches == 0);
        WorldPosition unchecked(47, slot.x, slot.y, -3);
        assert(PlayerDungeonFormationSpot(&brain, &bot, &leader, unchecked, true) == FormationSlotRead::Clear);
        bot.feet = {2, 0, 4};
        StationRecovery recovery;
        recovery.bot = &bot;
        assert(!recovery.StalledTick(&leader));
        recovery.now += kLedgeStandStillMs;
        assert(!recovery.StalledTick(&leader) && recovery.clock.target == 0);
        bot.pathType = kLandPathIncomplete;
        assert(recovery.StalledTick(&leader));
    }
    if (scenario == "landing-clears-slot" || scenario == "floor-change-clears-slot")
    {
        bot.feet = {2, 0, 2.5f};
        brain.trail.steps.push_back({3, 0, 2.5f});
        WorldPosition const slot(47, 4, 0, 0);
        StationRecovery recovery;
        recovery.bot = &bot;
        auto& station = recovery.memory;
        StationTick(station, recovery.lastMove, &brain, &bot, &leader, slot, false, recovery.now);
        assert(station.wantWalk);
        assert(!recovery.Finish(&brain, &leader, slot, {bot.feet, {3, 0, 2.5f}}));
        LeaderFloorPoint const original{slot.x, slot.y, slot.z};
        assert(station.floorChecks.Refused(original));
        if (scenario == "landing-clears-slot")
        {
            recovery.FinishLanding();
            assert(!station.floorChecks.Refused(original));
        }
        bot.feet.z = slot.z;
        StationTick(station, recovery.lastMove, &brain, &bot, &leader, slot, false, 2000);
        assert(!station.floorChecks.Refused(original));
        assert(station.slotRead == FormationSlotRead::Clear && station.wantWalk);
    }
    if (scenario == "shelf")
    {
        bot.feet = {4.8f, 0, -3};
        WorldPosition const slot(47, 4, 0, 0);
        memory.floorChecks.probeMs = 1000;
        StationTick(memory, lastMove, &brain, &bot, &leader, slot, false, 1200);
        assert(memory.slotRead == FormationSlotRead::Waiting && !memory.settled);
        StationTick(memory, lastMove, &brain, &bot, &leader, slot, false, 1600);
        assert(memory.slotRead == FormationSlotRead::NoSpot && !memory.settled);
        StationTick(memory, lastMove, &brain, &bot, &leader, slot, false, 2200);
        assert(memory.slotRead == FormationSlotRead::NoSpot && !memory.floorChecks.Refused({slot.x, slot.y, slot.z}));
        bot.feet.z = slot.z;
        StationTick(memory, lastMove, &brain, &bot, &leader, slot, false, 2800);
        assert(memory.slotRead == FormationSlotRead::Clear && memory.settled);
    }
    if (scenario == "nearby-feet-recovery")
    {
        bot.feet = {2.5f, 0, 3};
        WorldPosition const slot(47, 2, 0, 0);
        bot.route = {slot.getVector3(), leader.feet};
        StationRecovery recovery;
        recovery.bot = &bot;
        memory.floorChecks.probeMs = 1000;
        StationTick(memory, recovery.lastMove, &brain, &bot, &leader, slot, false, 1200);
        assert(memory.slotRead == FormationSlotRead::Waiting && !recovery.lastMove.gapFloorBlocked);
        StationTick(memory, recovery.lastMove, &brain, &bot, &leader, slot, false, 1600);
        assert(memory.slotRead == FormationSlotRead::NoSpot && !memory.wantWalk);
        assert(recovery.lastMove.gapFloorBlocked && recovery.lastMove.gapBlocked == leader.GetGUID());
        assert(!memory.floorChecks.Refused({slot.x, slot.y, slot.z}));
        recovery.now = 1600;
        assert(recovery.RecoverPlayerFollow(&leader) == false);
        recovery.now += kLedgeStandStillMs;
        recovery.UpdateOwnerSteps(&leader);
        assert(recovery.RecoverPlayerFollow(&leader) == true);
    }
    if (scenario == "station-recovery")
    {
        bot.feet = {2, 0, 2};
        brain.trail.steps.push_back({1, 0, 2});
        bot.route = {bot.feet, {1.5f, 0, 2}, {1, 0, 2}};
        bot.pathType = 2;
        StationRecovery recovery;
        recovery.bot = &bot;
        assert(!recovery.RecoverPlayerFollow(&leader).has_value());
        assert(!recovery.Finish(&brain, &leader, WorldPosition(47, 1, 0, 2), bot.route));
        assert(recovery.lastMove.moveFailReason == MOVE_FAIL_DISCONNECTED_LANDING);
        assert(recovery.memory.slotRead == FormationSlotRead::NoSpot && recovery.lastMove.gapFloorBlocked);
        assert(recovery.clock.target == leader.GetGUID().value);
        recovery.now += kLedgeStandStillMs / 2;
        recovery.UpdateOwnerSteps(&leader);
        assert(recovery.RecoverPlayerFollow(&leader) == false);
        recovery.now += kLedgeStandStillMs / 2;
        recovery.UpdateOwnerSteps(&leader);
        assert(recovery.RecoverPlayerFollow(&leader) == true);
    }
    if (scenario == "empty-station-route")
    {
        bot.feet = {2, 0, 2};
        WorldPosition const slot(47, 4, 0, 0);
        bot.route = {slot.getVector3(), leader.feet};
        assert(DungeonFollowFloorReaches(&brain, &bot, slot.getVector3(), &leader, true));
        StationRecovery recovery;
        recovery.bot = &bot;
        recovery.memory.floorChecks.probeMs = recovery.now - 100;
        for (int attempt = 1; attempt <= kFormationStationAims; ++attempt)
        {
            StationTick(recovery.memory, recovery.lastMove, &brain, &bot, &leader, slot, false, recovery.now);
            assert(recovery.memory.wantWalk);
            recovery.lastMove.moveFailReason = MOVE_FAIL_EMPTY_ROUTE;
            assert(!recovery.Finish(&brain, &leader, slot, {}));
            assert(recovery.memory.aims == attempt);
            assert(recovery.lastMove.gapFloorBlocked); // a new slot is probed at once
            assert(!recovery.memory.floorChecks.Refused({slot.x, slot.y, slot.z}));
            recovery.now += kFormationStationReaimMs;
        }
        StationTick(recovery.memory, recovery.lastMove, &brain, &bot, &leader, slot, false, recovery.now);
        assert(recovery.memory.gaveUp && !recovery.memory.wantWalk);
        recovery.now += kLedgeStandStillMs;
        recovery.UpdateOwnerSteps(&leader);
        assert(recovery.RecoverPlayerFollow(&leader) == true);
    }
    if (scenario == "unmeshed-deck")
    {
        bot.bridge = true;
        leader.feet = {40, 0, 0};
        assert(DeckLeg(&brain, &bot, &leader, {15, 0, 0}, {15, 0, 0}, false));
        assert(DeckLeg(&brain, &bot, &leader, {30, 0, 0}, {30, 0, 0}, false));
        assert(!DeckLeg(&brain, &bot, &leader, {35, 0, 0}, {35, 0, 0}, true));
        assert(!DeckLeg(&brain, &bot, &leader, {34.9f, 0, 0}, {35, 0, 0}, false));
        bot.route = {{35, 0, 0}, leader.feet};
        assert(DeckLeg(&brain, &bot, &leader, {34.9f, 0, 0}, {35, 0, 0}, false));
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
    if (scenario == "combat-reach-offset")
    {
        bot.groundDrop = 2.5f;
        Follow follow{&brain, &bot};
        assert(follow.Start(&leader, 4.0f, 0));
        assert(follow.attempted.size() == 2);
        assert(follow.attempted.front().x == 7.0f && follow.attempted.front().z == -2.5f);
        assert(follow.sent.x == leader.feet.x && follow.sent.z == leader.feet.z);
    }
    if (scenario == "kraul-copied-path-start")
    {
        leader.feet = {1985.1f, 1603.0f, 80.3f};
        bot.meshZ = leader.feet.z;
        for (float dz : {2.7f, 3.0f})
        {
            bot.feet = {1984.3f, 1597.2f, leader.feet.z + dz};
            bot.route = {bot.feet, leader.feet};
            assert(!DungeonFollowFloorReaches(&brain, &bot, bot.feet, &leader));
        }
        assert(bot.pathSearches == 0);
        bot.feet.z = *bot.meshZ;
        bot.route.front() = bot.feet;
        assert(DungeonFollowFloorReaches(&brain, &bot, bot.feet, &leader));
    }
    if (scenario == "connected-stairs-two-checks")
    {
        bot.stairs = true;
        WorldPosition slot(47, 2, 0, -3);
        assert(PlayerDungeonFormationSpot(&brain, &bot, &leader, slot) == FormationSlotRead::Clear);
        Follow follow{&brain, &bot};
        follow.adjustedEnd = Vector3{5.5f, 0, -3};
        assert(follow.Start(&leader, 2.0f, 0));
        assert(follow.sent.x == 5.5f && follow.attempted.size() == 1 && bot.pathSearches == 2);
        follow.adjustedEnd->x = 5.75f;
        assert(!follow.Start(&leader, 2.0f, 0));
        assert(follow.attempted.size() == 2 && bot.pathSearches == 2);
        assert(brain.lastMove.moveFailReason == MOVE_FAIL_NONE);
        assert(PlayerDungeonFormationSpot(&brain, &bot, &leader, slot) == FormationSlotRead::Clear);
        brain.now += kFormationStationReaimMs;
        assert(follow.Start(&leader, 2.0f, 0));
        assert(follow.sent.x == 5.75f && follow.attempted.size() == 3 && bot.pathSearches == 3);
    }
    if (scenario == "adjusted-landing-and-recorded-rise")
    {
        bot.feet = {0, 1, 0};
        leader.feet = {0, 0, 0};
        WorldPosition const slot(47, 4, 0, 0);
        Vector3 const raised{4, 0, 1.25f};
        WorldPosition landing(47, raised.x, raised.y, raised.z);
        assert(PlayerDungeonFormationSpot(&brain, &bot, &leader, landing, true) == FormationSlotRead::Replaced);
        StationRecovery recovery;
        recovery.bot = &bot;
        assert(!recovery.Finish(&brain, &leader, slot, {bot.feet, raised}));
        assert(bot.pathSearches == 0);

        auto const reaches = [&] {
            return FormationSpotRiseAllowed(&brain, &bot, &leader, raised.x, raised.y, raised.z);
        };
        brain.trail.steps.push_back({raised.x, raised.y, raised.z});
        assert(reaches());
        brain.trail.steps.back().jump = true;
        leader.feet.z = 0.3f;
        assert(reaches());
        leader.feet.z = 0;
        assert(!reaches());
        brain.trail.steps.back().jump = false;
        leader.feet.x = 0.6f;
        assert(reaches());
    }
}
"""


class FollowIslandReplay(unittest.TestCase):
    def test_follow_regressions(self):
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        start = dispatch.index("if (followLanding && groundLeader)")
        stop = dispatch.index("mm.Update(0); // Idle initialization", start)
        trigger_start = STATION.index("            std::vector<StandPullIdlePack> idle;\n", STATION.index(
            "// #1265: a slot an idle enemy would wake at is refused"))
        trigger_end = STATION.index("}, apartYd);", trigger_start) + len("}, apartYd);")
        trigger_entry = STATION.index("\n", STATION.index('LastMovement& lastMove =')) + 1
        trigger_scope = STATION[trigger_entry:STATION.index("if (ai->IsStateActive(", trigger_entry)]
        follow = body(MOVE, "bool MovementAction::GuardedFollow(")
        recover = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        off_mesh = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        deck_guard = off_mesh[off_mesh.index("G3D::Vector3 meshEnd = points.back();"):].split("\n        };", 1)[0]
        checks_start = off_mesh.index("\n    };", off_mesh.index("auto const safeRoute =")) + len("\n    };")
        floor_start = off_mesh.index("auto const floor = [&](ai::LedgePoint& point)")
        drop = (ROOT / "forever/src/host/TbGroundFollowWalk.h").read_text()
        first_drop, final_drop = re.findall(r"ai::GroundDropRoute\(bot, dropTarget, (?:line|pointPath), [^)]+\)", dispatch)
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        stalled = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        owner = body((ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text(), "void PlayerbotAI::UpdateOwnerSteps()")
        near_owner = owner.index("if (gapTrail && ownerUsable && gap <= GetRange")
        proximity = owner[near_owner:owner.index("if (recordSteps", near_owner)]
        fixtures = {
            "LANDING_CLEAR": dispatch[start:stop],
            "LANDING_RESET": off_mesh[off_mesh.index("movement.directFollowerSplineId ="):
                                      off_mesh.index("auto const& actual = checkLanding")],
            "STATION_ENTRY": trigger_scope.replace("FormationStationMemory& memory = lastMove.formationStation;", ""),
            "STATION_REST": STATION[STATION.index("bool const resting ="):
                                    STATION.index("std::uint32_t doorRevision =")],
            "STATION_CURRENT": STATION[STATION.index(" : leader;\n") + len(" : leader;\n"):
                                       STATION.index("// The common case after a walk:")],
            "STATION_FEET": STATION[STATION.index("bool const leaderStillSinceSettle ="):
                                    STATION.index("WorldPosition loc = formation->GetLocation();")],
            "STATION_TICK": STATION[trigger_start:trigger_end],
            "STATION_STAY": STATION[STATION.index("if (resting && memory.settled"):
                                    STATION.index("if (!memory.wantWalk)")],
            "RETURN_PROOF": body(MOVE, "bool ai::DungeonFollowFloorReaches(") + "\n}",
            "TRACK_PROOF": body(MOVE, "static bool FollowStepNearHeight(") + "\n}\n" +
                           body(MOVE, "bool ai::FormationSpotRiseAllowed(").replace("bool ai::", "bool ", 1) + "\n}",
            "FOLLOW_SPOT": body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFormationSpot(").replace(
                'ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get()', "ai->lastMove"
            ).replace("WorldTimer::getMSTime()", "ai->now") + "\n}",
            "RECOVERY_REFUSAL": recover[recover.index("bool const refused ="):recover.index("uint32 const now")],
            "RECOVERY_LEADER": off_mesh[off_mesh.index("Player* const leader ="):off_mesh.index("if (!leader ||")],
            "OWNER_PROXIMITY": proximity.replace(
                'aiObjectContext->GetValue<LastMovement&>("last movement")->Get()', "lastMove"),
            "STALLED_STEP": stalled[stalled.index("if (!ground && movement.gapBlocked.IsEmpty()"):stalled.index(
                "if (!ground && !watch.WalkDue(nowMs))")].rsplit("}", 1)[0],
            "STATION_CHECK": station[station.index("auto const checkFloor ="):station.index(
                "if (ai::RunFormationStationApplies(")],
            "STATION_OUTCOME": station[station.index("bool const noRoute ="):].replace("WorldTimer::getMSTime()", "now"),
            "DECK_LANDING_PROOF": deck_guard.replace("(!savedGuard || savedGuard(points))", "true"),
            "DROP_ROUTE": body(drop, "inline bool GroundDropRoute(") + "\n}",
            "FIRST_DROP_CHECK": first_drop,
            "FINAL_DROP_CHECK": "!approachingDoor && " + final_drop,
            "ISLAND_LANDING_CHECKS": off_mesh[checks_start:off_mesh.index("auto const walk =", checks_start)].replace(
                "ai::FollowFallbackTooLow(", "FollowFallbackTooLow("),
            "ISLAND_FLOOR": off_mesh[floor_start:off_mesh.index("\n        };", floor_start)] + "\n        };",
            "ISLAND_LANDING_SEARCH": off_mesh[off_mesh.index("bool const moved = ai::TryFollowIslandLanding("):
                                            off_mesh.index("if (!connected)\n            movement.followIslandStep.Probed(")],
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
            scenarios = ("interrupted", "station-during-rim-descent", "magma-onward",
                         "cached-no-second-search", "kraul-stationary-perch", "bot-led-base-parity",
                         "kraul-island-descent", "blackfathom-island-descent",
                         "landing-clears-slot", "floor-change-clears-slot", "combat-reach-offset",
                         "rubble-return", "shallow-stair-return", "refused-floor", "one-station-place", "stay-once-placed",
                         "kraul-copied-path-start", "connected-stairs-two-checks",
                         "shelf", "nearby-feet-recovery",
                         "station-recovery", "unstalled-nopath-drop",
                         "empty-station-route", "unmeshed-deck", "detour", "gate", "zero",
                         "adjusted-landing-and-recorded-rise")
            for scenario in scenarios:
                with self.subTest(scenario=scenario):
                    subprocess.run([str(exe), scenario], check=True)


if __name__ == "__main__":
    unittest.main()
