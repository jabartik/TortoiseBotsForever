#pragma once

#include "ai/playerbot/RouteReplayPolicy.h"
#include "ai/playerbot/policy/move/OwnerTrailPolicy.h"
#include "Map.h"
#include "MoveSpline.h"
#include "MoveSplineInit.h"
#include "MotionMaster.h"
#include "PathGenerator.h"
#include "Player.h"

namespace ai
{
inline TrailStep GroundFollowPoint(Unit const* unit)
{
    return {unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ()};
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
    return FirstUnsupportedGroundLeg(GroundFollowPoint(bot), first, end,
        [&](int32 i)
        {
            auto const p = at(i);
            return TrailStep{p.x, p.y, p.z};
        },
        [bot](float x, float y, float z) { return GroundFollowFloor(bot, x, y, z); },
        [&](TrailStep const& from, TrailStep const& to, int32 i)
        {
            return trail && OwnerTrailFollowsDrop(*trail, i == first && legStart ? *legStart : from, to);
        });
}

inline bool GroundFightReachable(Player* bot, Unit* target, bool canWalk, float searchRange)
{
    if (bot->IsWithinMeleeRange(target) && bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS))
        return true;
    if (!canWalk || bot->GetExactDist(target) > searchRange)
        return false;
    PathGenerator path(bot);
    if (!path.CalculatePath(target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()) ||
        path.GetPathType() != PATHFIND_NORMAL || path.GetPath().size() < 2)
        return false;
    auto const& points = path.GetPath();
    auto const& end = points.back();
    return target->GetExactDist(end.x, end.y, end.z) <= bot->GetMeleeRange(target) &&
        GroundWalkBlockedAt(bot, nullptr, 1, points.size(), [&](int32 i) { return points[i]; }) == int32(points.size());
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

template <typename Stop>
uint32 BrakeGroundFollow(Player* bot, int32 first, int32 blocked, bool keepPrefix, Stop stop)
{
    auto const& spline = bot->movespline->_Spline();
    auto const start = GroundFollowPoint(bot);
    auto const previous = spline.getPoint(first - 1);
    // A core follow can advance in the same map update that starts its spline.
    bool const stepBack = blocked == first && !GroundFollowFloor(bot, start.x, start.y, start.z) &&
        GroundFollowFloor(bot, previous.x, previous.y, previous.z);
    Movement::PointsArray prefix;
    if (keepPrefix && blocked > first)
    {
        prefix.emplace_back(start.x, start.y, start.z);
        for (int32 i = first; i < blocked; ++i)
            prefix.push_back(spline.getPoint(i));
    }
    bool const walk = bot->HasUnitMovementFlag(MOVEMENTFLAG_WALKING);
    stop();
    if (stepBack)
        bot->NearTeleportTo(previous.x, previous.y, previous.z, bot->GetOrientation());
    if (prefix.empty())
        return 0;
    bot->GetMotionMaster()->Update(0);
    Movement::MoveSplineInit init(bot);
    init.MovebyPath(prefix);
    init.SetWalk(walk);
    return init.Launch() > 0 ? bot->movespline->GetId() : 0;
}
}
