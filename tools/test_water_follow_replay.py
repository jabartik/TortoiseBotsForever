"""Replay water-follow decisions with a stubbed map and movement dispatch."""
import sys
import math
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_player_dungeon_follow_replay import follow_stalled
from test_water_reach_wiring import ACTIONS, FOLLOW, MOVE, ROOT, body


FIXTURE = r"""
#include "ai/playerbot/DungeonFollowStallPolicy.h"
#include "ai/playerbot/DungeonFollowHoldPolicy.h"
#include "ai/playerbot/FormationStationPolicy.h"
#include "ai/playerbot/PlayerSwimFollowPolicy.h"
#include "ai/playerbot/RouteReplayPolicy.h"
#include "ai/playerbot/SwimPathPolicy.h"
#include "ai/playerbot/policy/move/BotSwimPolicy.h"
#include "ai/playerbot/policy/combat/LeaderFightJoinPolicy.h"
#include "ai/playerbot/policy/move/OwnerShorePolicy.h"
#include "ai/playerbot/policy/move/OwnerTrailPolicy.h"
#include "ai/playerbot/policy/move/UnderwaterShorePolicy.h"
#include <cassert>
#include <cstdio>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

using namespace ai;
using uint32 = std::uint32_t;
using int32 = std::int32_t;
constexpr float INVALID_HEIGHT = -100000.0f;
WADE_SAMPLES
struct Event {};
enum { LINEOFSIGHT_ALL_CHECKS, FOLLOW_MOTION_TYPE, LIQUID_MAP_NO_WATER = kLiquidNoWater, BREATH_TIMER, MOVE_SWIM,
    SPELL_AURA_WATER_BREATHING };
enum { LIQUID_MAP_IN_WATER = kLiquidInWater, LIQUID_MAP_UNDER_WATER = kLiquidUnderWater,
    LIQUID_MAP_WATER_WALK = kLiquidWaterWalk, MOVEMENTFLAG_SWIMMING = 1 };
struct ObjectGuid
{
    int value = 0;
    ObjectGuid() = default;
    ObjectGuid(int v) : value(v) {}
    bool IsEmpty() const { return value == 0; }
    bool operator==(ObjectGuid other) const { return value == other.value; }
    bool operator!=(ObjectGuid other) const { return !(*this == other); }
};
enum class BotState { BOT_STATE_COMBAT };
namespace VMAP { enum class ModelIgnoreFlags { Nothing }; }
struct LiquidData { uint32 type_flags = kLiquidTypeWater; float level = 0, depth_level = 0; };
uint32 ClassicLiquidFlags(uint32 flags) { return flags; }
struct TerrainInfo
{
    float surface = -50.0f;
    bool phased = false;
    bool oceanFloor = false;
    std::function<float(float, float)> floor;
    std::function<float(float, float)> upperFloor;
    std::function<uint32(float, float)> liquidType;
    float Floor(float x, float y) const { return floor ? floor(x, y) : -80.0f; }
    float FloorAt(float x, float y, float z) const
    {
        float const upper = upperFloor ? upperFloor(x, y) : INVALID_HEIGHT;
        return upper > INVALID_HEIGHT && z >= upper ? upper : Floor(x, y);
    }
};
uint32 TerrainLiquidStatus(TerrainInfo const* terrain, float x, float y, float z, LiquidData* liquid)
{
    liquid->level = terrain->surface;
    liquid->depth_level = terrain->FloorAt(x, y, z);
    if (terrain->liquidType)
        liquid->type_flags = terrain->liquidType(x, y);
    if (liquid->depth_level >= terrain->surface)
        return LIQUID_MAP_NO_WATER;
    uint32 const floorBit = terrain->oceanFloor && z <= liquid->depth_level ? 0x10 : 0;
    if (terrain->upperFloor && z > liquid->level && z <= liquid->level + 0.1f)
        return kLiquidWaterWalk;
    return (z <= terrain->surface ? kLiquidInWater : kLiquidAboveWater) | floorBit;
}
struct Map
{
    TerrainInfo terrain;
    bool clear = true, dungeon = true, playerLed = true;
    bool unevenBottom = false, shutDoor = false, mixedWalk = false;
    bool hazardOnLine = false;
    bool breathLiquidKnown = true;
    std::optional<FollowHoldPack> idlePack;
    int id = 1;
    std::optional<float> roofZ;
    std::vector<std::pair<std::string, FollowTrailPoint>> followPlaces;
    std::function<bool(float, float, float, float)> sight;
    std::function<bool(float, float, float, float)> rim;
    std::function<bool(float, float)> walkableEnd;
    mutable std::pair<float, float> staticSight, phasedSight;
    bool IsDungeon() const { return dungeon; }
    bool IsRaid() const { return false; }
    TerrainInfo const* GetTerrain() const { return &terrain; }
    float GetHeight(int, float x, float y, float z, bool, float) const { return terrain.FloorAt(x, y, z); }
    uint32 GetLiquidStatus(int, float x, float y, float z, int, LiquidData* liquid) const
    {
        return TerrainLiquidStatus(&terrain, x, y, z, liquid);
    }
    bool ClearsBottom(float startZ, float endZ) const
    {
        return !unevenBottom || (startZ >= -53.5f && endZ >= -69.5f);
    }
    bool isInLineOfSight(int, float x1, float y1, float startZ, float x2, float y2, float endZ,
        int, VMAP::ModelIgnoreFlags) const
    {
        phasedSight = {startZ, endZ};
        bool const crossesRoof = roofZ && ((startZ > *roofZ) != (endZ > *roofZ));
        return clear && !crossesRoof && ClearsBottom(startZ, endZ) &&
            (!sight || sight(x1, y1, x2, y2)) && (!rim || rim(x1, startZ, x2, endZ));
    }
};
namespace G3D { using Vector3 = FollowTrailPoint; }
struct Spline
{
    FollowTrailPoint end{};
    uint32 id = 0;
    bool finalized = true;
    uint32 GetId() const { return id; }
    bool Initialized() const { return id != 0; }
    bool Finalized() const { return finalized; }
    FollowTrailPoint const& FinalDestination() const { return end; }
};
struct Motion { int GetCurrentMovementGeneratorType() const { return FOLLOW_MOTION_TYPE; } };
struct Group { bool IsLeader(ObjectGuid) const { return true; } };
struct Unit
{
    Map* map;
    float x, y, z;
    bool wet = true;
    bool fighting = false;
    bool wading = false;
    bool seated = false;
    Spline spline;
    Spline* movespline = &spline;
    Motion motion;
    int32 breathMs = -1;
    bool breathesWater = false;
    int guid = 1;
    Motion* GetMotionMaster() { return &motion; }
    Map* GetMap() const { return map; }
    Map* FindMap() const { return map; }
    int GetMapId() const { return map->id; }
    int GetInstanceId() const { return 1; }
    Group const* GetGroup() const { static Group group; return &group; }
    bool IsPlayer() const { return true; }
    bool IsNonMeleeSpellCast(bool, bool, bool) const { return false; }
    float GetExactDist(float a, float b, float c) const { return std::hypot(x - a, y - b, z - c); }
    float GetExactDist(Unit* other) const { return GetExactDist(other->x, other->y, other->z); }
    ObjectGuid GetGUID() const { return guid; }
    bool IsInWorld() const { return true; }
    bool GetVehicle() const { return false; }
    bool IsAlive() const { return true; }
    bool IsInCombat() const { return fighting; }
    bool IsSitState() const { return seated; }
    bool IsBeingTeleported() const { return false; }
    bool GetTransport() const { return false; }
    bool IsInFlight() const { return false; }
    bool IsFlying() const { return false; }
    bool IsFalling() const { return false; }
    bool HasAuraType(int aura) const { return aura == SPELL_AURA_WATER_BREATHING && breathesWater; }
    Unit* ToPlayer() { return this; }
    uint32 GetLiquidStatus() const
    {
        if (map->terrain.upperFloor)
        {
            LiquidData liquid{};
            return map->GetLiquidStatus(0, x, y, z, 0, &liquid);
        }
        return !wet ? kLiquidNoWater : z < map->terrain.surface ?
            kLiquidInWater | (map->terrain.oceanFloor && wading ? 0x10 : 0) : kLiquidWaterWalk;
    }
    bool HasUnitMovementFlag(int) const { return wet && !wading; }
    bool IsInWater() const { return wet && z <= map->terrain.surface; }
    bool IsUnderWater() const { return wet && z + GetCollisionHeight() < map->terrain.surface; }
    bool IsWithinLOS(float tx, float ty, float tz, int checks) const
    {
        return map->isInLineOfSight(0, x, y, z, tx, ty, tz, checks, VMAP::ModelIgnoreFlags::Nothing);
    }
    bool IsWithinLOSInMap(Unit* other, int) const
    {
        return map->isInLineOfSight(0, x, y, z, other->x, other->y, other->z, 0, VMAP::ModelIgnoreFlags::Nothing);
    }
    int32 GetMirrorTimerLeft(int) const { return breathMs; }
    float GetSpeed(int) const { return 4.7f; }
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
    float sqDistance2d(WorldPosition const& other) const { return std::pow(x - other.x, 2) + std::pow(y - other.y, 2); }
    WorldPosition operator+(WorldPosition const& p) const { return {mapId, x + p.x, y + p.y, z + p.z}; }
    WorldPosition operator-(WorldPosition const& p) const { return {mapId, x - p.x, y - p.y, z - p.z}; }
    WorldPosition operator*(float f) const { return {mapId, x * f, y * f, z * f}; }
    WorldPosition getVector3() const { return *this; }
    auto toPointsArray(std::vector<WorldPosition> const& points) const { return points; }
    float getPathLength(std::vector<WorldPosition> const& path) const { return GetPathLength(path); }
    static inline uint32 pathType = kPathTypeNormal;
    static inline unsigned pathSearches = 0;
    static std::vector<WorldPosition> pathAnswer;
    static uint32 LastPathStepType() { return pathType; }
    std::vector<WorldPosition> getPathStepFrom(WorldPosition const& start, Unit* bot, bool) const
    {
        ++pathSearches;
        if (bot->map->walkableEnd && !bot->map->walkableEnd(x, y))
            return {};
        return pathAnswer.empty() ? std::vector<WorldPosition>{start, *this} : pathAnswer;
    }
    float GetPathLength(std::vector<WorldPosition> const& path) const
    {
        float length = 0.0f;
        for (std::size_t i = 1; i < path.size(); ++i)
            length += path[i - 1].distance(path[i]);
        return length;
    }
    bool isPathTo(std::vector<WorldPosition> const&, float, float) const { return true; }
};
std::vector<WorldPosition> WorldPosition::pathAnswer;
struct PackHoldResult { bool hold = false; };
struct TravelPath
{
    TravelPath() = default;
    explicit TravelPath(std::vector<WorldPosition> path) : points(std::move(path)) {}
    std::vector<WorldPosition> points;
    void addPath(std::vector<WorldPosition> path) { points = std::move(path); }
    void ClipPath(struct PlayerbotAI*, Unit*, bool, PackHoldResult*) {}
    void ClipBeforePack(struct PlayerbotAI*, Unit* bot, bool, PackHoldResult& pack, bool alongRoute)
    {
        if (!alongRoute || !bot->map->idlePack)
            return;
        std::vector<FollowHoldPoint> route{{bot->x, bot->y, bot->z}};
        for (auto const& point : points)
            route.push_back({point.x, point.y, point.z});
        pack.hold = FindFollowHoldPoint(route.data(), route.size(), &*bot->map->idlePack, 1,
            kDungeonFollowHoldMarginYd).hold;
    }
};
namespace TortoiseBots::aoe
{
    bool PlayerLedDungeon(Unit* bot) { return bot->map->IsDungeon() && bot->map->playerLed; }
}
namespace TortoiseBots::run { OwnerRunRole RunRoleOf(Unit*); }
struct LastMovement
{
    FormationStationMemory formationStation;
    bool followLevelPlace = false;
    struct { bool IsEmpty() const { return true; } } gapBlocked;
    DungeonFollowStallWatch groundFollowStall;
    ObjectGuid groundFollowTarget;
    uint32 groundFollowInstance = 0, groundFollowTransition = 0, playerOrderMs = 0;
    RefusedFollowWalk<TrailStep> refusedFollowWalk;
    void ClearFollowRefusal() {}
    struct { uint32 splineId = 0; } playerDungeonDoors;
    uint32 directFollowerSplineId = 0;
    uint32 gapDropSpline = 0;
    uint32 breathUnderwaterSinceMs = 0, breathSurfaceSinceMs = 0, breathRetrySinceMs = 0;
    std::optional<BreathSearchRetry> breathSearchRetry;
    std::optional<uint32> breathSwimSpline;
    bool breathNoAirReported = false;
    void ClearBreathSearch()
    {
        breathSearchRetry.reset();
        breathSwimSpline.reset();
        breathNoAirReported = false;
    }
};
struct ReclaimBreathWatch
{
    uint32 underwaterSinceMs = 0, surfaceSinceMs = 0, retrySinceMs = 0;
    bool OwnsSwim(float, float, float) const { return false; }
    void OrderSwim(float, float, float) {}
};
struct Formation
{
    WorldPosition slot;
    WorldPosition GetLocation() const { return slot; }
    int GetSerial() const { return 1; }
    static bool IsNullLocation(WorldPosition const& point) { return !point.isValid(); }
};
namespace TortoiseBots::RemoteCommander
{
    bool DirectFollowerSplineRunning(bool initialized, bool finalized, uint32 id, uint32 directId)
    {
        return initialized && !finalized && id == directId;
    }
}
struct PlayerbotAI
{
    Formation formation;
    LastMovement lastMove;
    Unit* target = nullptr;
    Unit* movingBot = nullptr;
    Player* raiseCompanyHealer = nullptr;
    bool combat = false;
    bool breathHold = false;
    unsigned noBreathReports = 0, breathSearches = 0;
    bool shoreReady = false;
    bool stay = false;
    bool mealHold = false;
    PlayerSwimTrail swimTrail;
    PlayerSwimTrail& playerSwimTrail = swimTrail;
    OwnerStepsState ownerSteps;
    OwnerStepsState& GetOwnerSteps() { return ownerSteps; }
    ObjectGuid playerSwimTarget;
    int playerSwimMap = 0, playerSwimInstance = 0;
    struct Context
    {
        Unit*& target;
        template<class T> Context* GetValue(char const*) { return this; }
        Unit* Get() const { return target; }
    } context{target};
    Context* aiObjectContext = &context;
    Context* GetAiObjectContext() { return aiObjectContext; }
    ReclaimBreathWatch* ReclaimBreathForWait() { return nullptr; }
    bool CanSurfaceForBreath() const { return true; }
    Unit*& bot = movingBot;
    OwnerShoreTrail shore;
    bool botLed = false;
    bool IsSafe(Unit* unit) const { return unit != nullptr; }
    bool IsRealPlayer(Unit*) const { return true; }
    bool IsRealPlayer() const { return false; }
    uint32 GetTransitionGeneration() const { return 0; }
    bool IsStateActive(BotState) const { return combat; }
    BotState GetState() const { return BotState::BOT_STATE_COMBAT; }
    bool HasStrategy(char const*, BotState) const { return stay; }
    bool CanMove() const { return true; }
    bool IsJumping() const { return false; }
    bool KeepTrackedShore() const { return false; }
    bool LiquidEscapeRunning() const { return false; }
    bool OwnerShoreReady() const { return shoreReady; }
    float GetRange(char const*) const { return 3.0f; }
    bool PlayerDungeonSwimFollow(Unit* unit)
    {
        Unit* const bot = movingBot;
        Unit* const player = unit;
        return movingBot && unit && unit != movingBot && unit->map == movingBot->map && unit->map->IsDungeon() &&
            !botLed && SWIM_COMBAT true;
    }
    PlayerSwimTrail* GetPlayerSwimTrail(Unit*, bool active = false);
    void UpdatePlayerSwimTrail();
    Player* PartyRaiseCompanyHealer() { return raiseCompanyHealer; }
    bool PartyReturnHoldsMovement(bool) const { return false; }
    uint32 GetAIInternalUpdateDelay() const { return 100; }
    void StopPartyRaiseMove() {}
    bool IsFollowDrinkHold() const { return mealHold; }
    bool HasSeatedMeal(bool) const { return mealHold; }
    void UpdateSwimClock(Unit* bot, Unit* leader);
    void StopMoving(bool = true)
    {
        if (movingBot)
            movingBot->spline.finalized = true;
    }
    void TellDebug(Unit*, char const*, char const*) {}
    void TellPlayerNoFacing(Unit*, char const*) {}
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
OwnerRunRole TortoiseBots::run::RunRoleOf(Unit* bot)
{
    return bot->map->playerLed ? OwnerRunRole::None : OwnerRunRole::BotLed;
}
#define AI_VALUE(Type, Name) ai->value<Type>()
namespace ai
{
    bool ExitLatchBlocks(PlayerbotAI*, Unit*) { return false; }
    bool DungeonRunSwimOn(int map) { return map == 48; }
    bool RunDoorPoint(PlayerbotAI*, Unit* bot, uint32, float x, float y, float z, bool, char const*)
    {
        bot->spline.end = {x, y, z};
        ++bot->spline.id;
        bot->spline.finalized = false;
        return true;
    }
    bool SurfaceForBreath(PlayerbotAI*, Player*);
    bool BreathesWater(Player const& bot) { return bot.breathesWater; }
    std::optional<BreathRefuge> FindBreathRefuge(PlayerbotAI& brain, Player& bot, FollowTrailPoint const& from,
        bool keepRise)
    {
        ++brain.breathSearches;
        auto const airAt = [&](FollowTrailPoint const& p) -> std::optional<FollowTrailPoint> {
            return FollowTrailPoint{p.x, p.y, keepRise ? bot.map->terrain.surface + 1.0f :
                BotSwimPolicy::SwimZ(bot.map->terrain.surface, bot.GetCollisionHeight())};
        };
        auto const clear = [&](FollowTrailPoint const& a, FollowTrailPoint const& b) {
            return bot.map->isInLineOfSight(0, a.x, a.y, a.z, b.x, b.y, b.z, 0, VMAP::ModelIgnoreFlags::Nothing);
        };
        auto const wakes = [&](BreathRefuge const& route) {
            if (!bot.map->idlePack)
                return false;
            std::vector<WorldPosition> points;
            if (route.turn)
                points.emplace_back(bot.GetMapId(), route.turn->x, route.turn->y, route.turn->z);
            points.emplace_back(bot.GetMapId(), route.surface.x, route.surface.y, route.surface.z);
            PackHoldResult pack;
            TravelPath(std::move(points)).ClipBeforePack(&brain, &bot, false, pack, true);
            return pack.hold;
        };
        if (bot.map->breathLiquidKnown)
            if (auto const refuge = FindBreathRefuge(from, airAt, clear, wakes))
                return refuge;
        float const z = BotSwimPolicy::SurfaceTargetZ(bot.map->breathLiquidKnown, bot.map->terrain.surface, from.z);
        FollowTrailPoint const top{from.x, from.y, z};
        return clear(from, top) ? std::optional{BreathRefuge{top, {}, false}} : std::nullopt;
    }
    bool LaunchBreathSwim(PlayerbotAI& brain, FollowTrailPoint const&, BreathRefuge const& refuge)
    {
        FollowTrailPoint const& end = refuge.surface;
        return RunDoorPoint(&brain, brain.bot, 0, end.x, end.y, end.z, false, "surface for breath");
    }
    void ReportNoBreathRefuge(PlayerbotAI& brain) { ++brain.noBreathReports; }
    bool PathCrossesExit(Unit*, std::vector<WorldPosition> const&) { return false; }
    bool FollowShutDoorRoundHasPriority(PlayerbotAI*, Unit*) { return false; }
    bool StandLeashHoldsMember(PlayerbotAI*, Unit*) { return false; }
    bool FormationWalkRefused(PlayerbotAI*, Unit*, float, float, float) { return false; }
    bool PlayerDungeonShutDoorOnWay(PlayerbotAI*, Unit* bot, std::vector<WorldPosition> const&, Unit*)
    {
        return bot->map->shutDoor;
    }
    bool PlayerDungeonHasShutDoor(PlayerbotAI*, Unit*) { return false; }
    // Bot and player on one floor: the place in the formation stays as it is.
    FormationSlotRead PlayerDungeonFormationSpot(PlayerbotAI*, Player*, Unit*, WorldPosition&, bool = false)
    {
        return FormationSlotRead::Clear;
    }
    void NoteFollowPlace(Unit* bot, Unit*, float x, float y, float z, char const* reason)
    {
        bot->map->followPlaces.emplace_back(reason, FollowTrailPoint{x, y, z});
    }
    void FormationEndSlotMove(Unit*, Unit*, FormationStationMemory const&) {}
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
struct Config
{
    float reactDistance = 150.0f, targetPosRecalcDistance = 0.1f;
    uint32 reactDelay = 100;
    bool followPlayerWaterTrack = true;
    void logEvent(PlayerbotAI*, char const*, char const*, std::string const&) {}
} sPlayerbotAIConfig;

namespace ai
{
bool InWaterForApproach(Unit* unit) { return unit->wet && unit->z <= unit->map->terrain.surface; }
bool InSwimmableWater(Unit* unit, bool allowAboveSurface = false)
{
    return unit->wet && !unit->wading && !unit->map->terrain.phased &&
        unit->z <= unit->map->terrain.surface + (allowAboveSurface ? 1.0f : 0.0f);
}
SWIM_LIQUID
}
SWIM_GET
void PlayerbotAI::UpdateSwimClock(Unit* bot, Unit* leader)
{
    PlayerSwimTrail& playerSwimTrail = swimTrail;
SWIM_CLOCK
}
SWIM_SAMPLE
bool CheckShoreExit(PlayerbotAI& brain, TrackedShoreExit& trackedShore, TrackedShoreEntry& trackedDive)
{
    Unit* const bot = brain.movingBot;
    Player* const guide = brain.target;
    Unit* const followTarget = guide;
    Map* const map = bot->GetMap();
    bool const dungeon = map->IsDungeon(), followingOther = false;
    uint32 trackedGroundMs = 0;
    char const* trackedShoreWhy = nullptr;
    auto const release = [] { return false; };
    auto const GetPlayerSwimTrail = [&](Unit* target, bool active) { return brain.GetPlayerSwimTrail(target, active); };
SHORE_SAMPLE
    return !diving && trackedShore.Try(InWaterForApproach(bot), now);
}
bool StationDue(PlayerbotAI* ai, Unit* bot, Unit* followTarget)
{
    auto& memory = ai->lastMove.formationStation;
STATION_TRIGGER
    return true;
}
bool StationMoves(PlayerbotAI* ai, Unit* bot, Unit* leader)
{
STATION_ACTION
    return true;
}
std::vector<WorldPosition> RaiseCompanyLegFor(PlayerbotAI*, Unit* bot, Unit* healer)
{
    return {WorldPosition(bot), WorldPosition(healer)};
}
bool BotLiquidRead(Unit* unit, float& level, float& floor, bool& hazard, bool combined = false)
{
    if (unit->map->terrain.upperFloor)
    {
        LiquidData liquid{};
        auto const status = unit->map->GetLiquidStatus(0, unit->x, unit->y, unit->z, 0, &liquid);
        level = liquid.level;
        floor = liquid.depth_level;
        hazard = liquid.type_flags == kLiquidTypeMagma;
        return combined && (status & kSwimWetStatus);
    }
    level = unit->wading ? unit->z + 0.2f : unit->map->terrain.surface;
    floor = unit->wading ? unit->z : unit->map->terrain.Floor(unit->x, unit->y);
    hazard = false;
    return unit->wet;
}
bool DeepWaterUnder(Unit* bot, float& level, float& floor)
{
    bool hazard = false;
    return BotLiquidRead(bot, level, floor, hazard) && BotSwimPolicy::IsDeep(level, floor, bot->GetCollisionHeight());
}
#define TB_LOG_DETAIL(...)
void LogMovementReason(PlayerbotAI*, Unit*, char const*, char const*, int, float, float, float) {}
bool SurfacingForBreath(PlayerbotAI* brain) { return brain->breathHold || brain->lastMove.breathSurfaceSinceMs; }
SWIM_BREATH
bool GroundFollowOnFoot(Unit*, bool) { return true; }
template <typename At>
bool GroundWalkSupported(Player* bot, OwnerTrail const*, int32, int32, At, std::vector<int32> const&, GroundPathProof)
{
    return bot->map->mixedWalk;
}
static OwnerTrail* FollowWalkTrail(PlayerbotAI* brain, Player* bot, Player* player)
{
    auto& steps = brain->GetOwnerSteps();
    return steps.ownerKey == player->GetGUID().value && steps.mapId == bot->GetMapId() ? &steps.trail : nullptr;
}
namespace ai
{
    float GroundCrossingFloor(Player* bot, float x, float y, float z)
    {
        return bot->GetMap()->GetHeight(0, x, y, z + 1.0f, true, 2.0f);
    }
}
bool WalkCloudLandingRefused(PlayerbotAI*, Unit*, WorldPosition const&) { return false; }
bool SwimApproachWaterAt(TerrainInfo const* terrain, float x, float y, float z, float height,
    bool allowAboveSurface = true, bool = false, Unit* phaseGuide = nullptr)
{
    if (terrain->oceanFloor)
    {
        LiquidData liquid{};
        auto const status = TerrainLiquidStatus(terrain, x, y, z, &liquid);
        return (allowAboveSurface || z <= liquid.level) &&
            SwimApproachSample(status, liquid.type_flags, z, liquid.level, liquid.depth_level, height, phaseGuide);
    }
    return (!terrain->phased || phaseGuide) && z >= terrain->Floor(x, y) &&
        z <= terrain->surface + (allowAboveSurface ? 1.0f : 0.0f);
}
bool MapLineOfSight(Map const* map, float, float, float startZ, float, float, float endZ)
{
    map->staticSight = {startZ, endZ};
    return map->ClearsBottom(startZ, endZ);
}
bool RunLeadLineBlocked(PlayerbotAI*, Unit* bot, bool, WorldPosition const&, WorldPosition const&)
{
    return bot->map->hazardOnLine;
}
bool RunSwimWaterOfData(LiquidData const& liquid) { return liquid.type_flags == kLiquidTypeWater; }
bool FightTetherAllowsPoint(PlayerbotAI*, Unit*, float, float, float) { return true; }
bool SameLevelFloorHeight(Map* map, float x, float y, float refZ, float& floor, float maxStep)
{
    floor = map->GetHeight(0, x, y, refZ + maxStep, true, maxStep);
    return std::fabs(floor - refZ) <= maxStep;
}
bool RouteEntersLiquidHazard(Player*, WorldPosition const&, TravelPath&, WorldPosition&, bool, bool&) { return false; }
namespace Movement { using PointsArray = std::vector<WorldPosition>; }
namespace ai
{
struct StandPullIdlePack;
template <typename Bot> void CollisionIdlePacksRead(PlayerbotAI*, Bot*, std::vector<StandPullIdlePack>&) {}
}
static int packAtTheShore = 0; // 1 = beside the straight line only, 2 = beside both ways
template <typename Bot>
bool FollowWalkWakesIdlePack(Bot*, Movement::PointsArray const& route, std::vector<ai::StandPullIdlePack> const&)
{
    return packAtTheShore == 2 || (packAtTheShore == 1 && route.size() == 2);
}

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
    std::vector<WorldPosition> swimRoute;
    std::vector<WorldPosition> rescueRoute;
    uint32 duration = 0;
    uint32 waterMovementSplineId = 0;
    unsigned walks = 0, doorRefusals = 0;
    bool trackedShoreDispatch = false;
    bool WaterMovementLive(Unit* target, bool = false)
    {
        return target == leader && waterMovementSplineId != 0 &&
            bot->spline.id == waterMovementSplineId && !bot->spline.finalized;
    }
    bool WaterMovementResult(bool moved, uint32 before, Unit*, bool = false)
    {
        if (moved && bot->spline.id != before && !bot->spline.finalized)
            waterMovementSplineId = bot->spline.id;
        return moved;
    }
    void SetDuration(uint32 ms) { duration = ms; }
    std::optional<bool> RecoverPlayerFollow(Unit*, WorldPosition const* = nullptr, bool = false) { return std::nullopt; }
    bool TryFollowFromOffMesh(Unit*, bool = false) { return false; }
    bool RefusedFollowWalkPending(Unit*) { return false; }
    std::optional<bool> WalkStalledRunFollow(Unit*) { return std::nullopt; }
    bool RetryRunFollowAfterMagma(Unit*, WorldPosition const&) { return false; }
    bool CorrectRunFollowGoal(Unit*, float&, float&, float&) const { return false; }
    bool MoveTo2(WorldPosition const& end, bool, bool, bool noPath, bool, void*, char const* site,
        std::vector<WorldPosition> const* exactRoute, bool, bool, Unit* followed,
        bool fixedSpline = false, bool swim = false, bool = false, bool = false)
    {
        if (swim)
        {
            assert(noPath && fixedSpline && exactRoute && exactRoute->size() >= 2);
            assert(exactRoute->front().distance(WorldPosition(bot)) < 0.01f && exactRoute->back().distance(end) < 0.01f);
            if (bot->map->shutDoor && std::string_view(site) == "move_follow")
            {
                ++doorRefusals;
                return false;
            }
            assert(!firstSwimMs || bot->spline.finalized);
            firstSwimMs = WorldTimer::now;
            ++bot->spline.id;
            bot->spline.finalized = false;
            bot->spline.end = {end.x, end.y, end.z};
            swimEnd = end;
            swimRoute = *exactRoute;
            return true;
        }
        walkEnd = end;
        ++walks;
        if (exactRoute && bot->map->mixedWalk)
        {
            ++bot->spline.id;
            bot->spline.finalized = false;
            bot->spline.end = {end.x, end.y, end.z};
            return true;
        }
        if (followed && !rescueRoute.empty())
        {
            if (auto const direct = PlayerSwimShortcut(followed, WorldPosition(bot), rescueRoute, site))
                return *direct;
            ++bot->spline.id;
            bot->spline.finalized = false;
            return true;
        }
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
Player* GroundFollowLeader(PlayerbotAI*, Player*, Unit*) { return nullptr; }
bool GroundFollowOnFoot(Unit*, bool = false);
bool FollowBlockedByCast(bool casting) { return casting; }
namespace ai {
bool FollowLedgeWading(Player*) { return false; }
bool GroundFollowCatchUpNeeded(PlayerbotAI*, Player*, Unit*, bool = false);
}
GROUND_CATCH_UP
struct FollowAction : MovementAction
{
    using MovementAction::MovementAction;
    DungeonFollowStallWatch followStallWatch;
    DungeonRescueSwimWatch rescueSwim;
    bool holdGateOpen = false;
    bool holdStanding = false, holdFollowActive = false;
    unsigned steps = 0, rescueCalls = 0, followCalls = 0;
    bool observeStall = true, usualMoved = false, shoreExitReady = false;
    bool ObserveDungeonFollowStall(Unit*) { ++rescueCalls; return observeStall; }
    bool StepUpToLeaderInDungeon(Unit*, bool& moved, DungeonFollowStallWatch&)
    {
        ++steps;
        return moved = bot->wading;
    }
    bool StepDownOffLedge(Unit*) { return false; }
    Unit* GetMaster() { return leader; }
    bool RescueStalledDungeonFollow(Unit*, bool&, bool refusedWalk = false);
    bool UseHoldBeforePacks(Unit* player)
    {
        return holdGateOpen = WorldPosition(bot).distance(WorldPosition(player)) > 30.0f;
    }
    bool FollowPlayerSwim(Unit*, PlayerSwimTrail&, bool, bool);
    bool FollowWaterDepth(Unit*, OwnerShoreTrail&, uint32);
    bool FollowClimbOut(Unit* target)
    {
        if (!shoreExitReady || InWaterForApproach(target))
            return false;
        swimEnd = WorldPosition(target);
        firstSwimMs = WorldTimer::now;
        return true;
    }
    bool WalkPartyRaiseLeg(std::vector<WorldPosition> const& route)
    {
        walkEnd = route.back();
        ++walks;
        return true;
    }
    bool Execute(Event&);
    bool ExecuteDryFollow(Unit* target) { return ExecuteFollow(target); }
    bool ExecuteFollow(Unit* followTarget)
    {
WET_FOLLOW
        if (ai->shoreReady && ai->shore.Wet())
        {
            if (ai->shore.spline == bot->spline.id && !bot->spline.finalized)
                return true;
            if (FollowWaterDepth(followTarget, ai->shore, WorldTimer::now))
                return true;
        }
SHORE_EXIT
        bool moved = false;
        if (RescueStalledDungeonFollow(followTarget, moved))
            return moved;
        ++followCalls;
        return usualMoved;
    }
};
"""

REPLAY = r"""
static void ReplayMixedTrail(std::vector<FollowTrailPoint> const& points, Map& map, Unit& bot,
    float firstWalkYd, bool crossesIsland, std::optional<FollowTrailPoint> firstStep = {})
{
    map.mixedWalk = true;
    Unit player{&map, points.front().x, points.front().y, points.front().z};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    brain.ownerSteps.ownerKey = player.GetGUID().value;
    brain.ownerSteps.mapId = map.id;
    WorldTimer::now = 1000;
    for (auto const& p : points)
    {
        player.x = p.x;
        player.y = p.y;
        player.z = p.z;
        player.wet = p.z <= map.terrain.surface;
        if (!player.wet)
            TrailRecord(brain.ownerSteps.trail, p.x, p.y, p.z, false, true, WorldTimer::now);
        brain.UpdatePlayerSwimTrail();
        WorldTimer::now += 500;
    }
    FollowAction follow(&brain, &bot, &player);
    follow.observeStall = false;
    std::vector<WorldPosition> visited{WorldPosition(&bot)};
    bool walked = false, dryIsland = false;
    Event event;
    for (unsigned leg = 0; leg < 40 && visited.back().distance(WorldPosition(&player)) > 3.01f; ++leg)
    {
        uint32 const before = bot.spline.id;
        unsigned const walks = follow.walks;
        assert(follow.Execute(event) && bot.spline.id != before && !bot.spline.finalized);
        if (leg == 0 && firstWalkYd > 0.0f)
            assert(follow.walks > walks && WorldPosition(&bot).distance(follow.walkEnd) > firstWalkYd);
        walked |= follow.walks > walks;
        auto const& p = bot.spline.end;
        WorldPosition const end(map.id, p.x, p.y, p.z);
        if (leg == 0 && firstStep)
            assert(SwimTrailDistanceSq(p, *firstStep) < 0.01f && follow.walks > walks);
        if (crossesIsland && dryIsland && p.z <= map.terrain.surface)
            assert(!brain.swimTrail.swimWaypoint || brain.swimTrail.At(*brain.swimTrail.swimWaypoint).wet);
        for (auto const& point : visited)
            assert(point.distance(end) > 0.01f);
        visited.push_back(end);
        bot.x = p.x;
        bot.y = p.y;
        bot.z = p.z;
        bot.wet = p.z <= map.terrain.surface;
        bot.wading = bot.wet && map.terrain.surface - map.terrain.Floor(p.x, p.y) <= bot.GetCollisionHeight();
        dryIsland |= !bot.wet && p.x >= 8.0f && p.x <= 21.0f;
        bot.spline.finalized = true;
        WorldTimer::now += 1000;
    }
    assert(visited.back().distance(WorldPosition(&player)) <= 3.01f);
    assert(!crossesIsland || (dryIsland && walked));
}

static void TestW3Stand(unsigned index)
{
    FollowTrailPoint const stands[] = {{-443.4f, 257.7f, -57.3f}, {-450.8f, 255.4f, -55.8f},
        {-449.7f, 255.6f, -55.1f}, {-457.9f, 236.6f, -54.1f}, {-450.1f, 256.0f, -55.3f},
        {-456.5f, 239.9f, -54.2f}};
    std::vector<FollowTrailPoint> const track{{-441, 197, -52.6f}, {-463.4f, 223.8f, -53.3f},
        {-458.8f, 234.3f, -53.9f}, {-457.1f, 238.5f, -54.2f}, {-454.3f, 244.9f, -54.6f},
        {-449.7f, 255.6f, -55.1f}, {-447.6f, 260.5f, -55.4f}, {-446.4f, 263.7f, -56.4f},
        {-444.9f, 267.7f, -57.6f}, {-442.2f, 274.9f, -59.7f}, {-438, 286.4f, -63.2f},
        {-434.2f, 291.5f, -63.8f}, {-426.6f, 301.6f, -65.0f}, {-418.5f, 308.8f, -65.6f},
        {-412.7f, 318.4f, -66.2f}};
    auto const& p = stands[index];
    Map map;
    map.id = 48;
    map.terrain.surface = -56.0f;
    map.terrain.floor = [&](float x, float y) {
        if (index == 0 && y >= p.y && y <= 260.5f)
        {
            float const t = (y - p.y) / (260.5f - p.y);
            if (std::fabs(x - (p.x + t * (-447.6f - p.x))) < 0.05f)
                return p.z + t * (-55.4f - p.z);
        }
        for (std::size_t i = 1; i < track.size() && y < 267.0f; ++i)
            if (y <= track[i].y)
                return std::max(-57.9f, track[i - 1].z + (track[i].z - track[i - 1].z) *
                    (y - track[i - 1].y) / (track[i].y - track[i - 1].y));
        return -75.0f;
    };
    map.sight = [](float, float y1, float, float y2) { return std::fabs(y2 - y1) <= 14.0f; };
    Unit bot{&map, p.x, p.y, p.z};
    bot.wet = bot.wading = p.z <= map.terrain.surface;
    if (index == 0)
        WorldPosition::pathType = kPathTypeIncomplete;
    ReplayMixedTrail(track, map, bot, index == 0 ? 5.0f : 0.1f, false);
}

static void TestW3Ag10Stand(unsigned index)
{
    FollowTrailPoint const stands[] = {{-449.7f, 255.6f, -55.1f}, {-450.4f, 253.9f, -55.0f},
        {-452.0f, 272.3f, -54.7f}};
    std::vector<FollowTrailPoint> const track{{-454.3f, 244.9f, -54.5f}, {-452.5f, 249.0f, -54.8f},
        {-450.4f, 253.9f, -55.0f}, {-448.3f, 258.8f, -55.3f}, {-446.4f, 263.7f, -56.4f},
        {-444.1f, 269.8f, -58.2f}, {-442.2f, 274.9f, -59.7f}, {-439.3f, 282.8f, -62.1f},
        {-435.2f, 290.2f, -63.6f}, {-426.6f, 301.6f, -65.0f}, {-418.5f, 308.8f, -65.6f},
        {-412.7f, 318.4f, -66.2f}};
    auto const& stand = stands[index];
    Map map;
    map.id = 48;
    map.terrain.surface = -56.0f;
    map.terrain.floor = [&](float x, float y) {
        if (index == 2 && y > track[3].y && y <= stand.y)
        {
            float const t = (y - track[3].y) / (stand.y - track[3].y);
            if (std::fabs(x - (track[3].x + t * (stand.x - track[3].x))) < 0.1f)
                return track[3].z + t * (stand.z - track[3].z);
        }
        for (std::size_t i = 1; i < 6 && y < 267.0f; ++i)
            if (y <= track[i].y)
                return track[i - 1].z + (track[i].z - track[i - 1].z) * (y - track[i - 1].y) /
                    (track[i].y - track[i - 1].y);
        return -75.0f;
    };
    map.sight = [&](float x, float y, float toX, float toY) {
        if (index == 2 && x == stand.x && y == stand.y)
            return toX == track[3].x && toY == track[3].y;
        return std::fabs(toY - y) <= 14.0f;
    };
    Unit bot{&map, stand.x, stand.y, stand.z};
    bot.wet = false;
    ReplayMixedTrail(track, map, bot, 0.1f, false, track[index == 0 ? 2 : 3]);
}

static void TestW3MeasuredArch(std::string_view replay)
{
    bool const closed = replay == "w3-measured-closed", lava = replay == "w3-measured-lava";
    bool const direct = replay == "w3-measured-direct";
    FollowTrailPoint const stand{-450.4f, 253.9f, -55.0f}, arch{-447.6f, 260.5f, -55.4f};
    FollowTrailPoint const wet{-446.4f, 263.7f, -56.4f};
    // y, floor below the arch, and upper surface where measured.
    std::vector<FollowTrailPoint> const depth{{253.9f, -56.40f, INVALID_HEIGHT}, {255.6f, -56.53f, INVALID_HEIGHT},
        {258.0f, -56.94f, INVALID_HEIGHT}, {260.5f, -57.61f, -52.76f}, {262.0f, -58.01f, -53.86f},
        {263.7f, -58.37f, -55.25f}, {266.4f, -59.54f, -52.43f}, {269.2f, -61.03f, INVALID_HEIGHT},
        {272.0f, -62.54f, INVALID_HEIGHT}, {318.4f, -68.0f, INVALID_HEIGHT}};
    auto const surfaceAt = [&](float y, bool upper)
    {
        for (std::size_t i = 1; i < depth.size(); ++i)
        {
            auto const& a = depth[i - 1];
            auto const& b = depth[i];
            if (y > b.x)
                continue;
            if (upper && (y == b.x || a.z == INVALID_HEIGHT || b.z == INVALID_HEIGHT))
                return y == b.x ? b.z : INVALID_HEIGHT;
            return (upper ? a.z : a.y) + (y - a.x) / (b.x - a.x) * (upper ? b.z - a.z : b.y - a.y);
        }
        return upper ? INVALID_HEIGHT : depth.back().y;
    };
    Map map;
    map.id = 48;
    map.mixedWalk = true;
    map.terrain.surface = -55.97f;
    map.terrain.floor = [&](float, float y) { return surfaceAt(y, false); };
    map.terrain.upperFloor = [&](float, float y) { return surfaceAt(y, true); };
    map.terrain.liquidType = [&](float, float y) {
        return lava && y >= 261.0f && y <= 266.4f ? kLiquidTypeMagma : kLiquidTypeWater;
    };
    map.sight = [](float, float fromY, float, float toY) { return std::fabs(toY - fromY) <= 14.0f; };
    map.rim = [&](float fromX, float fromZ, float toX, float toZ) {
        float const lip = -447.0f;
        if ((fromX < lip) == (toX < lip))
            return true;
        float const z = fromZ + (toZ - fromZ) * (lip - fromX) / (toX - fromX);
        return !closed && z < -55.3f;
    };
    LiquidData liquid{};
    assert(map.GetLiquidStatus(0, stand.x, stand.y, stand.z, 0, &liquid) == kLiquidAboveWater);
    assert(map.GetLiquidStatus(0, wet.x, wet.y, stand.z, 0, &liquid) == kLiquidNoWater);
    assert(map.GetLiquidStatus(0, wet.x, wet.y, -52.0f, 0, &liquid) == kLiquidNoWater && liquid.depth_level == -55.25f);
    assert(map.GetLiquidStatus(0, wet.x, wet.y, -56.2f, 0, &liquid) == kLiquidInWater && liquid.depth_level == -58.37f);

    Unit bot{&map, stand.x, stand.y, stand.z}, player{&map, -412.7f, 318.4f, -66.2f};
    bot.wet = false;
    assert(bot.GetLiquidStatus() == kLiquidAboveWater && !PlayerSwimInLiquid(&bot));
    if (replay == "w3-measured-past")
    {
        bot.x += 0.4f;
        bot.y += 0.92f;
    }
    else if (replay == "w3-measured-between")
    {
        bot.x = -449.7f;
        bot.y = 255.6f;
        bot.z = -55.1f;
    }
    else if (replay == "w3-measured-water-walk")
    {
        bot.x = -451.1f;
        bot.y = 254.5f;
        bot.z = -55.9f;
        assert(bot.GetLiquidStatus() == kLiquidWaterWalk && !PlayerSwimInLiquid(&bot));
    }
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    brain.ownerSteps.ownerKey = player.GetGUID().value;
    brain.ownerSteps.mapId = map.id;
    TrailRecord(brain.ownerSteps.trail, stand.x, stand.y, stand.z, false, true, 1000);
    if (!direct)
        TrailRecord(brain.ownerSteps.trail, arch.x, arch.y, arch.z, false, true, 2000);
    brain.swimTrail.Record(wet, 3000);
    brain.swimTrail.Record({-443.3f, 272.0f, -58.8f}, 4000);
    brain.swimTrail.Record({-438.0f, 286.4f, -63.2f}, 5000);
    brain.swimTrail.Record({-412.7f, 318.4f, -66.2f}, 6000);
    WorldPosition::pathType = kPathTypeIncomplete;
    FollowAction follow(&brain, &bot, &player);
    follow.observeStall = false;
    Event event;
    WorldTimer::now = 6500;
    if (direct)
    {
        assert(follow.Execute(event) && follow.firstSwimMs == WorldTimer::now && follow.walks == 0);
        assert(follow.swimRoute.size() == 2 && SwimTrailDistanceSq(bot.spline.end, wet) < 0.01f);
        return;
    }
    if (!closed && !lava)
    {
        assert(follow.Execute(event) && !bot.spline.finalized);
        assert(SwimTrailDistanceSq(bot.spline.end, arch) < 0.01f);
    }
    bot.x = arch.x;
    bot.y = arch.y;
    bot.z = arch.z;
    bot.spline.finalized = true;
    WorldTimer::now += 1000;
    if (!closed && !lava)
    {
        assert(follow.Execute(event) && !bot.spline.finalized && follow.firstSwimMs == WorldTimer::now);
        assert(SwimTrailDistanceSq(bot.spline.end, wet) < 0.01f);
        return;
    }

    uint32 const before = bot.spline.id;
    std::string_view const reason = closed ? "follow-mixed-track refused: sight" : "follow-mixed-track refused: liquid";
    for (uint32 const until = WorldTimer::now + 65000; WorldTimer::now <= until; WorldTimer::now += 500)
    {
        map.followPlaces.clear();
        assert(!follow.Execute(event) && bot.spline.finalized && bot.spline.id == before);
        assert(std::any_of(map.followPlaces.begin(), map.followPlaces.end(), [&](auto const& note) {
            return note.first == reason && SwimTrailDistanceSq(note.second, wet) < 0.01f;
        }));
        assert(!brain.swimTrail.swimSpline && !brain.swimTrail.failedSince);
    }
}

static void TestW3Ag21()
{
    FollowTrailPoint const aim{-446.7f, 262.9f, -57.4f}, next{-444.9f, 267.7f, -57.6f};
    FollowTrailPoint const rise{-448.1f, 262.1f, -55.6f}, farSide{-438.0f, 286.4f, -63.2f};
    Map map;
    map.id = 48;
    map.terrain.surface = -55.97f;
    map.sight = [&](float x, float y, float, float toY) {
        return toY >= y && toY - y <= 12.0f && (x != rise.x || toY > aim.y);
    };
    map.rim = [&](float x, float z, float, float) { return x != rise.x || z < -55.0f; };
    Unit bot{&map, rise.x, rise.y, rise.z}, player{&map, -412.7f, 318.4f, -66.2f};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    uint32 ms = 610000;
    for (FollowTrailPoint const& point : {aim, next, {-444.0f, 270.1f, -58.3f},
        {-442.2f, 274.9f, -59.7f}, {-440.5f, 279.5f, -61.1f}, farSide, {player.x, player.y, player.z}})
    {
        trail.Record(point, ms, true, true);
        ms += 500;
    }
    trail.reached = trail.At(0).ms - 500;
    FollowAction follow(&brain, &bot, &player);
    Event event;
    for (WorldTimer::now = 622200; WorldTimer::now < 630000 && bot.y < farSide.y; WorldTimer::now += 1000)
    {
        assert(follow.Execute(event) && !bot.spline.finalized);
        assert(bot.spline.end.y > bot.y && bot.spline.end.y <= farSide.y);
        if (WorldTimer::now == 622200)
            assert(SwimTrailDistanceSq(bot.spline.end, next) < 0.01f);
        bot.x = bot.spline.end.x;
        bot.y = bot.spline.end.y;
        bot.z = bot.spline.end.z;
        bot.spline.finalized = true;
    }
    assert(SwimTrailDistanceSq({bot.x, bot.y, bot.z}, farSide) < 0.01f);
}

static void TestDirectPlayerSwim(bool pending)
{
    Map map;
    Unit bot{&map, 0, 0, -57}, player{&map, 20, 0, -57};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    trail.Record({0, 0, -57}, 1000, true, true);
    trail.reached = 1000;
    trail.swimWaypoint = 0;
    trail.swimOnTrail = true;
    if (pending)
        trail.Record({0, 10, -57}, 2000, true, true);
    FollowAction follow(&brain, &bot, &player);
    Event event;
    WorldTimer::now = 3000;
    assert(follow.Execute(event) && SwimTrailDistanceSq(bot.spline.end, {12, 0, -57}) < 0.01f);
}

static void TestDirectSwimProgress(std::string_view replay)
{
    bool const interrupted = replay == "swim-direct-interrupted";
    bool const crosses = replay == "swim-direct-crossing";
    float const offset = crosses || replay == "swim-direct-offset" ? 0.5f : 0.0f;
    Map map;
    map.terrain.floor = [](float x, float) { return x < 30.0f ? -70.0f : -49.0f; };
    Unit bot{&map, 0, 0, -57}, player{&map, 25, 0, -57};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    trail.Record({0, 0, -57}, 1000, true, true);
    trail.Record({5, offset, -57}, 2000, true, true);
    trail.Record({10, offset, -57}, 3000, true, true);
    trail.Record({11, 6, -57}, 4000, true, true); // more than one sample step (5 yd) away
    if (crosses)
        trail.Record({6, 0, -57}, 4500, true, true);
    trail.Record({20, 0, -57}, 5000, true, true);
    trail.reached = 1000;
    FollowAction follow(&brain, &bot, &player);
    Event event;
    WorldTimer::now = 6000;
    assert(follow.Execute(event) && bot.spline.end.x == 12.0f && trail.reached == 1000);
    bot.x = interrupted ? 7.0f : bot.spline.end.x;
    bot.spline.finalized = true;
    player.x = 30;
    player.z = -49;
    player.wet = false;
    trail.Record({30, 0, -49}, 7000, false, true);
    // The crossing track goes round a rock that hides the straight line to its last point.
    map.sight = [crosses](float from, float, float to, float y) {
        return to < 30.0f && (crosses ? !(from <= 12.5f && from > 11.5f && to >= 20.0f) : y != 6.0f);
    };
    WorldTimer::now = 8000;
    assert(follow.Execute(event) && (crosses ? bot.spline.end.y == 6.0f : bot.spline.end.x > bot.x));
    assert(trail.reached == (interrupted ? 2000u : 3000u));
}

static void TestR7TurnAfterClear()
{
    Map map;
    Unit bot{&map, 0, 0, -57}, player{&map, -5, 0, -57};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    WorldTimer::now = 1000;
    brain.UpdatePlayerSwimTrail();
    brain.swimTrail.reached = 1000;
    player.x = 2.0f;
    WorldTimer::now = 2000;
    brain.UpdatePlayerSwimTrail();
    auto& trail = brain.swimTrail;
    assert(trail.end == 1 && trail.Last()->ms == 2000 && !trail.reached);

    player.y = 5.0f;
    map.sight = [](float from, float, float, float y) { return from > 1.0f || y == 0.0f; };
    WorldTimer::now = 3000;
    brain.UpdatePlayerSwimTrail();
    assert(trail.end == 2 && !bot.IsWithinLOSInMap(&player, LINEOFSIGHT_ALL_CHECKS));
    FollowAction follow(&brain, &bot, &player);
    Event event;
    assert(follow.Execute(event) && bot.spline.end.x == 2.0f && bot.spline.end.y == 0.0f);
}

static void TestR7ShoreExit()
{
    Map map;
    map.terrain.floor = [](float x, float) { return x < 15.0f ? -70.0f : -49.0f; };
    Unit bot{&map, 0, 0, -57}, player{&map, 10, 0, -57};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    TrackedShoreExit shore;
    TrackedShoreEntry dive;
    WorldTimer::now = 1000;
    brain.UpdatePlayerSwimTrail();
    assert(!CheckShoreExit(brain, shore, dive) && shore.lastWet && !shore.firstDry);

    map.sight = [](float, float, float to, float) { return to != 10.0f; };
    player.x = 15.0f;
    player.z = -49.0f;
    player.wet = false;
    WorldTimer::now = 2000;
    brain.UpdatePlayerSwimTrail();
    auto const* trail = brain.GetPlayerSwimTrail(&player, true);
    assert(trail && trail->HasPendingWet());
    assert(!bot.IsWithinLOS(shore.lastWet->x, shore.lastWet->y, shore.lastWet->z, LINEOFSIGHT_ALL_CHECKS));
    assert(CheckShoreExit(brain, shore, dive) && shore.firstDry && shore.firstDry->x == 15.0f);

    brain.swimTrail.swimSpline = ++bot.spline.id;
    bot.spline.finalized = false;
    WorldTimer::now = 3000;
    assert(!CheckShoreExit(brain, shore, dive) && shore.firstDry && shore.firstDry->x == 15.0f);
}

static void TestR7DirectBend(std::string_view replay)
{
    bool const hidden = replay == "r7-3-bend-hidden", deep = replay == "r7-3-bend-deep";
    Map map;
    Unit bot{&map, 0, 0, -57}, player{&map, 41, 0, -57};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    trail.Record({0, 0, -57}, 1000);
    trail.Record({3, 4, -57}, 2000);
    for (unsigned x = 6; x <= 41; x += 5)
        trail.Record({float(x), 0, deep && x == 26 ? -60.0f : -57.0f}, x * 1000);
    assert(trail.end == 10 && trail.At(1).y == 4.0f);
    trail.reached = 1000;
    FollowAction follow(&brain, &bot, &player);
    Event event;
    for (float end : {12.0f, 24.0f})
    {
        WorldTimer::now += 3000;
        assert(follow.Execute(event) && bot.spline.end.x == end && bot.spline.end.y == 0.0f);
        bot.x = end;
        bot.spline.finalized = true;
    }
    map.sight = [hidden](float, float, float to, float) { return to != 41.0f && (!hidden || to != 26.0f); };
    WorldTimer::now += 3000;
    assert(follow.Execute(event) && bot.spline.end.x >= bot.x);
    assert(trail.reached == (hidden || deep ? 21000u : 26000u));
}

static void TestR8ShoreAfterShortcut()
{
    Map map;
    map.mixedWalk = true;
    map.terrain.surface = -55.5f;
    map.terrain.floor = [](float x, float) { return x < -1.0f || x >= 17.0f ? -55.0f : -70.0f; };
    Unit bot{&map, -1.2f, 0, -55}, player{&map, 16, 0, -56.5f};
    bot.wet = false;
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    trail.Record({0, 0, -56.5f}, 1000, true, true);
    trail.Record({5, 0, -56.5f}, 2000, true, true);
    FollowAction follow(&brain, &bot, &player);
    Event event;
    WorldTimer::now = 3000;
    WorldPosition::pathType = kPathTypeIncomplete;
    assert(follow.Execute(event) && bot.spline.end.x == 0.0f && follow.firstSwimMs);
    bot.x = bot.spline.end.x;
    bot.z = bot.spline.end.z;
    bot.wet = bot.spline.finalized = true;

    WorldTimer::now = 4000;
    assert(follow.Execute(event) && bot.spline.end.x == 12.0f && trail.directSwimStart);
    TrackedShoreExit shore;
    TrackedShoreEntry dive;
    FollowTrailPoint const bend[]{{8, 8, -56.5f}, {0, 0, -56}, {17, 0, -55}};
    for (auto const& p : bend)
    {
        player.x = p.x;
        player.y = p.y;
        player.z = p.z;
        player.wet = p.x < 17.0f;
        WorldTimer::now += 1000;
        brain.UpdatePlayerSwimTrail();
        assert(!CheckShoreExit(brain, shore, dive));
    }
    player.x = 28.0f;
    bot.x = bot.spline.end.x;
    bot.spline.finalized = true;
    WorldTimer::now += 1000;
    brain.UpdatePlayerSwimTrail();
    assert(CheckShoreExit(brain, shore, dive) && shore.lastWet->x == 0.0f && shore.firstDry->x == 17.0f);
    // The player waits on the bank within follow range: the shortcut is still known for the way ashore.
    auto const beforeBank = trail;
    float const farX = player.x;
    player.x = 17.0f;
    player.wet = false;
    bot.x = 15.0f;
    brain.UpdatePlayerSwimTrail();
    assert(trail.directSwimStart && trail.swimSpline == bot.spline.id && !trail.HasPendingWet());
    player.x = farX;
    bot.x = 12.0f;
    trail = beforeBank;
    char const* why = nullptr;
    // Sleeping enemies beside the straight line: the recorded way out stays.
    packAtTheShore = 1;
    auto const splineBefore = bot.spline;
    if (follow.LaunchTrackedShore(&player, shore, why))
        assert(std::any_of(follow.swimRoute.begin(), follow.swimRoute.end(), [&](auto const& p) { return p.x < bot.x; }));
    bot.spline = splineBefore;
    // Both ways pass the pack: the recorded way is no better, the straight line stays.
    packAtTheShore = 2;
    assert(follow.LaunchTrackedShore(&player, shore, why) && bot.spline.end.x == 17.0f);
    for (auto const& p : follow.swimRoute)
        assert(p.x >= bot.x);
    packAtTheShore = 0;
    bot.spline = splineBefore;
    assert(follow.LaunchTrackedShore(&player, shore, why) && bot.spline.end.x == 17.0f);
    for (auto const& p : follow.swimRoute)
        assert(p.x >= bot.x);

    bot.x = bot.spline.end.x;
    bot.z = bot.spline.end.z;
    bot.wet = false;
    bot.spline.finalized = true;
    WorldPosition::pathType = kPathTypeNormal;
    assert(follow.Execute(event) && bot.spline.end.x == player.x);
}

static void TestW3Ag25NoSwimBack()
{
    FollowTrailPoint const previous{-464.8f, 279.0f, -61.1f}, landed{-473.7f, 271.0f, -61.6f};
    Map map;
    map.id = 48;
    map.terrain.surface = -55.97f;
    map.sight = [](float x, float y, float toX, float toY) { return std::hypot(x - toX, y - toY) <= 12.1f; };
    Unit bot{&map, landed.x, landed.y, landed.z}, player{&map, -505.5f, 242.9f, -63.1f};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    trail.Record({-460, 283, -61}, 1000, true, true);
    trail.Record(previous, 2000, true, true);
    trail.Record({-479, 266, -61.9f}, 3000, true, true);
    trail.Record({player.x, player.y, player.z}, 4000, true, true);
    trail.reached = 1000;
    bot.spline.id = 1;
    trail.swimSpline = bot.spline.id;
    trail.directSwimStart = {previous.x, previous.y, previous.z + 0.5f};
    FollowAction follow(&brain, &bot, &player);
    Event event;
    WorldTimer::now = 5000;
    assert(follow.Execute(event) && trail.reached == 2000 && bot.spline.end.x < bot.x && bot.spline.end.y < bot.y);
}

static void TestDryNearWetSample()
{
    Map map;
    map.terrain.surface = -55.5f;
    map.terrain.floor = [](float x, float) { return x < 1 || x >= 20 ? -55.0f : -70.0f; };
    Unit bot{&map, 0, 0, -55}, player{&map, 20, 0, -55};
    bot.wet = player.wet = false;
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    FollowTrailPoint const entry{1.2f, 0, -55.7f};
    trail.Record(entry, 1000, true, true);
    trail.Record({7, 0, -56}, 2000, true, true);
    trail.Record({player.x, player.y, player.z}, 3000, false, true);
    MovementAction movement(&brain, &bot, &player);
    WorldTimer::now = 4000;
    assert(movement.TryPlayerSwimEntry(&player) && !trail.reached && movement.firstSwimMs);
    assert(SwimTrailDistanceSq(bot.spline.end, entry) < 0.01f);
}

static void TestW3Ag15(std::string_view replay)
{
    FollowTrailPoint const bank{-453.0f, 248.0f, -54.7f}, stalled{-453.7f, 246.4f, -54.6f};
    FollowTrailPoint const first{-451.8f, 250.7f, -56.1f}, arch{-449.8f, 255.3f, -56.5f};
    FollowTrailPoint const goal{-412.7f, 318.4f, -66.2f};
    Map map;
    map.id = 48;
    map.mixedWalk = true;
    map.terrain.surface = -55.97f;
    map.terrain.floor = [](float, float y) { return y < 249.0f ? -54.7f : -75.0f; };
    bool blocked = false;
    map.sight = [&](float, float from, float, float to) {
        return std::fabs(to - from) <= 14.0f && (!blocked || to < 248.0f);
    };
    Unit bot{&map, bank.x, bank.y, bank.z}, player{&map, first.x, first.y, first.z};
    bot.wet = false;
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    brain.ownerSteps.ownerKey = player.GetGUID().value;
    brain.ownerSteps.mapId = map.id;
    auto& steps = brain.ownerSteps.trail;
    TrailRecord(steps, -460.2f, 231.1f, -53.7f, false, true, 145000);
    TrailRecord(steps, -455.8f, 241.5f, -54.3f, false, true, 148000);
    TrailRecord(steps, bank.x, bank.y, bank.z, false, true, 150400);
    auto const record = [&](FollowTrailPoint const& p, uint32 ms) {
        player.x = p.x; player.y = p.y; player.z = p.z;
        player.wet = p.z <= map.terrain.surface;
        WorldTimer::now = ms;
        brain.UpdatePlayerSwimTrail();
    };
    record(first, 152605);
    record(arch, 154760);
    MovementAction movement(&brain, &bot, &player);
    assert(movement.TryPlayerSwimEntry(&player) && bot.spline.end.y > bank.y);
    bot.spline.finalized = true;
    if (replay == "w3-ag15-gap")
    {
        // The trace gives movement decisions, without the trail's sampling or reset events.
        // Reproduce the missing candidates with a gap between samples and the recorded end position.
        record(goal, 173500);
        WorldTimer::now = 175143;
        assert(movement.TryPlayerSwimEntry(&player) && bot.spline.end.y >= first.y && bot.spline.end.y <= arch.y);
        return;
    }

    record({-447.7f, 260.2f, -57.3f}, 156090);
    record({-444.1f, 269.8f, -58.2f}, 157619);
    bot.x = stalled.x; bot.y = stalled.y; bot.z = stalled.z;
    blocked = true;
    assert(!movement.TryPlayerSwimEntry(&player) && bot.spline.finalized);
    if (replay == "w3-ag15-leader")
    {
        Unit next{&map, player.x, player.y, player.z};
        next.guid = 2;
        brain.target = &next;
        brain.UpdatePlayerSwimTrail();
        brain.ownerSteps.ownerKey = next.GetGUID().value;
        steps.Clear();
        TrailRecord(steps, -455.8f, 241.5f, -54.3f, false, true, 157500);
        assert(movement.TryPlayerSwimEntry(&next) && bot.spline.end.y < stalled.y);
    }
    if (replay == "w3-ag15-entry")
    {
        record({-440.5f, 279.5f, -61.1f}, 160155);
        record({-438.0f, 286.4f, -63.2f}, 162410);
        record({-433.1f, 292.9f, -64.0f}, 163795);
        record({-426.6f, 301.6f, -65.0f}, 168138);
        record({-419.6f, 310.0f, -65.6f}, 170544);
        record(goal, 173500);
        blocked = false;
        bot.x = bank.x; bot.y = bank.y; bot.z = bank.z;
        FollowAction follow(&brain, &bot, &player);
        follow.observeStall = false;
        Event event;
        for (WorldTimer::now = 175143; WorldTimer::now < 222000 && bot.GetExactDist(&player) > 3.01f;
             WorldTimer::now += 1000)
        {
            assert(follow.Execute(event) && !bot.spline.finalized && bot.spline.end.y > bot.y);
            auto const& p = bot.spline.end;
            bot.x = p.x; bot.y = p.y; bot.z = p.z;
            bot.wet = p.z <= map.terrain.surface;
            bot.spline.finalized = true;
        }
        assert(bot.GetExactDist(&player) <= 3.01f);
    }
}

static void TestPoolEntry(bool bankStand)
{
    FollowTrailPoint const early{-370.1f, 177.6f, -55.2f}, bankJoin{-357.6f, 190.2f, -55.8f};
    FollowTrailPoint const shelf{-359.2f, 189.1f, -57.2f}, pocket{-345.1f, 192.0f, -56.6f};
    FollowTrailPoint const stand = bankStand ? FollowTrailPoint{-357.9f, 186.5f, -55.3f} :
        FollowTrailPoint{-362.6f, 184.7f, -54.8f};
    FollowTrailPoint const points[] = {{-369.8f, 175.6f, -54.7f}, early, {-370.4f, 180.0f, -57.2f},
        {-368.8f, 181.3f, -55.5f}, {-367.3f, 182.5f, -55.5f}, {-364.2f, 185.0f, -55.4f},
        {-361.1f, 187.6f, -55.6f}, shelf, {-355.9f, 191.3f, -57.2f}, {-353.3f, 193.1f, -57.2f},
        {-350.4f, 194.9f, -57.2f}, {-344.4f, 194.8f, -57.2f}, {-337.4f, 194.2f, -57.2f},
        {-320.0f, 192.0f, -57.2f}};
    auto const near = [](float x, float y, FollowTrailPoint const& p, float radius) {
        return std::hypot(x - p.x, y - p.y) <= radius;
    };
    auto const bank = [](float x, float y) {
        return x < -344.0f && y <= std::min(193.0f, 189.8f + (x + 357.6f) * 0.65f);
    };
    Map map;
    map.id = 48;
    map.mixedWalk = true;
    map.terrain.surface = -56.0f;
    map.terrain.oceanFloor = true;
    map.terrain.upperFloor = [](float, float) { return INVALID_HEIGHT; };
    map.terrain.floor = [&](float x, float y) {
        if (near(x, y, shelf, 0.6f) || near(x, y, pocket, 0.3f))
            return -57.2f;
        if (near(x, y, bankJoin, 0.6f))
            return bankJoin.z;
        return bank(x, y) ? -55.3f : -65.0f;
    };
    map.sight = [&](float x1, float y1, float x2, float y2) {
        if (near(x1, y1, pocket, 0.4f) || near(x2, y2, pocket, 0.4f))
            return false;
        if (!bankStand && (near(x1, y1, points[0], 0.4f) || near(x2, y2, points[0], 0.4f)))
            return false;
        return bank(x1, y1) == bank(x2, y2) || near(x1, y1, bankJoin, 0.6f) || near(x2, y2, bankJoin, 0.6f);
    };
    map.walkableEnd = [&](float x, float y) { return near(x, y, bankJoin, 0.1f) || near(x, y, early, 0.1f); };
    std::size_t const last = bankStand ? 11 : std::size(points) - 1;
    auto const& goal = points[last];
    Unit bot{&map, stand.x, stand.y, stand.z}, player{&map, goal.x, goal.y, goal.z};
    if (bankStand)
        bot.wet = false;
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    if (!bankStand)
    {
        brain.ownerSteps.ownerKey = player.GetGUID().value;
        brain.ownerSteps.mapId = map.id;
        TrailRecord(brain.ownerSteps.trail, stand.x, stand.y, stand.z, false, true, 78000);
    }
    WorldTimer::now = 79000;
    auto const record = [&](FollowTrailPoint const& p) {
        brain.swimTrail.Record(p, WorldTimer::now, p.z < -56.0f || p.y == points[0].y, true);
        WorldTimer::now += 500;
    };
    for (std::size_t i = 0; i <= last; ++i)
    {
        record(points[i]);
        if (points[i].x == shelf.x)
            brain.swimTrail.Record(bankJoin, WorldTimer::now++, false, true);
    }
    FollowAction follow(&brain, &bot, &player);
    Event event;
    if (bankStand)
    {
        WorldTimer::now = 94900;
        assert(!map.sight(pocket.x, pocket.y, goal.x, goal.y));
    }
    assert(follow.Execute(event) && !bot.spline.finalized && follow.rescueCalls == 0);
    if (SwimTrailDistanceSq(bot.spline.end, bankJoin) > 0.01f)
        std::fprintf(stderr, "Pool entry ended at %.1f %.1f %.1f\n", bot.spline.end.x, bot.spline.end.y, bot.spline.end.z);
    assert(SwimTrailDistanceSq(bot.spline.end, bankJoin) <= 0.01f);
    if (bankStand)
    {
        auto const& trail = brain.swimTrail;
        assert(SwimTrailDistanceSq(bot.spline.end, stand) <= 64.0f);
        assert(trail.swimWaypoint && SwimTrailDistanceSq(trail.At(*trail.swimWaypoint), bankJoin) <= 0.01f);
    }
    float furthest = 0.0f;
    float const dx = player.x - stand.x, dy = player.y - stand.y;
    for (unsigned tick = 0; tick < 40; ++tick)
    {
        if (!bot.spline.finalized)
        {
            auto const& p = bot.spline.end;
            assert(!bankStand || !near(p.x, p.y, pocket, 0.4f));
            float const progress = ((p.x - stand.x) * dx + (p.y - stand.y) * dy) / std::hypot(dx, dy);
            assert(progress >= furthest - 3.0f);
            furthest = std::max(furthest, progress);
            bot.x = p.x;
            bot.y = p.y;
            bot.z = p.z;
            if (bankStand)
                bot.wet = p.z <= map.terrain.surface;
            bot.spline.finalized = true;
        }
        if (bot.GetExactDist(&player) <= 3.01f)
            break;
        WorldTimer::now += 1000;
        follow.Execute(event);
    }
    assert(bot.GetExactDist(&player) <= 3.01f);
}

static void TestMixedRetryNext()
{
    Map map;
    map.mixedWalk = true;
    map.terrain.surface = -56.0f;
    map.terrain.floor = [](float x, float) { return x < 5.0f ? -55.0f : -70.0f; };
    Unit bot{&map, 0, 0, -55}, player{&map, 30, 0, -58};
    bot.wet = false;
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    trail.Record({0, 0, -55}, 1000, false);
    trail.Record({5, 4, -58}, 2000);
    trail.Record({12, 0, -58}, 3000);
    trail.Record({30, 0, -58}, 4000);
    MovementAction movement(&brain, &bot, &player);
    map.sight = [](float, float, float to, float) { return to == 5.0f || to == 12.0f; };
    map.terrain.liquidType = [](float, float y) { return y >= 3.0f ? kLiquidTypeMagma : kLiquidTypeWater; };
    WorldTimer::now = 5000;
    assert(!movement.TryPlayerSwimEntry(&player) && bot.spline.finalized);
    assert(movement.TryPlayerSwimEntry(&player, 2) && bot.spline.end.x == 12.0f);
}

static void TestShoreExit(bool alreadyAcross)
{
    Map map;
    map.mixedWalk = true;
    map.terrain.surface = -56.0f;
    map.terrain.floor = [](float x, float y) { return x < 2.0f || x >= 12.0f || y >= 3.0f ? -55.0f : -70.0f; };
    Unit bot{&map, alreadyAcross ? 17.0f : 0.0f, 0, -55}, player{&map, alreadyAcross ? 0.0f : 30.0f, 5, -55};
    bot.wet = player.wet = false;
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    trail.Record({0, 0, -55}, 1000, false, true);
    trail.Record({alreadyAcross ? 10.0f : 5.0f, 0, -57}, 2000, true, true);
    trail.Record({12, 0, -55}, 3000, false, true);
    if (alreadyAcross)
        trail.Record({17, 0, -55}, 3500, false, true);
    trail.Record({player.x, player.y, player.z}, 4000, false, true);
    FollowAction follow(&brain, &bot, &player);
    follow.observeStall = false;
    Event event;
    WorldTimer::now = 5000;
    WorldPosition::pathType = kPathTypeIncomplete;
    follow.Execute(event);
    if (!alreadyAcross)
    {
        assert(follow.firstSwimMs && bot.spline.end.x == 5.0f);
        return;
    }
    assert(!follow.firstSwimMs && !trail.HasPendingWet());
}

static void TestBentShore(std::string_view replay)
{
    bool const landing = replay != "shore-bend", completeWalk = replay == "shore-land-route";
    Map map;
    map.mixedWalk = true;
    map.terrain.surface = -56.0f;
    map.terrain.floor = [](float x, float y) { return x < 2.0f || (x >= 12.0f && y <= 2.0f) ? -55.0f : -70.0f; };
    Unit bot{&map, landing ? 17.0f : 0.0f, landing ? 1.0f : 0.0f, -55}, player{&map, 30, 1, -55};
    bot.wet = player.wet = false;
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    trail.Record({bot.x, bot.y, bot.z}, 1000, false, true);
    trail.Record({5, 0, -57}, 2000, true, true);
    trail.Record({12, 4, -57}, 3000, true, true);
    trail.Record({12, 1, -55}, 4000, false, true);
    trail.Record({17, 1.5f, -55}, 5000, false, true);
    trail.Record({30, 1, -55}, 6000, false, true);
    FollowAction follow(&brain, &bot, &player);
    follow.observeStall = false;
    Event event;
    WorldTimer::now = 7000;
    WorldPosition::pathType = completeWalk ? kPathTypeNormal : kPathTypeIncomplete;
    bool const moved = follow.Execute(event);
    if (!landing)
        assert(moved && follow.firstSwimMs && bot.spline.end.x == 5.0f);
    else
    {
        assert(!follow.firstSwimMs && trail.reached == 5000 && !trail.HasPendingWet());
        assert(!moved || bot.spline.end.x >= bot.x);
        if (completeWalk)
            assert(moved && follow.walks == 1 && bot.spline.end.x == player.x);
    }
}

static void TestSwimBeyondFullTrail()
{
    Map map;
    map.mixedWalk = true;
    map.terrain.surface = -56.0f;
    map.terrain.floor = [](float x, float) { return x >= 295.0f ? -56.0f : -70.0f; };
    map.sight = [](float x, float, float to, float) { return std::fabs(to - x) <= 12.01f; };
    Unit bot{&map, 0, 0, -56}, player{&map, 0, 0, -56};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    WorldTimer::now = 1000;
    for (; player.x < 295.0f; player.x += 5.0f, WorldTimer::now += 1000)
        brain.UpdatePlayerSwimTrail();
    player.wet = false;
    brain.UpdatePlayerSwimTrail();
    auto& trail = brain.swimTrail;
    assert(trail.Last()->x == player.x && !trail.Last()->wet && trail.HasPendingWet());
    FollowAction follow(&brain, &bot, &player);
    follow.observeStall = false;
    Event event;
    for (unsigned leg = 0; leg < 60 && bot.GetExactDist(&player) > 3.01f; ++leg)
    {
        assert(follow.Execute(event) && !bot.spline.finalized && bot.spline.end.x > bot.x);
        bot.x = bot.spline.end.x;
        bot.z = bot.spline.end.z;
        bot.wet = bot.x < player.x;
        bot.spline.finalized = true;
        WorldTimer::now += 1000;
        brain.UpdatePlayerSwimTrail();
    }
    assert(bot.GetExactDist(&player) <= 3.01f && !trail.HasPendingWet());
}

static void TestPendingSwimBound()
{
    Map map;
    Unit bot{&map, 0, 0, -55}, player{&map, 0, 0, -55};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    WorldTimer::now = 1000;
    brain.UpdatePlayerSwimTrail();
    player.wet = false;
    bot.spline.id = 1;
    for (std::size_t i = 1; i < 120; ++i)
    {
        player.x += 5.0f;
        WorldTimer::now += 1000;
        brain.UpdatePlayerSwimTrail();
    }
    auto* trail = brain.GetPlayerSwimTrail(&player, true);
    assert(trail && trail->end == 120 && trail->Begin() == 0);

    player.wet = true;
    player.y = 6.0f;
    WorldTimer::now += 1000;
    brain.UpdatePlayerSwimTrail();
    player.wet = false;
    player.x += 5.0f;
    WorldTimer::now += 1000;
    brain.UpdatePlayerSwimTrail();
    assert(trail->end == 122 && trail->Begin() == 2 && trail->At(trail->Begin()).x == 10.0f);
    assert(trail->At(120).wet && trail->At(120).y == 6.0f && trail->Last()->x == player.x && trail->HasPendingWet());
    trail->reached = trail->At(trail->Begin()).ms - 1;
    map.mixedWalk = true;
    map.terrain.surface = -56.0f;
    map.terrain.floor = [](float, float) { return -55.0f; };
    bot.wet = player.wet = false;
    player.x = 12.0f;
    FollowAction follow(&brain, &bot, &player);
    Event event;
    assert(follow.Execute(event) && follow.walks == 1 && bot.spline.end.x == player.x);
    bot.x = player.x - 1.0f;
    bot.y = player.y;
    bot.spline.finalized = true;
    map.clear = false;
    brain.UpdatePlayerSwimTrail();
    assert(trail->reached && trail->HasPendingWet());
    map.clear = true;
    brain.UpdatePlayerSwimTrail();
    assert(!trail->Last() && !trail->reached && !trail->HasPendingWet());
}

static void TestMixedCorner(std::string_view replay)
{
    bool const swims = replay == "corner-swim", shallow = replay == "corner-shallow";
    FollowTrailPoint const stand{0, 0, -50}, bend{0, 2.5f, -50};
    FollowTrailPoint const end{2.5f, 2.5f, shallow ? -50.5f : swims ? -49.95f : -50.0f};
    Map map;
    map.mixedWalk = true;
    map.terrain.upperFloor = [](float, float) { return INVALID_HEIGHT; };
    map.terrain.floor = [&](float x, float y) {
        if (x > 6.0f || (x > 0.5f && x < 2.0f && y > 0.5f && y < 2.0f))
            return shallow && x <= 6.0f ? -50.5f : -69.0f;
        return y >= 2.0f && x >= 2.0f && (shallow || swims) ? -50.5f : -50.0f;
    };
    map.sight = [](float x1, float, float x2, float) { return std::fabs(x2 - x1) <= 5.0f; };
    Unit bot{&map, stand.x, stand.y, stand.z}, player{&map, 20, 2.5f, -51};
    bot.wet = false;
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    brain.ownerSteps.ownerKey = player.GetGUID().value;
    brain.ownerSteps.mapId = map.id;
    auto& steps = brain.ownerSteps.trail;
    TrailRecord(steps, stand.x, stand.y, stand.z, false, true, 1000);
    TrailRecord(steps, bend.x, bend.y, bend.z, false, true, 1500);
    assert(steps.steps.size() == 1);
    if (swims)
        brain.swimTrail.Record(end, 2000);
    else
        TrailRecord(steps, end.x, end.y, end.z, false, true, 2000);
    brain.swimTrail.Record({player.x, player.y, player.z}, 3000);
    FollowAction follow(&brain, &bot, &player);
    follow.observeStall = false;
    Event event;
    WorldTimer::now = 3500;
    if (!swims && !shallow)
    {
        assert(!follow.Execute(event) && bot.spline.finalized && follow.followCalls == 1);
        assert(follow.walks == 0 && !follow.firstSwimMs);
        assert(!map.followPlaces.empty());
        assert(map.followPlaces.back().first == "follow-mixed-track refused: deep water beside the track");
        return;
    }
    assert(follow.Execute(event) && !bot.spline.finalized && follow.followCalls == 0);
    assert(SwimTrailDistanceSq(bot.spline.end, end) < 0.01f);
    assert(follow.walks == (shallow ? 1u : 0u) && follow.firstSwimMs.has_value() == swims);
    assert(!swims || follow.swimRoute.size() == 2);
}

static void TestDryIsland()
{
    Map map;
    map.terrain.surface = -56.0f;
    map.terrain.floor = [](float x, float) { return x >= 8.0f && x <= 21.0f ? -55.0f : -65.0f; };
    Unit bot{&map, 0, 0, -57};
    ReplayMixedTrail({{0, 0, -57}, {6, 0, -57}, {10, 0, -55}, {16, 0, -55}, {21, 0, -55},
        {26, 0, -57}, {32, 0, -57}, {38, 0, -57}}, map, bot, 0.0f, true);
}

static void TestDryLedgeJoin()
{
    Map map;
    map.mixedWalk = true;
    map.terrain.surface = -56.0f;
    map.terrain.floor = [](float x, float) { return x <= 10.0f ? -54.0f : -75.0f; };
    Unit bot{&map, 0, 0, -54}, player{&map, 20, 0, -58};
    bot.wet = false;
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    brain.ownerSteps.ownerKey = player.GetGUID().value;
    brain.ownerSteps.mapId = map.id;
    TrailRecord(brain.ownerSteps.trail, 10, 0, -54, false, true, 1000);
    WorldTimer::now = 2000;
    brain.UpdatePlayerSwimTrail();
    FollowAction follow(&brain, &bot, &player);
    follow.observeStall = false;
    Event event;
    WorldPosition::pathType = kPathTypeIncomplete;
    assert(!follow.Execute(event) && follow.walks == 0 && !follow.firstSwimMs);
    WorldPosition::pathType = kPathTypeNormal;
    assert(follow.Execute(event) && follow.walks == 1 && follow.walkEnd.x == 10.0f && !follow.firstSwimMs);
}

static void ReplaySwim(FollowAction& follow, Unit& bot, Unit& player, bool entersFromShallows)
{
    std::vector<WorldPosition> visited{WorldPosition(&bot)};
    Event event;
    for (unsigned leg = 0; leg < 16 && visited.back().distance(WorldPosition(&player)) > 3.01f; ++leg)
    {
        WorldTimer::now = 1000 + leg * 1000;
        assert(follow.Execute(event) && !bot.spline.finalized);
        auto const& end = follow.swimEnd;
        if (leg == 0 && entersFromShallows)
            assert(bot.map->terrain.Floor(end.x, end.y) == -80.0f && end.x <= 6.0f);
        for (auto const& point : visited)
            assert(point.distance(end) > 0.01f);
        visited.push_back(end);
        bot.x = end.x;
        bot.y = end.y;
        bot.z = end.z;
        bot.wading = false;
        bot.spline.finalized = true;
    }
    assert(visited.size() > 3 && visited.back().distance(WorldPosition(&player)) <= 3.01f);
}

static void TestCombinedShallowStatus()
{
    Map map;
    map.terrain.oceanFloor = true;
    map.terrain.floor = [](float x, float) { return x < 4.0f ? -50.5f : -80.0f; };
    Unit bot{&map, 0, 0, -50.5f}, player{&map, 34, 0, -54};
    bot.wading = true;
    assert(bot.GetLiquidStatus() == 0x14);
    assert(SwimSampleInWater(0x14, kLiquidTypeWater, true) && !SwimSampleInWater(0x11, kLiquidTypeWater, true));
    assert(!SwimApproachSample(0x12, kLiquidTypeWater, -50, -50, -50.5f, 2, true));
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    brain.swimTrail.Record({player.x, player.y, player.z});
    FollowAction follow(&brain, &bot, &player);
    ReplaySwim(follow, bot, player, true);
}

static void TestSwimAroundWall()
{
    Map map;
    map.sight = [](float x1, float y1, float x2, float y2) {
        if ((x1 < 16.0f) == (x2 < 16.0f))
            return true;
        return y1 + (y2 - y1) * (16.0f - x1) / (x2 - x1) >= 19.0f;
    };
    Unit bot{&map, 0, 0, -54}, player{&map, 40, 0, -54};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    for (FollowTrailPoint const point : {FollowTrailPoint{0, 0, -54}, {0, 20, -54}, {40, 20, -54}, {40, 0, -54}})
        brain.swimTrail.Record(point);
    FollowAction follow(&brain, &bot, &player);
    ReplaySwim(follow, bot, player, false);
}

static void TestFirstLegAfterBreath()
{
    Map map;
    Unit bot{&map, 0, 0, -49.8f}, player{&map, std::sqrt(900.0f - 4.2f * 4.2f), 0, -54.0f};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    brain.swimTrail.Record({player.x, player.y, player.z});
    FollowAction follow(&brain, &bot, &player);
    Event event;
    brain.breathHold = true;
    assert(!follow.Execute(event));
    brain.breathHold = false;
    assert(follow.Execute(event) && follow.firstSwimMs);
    assert(std::fabs(WorldPosition(&bot).distance(follow.swimEnd) - 12.0f) < 0.01f && follow.swimEnd.z < -50.0f);
}

static void TestRecordedLegChecksOnlyPacksOnTheWay()
{
    Map map;
    map.sight = [](float, float, float x, float) { return x < 0.1f; };
    map.idlePack = FollowHoldPack{0, 5, -54, 5, 5};
    Unit bot{&map, 0, 0, -54}, player{&map, 30, 12, -54};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    for (FollowTrailPoint const point : {FollowTrailPoint{0, 0, -54}, {0, 12, -54}, {30, 12, -54}})
        brain.swimTrail.Record(point);
    FollowAction follow(&brain, &bot, &player);
    Event event;
    WorldTimer::now = 100;
    assert(!follow.Execute(event) && follow.holdGateOpen && !follow.firstSwimMs);
    map.idlePack->y = -4;
    WorldTimer::now = 5100;
    assert(follow.Execute(event) && follow.swimEnd.x == 0 && follow.swimEnd.y > 1.5f);
}

static void TestRecordedStop()
{
    Map map;
    map.id = 48;
    map.terrain.surface = -55.8f;
    Unit bot{&map, -446.4f, 263.7f, -56.4f}, player{&map, -412.7f, 318.4f, -66.2f};
    FollowTrailPoint const next{-442.2f, 274.9f, -59.7f};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    for (FollowTrailPoint const point : {FollowTrailPoint{bot.x, bot.y, bot.z}, next,
        {-438.0f, 286.4f, -63.2f}, {-426.6f, 301.6f, -65.0f}, {player.x, player.y, player.z}})
        brain.swimTrail.Record(point);
    assert(SwimTrailDistanceSq({bot.x, bot.y, bot.z}, next) > 144.0f);
    map.terrain.floor = [](float, float y) { return y < 270.0f ? -56.0f : -80.0f; };
    map.roofZ = -55.5f;
    FollowAction follow(&brain, &bot, &player);
    Event event;
    brain.breathHold = true;
    assert(!follow.Execute(event) && !follow.firstSwimMs);
    brain.breathHold = false;
    map.sight = [](float, float, float, float) { return false; };
    for (int scenario = 0; scenario < 4; ++scenario)
    {
        brain.botLed = scenario == 0;
        map.dungeon = scenario != 1;
        brain.stay = scenario == 2;
        bot.fighting = scenario == 3;
        assert(!follow.Execute(event) && !brain.swimTrail.failedSince);
    }
    bot.fighting = false;
    WorldTimer::now = 100;
    unsigned const oldFollows = follow.followCalls, oldRescues = follow.rescueCalls;
    assert(!follow.Execute(event) && brain.swimTrail.failedSince == 100);
    map.sight = [](float, float, float, float y) { return y < 273.0f; };
    WorldTimer::now = 5099;
    assert(!follow.Execute(event) && !follow.firstSwimMs);
    WorldTimer::now = 5100;
    assert(follow.Execute(event));
    assert(follow.firstSwimMs == 5100 && follow.followCalls == oldFollows && follow.rescueCalls == oldRescues);
    assert(follow.swimEnd.y > bot.y + 1.5f && follow.swimEnd.y < next.y);
    auto const near = brain.swimTrail.SwimLeg({next.x, next.y - 0.5f, next.z}, 1.5f,
        [](FollowTrailPoint const&) { return true; });
    assert(near && near->y > next.y + 1.5f);

    bot.x = -448.0f;
    bot.y = 266.0f;
    bot.z = -55.9f;
    bot.wading = true;
    bot.spline.finalized = true;
    player.wading = true;
    brain.formation.slot = {48, -451.3f, 271.1f, -54.7f};
    map.clear = false;
    WorldTimer::now = 10100;
    assert(!follow.Execute(event) && follow.followCalls == oldFollows && follow.rescueCalls == oldRescues);
}

static void TestPinnedSwimRetry()
{
    Map map;
    Unit bot{&map, 0, 0, -55}, player{&map, 6, 11, -55};
    map.sight = [](float x1, float, float x2, float y2)
    {
        return (y2 == 0 && x2 <= 5.0f) || (x1 >= 4.99f && y2 > 0 && y2 <= 5.0f);
    };
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    trail.Record({0, 0, -55});
    trail.Record({6, 0, -55});
    trail.Record({5, 5, -55});
    trail.Record({6, 11, -55});
    FollowAction follow(&brain, &bot, &player);
    WorldTimer::now = 1000;
    assert(follow.FollowPlayerSwim(&player, trail, false, true));
    assert(follow.swimEnd.x == 5.0f && follow.swimEnd.y == 0 && trail.swimWaypoint == 1);
    bot.x = follow.swimEnd.x;
    bot.spline.finalized = true;
    brain.lastMove.groundFollowStall.Reset();
    for (uint32 now : {2000u, 7000u, 11999u})
    {
        WorldTimer::now = now;
        assert(!follow.FollowPlayerSwim(&player, trail, false, true));
        assert(trail.swimWaypoint == 1);
    }
    WorldTimer::now = 12000;
    assert(follow.FollowPlayerSwim(&player, trail, false, true));
    assert(follow.swimEnd.x == 5.0f && follow.swimEnd.y == 5.0f && trail.swimWaypoint == 2);
}

static void TestCutSwimJoin(float corner, bool closed)
{
    Map map;
    float const turn = closed ? 12.0f : corner;
    Unit bot{&map, 0, 0, -55}, player{&map, turn, 25, -55};
    bool checkedClosedArch = false;
    map.sight = [&](float x1, float y1, float x2, float y2) {
        return (y1 == 0 && y2 == 0) || (x1 == turn && x2 == turn &&
            (y1 > 0 || (y2 <= 10 && (!closed || WorldTimer::now >= 32000))));
    };
    map.rim = [&](float x1, float z1, float x2, float) {
        if (x1 == turn && x2 == turn)
            return true;
        if (closed && x1 == 12.0f && x2 == corner)
        {
            checkedClosedArch |= z1 == -54.0f;
            return false;
        }
        return z1 == -54.0f;
    };
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    trail.Record({corner, 0, -55});
    trail.Record({turn, 10, -55});
    trail.Record({player.x, player.y, player.z});
    FollowAction follow(&brain, &bot, &player);
    for (WorldTimer::now = 1000; WorldTimer::now <= 66000; WorldTimer::now += 1000)
    {
        if (follow.FollowPlayerSwim(&player, trail, false, true))
        {
            assert(follow.swimEnd.distance(WorldPosition(&bot)) <= 12.01f);
            if (bot.y == 0)
            {
                if (follow.swimEnd.y == 0)
                    assert(std::fabs(follow.swimEnd.x - std::min(bot.x + 12.0f, corner)) < 0.01f);
                else
                    assert(bot.x == turn && follow.swimEnd.x == turn && follow.swimEnd.y == 10);
            }
            bot.x = follow.swimEnd.x;
            bot.y = follow.swimEnd.y;
            bot.spline.finalized = true;
        }
        if (closed && WorldTimer::now == 27000)
            assert(bot.x == 12 && bot.y == 0 && checkedClosedArch && !trail.swimWaypoint);
    }
    assert(bot.GetExactDist(&player) <= brain.GetRange("follow") + 0.01f);
}

static void TestW1Swimmer(bool rock, bool halfHeight)
{
    Map map;
    map.id = 48;
    map.terrain.surface = -56.0f;
    map.terrain.floor = [](float, float) { return -63.91f; };
    Unit bot{&map, -350.3f, 194.1f, -56.8f}, player{&map, -344.4f, 194.8f, -57.2f};
    if (halfHeight)
    {
        bot.x = -350.0f;
        bot.z = -57.0f;
    }
    // The trace gives positions and the final refusal, so the stub supplies the individual sight rays.
    map.rim = [&](float x1, float z1, float x2, float) {
        bool const clear = halfHeight ? z1 == -56.0f : z1 < -56.0f;
        return x1 != bot.x || x1 == -351.0f || (!rock && x2 == -351.0f && clear);
    };
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    brain.swimTrail.Record({-351.0f, 194.0f, -57.2f});
    brain.UpdatePlayerSwimTrail();
    FollowAction follow(&brain, &bot, &player);
    Event event;
    WorldTimer::now = 12000;
    assert(follow.Execute(event) == !rock);
    if (rock)
    {
        assert(!follow.firstSwimMs && brain.swimTrail.failedSince == 12000);
        WorldTimer::now = 22000;
        assert(!follow.Execute(event) && !follow.firstSwimMs);
        return;
    }
    assert(follow.swimEnd.distance({48, -351.0f, 194.0f, -57.2f}) < 0.01f);
    bot.x = follow.swimEnd.x;
    bot.y = follow.swimEnd.y;
    bot.z = follow.swimEnd.z;
    bot.spline.finalized = true;
    WorldTimer::now = 13000;
    assert(follow.Execute(event) && follow.swimEnd.distance(WorldPosition(&player)) < 0.01f);
}

static void TestW1WetLedge()
{
    Map map;
    map.id = 48;
    map.terrain.surface = -56.0f;
    map.terrain.floor = [](float, float y) { return y <= 191.7f ? -57.0f : -63.91f; };
    Unit bot{&map, -352.2f, 191.7f, -57.0f}, player{&map, -351.0f, 194.0f, -57.2f};
    bot.wading = true;
    map.rim = [](float, float z1, float, float) { return z1 < -56.0f && z1 > -57.0f; };
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    brain.UpdatePlayerSwimTrail();
    MovementAction movement(&brain, &bot, &player);
    assert(movement.TryPlayerSwimEntry(&player));
    assert(movement.swimEnd.distance(WorldPosition(&player)) < 0.01f && movement.swimRoute.size() == 2);
}

static void TestW4dBreathReturn(std::string_view replay)
{
    bool const closed = replay == "w4d-closed", cut = replay == "w4d-cut", far = replay == "w4d-far";
    Map map;
    map.id = 48;
    map.terrain.surface = -56;
    Unit bot{&map, -360, 290, -64}, player{&map, -362, 267.6f, -64};
    WorldPosition const takeoff(48, -361, 289, -63.2f), corner(48, -364, 286, -64);
    WorldPosition const next(48, -361.5f, 281.5f, -64), trapped(48, -363.4f, 286.6f, -62.2f);
    // The recording supplies positions. The stub supplies a rock lip and, in one case, a blocked dive.
    map.rim = [&](float x1, float z1, float x2, float z2) {
        if (closed && x1 == takeoff.x && x2 == takeoff.x && z1 > -57 && z2 < -61)
            return false;
        if ((x1 < -363.5f) == (x2 < -363.5f))
            return true;
        return z1 + (z2 - z1) * (-363.5f - x1) / (x2 - x1) < -62.8f;
    };
    map.sight = [&](float x1, float y1, float x2, float y2) {
        if (std::hypot(x1 - trapped.x, y1 - trapped.y) < 0.1f)
            return false;
        if (y1 > 288 && y2 < 285)
            return (closed || cut) && x2 == next.x && y2 == next.y;
        return true;
    };
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    for (FollowTrailPoint const& point : {FollowTrailPoint{-360, 290, -64}, {-364, 286, -64},
        {-361.5f, 281.5f, -64}, {-362, 273, -64}, {-362, 267.6f, -64}})
        trail.Record(point);
    trail.swimWaypoint = 0;
    trail.swimOnTrail = true;
    FollowAction follow(&brain, &bot, &player);
    follow.observeStall = false;
    Event event;
    auto const place = [&](FollowTrailPoint const& p) {
        bot.x = p.x;
        bot.y = p.y;
        bot.z = p.z;
        bot.spline.finalized = true;
    };
    auto const arrive = [&] { place(bot.spline.end); };
    auto const surface = [&] {
        bot.breathMs = 1000;
        assert(SurfaceForBreath(&brain, &bot));
        assert(!follow.Execute(event));
        arrive();
        assert(bot.x == takeoff.x && bot.y == takeoff.y && bot.z == -55);
        WorldTimer::now += 5500;
        bot.breathMs = -1;
        assert(!SurfaceForBreath(&brain, &bot));
    };

    WorldTimer::now = 294518;
    assert(follow.Execute(event) && follow.swimEnd.distance(corner) < 0.01f);
    place({takeoff.x, takeoff.y, takeoff.z});
    WorldTimer::now = 295000;
    if (cut)
        place({takeoff.x, takeoff.y, -55});
    else
        surface();
    if (far)
    {
        for (int i = 0; i < 12; ++i)
        {
            WorldTimer::now += 500;
            player.y -= 8;
            brain.UpdatePlayerSwimTrail();
        }
        assert(WorldPosition(&bot).distance(WorldPosition(&player)) > kSwimMaxLineYd);
    }

    char const* refusal = "";
    assert(!follow.SwimLegClear(trapped, corner, false, true, false, false, false, &refusal, true));
    assert(std::string_view(refusal) == "swim-leg-refused: sight");
    auto const limit = WorldTimer::now + 65000;
    if (cut || closed)
    {
        assert(!follow.Execute(event));
        for (WorldTimer::now += 500; WorldTimer::now < limit; WorldTimer::now += 500)
            if (follow.Execute(event))
                break;
        assert(WorldTimer::now < limit && follow.swimEnd.distance(next) < 0.01f);
    }
    else
    {
        assert(follow.Execute(event) && follow.swimEnd.distance(takeoff) < 0.01f);
        if (replay == "w4d-second-breath")
        {
            place({takeoff.x, takeoff.y, -59});
            ++WorldTimer::now;
            surface();
            assert(follow.Execute(event) && follow.swimEnd.distance(takeoff) < 0.01f);
        }
        arrive();
        WorldTimer::now += 2000;
        assert(follow.Execute(event) && follow.swimEnd.distance(corner) < 0.01f);
    }
    arrive();
    for (; WorldTimer::now < limit && bot.GetExactDist(&player) > 3.01f; WorldTimer::now += 1000)
        if (follow.Execute(event))
            arrive();
    assert(bot.GetExactDist(&player) <= 3.01f);
}

// Blackfathom Deeps: the party waited beside the player, rose for air and found no way down again.
static void TestBreathBesideTheWaitingPlayer(bool playerSurfaces, bool fought = false, bool joining = false)
{
    Map map;
    map.id = 48;
    map.terrain.surface = -55;
    // A rock roof: from the surface only the way straight down is free.
    map.rim = [](float x1, float z1, float x2, float z2) { return x1 == x2 || (z1 < -61 && z2 < -61); };
    Unit bot{&map, 3, 0, -71}, player{&map, 0, 0, -71};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    trail.Record({0, 0, -71}, 1000);
    FollowAction follow(&brain, &bot, &player);
    follow.observeStall = false;
    Event event;
    WorldTimer::now = 2000;
    assert(!follow.Execute(event) && !trail.swimSpline);
    if (fought)
    {
        trail.swimSpline = bot.spline.id - 1;
        trail.swimWaypoint = 0;
        trail.swimOnTrail = true;
    }
    if (joining)
    {
        trail.swimSpline = bot.spline.id;
        trail.swimWaypoint = 0;
    }
    bot.breathMs = 1000;
    assert(SurfaceForBreath(&brain, &bot) && trail.breathReturn);
    bot.x = bot.spline.end.x;
    bot.y = bot.spline.end.y;
    bot.z = bot.spline.end.z;
    bot.spline.finalized = true;
    WorldTimer::now += 5500;
    bot.breathMs = -1;
    assert(!SurfaceForBreath(&brain, &bot));
    if (playerSurfaces)
    {
        // Behind the rock lip only the way straight down helps; beside the bot he stays up.
        player.x = 20;
        player.z = -55;
        assert(follow.Execute(event) && follow.swimEnd.distance(WorldPosition(48, 3, 0, -71)) < 0.01f && trail.breathReturn);
        bot.spline.finalized = true;
        player.x = 3;
        player.y = 1;
        auto const spline = bot.spline.id;
        assert(!follow.Execute(event) && !trail.breathReturn && bot.spline.id == spline);
        return;
    }
    assert(follow.Execute(event) && follow.swimEnd.distance(WorldPosition(48, 3, 0, -71)) < 0.01f);
    // The dive led nowhere: the next breath at the same place does not send him down again.
    player.x = 40;
    trail.Record({40, 0, -71}, WorldTimer::now);
    map.rim = [](float x1, float, float x2, float) { return x1 == x2; };
    bot.x = bot.spline.end.x;
    bot.y = bot.spline.end.y;
    bot.z = bot.spline.end.z;
    bot.spline.finalized = true;
    WorldTimer::now += 500;
    follow.Execute(event);
    assert(!trail.breathReturn && trail.breathReturned);
    bot.spline.finalized = true;
    bot.breathMs = 1000;
    WorldTimer::now += 500;
    assert(SurfaceForBreath(&brain, &bot) && !trail.breathReturn);
}

static void TestDungeonBreathWithoutFollow(std::string_view replay)
{
    Map map;
    map.id = 349;
    map.terrain.surface = -190.0f;
    map.terrain.floor = [](float, float) { return -210.0f; };
    Unit bot{&map, 14, -244, replay == "breath-after-fight-shallower" ? -200.0f : -207.0f};
    PlayerbotAI brain;
    brain.movingBot = &bot;
    WorldTimer::now = 1000;
    bot.breathMs = 1000;
    if (replay == "breath-water-breathing")
    {
        bot.breathesWater = true;
        assert(!SurfaceForBreath(&brain, &bot) && bot.spline.id == 0);
        return;
    }
    if (replay == "breath-combat")
    {
        bot.fighting = true;
        bot.breathMs = 20000;
        assert(!SurfaceForBreath(&brain, &bot) && bot.spline.id == 0);
        bot.breathMs = 1000;
    }
    if (replay == "breath-no-air" || replay == "breath-retry-time" || replay == "breath-retry-moved")
    {
        map.rim = [](float, float z1, float, float z2) { return z1 == z2; };
        assert(!SurfaceForBreath(&brain, &bot) && brain.noBreathReports == 1);
        if (replay != "breath-no-air")
            map.rim = {};
        WorldTimer::now += replay == "breath-retry-moved" ? 1 : 1999;
        if (replay == "breath-retry-moved")
            bot.x += 3.0f;
        assert(!SurfaceForBreath(&brain, &bot) && brain.breathSearches == 1);
        if (replay == "breath-retry-moved")
            bot.x += 0.1f;
        else
            ++WorldTimer::now;
        assert(SurfaceForBreath(&brain, &bot) == (replay != "breath-no-air"));
        assert(brain.noBreathReports == 1 && brain.breathSearches == 2);
        return;
    }
    if (replay == "breath-unknown-rise")
    {
        map.breathLiquidKnown = false;
        assert(SurfaceForBreath(&brain, &bot) && bot.spline.end.z == bot.z + BotSwimPolicy::kSurfaceUnknownRise);
        assert(brain.breathSearches == 1);
        SurfaceForBreath(&brain, &bot);
        assert(brain.breathSearches == 1);
        return;
    }
    if (replay == "breath-pack-preference" || replay == "breath-pack-only-way")
    {
        map.idlePack = FollowHoldPack{20, -244, -202, 1, 0};
        map.rim = [&](float x1, float z1, float x2, float z2) {
            bool const opening = x1 == 20.0f || (replay == "breath-pack-preference" && x1 == 5.0f);
            return z1 == z2 || (opening && x1 == x2);
        };
        assert(SurfaceForBreath(&brain, &bot) && brain.noBreathReports == 0);
        assert(bot.spline.end.x == (replay == "breath-pack-preference" ? 5 : 20));
        return;
    }
    assert(SurfaceForBreath(&brain, &bot) && brain.noBreathReports == 0);
    assert(bot.spline.end.x == 14);
    uint32 const spline = bot.spline.id;
    assert(SurfaceForBreath(&brain, &bot) && bot.spline.id == spline);
    bot.x = bot.spline.end.x;
    bot.z = bot.spline.end.z;
    bot.spline.finalized = true;
    assert(!bot.IsUnderWater() && SurfaceForBreath(&brain, &bot));
    if (replay == "breath-interrupted-refill" || replay == "breath-blocked-refill")
    {
        bot.breathMs = 35000;
        bot.z -= 5.0f;
        ++WorldTimer::now;
        if (replay == "breath-blocked-refill")
        {
            map.rim = [](float, float z1, float, float z2) { return z1 == z2; };
            assert(!SurfaceForBreath(&brain, &bot) && !SurfacingForBreath(&brain));
            map.rim = {};
            WorldTimer::now += 2000;
        }
        assert(bot.IsUnderWater() && SurfaceForBreath(&brain, &bot));
        assert(bot.spline.id != spline && bot.spline.end.z > bot.z);
        return;
    }
    bot.breathMs = -1;
    assert(!SurfaceForBreath(&brain, &bot) && bot.spline.id == spline);
}

static void TestBreathReturnUnderCeiling(std::string_view replay)
{
    Map map;
    map.id = 349;
    map.terrain.surface = -190.0f;
    map.terrain.floor = [](float, float) { return -210.0f; };
    Unit bot{&map, 14, -244, -207}, player{&map, 13, -244, -207};
    bool riseBlocked = false, acrossBlocked = false;
    map.rim = [&](float x1, float z1, float x2, float z2) {
        return (z1 == z2 && (!acrossBlocked || (x1 >= 20.0f) == (x2 >= 20.0f))) ||
            (!riseBlocked && x1 >= 20.0f && x1 == x2);
    };
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    brain.swimTrail.Record({player.x, player.y, player.z}, 1000);
    FollowAction follow(&brain, &bot, &player);
    follow.observeStall = false;
    Event event;
    auto const arrive = [&] {
        bot.x = bot.spline.end.x;
        bot.y = bot.spline.end.y;
        bot.z = bot.spline.end.z;
        bot.spline.finalized = true;
        WorldTimer::now += 2000;
    };
    WorldTimer::now = 1000;
    bot.breathMs = 1000;
    assert(SurfaceForBreath(&brain, &bot) && bot.spline.end.x == 20);
    arrive();
    assert(!bot.IsUnderWater() && SurfaceForBreath(&brain, &bot));
    assert(!follow.Execute(event));
    bot.breathMs = -1;
    assert(!SurfaceForBreath(&brain, &bot));
    if (replay == "breath-ceiling-return-blocked-rise")
    {
        riseBlocked = true;
        assert(!follow.FollowPlayerSwim(&player, brain.swimTrail, false, true));
        return;
    }
    assert(follow.Execute(event) && follow.swimEnd.distance(WorldPosition(349, 20, -244, -207)) < 0.01f);
    arrive();
    if (replay == "breath-ceiling-return-blocked-crossing")
    {
        acrossBlocked = true;
        assert(!follow.FollowPlayerSwim(&player, brain.swimTrail, false, true));
        return;
    }
    assert(follow.Execute(event) && follow.swimEnd.distance(WorldPosition(349, 14, -244, -207)) < 0.01f);
    arrive();
    follow.Execute(event);
    assert(bot.GetExactDist(&player) <= 3 && !brain.swimTrail.breathReturn);
}

static void TestSwimRetryInWater()
{
    Map map;
    Unit bot{&map, 0, 0, -55}, player{&map, 20, 0, -55};
    map.clear = false;
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    trail.Record({0, 0, -55});
    trail.Record({10, 0, -55});
    trail.Record({20, 0, -55});
    trail.swimWaypoint = 1;
    trail.swimOnTrail = true;
    FollowAction follow(&brain, &bot, &player);
    follow.holdStanding = follow.holdFollowActive = true;
    brain.lastMove.refusedFollowWalk.pending = true;
    for (uint32 now : {1000u, 6000u, 11000u, 15999u})
    {
        WorldTimer::now = now;
        if (now == 6000)
            bot.x = 3;
        assert(!follow.FollowPlayerSwim(&player, trail, false, true) && trail.swimWaypoint == 1);
    }
    map.clear = true;
    WorldTimer::now = 16000;
    assert(follow.FollowPlayerSwim(&player, trail, false, true));
    assert(follow.swimEnd.distance({1, 15, 0, -55}) < 0.01f && !trail.failedSince);
    assert(!follow.holdStanding && !follow.holdFollowActive && !brain.lastMove.refusedFollowWalk.pending);
    assert(!GroundFollowCatchUpNeeded(&brain, &bot, &player, true));
}

static void TestRetryPrefersClearSwim()
{
    Map map;
    Unit bot{&map, 0, 0, -55}, player{&map, 20, 0, -55};
    map.sight = [](float, float, float, float y) { return y == 0; };
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    trail.Record({0, 0, -55});
    trail.Record({0, 10, -55});
    trail.Record({20, 0, -55});
    FollowAction follow(&brain, &bot, &player);
    WorldTimer::now = 1000;
    assert(!follow.FollowPlayerSwim(&player, trail, false, true));
    for (uint32 retry : {11000u, 21000u})
    {
        for (uint32 before : {9999u, 5000u, 1u})
        {
            WorldTimer::now = retry - before;
            assert(!follow.FollowPlayerSwim(&player, trail, false, true));
        }
        WorldTimer::now = retry;
        assert(follow.FollowPlayerSwim(&player, trail, false, true));
        assert(follow.swimEnd.distance({1, 12, 0, -55}) < 0.01f);
        bot.spline.finalized = true;
    }
}

static void TestRetryWhilePlayerFights()
{
    Map map;
    Unit bot{&map, 0, 0, -55}, player{&map, 20, 0, -55};
    map.sight = [&](float, float, float x, float y) { return player.fighting && x >= 5 && y == 5; };
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    for (FollowTrailPoint const point : {FollowTrailPoint{0, 0, -55}, {0, 10, -55}, {10, 5, -55}, {5, 5, -55}})
        trail.Record(point);
    FollowAction follow(&brain, &bot, &player);
    for (uint32 now : {1000u, 6000u, 10999u})
    {
        WorldTimer::now = now;
        player.fighting = now >= 6000;
        assert(!follow.FollowPlayerSwim(&player, trail, false, true));
    }
    WorldTimer::now = 11000;
    assert(follow.FollowPlayerSwim(&player, trail, false, true));
    assert(follow.swimEnd.distance({1, 5, 5, -55}) < 0.01f && trail.swimWaypoint == 3);
    bot.fighting = true;
    assert(!GroundFollowCatchUpNeeded(&brain, &bot, &player, true));
    assert(!brain.lastMove.groundFollowStall.ground);
}

static void TestStopBesideWadingPlayer()
{
    Map map;
    map.terrain.surface = -55.0f;
    map.terrain.floor = [](float, float) { return -55.2f; };
    Unit bot{&map, 3, 0, -55.2f}, player{&map, 3, 0, -55.2f};
    bot.wading = player.wading = true;
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    brain.swimTrail.Record({0, 0, -55.2f});
    FollowAction follow(&brain, &bot, &player);
    for (float x : {3.0f, 0.0f})
    {
        bot.x = x;
        assert(!follow.FollowPlayerSwim(&player, brain.swimTrail, false, true));
        assert(!follow.walks && !bot.spline.GetId());
    }
}

static void TestSwimmerReturnsPastBot()
{
    Map map;
    Unit bot{&map, 0, 1, -55}, player{&map, 20, 0, -55};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    auto& trail = brain.swimTrail;
    for (FollowTrailPoint const point : {FollowTrailPoint{0, 0, -55}, {10, 0, -55}, {20, 0, -55}})
        trail.Record(point);
    FollowAction follow(&brain, &bot, &player);
    WorldTimer::now = 1000;
    assert(follow.FollowPlayerSwim(&player, trail, false, true) && follow.swimEnd.x == 0);
    bot.y = 0;
    bot.spline.finalized = true;
    player.x = -10;
    trail.Record({0, 0, -55});
    trail.Record({-10, 0, -55});
    for (float const x : {10.0f, 20.0f, 8.0f, 0.0f, -10.0f})
    {
        WorldTimer::now += 1000;
        assert(follow.FollowPlayerSwim(&player, trail, false, true) && follow.swimEnd.x == x);
        bot.x = x;
        bot.spline.finalized = true;
    }
}

static void TestRecordedEntry()
{
    Map map;
    map.id = 48;
    map.terrain.surface = -55.8f;
    map.roofZ = -60.0f;
    Unit bot{&map, -336.9f, 191.0f, -52.1f}, player{&map, -317.3f, 189.7f, -63.2f};
    bot.wet = false;
    map.terrain.floor = [](float x, float y) { return x > -325.0f || y >= 193.0f ? -80.0f : -52.1f; };
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    brain.swimTrail.Record({-339.3f, 194.4f, -55.8f});
    brain.swimTrail.Record({-323.9f, 193.8f, -55.8f});
    brain.swimTrail.Record({player.x, player.y, player.z});
    brain.formation.slot = {48, -339.3f, 192.3f, -53.4f};
    FollowAction follow(&brain, &bot, &player);
    follow.followStallWatch.rescuing = true;
    bool moved = false;
    assert(follow.RescueStalledDungeonFollow(&player, moved) && moved && follow.walkEnd.z == player.z);
    assert(follow.swimEnd.y >= 193.0f && follow.swimEnd.x < bot.x && follow.swimEnd.z == -55.8f);
}

static void TestW4WetFollow()
{
    Map map;
    map.id = 48;
    map.terrain.surface = -55.97f;
    Unit bot{&map, -332.8f, 288.3f, -56.4f}, player{&map, -330.6f, 301.6f, -60.0f};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    brain.formation.slot = {48, bot.x, bot.y, -51.5f};
    brain.swimTrail.Record({bot.x, bot.y, bot.z});
    brain.swimTrail.Record({player.x, player.y, player.z});
    player.fighting = true;
    FollowAction follow(&brain, &bot, &player);
    follow.observeStall = false;
    follow.usualMoved = true;
    Event event;
    assert(follow.Execute(event) && follow.firstSwimMs && follow.swimEnd.z <= map.terrain.surface);
    assert(follow.followCalls == 0 && follow.rescueCalls == 0);

    brain.swimTrail.ResetProgress();
    bot.spline.end = {bot.x, bot.y, -51.5f};
    bot.spline.finalized = false;
    map.clear = false;
    follow.firstSwimMs.reset();
    assert(!follow.Execute(event) && bot.spline.finalized);
    assert(follow.followCalls == 0 && follow.rescueCalls == 0 && !follow.firstSwimMs);

    bot.fighting = true;
    follow.Execute(event);
    assert(follow.followCalls == 1);
    bot.fighting = false;
    brain.botLed = true;
    follow.Execute(event);
    assert(follow.followCalls == 2);
    brain.botLed = false;
    player.fighting = false;
    player.wet = false;
    player.z = -51.5f;
    brain.swimTrail.Clear();
    follow.shoreExitReady = true;
    follow.Execute(event);
    assert(follow.followCalls == 2 && follow.firstSwimMs && follow.swimEnd.z == player.z);
}

static void TestW4SurfaceAndRefusal()
{
    Map map;
    map.id = 48;
    map.terrain.surface = -57.3f;
    Unit bot{&map, -328.0f, 308.0f, -59.2f}, player{&map, -330.9f, 298.0f, -57.4f};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    FollowAction follow(&brain, &bot, &player);
    follow.observeStall = false;
    Event event;
    brain.UpdatePlayerSwimTrail();
    assert(follow.Execute(event) && follow.firstSwimMs);
    auto const swimId = bot.spline.id;
    player.z = -57.2f;
    map.terrain.phased = true;
    brain.lastMove.formationStation.walking = true;
    brain.UpdatePlayerSwimTrail();
    assert(!StationDue(&brain, &bot, &player) && !StationMoves(&brain, &bot, &player));
    assert(follow.Execute(event) && !bot.spline.finalized && bot.spline.id == swimId);
    bot.spline.finalized = true;
    map.hazardOnLine = true;
    assert(!follow.Execute(event) && follow.followCalls == 0 && follow.rescueCalls == 0);
    assert(bot.spline.id == swimId);
}

static void TestW4FirstLegUsesPhasedWater()
{
    Map map;
    map.id = 48;
    map.terrain.phased = true;
    map.terrain.surface = -57.2f;
    Unit bot{&map, -328.0f, 308.0f, -59.2f}, player{&map, -330.9f, 298.0f, -57.2f};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    MovementAction movement(&brain, &bot, &player);
    assert(movement.TrySwimLeg(WorldPosition(&player), "replay", false, true) == true);
    assert(movement.swimEnd.distance(WorldPosition(&player)) < 0.01f);
    map.hazardOnLine = true;
    char const* refusal = "";
    assert(!movement.SwimLegClear(WorldPosition(&bot), WorldPosition(&player), false, true, false, false, false, &refusal));
    assert(std::string_view(refusal) == "swim-leg-refused: hazard or enemy");
    map.hazardOnLine = false;
    map.playerLed = false;
    assert(!movement.SwimLegClear(WorldPosition(&bot), WorldPosition(&player), false, true));
}

static void TestW4RimEntry()
{
    Map map;
    map.id = 48;
    map.terrain.surface = -55.97f;
    map.terrain.floor = [](float x, float) { return x < -331.5f ? -51.5f : -70.0f; };
    map.rim = [](float x1, float z1, float x2, float z2)
    {
        if ((x1 < -331.5f) == (x2 < -331.5f))
            return true;
        return z1 + (z2 - z1) * (-331.5f - x1) / (x2 - x1) > -51.5f;
    };
    FollowTrailPoint const entry{-330.6f, 288.6f, -57.2f};
    Unit player{&map, -257.6f, 288.6f, -62.0f};
    player.fighting = true;
    // One captured place and three nearby approaches to the same rim.
    for (float y : {288.3f, 287.0f, 290.0f, 292.0f})
    {
        Unit bot{&map, -332.8f, y, -51.5f};
        bot.wet = false;
        PlayerbotAI brain;
        brain.target = &player;
        brain.movingBot = &bot;
        brain.swimTrail.Record(entry);
        brain.swimTrail.Record({-300.0f, 290.0f, -60.0f});
        brain.swimTrail.Record({player.x, player.y, player.z});
        FollowAction follow(&brain, &bot, &player);
        follow.observeStall = false;
        Event event;
        brain.breathHold = true;
        assert(!follow.Execute(event) && !follow.firstSwimMs);
        brain.breathHold = false;
        assert(follow.Execute(event) && follow.firstSwimMs && follow.followCalls == 0);
        assert(follow.swimEnd.distance(WorldPosition(48, entry.x, entry.y, entry.z)) < 0.01f);
        assert(follow.swimRoute.size() == 4 && follow.swimRoute[1].z > bot.z);
        assert(follow.Execute(event) && follow.followCalls == 0 && follow.rescueCalls == 0);
    }
}

static void TestW4EntryBeyondExactRange()
{
    Map map;
    map.id = 48;
    map.terrain.surface = -57.2f;
    map.terrain.floor = [](float x, float) { return x < -330.0f ? -52.0f : -75.0f; };
    Unit bot{&map, -335.0f, 287.0f, -52.0f};
    bot.wet = false;
    Unit player{&map, -328.0f, 287.0f, -57.2f};
    PlayerbotAI brain;
    brain.target = &player;
    brain.movingBot = &bot;
    FollowAction follow(&brain, &bot, &player);
    follow.observeStall = false;
    for (int i = 0; i <= 7; ++i)
    {
        player.y = 287.0f - 10.0f * i;
        if (i == 7)
            player.z = -57.1f;
        brain.UpdatePlayerSwimTrail();
    }
    Event event;
    assert(follow.Execute(event) && follow.firstSwimMs);
    assert(follow.swimEnd.sqDistance2d(WorldPosition(&bot)) <= 36.0f);
    assert(std::fabs(follow.swimEnd.y - bot.y) < 0.01f && follow.followCalls == 0);
}

static void TestThornBridge()
{
    std::vector<TrailStep> deck{{2090.7f,1557.3f,81.6f}, {2070.4f,1565.6f,80.4f}, {2063,1555,81.3f},
        {2061,1548,80.4f}, {2058,1544,80.4f}, {2056,1543,78.2f}, {2049,1543,79.6f}};
    auto const distance = [](TrailStep const& a, TrailStep const& b) { return std::sqrt(SwimTrailDistanceSq(
        {a.x, a.y, a.z}, {b.x, b.y, b.z})); };
    for (int direction = 0; direction < 2; ++direction)
    {
        OwnerTrail trail;
        for (auto const& p : deck)
            TrailRecord(trail, p.x, p.y, p.z, false, true, 410000);
        for (int member = 0; member < 4; ++member)
        {
            auto here = deck.front();
            auto const& goal = deck.back();
            unsigned legs = 0;
            while (distance(here, goal) > 0.01f)
            {
                assert(++legs < 20);
                float length = 0;
                bool const found = FollowGroundTrailWalk(trail, here, goal,
                    [](TrailStep const&, TrailStep const& to, bool recorded) {
                        return to.z >= 78.2f - 0.01f && (recorded || to.x >= 2070.4f);
                    },
                    [&](TrailStep const& to, bool) {
                        length += distance(here, to);
                        here = to;
                    }, legs > 1);
                assert(found && length > 0.0f && length <= 7.01f);
                if (here.x > 2052.0f && here.x < 2068.0f && distance(here, goal) > 1.0f)
                    here.y += 0.05f * (member + 1);
            }
            assert(legs >= 6);
        }
        if (direction == 0)
        {
            TrailStep const thirdStart{2064.6f, 1557.3f, 81.1f};
            auto const deckClear = [](TrailStep const&, TrailStep const& to, bool recorded) {
                return recorded && to.z > 78.0f;
            };
            TrailStep end = thirdStart;
            auto const append = [&](TrailStep const& to, bool) { end = to; };
            assert(!FollowGroundTrailWalk(trail, thirdStart, deck.back(), deckClear, append));
            assert(FollowGroundTrailWalk(trail, thirdStart, deck.back(), deckClear, append, true));
            assert(end.x < thirdStart.x && end.y < thirdStart.y);
        }
        std::reverse(deck.begin(), deck.end());
    }
}

static void TestDryLedge()
{
    Map map;
    map.id = 48;
    map.terrain.surface = -56.5f;
    map.terrain.floor = [](float x, float) { return x <= -451.0f ? -54.2f : -80.0f; };
    Unit bot{&map, -452.0f, 272.3f, -54.2f};
    bot.wet = false;
    Unit swimmer{&map, -411.4f, 331.8f, -70.6f};
    WorldPosition const entry(48, -448.0f, 271.0f, -58.0f);
    PlayerbotAI brain;
    brain.target = &swimmer;
    brain.movingBot = &bot;
    brain.swimTrail.Record({entry.x, entry.y, entry.z});
    brain.swimTrail.Record({-435.0f, 292.0f, -66.0f});
    FollowAction follow(&brain, &bot, &swimmer);
    follow.observeStall = false;
    Event event;

    assert(!InWaterForApproach(&bot) && !InSwimmableWater(&bot, true));
    auto const stays = [&]
    {
        brain.swimTrail.ResetProgress();
        for (WorldTimer::now = 1000; WorldTimer::now <= 11000; WorldTimer::now += 1000)
        {
            brain.UpdateSwimClock(&bot, &swimmer);
            assert(!follow.Execute(event) && !follow.firstSwimMs);
        }
    };
    bot.spline.finalized = false;
    stays();
    assert(!brain.swimTrail.failedSince);
    bot.spline.finalized = true;
    bot.fighting = true;
    stays();
    bot.fighting = false;
    brain.stay = true;
    stays();
    brain.stay = false;
    bot.seated = true;
    brain.mealHold = true;
    stays();
    brain.mealHold = false;
    bot.seated = false;
    brain.botLed = true;
    stays();
    brain.botLed = false;
    brain.target = nullptr;
    stays();
    brain.target = &swimmer;
    map.clear = false;
    stays();
    map.clear = true;
    map.shutDoor = true;
    stays();
    assert(follow.doorRefusals == 0);
    map.shutDoor = false;

    brain.swimTrail.ResetProgress();
    WorldTimer::now = 1000;
    assert(follow.Execute(event) && follow.firstSwimMs == 1000);
    assert(follow.swimEnd.distance(entry) == 0.0f);
    unsigned const oldFollows = follow.followCalls, oldRescues = follow.rescueCalls;
    WorldTimer::now = 6100;
    brain.UpdateSwimClock(&bot, &swimmer);
    assert(follow.Execute(event) && follow.followCalls == oldFollows && follow.rescueCalls == oldRescues);

    bot.x = entry.x;
    bot.y = entry.y;
    bot.z = entry.z;
    bot.wet = true;
    bot.spline.finalized = true;
    follow.firstSwimMs.reset();
    assert(InWaterForApproach(&bot));
    WorldTimer::now = 9000;
    assert(follow.Execute(event) && follow.followCalls == oldFollows);
    assert(follow.firstSwimMs == 9000 && follow.swimEnd.distance(entry) <= 12.01f);
}

static void TestRecordedDive()
{
    Map map;
    map.id = 48;
    map.terrain.surface = -56.0f;
    Unit bot{&map, -355.4f, 287.7f, -55.0f}, swimmer{&map, -357.2f, 289.0f, -77.0f};
    PlayerbotAI brain;
    brain.target = &swimmer;
    brain.shoreReady = true;
    brain.shore.Record({swimmer.x, swimmer.y, swimmer.z}, true, 1);
    assert(!OwnerShoreWetGoal(brain.shore.ReplayPoints(), 0, false));
    FollowAction follow(&brain, &bot, &swimmer);
    follow.observeStall = false;
    follow.usualMoved = true;
    Event event;
    WorldTimer::now = 1;
    map.roofZ = -74.5f;
    assert(follow.Execute(event) && !follow.firstSwimMs);
    map.roofZ.reset();
    map.shutDoor = true;
    assert(follow.Execute(event) && !follow.firstSwimMs);
    map.shutDoor = false;
    sPlayerbotAIConfig.followPlayerWaterTrack = false;
    brain.shoreReady = false;
    unsigned const offFollowCalls = follow.followCalls;
    follow.Execute(event);
    assert(follow.followCalls == offFollowCalls + 1 && !follow.firstSwimMs);
    sPlayerbotAIConfig.followPlayerWaterTrack = true;
    brain.shoreReady = true;
    unsigned const ordinaryFollows = follow.followCalls;

    // A one-minute test timer, an eight-second refill, and the ascent speed from the trace.
    uint32 underwaterSince = 0, surfaceSince = 1, retrySince = 0;
    unsigned dives = 0, surfaces = 0;
    uint32 arrived = 0, leftDepth = 0, refillStarted = 1, diveArrives = 0;
    for (WorldTimer::now = 1; WorldTimer::now < 180001; WorldTimer::now += 100)
    {
        uint32 const now = WorldTimer::now;
        if (diveArrives && now >= diveArrives)
        {
            bot.x = follow.swimEnd.x;
            bot.y = follow.swimEnd.y;
            bot.z = follow.swimEnd.z;
            bot.spline.finalized = true;
            follow.firstSwimMs.reset();
            brain.shore.spline.reset();
            assert(WorldPosition(&bot).distance(WorldPosition(&swimmer)) <= 5.05f);
            bot.breathMs = 60000 - static_cast<int32>(now - arrived);
            arrived = now;
            diveArrives = 0;
        }
        else if (bot.IsUnderWater())
            bot.breathMs -= 100;
        else if (surfaceSince)
            bot.breathMs = now - refillStarted >= 8000 ? -1 : 20000;

        auto const breath = BotSwimPolicy::BreathWatchStep(bot.IsUnderWater(), bot.breathMs, now,
            underwaterSince, surfaceSince, retrySince);
        if (breath == BotSwimPolicy::BreathWatch::Surface)
        {
            assert(now - arrived >= 5000);
            ++surfaces;
            leftDepth = now;
            refillStarted = now;
            bot.z = -55.0f;
        }
        brain.breathHold = surfaceSince != 0;
        if (brain.breathHold)
        {
            assert(!follow.Execute(event) && !follow.firstSwimMs);
            continue;
        }
        assert(follow.Execute(event));
        if (!diveArrives && follow.firstSwimMs)
        {
            ++dives;
            arrived = now;
            float const length = WorldPosition(&bot).distance(follow.swimEnd);
            diveArrives = now + static_cast<uint32>(std::ceil(length * 1000.0f / bot.GetSpeed(MOVE_SWIM)));
            assert(diveArrives - now < 5000);
        }
    }
    assert(dives >= 3 && surfaces >= 3 && leftDepth > 120000 && follow.followCalls == ordinaryFollows);

    // The player moves while the bot is breathing. The dive uses the current position even with an old sample.
    brain.breathHold = true;
    bot.z = -55.0f;
    bot.spline.finalized = true;
    bot.breathMs = -1;
    brain.shore.spline.reset();
    follow.firstSwimMs.reset();
    swimmer.y += 9.0f;
    assert(!follow.Execute(event));
    brain.breathHold = false;
    assert(follow.Execute(event) && follow.firstSwimMs);
    assert(std::fabs(follow.swimEnd.distance(WorldPosition(&swimmer)) - 5.0f) < 0.01f);
}

static void TestFollowingHealerToDeadMemberWaitsForBreath()
{
    Map map;
    Unit bot{&map, 0, 0, -49.75f}, healer{&map, 8, 0, -56};
    PlayerbotAI brain;
    brain.raiseCompanyHealer = &healer;
    brain.breathHold = true;
    FollowAction follow(&brain, &bot, &healer);
    Event event;
    assert(!follow.Execute(event) && follow.walks == 0);

    brain.breathHold = false;
    assert(follow.Execute(event) && follow.walks == 1 && follow.walkEnd.z == healer.z);
}

static void TestRecordedOffsetDive(bool blocked)
{
    Map map;
    map.id = 48;
    map.terrain.surface = -56.0f;
    Unit bot{&map, -306.2f, 217.0f, -56.0f}, swimmer{&map, -325.0f, 205.2f, -68.6f};
    FollowTrailPoint const turn{-328.5f, 207.1f, -68.65f};
    // The trace records positions. This wall models a blocked direct line with a clear route around its end.
    if (blocked)
        map.sight = [](float x1, float y1, float x2, float y2)
        {
            return (y1 > 206.0f) == (y2 > 206.0f) || x1 + (x2 - x1) * (206.0f - y1) / (y2 - y1) < -325.8f;
        };
    PlayerbotAI brain;
    brain.target = &swimmer;
    brain.shoreReady = true;
    brain.shore.Record({-331.1f, 208.5f, -68.7f}, true, 1);
    brain.shore.Record(turn, true, 2);
    brain.shore.Record({swimmer.x, swimmer.y, swimmer.z}, true, 3);
    assert(!OwnerShoreWetGoal(brain.shore.ReplayPoints(), 1, false));
    FollowAction follow(&brain, &bot, &swimmer);
    follow.observeStall = false;
    follow.usualMoved = true;
    Event event;
    WorldTimer::now = 1000;
    assert(follow.SwimLegClear(WorldPosition(&bot), WorldPosition(&swimmer), true, true) == !blocked);
    assert(follow.Execute(event) && follow.firstSwimMs == 1000 && follow.followCalls == 0);
    assert(follow.swimEnd.distance(WorldPosition(&swimmer)) <= 5.05f);
    assert(brain.shore.spline == bot.movespline->GetId());
    if (blocked)
        assert(follow.swimEnd.distance(WorldPosition(48, turn.x, turn.y, turn.z)) < 0.01f);
    else
        assert(std::fabs(follow.swimEnd.distance(WorldPosition(&swimmer)) - 5.0f) < 0.01f);
}

static void TestSurfaceRescueDetour()
{
    Map map;
    map.terrain.surface = -32.0f;
    PlayerbotAI brain;
    Unit bot{&map, -742.1f, -98.1f, -35.5f}, player{&map, -778.0f, -106.0f, -31.4f};
    brain.target = &player;
    brain.movingBot = &bot;
    WorldPosition const start(&bot), goal(&player);
    // The capture gives positions, so the surface and obstructions are supplied by the stub map.
    std::vector<WorldPosition> const detour{start, {1, -749.6f, -100.7f, -37.5f},
        {1, -733.9f, -116.4f, -34.7f}, {1, -706.4f, -91.6f, -37.2f}, {1, -687.8f, -43.9f, -36.8f}, goal};
    assert(start.GetPathLength(detour) > 1.5f * start.distance(goal));
    assert(!InWaterForApproach(&player) && InSwimmableWater(&player, true));
    WorldTimer::now = 64190;
    Event event;
    for (int scenario = 0; scenario < 6; ++scenario)
    {
        map.roofZ = scenario == 1 ? std::optional<float>{-30.5f} : std::nullopt;
        map.shutDoor = scenario == 2;
        map.hazardOnLine = scenario == 3;
        brain.botLed = scenario == 4;
        bot.spline.finalized = true;
        FollowAction follow(&brain, &bot, &player);
        follow.followStallWatch.rescuing = true;
        follow.rescueRoute = scenario == 5 ? std::vector<WorldPosition>{start, goal} : detour;
        unsigned const searches = WorldPosition::pathSearches;
        assert(follow.Execute(event));
        assert(WorldPosition::pathSearches == searches);
        assert(follow.firstSwimMs.has_value() == (scenario == 0));
        assert(follow.walks == 1);
        if (scenario == 0)
        {
            assert(follow.swimEnd.distance(goal) < 0.01f);
            assert(follow.duration == 3000 && follow.rescueSwim.spline == bot.movespline->GetId());
            brain.breathHold = true;
            assert(!follow.Execute(event));
            brain.breathHold = false;
        }
    }
    brain.botLed = false;
    map.roofZ = -30.5f;
    bot.spline.finalized = true;
    FollowAction watch(&brain, &bot, &player);
    watch.followStallWatch.rescuing = true;
    watch.rescueRoute = detour;
    bool moved = false;
    assert(watch.RescueStalledDungeonFollow(&player, moved) && moved && !watch.firstSwimMs);
    WorldTimer::now += 3000;
    assert(watch.RescueStalledDungeonFollow(&player, moved) && moved && watch.walks == 1);
    map.roofZ.reset();
    bot.x = -733.9f;
    bot.y = -116.4f;
    bot.z = -34.7f;
    WorldTimer::now += 2999;
    assert(watch.RescueStalledDungeonFollow(&player, moved) && moved && watch.walks == 1);
    ++WorldTimer::now;
    assert(watch.RescueStalledDungeonFollow(&player, moved) && moved && watch.walks == 2);
    assert(watch.firstSwimMs == WorldTimer::now);

    bot.x = start.x;
    bot.y = start.y;
    bot.z = start.z;
    bot.spline.finalized = true;
    MovementAction normal(&brain, &bot, &player);
    map.terrain.surface = player.z;
    WorldPosition::pathAnswer = {start, goal};
    unsigned const searches = WorldPosition::pathSearches;
    assert(!normal.TrySwimApproach(&player, 3.0f, "move_follow", true));
    WorldPosition::pathAnswer = detour;
    assert(normal.TrySwimApproach(&player, 3.0f, "move_follow", true) == true);
    assert(WorldPosition::pathSearches == searches + 2);
    WorldPosition::pathAnswer.clear();

    bot.spline.finalized = true;
    player.wet = false;
    player.z = -30.1f;
    map.terrain.floor = [](float x, float) { return x < -776.0f ? -30.1f : -80.0f; };
    MovementAction edge(&brain, &bot, &player);
    assert(edge.PlayerSwimShortcut(&player, start, detour, "move_follow") == true);
}

void TestCollisionSwimSight()
{
    Map map;
    map.id = 48;
    map.terrain.surface = -56.0f;
    Unit bot{&map, -351.0f, 197.0f, -56.7f};
    WorldPosition const player(48, -351.0f, 197.0f, -57.2f);
    for (auto const& [startZ, step] : {std::pair{-56.7f, WorldPosition(48, -350.0f, 193.1f, -57.4f)},
                                      std::pair{-55.0f, WorldPosition(48, -349.4f, 193.3f, -57.7f)}})
    {
        bot.z = startZ;
        map.sight = [](float, float fromY, float, float toY) { return (fromY < 195.0f) == (toY < 195.0f); };
        assert(!SwimStepSightClear(&bot, step, player));
        assert(!SwimStepSightClear(&bot, step, step));
        Unit botAcrossRock{&map, step.x, step.y, step.z};
        assert(!SwimStepSightClear(&botAcrossRock, step, player));
        map.sight = {};
        assert(SwimStepSightClear(&bot, step, player));
    }
}

int main(int argc, char** argv)
{
    if (argc > 1)
    {
        std::string_view const replay = argv[1];
        if (replay.substr(0, 11) == "w3-measured")
            TestW3MeasuredArch(replay);
        else if (replay.substr(0, 8) == "w3-ag15-")
            TestW3Ag15(replay);
        else if (replay == "w3-ag21-arch")
            TestW3Ag21();
        else if (replay == "swim-visible" || replay == "swim-no-points-left")
            TestDirectPlayerSwim(replay == "swim-visible");
        else if (replay.substr(0, 12) == "swim-direct-")
            TestDirectSwimProgress(replay);
        else if (replay == "r7-1-turn-after-clear")
            TestR7TurnAfterClear();
        else if (replay == "r7-2-shore-exit")
            TestR7ShoreExit();
        else if (replay.substr(0, 9) == "r7-3-bend")
            TestR7DirectBend(replay);
        else if (replay == "r8-shore-after-shortcut")
            TestR8ShoreAfterShortcut();
        else if (replay == "w3-ag25-no-swim-back")
            TestW3Ag25NoSwimBack();
        else if (replay == "dry-near-wet-sample")
            TestDryNearWetSample();
        else if (replay == "mixed-retry-next")
            TestMixedRetryNext();
        else if (replay == "pool-bank-entry" || replay == "pool-bank-stand")
            TestPoolEntry(replay == "pool-bank-stand");
        else if (replay == "shore-exit-ahead" || replay == "shore-exit-passed")
            TestShoreExit(replay == "shore-exit-passed");
        else if (replay == "shore-bend" || replay == "shore-dry-rejoin" || replay == "shore-land-route")
            TestBentShore(replay);
        else if (replay == "swim-beyond-full-trail")
            TestSwimBeyondFullTrail();
        else if (replay == "pending-swim-bound")
            TestPendingSwimBound();
        else if (replay.substr(0, 8) == "w3-ag10-")
            TestW3Ag10Stand(replay[8] - '1');
        else if (replay.substr(0, 3) == "w3-")
            TestW3Stand(replay[3] - '1');
        else if (replay == "dry-island")
            TestDryIsland();
        else if (replay == "dry-ledge-join")
            TestDryLedgeJoin();
        else if (replay.substr(0, 7) == "corner-")
            TestMixedCorner(replay);
        else if (replay == "w1-swimmer" || replay == "w1-half-height" || replay == "w1-rock")
            TestW1Swimmer(replay == "w1-rock", replay == "w1-half-height");
        else if (replay == "w1-ledge")
            TestW1WetLedge();
        else if (replay.substr(0, 14) == "breath-ceiling")
            TestBreathReturnUnderCeiling(replay);
        else if (replay.substr(0, 7) == "breath-")
            TestDungeonBreathWithoutFollow(replay);
        else if (replay.substr(0, 4) == "w4d-")
        {
            TestW4dBreathReturn(replay);
            TestBreathBesideTheWaitingPlayer(false);
            TestBreathBesideTheWaitingPlayer(true);
            TestBreathBesideTheWaitingPlayer(false, true);
            TestBreathBesideTheWaitingPlayer(true, false, true);
        }
        else if (replay == "water-retry")
            TestSwimRetryInWater();
        else if (replay == "retry-direct")
            TestRetryPrefersClearSwim();
        else if (replay == "retry-fighting")
            TestRetryWhilePlayerFights();
        else if (replay == "wading-stop")
            TestStopBesideWadingPlayer();
        else if (replay == "swim-return")
            TestSwimmerReturnsPastBot();
        else if (replay == "arch-18")
            TestCutSwimJoin(18, false);
        else if (replay == "arch-25")
            TestCutSwimJoin(25, false);
        else if (replay == "arch-40")
            TestCutSwimJoin(40, false);
        else if (replay == "arch-closed")
            TestCutSwimJoin(18, true);
        else if (replay == "shallows")
            TestCombinedShallowStatus();
        else
            TestSwimAroundWall();
        return 0;
    }
    TestCollisionSwimSight();
    TestFirstLegAfterBreath();
    TestRecordedLegChecksOnlyPacksOnTheWay();
    TestW4WetFollow();
    TestW4SurfaceAndRefusal();
    TestW4FirstLegUsesPhasedWater();
    TestW4RimEntry();
    TestW4EntryBeyondExactRange();
    TestThornBridge();
    TestRecordedStop();
    TestRecordedEntry();
    TestPinnedSwimRetry();
    TestSurfaceRescueDetour();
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

    TestDryLedge();
    TestRecordedDive();
    TestRecordedOffsetDive(false);
    TestRecordedOffsetDive(true);
    TestFollowingHealerToDeadMemberWaitsForBreath();
}
"""


class WaterFollowReplay(unittest.TestCase):
    def test_pool_bank_entry_prefers_a_checked_later_sample(self):
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        self.assertIn("if (laterEntry(onTrack, true))", entry)
        join = body(entry, "auto const laterEntry =")
        self.assertIn("trail->NotBehind(p.ms)", join)
        self.assertIn("walk(end)", join)
        self.assertIn("enter(end, true, true)", join)
        self.assertIn("std::sqrt(gap) + 3.0f < firstGap", join)

    def test_blackfathom_collision_sidestep_replay(self):
        action = body(MOVE, "bool MoveOutOfCollisionAction::Execute(")
        checks_sight = "SwimStepSightClear(" in body(action, "auto wakesPack =")
        player = (-351.0, 197.0, -57.2)
        for start_z, step in ((-56.7, (-350.0, 193.1, -57.4)), (-55.0, (-349.4, 193.3, -57.7))):
            start = (-351.0, 197.0, start_z)
            for rock in (True, False):
                with self.subTest(start=start, step=step, rock=rock):
                    def sees(a, b):
                        return not rock or (a[1] < 195.0) == (b[1] < 195.0)

                    refused = checks_sight and not (sees(step, start) and sees(step, player))
                    self.assertEqual(start if refused else step, start if rock else step)

    def test_wet_collision_sidestep_checks_both_landings_before_moving(self):
        action = body(MOVE, "bool MoveOutOfCollisionAction::Execute(")
        candidates = (("randomPoint.getX(), randomPoint.getY(), randomPoint.getZ()", "continue;"),
                      ("oldX, oldY, oldZ", "return noMove();"))
        for point, refusal in candidates:
            with self.subTest(point=point):
                self.assertRegex(action, rf"if \(wakesPack\({re.escape(point)}\)\)\s+{re.escape(refusal)}")
                self.assertLess(action.index(f"wakesPack({point})"), action.index(f"moveAside({point})"))
        self.assertIn("!group->isRaidGroup() && group->GetMembersCount() <= MAX_GROUP_SIZE", action)
        self.assertIn("ai::InSwimmableWater(bot, true) && TortoiseBots::aoe::PlayerLedDungeon(bot)", action)
        check = body(action, "auto wakesPack =")
        self.assertRegex(check, r"swimLeader && swimLeader->FindMap\(\) == bot->GetMap\(\) &&\s+"
                                r"!SwimStepSightClear\(bot, spot, WorldPosition\(swimLeader\)\)\)\s+return true;")
        sight = body(MOVE, "bool SwimStepSightClear(")
        self.assertIn("sees(WorldPosition(bot)) && sees(leader)", sight)
        self.assertIn("SwimSightAtHeight(bot, map, spot, to, 0.5f) &&", sight)
        self.assertIn("SwimSightAtHeight(bot, map, spot, to, bot->GetCollisionHeight())", sight)
        self.assertIn("SwimSightAtHeight(bot, map, start, end, height)", body(MOVE, "bool MovementAction::SwimLegClear("))

    def test_dry_mixed_track_can_still_enter_its_closest_wet_sample(self):
        track = body(MOVE, "auto const mixedTrack =")
        self.assertIn("nearest->wet && !wading", track)
        self.assertRegex(track, r"if \(onTrack && !\w+\)\s+trail->reached = nearest->ms;")

    def test_direct_swim_checks_the_next_samples_in_recorded_order(self):
        policy = (ROOT / "ai/playerbot/PlayerSwimFollowPolicy.h").read_text()
        advance = body(policy, "void AdvanceReached(")
        self.assertIn("if (from)", advance)
        direct = body(advance, "if (from)")
        self.assertRegex(direct, r"for \(auto i = first; i < end; \+\+i\)")
        self.assertLess(direct.index("SwimTrailContains("), direct.index("break;"))
        self.assertLess(direct.index("break;"), direct.index("reached = p.ms;"))

    def test_swim_history_keeps_recording_at_capacity(self):
        policy = (ROOT / "ai/playerbot/PlayerSwimFollowPolicy.h").read_text()
        record = body(policy, "void Record(")
        self.assertIn("kPlayerSwimPoints = 120;", policy)
        self.assertIn("points[end++ % points.size()]", record)
        self.assertNotIn("end >= points.size()", record)

    def test_dry_mixed_track_checks_progress_after_the_last_wet_step(self):
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        mixed = body(entry, "auto const mixedTrack =")
        self.assertIn("*trail->lastWet + 1", mixed)
        self.assertIn("trail->AdvanceReached(", mixed)
        self.assertLess(mixed.index("trail->AdvanceReached("), mixed.index("auto const offer"))
        self.assertNotIn("dotFrom", mixed)

    def test_direct_swim_updates_progress_before_choosing_a_waypoint(self):
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        self.assertIn("trail.AdvanceReached(", swim)
        self.assertLess(swim.index("trail.AdvanceReached("), swim.index("trail.Waypoint("))
        self.assertIn("trail.swimSpline == bot->movespline->GetId()", swim)

    def test_swim_handoff_keeps_a_route_when_the_player_is_out_of_sight(self):
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        handoff = swim[swim.index("WorldPosition const end = start"):swim.index("std::optional<float> const forwardArrival")]
        self.assertRegex(handoff, r"wetAhead = playerLedDungeon && trail.HasPendingWet\(\)")
        self.assertIn("resumeWetTrack = wetAhead && trail.reached", handoff)
        self.assertIn("wideJoin = retryHeld || resumeWetTrack", handoff)
        self.assertIn("wideJoin ? kSwimMaxLineYd", handoff)
        self.assertIn("resumeWetTrack ? trail.Begin() : first", handoff)
        self.assertEqual(handoff.count("(!wetAhead || inSight) && clear(goal)"), 2)

    def test_mixed_progress_survives_retry_until_the_track_changes(self):
        policy = (ROOT / "ai/playerbot/PlayerSwimFollowPolicy.h").read_text()
        self.assertNotIn("reached.reset()", body(policy, "void ResetProgress()"))
        self.assertIn("reached.reset()", body(policy, "void Clear()"))
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        self.assertIn("trail->NotBehind(p.ms)", body(entry, "auto const mixedTrack ="))

    def test_mixed_retry_rejects_one_sample_without_moving_the_start(self):
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        track = body(entry, "auto const mixedTrack =")
        self.assertIn("auto const first = trail->Begin()", track)
        self.assertIn("&trail->At(i) != refusedSample", track)

    def test_pending_swim_keeps_the_trail_active_after_the_leader_leaves_water(self):
        brain = (ACTIONS.parents[1] / "PlayerbotAI.cpp").read_text()
        lookup = body(brain, "ai::PlayerSwimTrail* PlayerbotAI::GetPlayerSwimTrail(")
        self.assertIn("!playerSwimTrail.HasPendingWet()", lookup)
        policy = (ROOT / "ai/playerbot/PlayerSwimFollowPolicy.h").read_text()
        self.assertIn("!(mixed && HasPendingWet())", body(policy, "void Record("))

    def test_pending_swim_yields_to_ground_follow(self):
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertNotIn("wetTrail->HasPendingWet()", follow)
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        self.assertLess(entry.index('walk(goal, "follow")'), entry.index("auto const nearest"))

    def test_swim_history_clears_when_the_follower_arrives(self):
        brain = (ACTIONS.parents[1] / "PlayerbotAI.cpp").read_text()
        sample = body(brain, "void PlayerbotAI::UpdatePlayerSwimTrail(")
        in_range = 'bot->GetExactDist(leader) <= GetRange("follow")'
        self.assertIn(in_range, sample)
        arrival = sample[sample.index(in_range):]
        self.assertIn("bot->IsWithinLOSInMap(leader, LINEOFSIGHT_ALL_CHECKS)", arrival)
        self.assertLess(arrival.index("playerSwimTrail.Clear()"), arrival.index("playerSwimTrail.Record("))

    def test_r7_1_cleared_history_records_the_current_wet_sample(self):
        brain = (ACTIONS.parents[1] / "PlayerbotAI.cpp").read_text()
        sample = body(brain, "void PlayerbotAI::UpdatePlayerSwimTrail(")
        caught_up = body(sample, "if (mixed && playerSwimTrail.Last()")
        self.assertRegex(caught_up, r"playerSwimTrail\.Clear\(\);\s*if \(!wet\)\s*\{[^}]*\}\s*return;")

    def test_r7_2_pending_samples_do_not_override_a_checked_shore_exit(self):
        brain = (ACTIONS.parents[1] / "PlayerbotAI.cpp").read_text()
        shore = body(brain, "bool PlayerbotAI::KeepTrackedShore(")
        self.assertIn("swimTrail && ai::PlayerSwimInLiquid(guide)", shore)
        self.assertNotIn("swimTrail ||", shore)
        self.assertIn("guideSwimming && ai::PlayerSwimInLiquid(bot)", shore)

    def test_r7_3_direct_swim_checks_the_latest_visible_endpoint_before_the_leg(self):
        policy = (ROOT / "ai/playerbot/PlayerSwimFollowPolicy.h").read_text()
        advance = body(policy, "void AdvanceReached(")
        endpoint = advance[:advance.index("if (from)")]
        self.assertIn("endpointVisible(p)", endpoint)
        self.assertIn("auto i = end", endpoint)
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        self.assertIn("bot->IsWithinLOS(p.x, p.y, p.z, LINEOFSIGHT_ALL_CHECKS)", swim)

    def test_r8_shore_after_shortcut_checks_the_exit_before_replacing_the_route(self):
        shore = body(MOVE, "bool MovementAction::LaunchTrackedShore(")
        self.assertIn("route = {start, edge};", shore)
        prefer = shore[shore.index("route.push_back(edge);"):shore.index("route = {start, edge};")]
        for check in ("trail->directSwimStart", "bot->movespline->Finalized()", "SwimLegClear(",
                      "PlayerDungeonShutDoorOnWay(", "RouteEntersLiquidHazard(", "FollowWalkWakesIdlePack("):
            self.assertIn(check, prefer)

    def test_a_shortcut_that_ends_beside_the_player_on_the_bank_is_kept_for_the_exit(self):
        source = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        start = source.index("void PlayerbotAI::UpdatePlayerSwimTrail()")
        update = source[start:source.index("\n}\n", start)]
        clear = update[update.index("playerSwimTrail.Clear();\n        if (!wet)"):]
        kept = clear[:clear.index("return;")]
        self.assertIn("if (shortcut && ai::InSwimmableWater(bot))", kept)
        self.assertIn("playerSwimTrail.directSwimStart = shortcut;", kept)
        self.assertIn("playerSwimTrail.swimSpline = spline;", kept)

    def test_breath_return_gives_up_after_cut_dives_or_no_progress(self):
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        returning = swim[swim.index("if (trail.breathReturn)"):swim.index("float const stop =")]
        cap = re.search(r"trail\.breathReturn->dives < (\d+)", returning)
        timed = "trail.breathReturn->progress.Stalled(now, gap)" in returning
        self.assertLess(returning.index("return true;"), returning.index("trail.breathReturn.reset();"))
        self.assertIn("recorded = false;", returning)

        def replay(samples):
            dives, following = 0, []
            for i, (now, _, _) in enumerate(samples):
                if following or (cap and dives == int(cap[1])) or (timed and follow_stalled(samples[:i + 1]) == now):
                    following.append(now)
                else:
                    dives += 1
            return dives, following

        self.assertEqual(replay([(ms, 8, False) for ms in range(0, 6000, 1000)]), (3, [3000, 4000, 5000]))
        self.assertEqual(replay([(0, 8, False), (9999, 7, False), (10000, 7, False)]), (2, [10000]))
        self.assertEqual(replay([(0, 8, False), (9999, 6, False), (10000, 6, False)]), (3, []))
        self.assertRegex(returning, r"swim\(back\)\)\s*\{\s*\+\+trail\.breathReturn->dives;\s*return true;")

    def test_w4d_breath_return_precedes_retry(self):
        policy = (ROOT / "ai/playerbot/PlayerSwimFollowPolicy.h").read_text()
        self.assertIn("breathReturn.reset()", body(policy, "void ResetProgress()"))
        surface = body(MOVE, "bool ai::SurfaceForBreath(")
        self.assertLess(surface.index("!trail->breathReturn"), surface.index('"surface for breath"))'))
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        self.assertLess(swim.index("if (trail.breathReturn)"), swim.index("bool const retryHeld"))
        self.assertIn("recorded = true", swim[swim.index("if (trail.breathReturn)"):swim.index("bool const retryHeld")])

    def test_w4d_partial_leg_checks_the_remaining_join(self):
        policy = (ROOT / "ai/playerbot/PlayerSwimFollowPolicy.h").read_text()
        leg = policy[policy.index("std::optional<FollowTrailPoint> SwimLeg("):
                     policy.index("FollowTrailPoint const* Waypoint(")]
        self.assertIn("clearRemainder(leg, *next)", leg)
        self.assertLess(leg.index("clearRemainder(leg, *next)"), leg.index("clear(leg)"))
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        self.assertIn("clear(position(next), true, &from)", swim)

    def test_w1_joins_the_recorded_point_before_trying_a_shortcut(self):
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        self.assertIn("kPlayerSwimJoinYd", swim)
        self.assertLess(swim.index("trail.Waypoint("), swim.index("if (!retryHeld && !pending &&"))
        leg = body(MOVE, "bool MovementAction::SwimLegClear(")
        self.assertIn("sees(bodyHeight * 0.5f)", leg)

    def test_w1_wading_uses_the_exact_recorded_entry(self):
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        self.assertIn("join(true, kPlayerSwimJoinYd)", entry)
        self.assertIn("trail->swimWaypoint = index", entry)

    def test_wet_retry_discards_the_previous_waypoint_before_choosing(self):
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        retry = swim[swim.index("bool const retryHeld"):swim.index("trail.FailureReady(now)")]
        self.assertIn("trail.ResetProgress()", retry)
        self.assertIn("TryPlayerSwimEntry(followTarget, first)", swim)

    def test_timed_retry_checks_full_line_before_rejoining(self):
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        direct = swim[swim.index("if ((retryHeld ||"):swim.index("trail.Waypoint(")]
        self.assertIn("(!wetAhead || inSight) && clear(goal) && swim(end)", direct)
        self.assertIn("return true;", direct)

    def test_cut_join_reuses_join_checks_before_skipping(self):
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        self.assertIn("auto const swimJoin =", swim)
        join = body(swim, "auto const swimJoin =")
        self.assertIn("clear(waypoint, true)", join)
        self.assertIn("waypoint, true)", join)
        self.assertLess(swim.index("swimJoin(position(point), true)"), swim.index("first = *previousWaypoint"))
        self.assertIn("trail.swimJoin = index", swim)
        policy = (ROOT / "ai/playerbot/PlayerSwimFollowPolicy.h").read_text()
        self.assertIn("swimJoin.reset()", body(policy, "void ResetProgress()"))

    def test_failed_swim_retry_drops_its_waypoint(self):
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        failure = swim[swim.index("if (moved)"):]
        self.assertIn("if (retryHeld)\n        trail.ResetProgress();", failure)
        self.assertNotIn("previousWaypoint", failure)

    def test_fighting_player_keeps_an_active_swim_retry(self):
        retry = body(MOVE, "bool ai::GroundFollowCatchUpNeeded(")
        self.assertNotIn("target->IsInCombat()", retry[:retry.index("bool const playerLed")])
        self.assertRegex(retry, r"target->IsInCombat\(\) &&\s+\(!swim \|\| !swim->Last\(\)")

    def test_close_entry_requires_deep_water_at_the_player(self):
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        guard = entry[:entry.index("auto const enter")]
        self.assertIn("BotSwimPolicy::IsDeep(targetLevel, targetFloor, target->GetCollisionHeight())", guard)
        self.assertIn("bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS)", guard)

    def test_combined_shallow_status_rejoins_a_waiting_swimmer(self):
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        policy = (ROOT / "ai/playerbot/SwimPathPolicy.h").read_text()
        sample = body(policy, "inline bool SwimSampleInWater(")
        accepts_combined = "liquidStatus &" in sample
        can_wade = "playerLedDungeon || !InSwimmableWater(bot, true)" in swim
        bot, player, status = 0, 34, 0x14
        for _ in range(5):
            if status == 0x14 and accepts_combined and can_wade:
                bot, status = 4.99, 0x04
            elif status == 0x04:
                bot = min(bot + 12, player - 3)
        self.assertEqual(bot, player - 3)

    def test_waiting_swimmer_is_reached_without_revisiting_a_point(self):
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        whole_direct = "clear(goal) && swim(end)" in swim
        bot, player = (0, 0), (40, 0)
        trail = (bot, (0, 20), (40, 20), player)
        visited = [bot]

        def clear(a, b):
            if (a[0] < 16) == (b[0] < 16):
                return True
            return a[1] + (b[1] - a[1]) * (16 - a[0]) / (b[0] - a[0]) >= 19

        def leg(goal, stop=0):
            distance = math.dist(bot, goal)
            fraction = min(12, max(0, distance - stop)) / distance
            return tuple(a + fraction * (b - a) for a, b in zip(bot, goal))

        waypoint = 1
        for _ in range(16):
            if math.dist(bot, player) <= 3.01:
                break
            direct = leg(player, 3)
            if clear(bot, player if whole_direct else direct):
                bot = direct
            elif whole_direct:
                bot = leg(trail[waypoint])
                if bot == trail[waypoint]:
                    waypoint += 1
            else:
                bot = leg(min((point for point in trail if clear(bot, point)), key=lambda p: math.dist(bot, p)))
            self.assertNotIn(bot, visited)
            visited.append(bot)
        self.assertLessEqual(math.dist(bot, player), 3.01)

    def test_wet_follow_checks_recorded_legs_for_packs(self):
        usual = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        wet = usual[usual.index("if (wetTrail &&"):usual.index("return FollowPlayerSwim(")]
        self.assertIn("UseHoldBeforePacks(followTarget)", wet)
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        clear = swim[swim.index("auto const clear ="):swim.index("auto const swim =")]
        self.assertIn("if (!door && !exit && playerLedDungeon)", clear)
        self.assertIn("ClipBeforePack(ai, bot, false, pack, true)", clear)
        self.assertRegex(swim, r"return clear\(position\(p\)\) && \(!recorded \|\| swim\(position\(p\)\)\)")

    def test_first_swim_checks_the_full_line_after_breath(self):
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        self.assertIn("end = start + (goal - start) * fraction;", swim)
        self.assertIn("if (!retryHeld && !pending && (!wetAhead || inSight) && clear(goal) && swim(end))", swim)
        clear = body(MOVE, "bool MovementAction::SwimLegClear(")
        self.assertIn("ShoreSwimLine(start, end, shoreAt, phased ? kSwimMaxLineYd : kShoreSwimMaxLineYd)", clear)
        policy = (ROOT / "ai/playerbot/PlayerSwimFollowPolicy.h").read_text()
        self.assertIn("end - Begin() > 1", policy)
        self.assertLess(swim.index("&& swim(end)"), swim.index("trail.SwimLeg("))

    def test_wet_follow_owns_the_spline_and_entry_precedes_walking(self):
        usual = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertIn("TryPlayerSwimEntry(", usual)
        self.assertLess(usual.index("TryPlayerSwimEntry("), usual.index("RescueStalledDungeonFollow("))
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        self.assertIn("!bot->movespline->Finalized() ||", swim)
        leg = body(MOVE, "bool MovementAction::SwimLegClear(")
        self.assertIn("hasLiquid && z <= liquid.level", leg)
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        self.assertLess(station.index("GetPlayerSwimTrail(leader, true)"), station.index("KeepTrackedShore()"))

    def test_wet_follow_uses_the_bots_combat_state(self):
        scope = body(MOVE, "bool PlayerbotAI::PlayerDungeonSwimFollow(")
        self.assertIn("!bot->IsInCombat()", scope)
        self.assertNotIn("!player->IsInCombat()", scope)

    def test_dry_entry_checks_the_rim_and_tries_the_trail_first(self):
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        self.assertIn("join(true) || enter(goal, true)", entry)
        self.assertIn("trail->Waypoint(", entry)
        self.assertIn("TrackedShoreLineClear(ai, bot, up, across)", entry)
        self.assertNotIn("SwimLegClear(end, aim", entry)

    def test_recorded_water_regressions(self):
        leg = body(MOVE, "bool MovementAction::SwimLegClear(")
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        usual = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        brain = (ACTIONS.parents[1] / "PlayerbotAI.cpp").read_text()
        checks = {
            "W3 recorded leg": ("recorded ? !sees(0.5f) && !sees(bodyHeight)", leg),
            "W3 shallows": ("InWaterForApproach(leader)", body(brain, "void PlayerbotAI::UpdatePlayerSwimTrail(")),
            "W1 entry": ("trail->Waypoint(", entry),
            "W1 formation": ("wetTrail ? nullptr", usual),
            "refusal trace": ("swim-entry-refused: line", entry),
        }
        for scenario, (expected, source) in checks.items():
            with self.subTest(scenario=scenario):
                self.assertIn(expected, source)

    def test_mixed_trail_uses_ground_steps_and_requires_a_complete_walk(self):
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        for check in ("FollowWalkTrail(", "kPathTypeNormal", "GroundPathProof::Complete"):
            with self.subTest(check=check):
                self.assertIn(check, entry)

    def test_mixed_trail_checks_the_forward_leg_at_recorded_height(self):
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        self.assertIn("for (auto point = nearest.base() - (entryAhead ? 1 : 0);", entry)
        self.assertIn("follow-mixed-track refused: sight", entry)
        self.assertIn("follow-mixed-track refused: liquid", entry)
        self.assertIn("GetLiquidStatus(bot->GetPhaseShift(), x, y, z, {}, &water)", entry)
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertIn("checkGroundFollow = !swimLeg && !recordedRunFollow", dispatch)

    def test_dry_mixed_track_refuses_deep_water_before_launching(self):
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        track = body(entry, "auto const mixedTrack =")
        self.assertRegex(track, r"if \(deep && !point->wet\)\s*\{\s*"
                                r'refusal = "follow-mixed-track refused: deep water beside the track";\s*return false;')
        self.assertLess(track.index("deep water beside the track"), track.index("!launch({start, end}"))
        self.assertRegex(entry, r"if \(!entered && entriesLeft\)[^}]+entered = tryEntry\(\);")

    def test_mixed_track_swims_into_wet_points_and_walks_shallows(self):
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        track = body(entry, "auto const mixedTrack =")
        self.assertIn("offer(p, false)", track)
        self.assertIn("offer(trail->At(i), trail->At(i).wet)", track)
        self.assertRegex(track, r"deep \|= .*BotSwimPolicy::IsDeep\(water.level, water.depth_level, height\)")
        self.assertIn("SegmentRefused(start.x, start.y, trackZ, end.x, end.y, end.z, unsafe)", track)
        self.assertIn("bool const swim = deep;", track)
        self.assertIn("!launch({start, end}, swim, !swim, true)", track)

    def test_dry_island_entry_advances_past_the_dry_waypoint(self):
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        launch = body(entry, "auto const launch =")
        self.assertIn("trail->swimWaypoint = nextWet;", launch)
        self.assertLess(launch.index("if (moved && dive"), launch.index("trail->swimWaypoint = nextWet;"))

    def test_wet_dungeon_follow_yields_to_breath_and_takes_over_from_the_walking_map(self):
        execute = body(FOLLOW, "bool FollowAction::Execute(Event&)")
        self.assertLess(execute.index("SurfacingForBreath(ai)"), execute.index("ExecuteFollow("))
        usual = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        gate = "GetPlayerSwimTrail(followTarget, true)"
        self.assertLess(usual.index(gate), usual.index("RescueStalledDungeonFollow("))
        self.assertLess(usual.index("return FollowPlayerSwim("), usual.index("SettleSwimZ("))
        swim = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        self.assertLess(swim.index("&& swim(end)"), swim.index("trail.SwimLeg("))
        self.assertIn("PlayerDungeonShutDoorOnWay(", swim)
        self.assertIn("SwimLegClear(", swim)
        self.assertIn("trail.FailureReady(now)", swim)
        triggers = (ACTIONS.parent / "triggers/RangeTriggers.h").read_text()
        station = body(triggers, "class FormationStationTrigger")
        self.assertLess(station.index(gate), station.index("formation->GetLocation()"))
        self.assertIn(gate, body(triggers, "class UpdateFollowTrigger"))

    def test_tracked_depth_follow_yields_to_breath_and_precedes_ordinary_follow(self):
        execute = body(FOLLOW, "bool FollowAction::Execute(Event&)")
        self.assertLess(execute.index("SurfacingForBreath(ai)"), execute.index("PartyRaiseCompanyHealer()"))
        usual = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertLess(usual.index("FollowOwnerShore("), usual.index("moved = Follow("))
        shore = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        self.assertLess(shore.index("wet && !live && FollowWaterDepth("), shore.index("OwnerShoreWetGoal("))
        dive = body(FOLLOW, "bool FollowAction::FollowWaterDepth(")
        self.assertLess(dive.index("SwimLegClear(start, goal, true, true)"), dive.index("OwnerShoreJoin("))
        self.assertLess(dive.index("OwnerShoreJoin("), dive.index("TrySwimLeg(end,"))

    def test_player_swim_and_entry_are_on_the_follow_path(self):
        execute = body(FOLLOW, "bool FollowAction::Execute(")
        self.assertIn("ExecuteFollow(followTarget)", execute)
        usual = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        for move in ("RescueStalledDungeonFollow(", "Follow(followTarget", "SettleSwimZ("):
            self.assertIn(move, usual)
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
        self.assertIn("!ai::InSwimmableWater(bot, true) && !bot->movespline->Finalized()", sample)
        self.assertIn("playerSwimTrail.swimSpline != bot->movespline->GetId()", sample)

    def test_w4_surface_keeps_the_swim(self):
        brain = (ACTIONS.parents[1] / "PlayerbotAI.cpp").read_text()
        sample = body(brain, "void PlayerbotAI::UpdatePlayerSwimTrail(")
        self.assertIn("ai::PlayerSwimInLiquid(leader)", sample)
        scope = body(MOVE, "bool ai::PlayerSwimInLiquid(")
        self.assertIn("GetLiquidStatus()", scope)
        shore = body(brain, "bool PlayerbotAI::KeepTrackedShore(")
        self.assertLess(shore.index("swimTrail->swimSpline"), shore.index("LaunchTrackedDive("))

    def test_w4_entry_aims_at_the_nearby_recorded_swim(self):
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        self.assertIn("PlayerSwimInLiquid(target)", entry)
        self.assertRegex(entry, r"join\(true, kPlayerSwimJoinYd\) \|\| \(!wading && join\(true\)\) \|\| join\(false\) \|\|"
                         r"\s*\(!wading && enter\(goal, true\)\) \|\| enter\(goal, false\)")
        self.assertIn("playerLedDungeon && trail ? mixedTrack() : tryEntry()", entry)

    def test_w4_first_leg_reads_phased_liquid(self):
        leg = body(MOVE, "bool MovementAction::SwimLegClear(")
        self.assertIn("playerSwim && TortoiseBots::aoe::PlayerLedDungeon(bot)", leg)
        self.assertIn("phaseGuide->GetPhaseShift()", body(MOVE, "bool SwimApproachWaterAt("))
        for reason in ("sight", "liquid", "hazard or enemy"):
            self.assertIn(f'"swim-leg-refused: {reason}"', leg)

    def test_thorn_bridge_restarts_after_each_spline(self):
        triggers = (ACTIONS.parent / "triggers/RangeTriggers.h").read_text()
        tick = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertIn("GroundFollowTrailDue(", tick)
        for signature in ("class UpdateFollowTrigger", "class FormationStationTrigger"):
            self.assertIn("GroundFollowTrailDue(", body(triggers, signature))
        self.assertLess(follow.index("GroundFollowTrailDue("), follow.index("TryFollowFromOffMesh("))
        trail = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
        self.assertIn("!continuing && !supportRefused", trail)
        self.assertIn('"follow-ground-trail-end: segment"', trail)
        self.assertIn("clear, append, continuing || refusedWalk, &piece", trail)
        policy = (ACTIONS.parents[1] / "policy/move/OwnerTrailPolicy.h").read_text()
        self.assertIn("(continuing || trail.ground.reached) && gap <= kFollowGroundTrailResumeYd", policy)
        trace = body((ROOT / "runtime/RunTrace.cpp").read_text(), "void RunTraceSession::NoteFollowPlace(")
        self.assertIn('key = "follow-ground-trail-end"', trace)
        self.assertIn("elapsedMs_ - added.first->second < interval", trace)

    def test_combat_window_and_rescue_fallbacks(self):
        header = (ACTIONS / "MovementActions.h").read_text()
        declarations = [
            header[header.index(declaration):].split(";", 1)[0] + ";"
            for declaration in ("std::optional<bool> TrySwimApproach(", "std::optional<bool> TrySwimLeg(",
                                "bool SwimLegClear(", "bool TryPlayerSwimEntry(", "bool LaunchTrackedShore(",
                                "std::optional<bool> PlayerSwimShortcut(")
        ]
        definitions = []
        for source, signature in (
            (MOVE, "bool SwimSightAtHeight("),
            (MOVE, "bool SwimStepSightClear("),
            (MOVE, "std::optional<bool> MovementAction::TrySwimApproach("),
            (MOVE, "std::optional<bool> MovementAction::TrySwimLeg("),
            (MOVE, "bool MovementAction::SwimLegClear("),
            (MOVE, "static bool TrackedShoreLineClear("),
            (MOVE, "bool MovementAction::TryPlayerSwimEntry("),
            (MOVE, "bool MovementAction::LaunchTrackedShore("),
            (MOVE, "std::optional<bool> MovementAction::PlayerSwimShortcut("),
            (FOLLOW, "bool ReachLeaderFightAction::Execute("),
            (FOLLOW, "bool FollowAction::RescueStalledDungeonFollow("),
            (FOLLOW, "bool FollowAction::Execute(Event&"),
            (FOLLOW, "bool FollowAction::FollowWaterDepth("),
            (FOLLOW, "bool FollowAction::FollowPlayerSwim("),
        ):
            definition = source[source.index(signature):]
            implementation = body(definition, signature)
            definitions.append(definition[:definition.index("{")] + implementation)
        brain = (ACTIONS.parents[1] / "PlayerbotAI.cpp").read_text()
        sample = body(brain, "void PlayerbotAI::UpdatePlayerSwimTrail(")
        clock = sample[sample.index("    if (playerSwimTrail.failedSince"):sample.rindex("}")]
        stubs = FIXTURE.replace("SWIM_DECLARATIONS", "\n    ".join(declarations)).replace("SWIM_CLOCK", clock.rstrip())
        breath = body(MOVE, "bool ai::SurfaceForBreath(").replace(
            'ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get()', "ai->lastMove"
        )
        stubs = stubs.replace("SWIM_BREATH", "bool ai::SurfaceForBreath(PlayerbotAI* ai, Player* bot)\n" + breath)
        liquid_policy = (ROOT / "forever/src/host/run/TbRunLiquid.h").read_text()
        start = liquid_policy.index("template <class Refused>\ninline bool SegmentRefused(")
        end = liquid_policy.index("// ---- a MOVE", start)
        stubs = stubs.replace("WADE_SAMPLES", "namespace TortoiseBots::run::liquid {\n"
                              + "constexpr float kSegmentSampleYd = 1.5f;\n" + liquid_policy[start:end] + "}\n")
        catch_up = body(MOVE, "bool ai::GroundFollowCatchUpNeeded(").replace(
            'ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get()', "ai->lastMove"
        )
        stubs = stubs.replace(
            "GROUND_CATCH_UP",
            "bool ai::GroundFollowCatchUpNeeded(PlayerbotAI* ai, Player* bot, Unit* target, bool takeRetry)" + catch_up,
        )
        stubs = stubs.replace("SWIM_SAMPLE", "void PlayerbotAI::UpdatePlayerSwimTrail()\n" + sample)
        shore = body(brain, "bool PlayerbotAI::KeepTrackedShore(")
        shore = shore[shore.index("    uint32 const now"):shore.index("    bool const finishedApproach")]
        stubs = stubs.replace("SHORE_SAMPLE", shore.rstrip())
        lookup = body(brain, "ai::PlayerSwimTrail* PlayerbotAI::GetPlayerSwimTrail(")
        bind = """
    if (!target || target != this->target || botLed || !target->map->IsDungeon())
        return nullptr;
    if (playerSwimTarget.IsEmpty() && swimTrail.Last())
    {
        playerSwimTarget = target->GetGUID();
        playerSwimMap = bot->GetMapId();
        playerSwimInstance = bot->GetInstanceId();
    }
"""
        stubs = stubs.replace("SWIM_GET", "PlayerSwimTrail* PlayerbotAI::GetPlayerSwimTrail(Unit* target, bool active)\n"
                              + lookup.replace("{", "{" + bind, 1))
        swim_scope = "bool ai::PlayerSwimInLiquid("
        liquid = "bool PlayerSwimInLiquid(Unit* player)\n" + body(MOVE, swim_scope) if swim_scope in MOVE else ""
        stubs = stubs.replace("SWIM_LIQUID", liquid)
        scope = body(MOVE, "bool PlayerbotAI::PlayerDungeonSwimFollow(")
        combat = next(line for line in scope.splitlines() if "!bot->IsInCombat()" in line)
        stubs = stubs.replace("SWIM_COMBAT", combat.strip())
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        wet = follow[follow.index("    auto* const wetTrail"):follow.index("    if (ai->OwnerShoreReady()")]
        shore_exit = next(line for line in follow.splitlines() if "if (FollowClimbOut(" in line)
        stubs = stubs.replace("WET_FOLLOW", wet.rstrip()).replace("SHORE_EXIT", shore_exit)
        triggers = (ACTIONS.parent / "triggers/RangeTriggers.h").read_text()
        station = body(triggers, "class FormationStationTrigger")
        station = station[station.index("            auto const* wetTrail"):station.index("            // A mounted pair")]
        action = body(FOLLOW, "bool FormationStationAction::Execute(")
        action = action[action.index("    auto const* wetTrail"):action.index("    if (ai->KeepTrackedShore()")]
        stubs = stubs.replace("STATION_TRIGGER", station.rstrip()).replace("STATION_ACTION", action.rstrip())
        with tempfile.TemporaryDirectory() as folder:
            fixture = Path(folder) / "replay.cpp"
            executable = fixture.with_suffix("")
            fixture.write_text(stubs + "\n".join(definitions) + REPLAY)
            subprocess.run(
                [os.environ.get("CXX", "c++"), "-std=c++17", "-I", str(ROOT), str(fixture), "-o", str(executable)],
                check=True,
            )
            for replay in ("shore-bend", "shore-dry-rejoin", "shore-land-route", "shore-exit-ahead", "shore-exit-passed",
                           "swim-direct-progress", "swim-direct-interrupted", "swim-direct-offset", "swim-direct-crossing",
                           "r7-1-turn-after-clear", "r7-2-shore-exit", "r7-3-bend", "r7-3-bend-hidden", "r7-3-bend-deep",
                           "r8-shore-after-shortcut", "dry-near-wet-sample", "w3-ag25-no-swim-back",
                           "swim-beyond-full-trail", "w3-ag21-arch", "swim-visible", "swim-no-points-left",
                           "corner-dry", "corner-swim", "corner-shallow", "w3-measured-direct",
                           None, "shallows", "wall", "w1-swimmer", "w1-half-height", "w1-ledge", "w1-rock",
                           "water-retry", "retry-direct", "retry-fighting", "wading-stop", "swim-return",
                           "arch-18", "arch-25", "arch-40", "arch-closed",
                           "w3-1", "w3-2", "w3-3", "w3-4", "w3-5", "w3-6",
                           "w3-ag10-1", "w3-ag10-2", "w3-ag10-3", "dry-island", "dry-ledge-join",
                           "w3-measured-stand", "w3-measured-past", "w3-measured-between", "w3-measured-water-walk",
                           "w3-measured-closed", "w3-measured-lava",
                           "w4d-recorded", "w4d-second-breath", "w4d-far", "w4d-closed", "w4d-cut",
                           "breath-after-fight", "breath-after-fight-shallower", "breath-ceiling", "breath-no-air",
                           "breath-ceiling-return-blocked-rise", "breath-ceiling-return-blocked-crossing",
                           "breath-retry-time", "breath-retry-moved", "breath-unknown-rise", "breath-interrupted-refill",
                           "breath-blocked-refill", "breath-pack-preference", "breath-pack-only-way",
                           "breath-water-breathing", "breath-combat",
                           "w3-ag15-back", "w3-ag15-entry", "w3-ag15-gap", "w3-ag15-leader", "mixed-retry-next",
                           "pending-swim-bound", "pool-bank-entry", "pool-bank-stand"):
                with self.subTest(replay=replay):
                    subprocess.run([str(executable)] + ([replay] if replay else []), check=True)


if __name__ == "__main__":
    unittest.main()
