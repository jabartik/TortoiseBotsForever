#pragma once

#include "ai/playerbot/RouteReplayPolicy.h"
#include "ai/playerbot/policy/move/OwnerTrailPolicy.h"
#include "Map.h"
#include "MoveSpline.h"
#include "MoveSplineInit.h"
#include "MotionMaster.h"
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
    float const height = bot->GetMap()->GetHeight(bot->GetPhaseShift(), x, y, z + 0.5f, true, 2.0f);
    return height > INVALID_HEIGHT && std::fabs(height - z) <= 1.5f;
}

template <typename At>
int32 GroundWalkBlockedAt(Player* bot, TrailStep const& goal, OwnerTrail const* trail, int32 first, int32 end, At at,
    TrailStep const* legStart = nullptr)
{
    auto from = GroundFollowPoint(bot);
    // A fall can be cut into many short legs. Steep legs in a row are judged together, from where the first one began.
    auto steepFrom = from;
    int32 steepFirst = first;
    for (int32 i = first; i < end; ++i)
    {
        auto const point = at(i);
        TrailStep const to{point.x, point.y, point.z};
        if (!GroundWalkLegSteep(from.x, from.y, from.z, to.x, to.y, to.z))
        {
            steepFrom = from;
            steepFirst = i;
        }
        if (!GroundWalkLegSupported(steepFrom.x, steepFrom.y, steepFrom.z, to.x, to.y, to.z,
                [bot](float x, float y, float z) { return GroundFollowFloor(bot, x, y, z); }) &&
            !(trail && OwnerTrailFollowsDrop(*trail, steepFirst == first && legStart ? *legStart : steepFrom, to, goal)))
            return steepFirst;
        if (!GroundWalkLegSteep(from.x, from.y, from.z, to.x, to.y, to.z))
        {
            steepFrom = to;
            steepFirst = i + 1;
        }
        from = to;
    }
    return end;
}

inline int32 GroundSplineBlockedAt(Player* bot, TrailStep const& goal, OwnerTrail const* trail, int32 first, int32 end)
{
    if (first >= end)
        return end;
    auto const& spline = bot->movespline->_Spline();
    auto const& point = spline.getPoint(first - 1);
    TrailStep const legStart{point.x, point.y, point.z};
    return GroundWalkBlockedAt(bot, goal, trail, first, end, [&](int32 i) { return spline.getPoint(i); }, &legStart);
}

inline bool GroundFollowMoving(Player* bot)
{
    auto const* move = bot->movespline.get();
    return move && !move->Finalized() && !move->isFalling() && !bot->IsFalling() &&
        !bot->HasUnitState(UNIT_STATE_JUMPING | UNIT_STATE_CHARGING) &&
        bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != EFFECT_MOTION_TYPE;
}

template <typename Stop>
uint32 BrakeGroundFollow(Player* bot, int32 first, int32 blocked, bool follows, Stop stop)
{
    auto const& spline = bot->movespline->_Spline();
    auto const start = GroundFollowPoint(bot);
    auto const previous = spline.getPoint(first - 1);
    // A core follow can advance in the same map update that starts its spline.
    bool const stepBack = blocked == first && !GroundFollowFloor(bot, start.x, start.y, start.z) &&
        GroundFollowFloor(bot, previous.x, previous.y, previous.z);
    Movement::PointsArray prefix;
    if (follows && blocked > first)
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
