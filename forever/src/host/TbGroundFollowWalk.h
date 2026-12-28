#pragma once

#include "ai/playerbot/RouteReplayPolicy.h"
#include "ai/playerbot/policy/move/OwnerTrailPolicy.h"
#include "host/TbH4.h"
#include "host/run/TbRunLiquid.h"
#include "DetourNavMeshQuery.h"
#include "MMapManager.h"
#include "Map.h"
#include "MoveSpline.h"
#include "MoveSplineInit.h"
#include "MotionMaster.h"
#include "PathGenerator.h"
#include "Player.h"

#include <limits>

namespace ai
{
inline TrailStep GroundFollowPoint(WorldObject const* object)
{
    return {object->GetPositionX(), object->GetPositionY(), object->GetPositionZ()};
}

inline bool GroundFollowOnFoot(Player* player)
{
    return player->IsAlive() && !player->IsBeingTeleported() && !player->GetTransport() && !player->GetVehicle() &&
        !player->IsInWater() && !player->IsUnderWater() && !player->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING) &&
        !player->IsFlying() && !player->IsInFlight();
}

inline bool GroundFollowFloor(Player* bot, float x, float y, float z)
{
    float const height = bot->GetMap()->GetHeight(bot->GetPhaseShift(), x, y, z + 2.0f, true, 4.5f);
    return height > INVALID_HEIGHT && std::fabs(height - z) <= 2.5f;
}

inline bool GroundStopFloor(Player* bot, float x, float y, float z)
{
    // A spline sample can be counted near the deck after the bot has already passed underneath it.
    float const height = bot->GetMap()->GetHeight(bot->GetPhaseShift(), x, y, z + 2.0f, true, 4.5f);
    return height > INVALID_HEIGHT && height <= z + 0.1f && height >= z - 0.5f;
}

inline std::optional<float> GroundAnchorFloor(Player* bot, TrailStep const& feet)
{
    float const height = bot->GetMap()->GetHeight(bot->GetPhaseShift(), feet.x, feet.y,
        feet.z + kGroundStopNoPacketYd, true, 0.6f);
    if (height > INVALID_HEIGHT && GroundStopFloorNear(feet.z, height))
        return height;
    return std::nullopt;
}

inline bool GroundStopOnFoot(Player* bot)
{
    return GroundFollowOnFoot(bot) && !bot->IsFalling() &&
        !bot->HasUnitState(UNIT_STATE_JUMPING | UNIT_STATE_CHARGING) &&
        bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != EFFECT_MOTION_TYPE &&
        (!bot->movespline || !bot->movespline->isFalling() || bot->movespline->Finalized());
}

inline void RememberGroundStop(Player* bot, GroundStopAnchor<TrailStep>& anchor)
{
    auto const feet = GroundFollowPoint(bot);
    if (auto const floor = GroundAnchorFloor(bot, feet))
        anchor.Remember({feet.x, feet.y, std::max(feet.z, *floor)}, true);
}

inline bool RestoreGroundStop(Player* bot, GroundStopAnchor<TrailStep>& anchor)
{
    if (!GroundStopOnFoot(bot))
        return false;
    auto const feet = GroundFollowPoint(bot);
    auto const floor = GroundStopFloorAbove(feet.z, [&](float probeZ)
    {
        return bot->GetMap()->GetHeight(bot->GetPhaseShift(), feet.x, feet.y, probeZ, true, probeZ - feet.z + 0.001f);
    });
    if (floor)
    {
        if (anchor.StandOn(feet, *floor))
            bot->NearTeleportTo(feet.x, feet.y, *floor, bot->GetOrientation());
        return false;
    }
    bool const hasFloor = GroundAnchorFloor(bot, feet).has_value();
    anchor.Remember(feet, hasFloor);
    auto const safe = anchor.Correction(feet, hasFloor);
    if (!safe || !GroundAnchorFloor(bot, *safe))
        return false;
    bot->NearTeleportTo(safe->x, safe->y, safe->z, bot->GetOrientation());
    return true;
}

inline std::optional<float> GroundFootFloor(Player* bot, TrailStep const& point)
{
    float const floor = bot->GetMap()->GetHeight(bot->GetPhaseShift(), point.x, point.y, point.z + 0.1f,
        true, kGroundDepartureYd + 0.1f);
    if (floor > INVALID_HEIGHT && floor <= point.z + 0.1f && point.z - floor <= kGroundDepartureYd)
        return floor;
    return std::nullopt;
}

inline bool GroundMeshNearFloor(Player* bot, TrailStep const& point, float floor, float vertical)
{
    MMAP::NavMeshReadLock lock;
    auto* const mesh = MMAP::MMapManager::instance()->GetNavMesh(bot->GetMapId(), bot->GetInstanceId());
    dtNavMeshQuery query;
    if (!mesh || dtStatusFailed(query.init(mesh, 16)))
        return false;
    dtQueryFilter filter;
    filter.setIncludeFlags(NAV_GROUND | NAV_ROAD | NAV_GROUND_STEEP);
    filter.setExcludeFlags(NAV_MAGMA_SLIME | NAV_WATER);
    float const center[] = {point.y, floor, point.x};
    float const extent[] = {1.0f, vertical, 1.0f};
    dtPolyRef poly = 0;
    float nearest[3];
    return !dtStatusFailed(query.findNearestPoly(center, extent, &filter, &poly, nearest)) &&
        poly && std::fabs(nearest[1] - floor) <= vertical;
}

inline bool GroundCoreStartBlocked(Player* bot)
{
    if (!GroundFollowOnFoot(bot) || bot->IsFalling() || bot->HasUnitState(UNIT_STATE_JUMPING | UNIT_STATE_CHARGING))
        return false;
    TrailStep const start = GroundFollowPoint(bot);
    auto const floor = GroundFootFloor(bot, start);
    return floor && !GroundMeshNearFloor(bot, start, *floor, kGroundDepartureYd);
}

inline bool GroundFightHopTarget(Player* bot, Unit* target)
{
    return !target->IsFlying() && !target->HasUnitMovementFlag(MOVEMENTFLAG_FALLING) &&
        !target->HasUnitMovementFlag(MOVEMENTFLAG_FALLING_FAR) && bot->GetExactDist(target) <= kOwnerGapHopYd &&
        std::fabs(bot->GetPositionZ() - target->GetPositionZ()) <= kGroundWalkCheckDz &&
        GroundFollowFloor(bot, target->GetPositionX(), target->GetPositionY(), target->GetPositionZ());
}

template <typename At>
int32 GroundWalkBlockedAt(Player* bot, OwnerTrail const* trail, int32 first, int32 end, At at,
    TrailStep const* legStart = nullptr)
{
    TrailStep const start = legStart ? *legStart : GroundFollowPoint(bot);
    auto const point = [&](int32 i)
    {
        auto const p = at(i);
        return TrailStep{p.x, p.y, p.z};
    };
    int32 const departure = FirstGroundDeparture(start, first, end, point,
        [bot](TrailStep const& p) { return GroundFootFloor(bot, p); });
    if (departure != end && !(trail && OwnerTrailFollowsDrop(*trail, start, point(departure))))
        return departure;
    return FirstUnsupportedGroundLeg(start, first, end, point,
        [bot](float x, float y, float z) { return GroundFollowFloor(bot, x, y, z); },
        [&](TrailStep const& from, TrailStep const& to, int32)
        {
            return trail && OwnerTrailFollowsDrop(*trail, from, to);
        });
}

inline bool GroundFightNeedsPath(Player* bot, Unit* target)
{
    return std::fabs(bot->GetPositionZ() - target->GetPositionZ()) > kGroundWalkCheckDz;
}

inline bool GroundDropLine(Player* bot, WorldObject const* target, G3D::Vector3 const& end)
{
    if (!target || !target->IsInWorld() || target->FindMap() != bot->FindMap() || !bot->InSamePhase(target) ||
        !GroundFollowOnFoot(bot) || bot->IsFalling())
        return false;
    if (Unit const* const unit = target->ToUnit(); unit && (unit->IsFlying() || unit->IsFalling()))
        return false;
    auto const start = GroundFollowPoint(bot);
    auto const goal = GroundFollowPoint(target);
    TrailStep const landing{end.x, end.y, end.z};
    if (!GroundDropAllowed(start, landing, goal, 0.0f, 0.0f, true, true))
        return false;

    Map* const map = bot->GetMap();
    auto const& phase = bot->GetPhaseShift();
    G3D::Vector3 const from(start.x, start.y, start.z), lift(0.0f, 0.0f, 1.0f);
    if (!map->isInLineOfSight(phase, start.x, start.y, start.z + lift.z, end.x, end.y, end.z + lift.z,
            LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing))
        return false;
    G3D::Vector3 door;
    if (map->FindClosedDoorOnSegment(phase, from + lift, end + lift, door))
        return false;

    float const floor = map->GetHeight(phase, end.x, end.y, end.z + kGroundDropLandingFloorYd,
        true, 2.0f * kGroundDropLandingFloorYd);
    if (floor <= INVALID_HEIGHT || std::fabs(floor - end.z) > kGroundDropLandingFloorYd ||
        !GroundMeshNearFloor(bot, landing, floor, kGroundDropLandingFloorYd))
        return false;

    float const horizontal = std::hypot(end.x - from.x, end.y - from.y);
    int const samples = std::max(1, static_cast<int>(std::ceil((end - from).length() * 2.0f)));
    float firstUnsupported = 1.0f, lastUnsupported = 0.0f;
    for (int i = 0; i <= samples; ++i)
    {
        float const fraction = float(i) / samples;
        auto const point = from + (end - from) * fraction;
        LiquidData liquid{};
        float const z = i == samples ? std::min(point.z, floor) : point.z;
        auto const status = map->GetLiquidStatus(phase, point.x, point.y, z, {}, &liquid);
        bool const magma = liquid.type_flags.HasFlag(map_liquidHeaderTypeFlags::Magma) &&
            TortoiseBots::run::liquid::PointRefused(static_cast<uint32>(status), liquid.level, z);
        if (magma ||
            TortoiseBots::h4::InExitTrigger(bot->GetMapId(), point.x, point.y, point.z, bot->GetCombatReach()))
            return false;
        if (i < samples && !GroundFootFloor(bot, {point.x, point.y, point.z}))
        {
            firstUnsupported = std::min(firstUnsupported, fraction);
            lastUnsupported = fraction;
            if (horizontal * (lastUnsupported - firstUnsupported) > kGroundDropMaxUnsupportedYd)
                return false;
        }
    }
    float const unsupported = horizontal * std::max(0.0f, lastUnsupported - firstUnsupported + 1.0f / samples);
    return GroundDropAllowed(start, landing, goal, unsupported, floor - end.z, true, true);
}

inline bool GroundDropRoute(Player* bot, WorldObject const* target, Movement::PointsArray& points, bool pathReaches = false)
{
    if (points.size() < 2 || !GroundDropLine(bot, target, points.back()))
        return false;
    auto const end = points.back();
    if (!pathReaches)
    {
        PathGenerator path(bot);
        if (!path.CalculatePath(end.x, end.y, end.z) || path.GetPath().size() < 2 ||
            !GroundDropPathReaches(path.GetPathType(), (path.GetPath().back() - end).length()))
            return false;
    }
    auto const start = GroundFollowPoint(bot);
    points = {{start.x, start.y, start.z}, end};
    return true;
}

inline uint32 LaunchGroundDrop(Player* bot, WorldObject const* target, Movement::PointsArray const& line, bool walk)
{
    if (!GroundDropLine(bot, target, line.back()))
        return 0;
    Movement::MoveSplineInit init(bot);
    init.MovebyPath(line);
    init.SetWalk(walk);
    return init.Launch() > 0 ? bot->movespline->GetId() : 0;
}

inline bool GroundFightReachable(Player* bot, Unit* target, bool canWalk,
    float searchRange = std::numeric_limits<float>::max(), bool canDrop = false)
{
    if (bot->IsWithinMeleeRange(target) && bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS))
        return true;
    if (!canWalk || bot->GetExactDist(target) > searchRange)
        return false;
    PathGenerator path(bot);
    if (!path.CalculatePath(target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()) ||
        path.GetPath().size() < 2)
        return false;
    auto const& points = path.GetPath();
    auto const& end = points.back();
    float const endGap = target->GetExactDist(end.x, end.y, end.z);
    if (path.GetPathType() == PATHFIND_NORMAL && endGap <= bot->GetMeleeRange(target) &&
        GroundWalkBlockedAt(bot, nullptr, 1, points.size(), [&](int32 i) { return points[i]; }) == int32(points.size()))
        return true;
    return canDrop && GroundDropPathReaches(path.GetPathType(), endGap) && GroundDropLine(bot, target, end);
}

inline int32 GroundSplineBlockedAt(Player* bot, OwnerTrail const* trail, int32 first, int32 end)
{
    if (first >= end)
        return end;
    auto const& spline = bot->movespline->_Spline();
    auto const& point = spline.getPoint(first - 1);
    TrailStep const legStart{point.x, point.y, point.z};
    return GroundWalkBlockedAt(bot, trail, first, end, [&](int32 i) { return spline.getPoint(i); }, &legStart);
}

inline bool GroundFollowMoving(Player* bot)
{
    auto const* move = bot->movespline.get();
    return move && !move->Finalized() && !move->isFalling() && !bot->IsFalling() &&
        !bot->HasUnitState(UNIT_STATE_JUMPING | UNIT_STATE_CHARGING) &&
        bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != EFFECT_MOTION_TYPE;
}

inline float GroundCrossingFloor(Player* bot, float x, float y, float z)
{
    return bot->GetMap()->GetHeight(bot->GetPhaseShift(), x, y, z + 1.0f, true, 2.0f);
}

template <typename Hazard>
bool GroundCrossingLineClear(Player* bot, G3D::Vector3 const& from, G3D::Vector3 const& to, Hazard hazard,
    bool checkedDrop = false)
{
    Map* const map = bot->GetMap();
    auto const& phase = bot->GetPhaseShift();
    auto const sees = [&](float height)
    {
        return map->isInLineOfSight(phase, from.x, from.y, from.z + height, to.x, to.y, to.z + height,
            LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing);
    };
    G3D::Vector3 const lift(0.0f, 0.0f, 1.0f);
    G3D::Vector3 door;
    if (!checkedDrop && (!sees(0.5f) || !sees(bot->GetCollisionHeight()) ||
            map->FindClosedDoorOnSegment(phase, from + lift, to + lift, door)))
        return false;
    int const samples = std::max(1, static_cast<int>(std::ceil((to - from).length())));
    for (int i = 0; i <= samples; ++i)
    {
        auto const p = from + (to - from) * (float(i) / samples);
        if (checkedDrop)
        {
            if (hazard(p))
                return false;
            continue;
        }
        float const floor = GroundCrossingFloor(bot, p.x, p.y, p.z);
        if (floor <= INVALID_HEIGHT || std::fabs(floor - p.z) > 1.0f)
            return false;
        float const z = std::min(floor, p.z);
        LiquidData liquid{};
        auto const status = map->GetLiquidStatus(phase, p.x, p.y, z, {}, &liquid);
        if (TortoiseBots::run::liquid::PointRefused(static_cast<uint32>(status), liquid.level, z) || hazard(p))
            return false;
    }
    return true;
}

inline uint32 WalkGroundCrossing(Player* bot, Player* leader, float followDistance)
{
    TrailStep const start = GroundFollowPoint(bot), goal = GroundFollowPoint(leader);
    if (std::fabs(start.z - goal.z) > kGroundDepartureYd)
        return 0;
    for (float step = std::min(kOwnerGapHopYd, bot->GetExactDist(leader) - followDistance); step >= 1.0f; step *= 0.5f)
    {
        auto end = GroundCrossingEnd(start, goal, step);
        end.z = GroundCrossingFloor(bot, end.x, end.y, end.z);
        if (end.z <= INVALID_HEIGHT)
            continue;
        G3D::Vector3 const from(start.x, start.y, start.z), to(end.x, end.y, end.z);
        if ((to - from).length() > kOwnerGapHopYd + 0.01f ||
            !GroundCrossingLineClear(bot, from, to, [](auto const&) { return false; }) ||
            GroundWalkBlockedAt(bot, nullptr, 0, 1, [&](int32) { return to; }) != 1)
            continue;
        Movement::MoveSplineInit init(bot);
        init.MovebyPath(Movement::PointsArray{from, to});
        if (init.Launch() > 0)
            return bot->movespline->GetId();
    }
    return 0;
}

template <typename Stop>
bool StopGroundWalk(Player* bot, Stop stop)
{
    std::optional<TrailStep> safe;
    if (GroundFollowOnFoot(bot) && GroundFollowMoving(bot))
    {
        auto const& spline = bot->movespline->_Spline();
        int32 const first = std::max<int32>(spline.first(), bot->movespline->_currentSplineIdx());
        safe = LastGroundWalkPoint(GroundFollowPoint(bot), spline.first(), first + 1, [&](int32 i)
        {
            auto const& p = spline.getPoint(i);
            return TrailStep{p.x, p.y, p.z};
        }, [bot](TrailStep const& p) { return GroundStopFloor(bot, p.x, p.y, p.z); });
        if (!safe)
        {
            auto const& start = spline.getPoint(spline.first());
            if (auto const floor = GroundFootFloor(bot, {start.x, start.y, start.z}))
                safe = TrailStep{start.x, start.y, *floor};
        }
    }
    stop();
    if (!safe)
        return false;
    auto const now = GroundFollowPoint(bot);
    auto const floor = GroundFootFloor(bot, {now.x, now.y, std::max(now.z, safe->z)});
    if (!GroundStopBelowFloor(now.z, floor.value_or(safe->z)))
        return false;
    if (floor)
        bot->NearTeleportTo(now.x, now.y, *floor, bot->GetOrientation());
    else
        bot->NearTeleportTo(safe->x, safe->y, safe->z, bot->GetOrientation());
    return true;
}

template <typename Stop>
uint32 BrakeGroundFollow(Player* bot, int32 first, int32 blocked, bool keepPrefix, Stop stop,
    GroundStopAnchor<TrailStep>* anchor = nullptr)
{
    auto const& spline = bot->movespline->_Spline();
    auto const start = GroundFollowPoint(bot);
    auto const floor = [bot](TrailStep const& point) { return GroundStopFloor(bot, point.x, point.y, point.z); };
    auto const safe = LastGroundWalkPoint(start, spline.first(), first, [&](int32 i) {
        auto const& point = spline.getPoint(i);
        return TrailStep{point.x, point.y, point.z};
    }, floor);
    Movement::PointsArray prefix;
    if (keepPrefix && blocked > first && safe)
    {
        prefix.emplace_back(safe->x, safe->y, safe->z);
        for (int32 i = first; i < blocked; ++i)
            prefix.push_back(spline.getPoint(i));
    }
    bool const walk = bot->HasUnitMovementFlag(MOVEMENTFLAG_WALKING);
    if (anchor)
    {
        RememberGroundStop(bot, *anchor);
        stop();
        if (!GroundStopOnFoot(bot) || RestoreGroundStop(bot, *anchor) ||
            !GroundAnchorFloor(bot, GroundFollowPoint(bot)))
            return 0;
    }
    else
    {
        if (StopGroundWalk(bot, [&] { stop(); }))
            return 0;
        if (safe && !floor(GroundFollowPoint(bot)))
        {
            bot->NearTeleportTo(safe->x, safe->y, safe->z, bot->GetOrientation());
            return 0;
        }
    }
    if (prefix.empty())
        return 0;
    bot->GetMotionMaster()->Update(0);
    if (anchor && RestoreGroundStop(bot, *anchor))
        return 0;
    if (GroundWalkBlockedAt(bot, nullptr, 1, prefix.size(), [&](int32 i) { return prefix[i]; }) != int32(prefix.size()))
        return 0;
    Movement::MoveSplineInit init(bot);
    init.MovebyPath(prefix);
    init.SetWalk(walk);
    return init.Launch() > 0 ? bot->movespline->GetId() : 0;
}
}
