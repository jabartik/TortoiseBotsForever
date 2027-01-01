#pragma once

#include "ai/playerbot/RouteReplayPolicy.h"
#include "ai/playerbot/policy/move/OwnerTrailPolicy.h"
#include "host/TbAoeKeepLanding.h"
#include "host/TbH4.h"
#include "host/run/TbRunLiquid.h"
#include "DetourNavMeshQuery.h"
#include "GameObject.h"
#include "MMapManager.h"
#include "Map.h"
#include "MoveSpline.h"
#include "MoveSplineInit.h"
#include "MotionMaster.h"
#include "PathGenerator.h"
#include "Player.h"

#include <iterator>
#include <limits>
#include <string_view>
#include <tuple>

namespace ai
{
inline bool IgnoreBrdFakeDoor(Player* bot, GameObject* door)
{
    if (!door || door->GetEntry() != 161462 || bot->GetMapId() != 230 || !TortoiseBots::aoe::PlayerLedDungeon(bot))
        return false;
    // The Shadowforge Lock sets the invisible collision and the visible Giant Doors to opposite states.
    auto const* visible = door->FindNearestGameObject(157923, 5.0f);
    return visible && visible->isSpawned() && visible->GetGoState() == GO_STATE_ACTIVE &&
        door->GetExactDist(visible) <= 5.0f;
}

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
bool FollowFindClosedDoorOnSegment(Player* bot, G3D::Vector3 const& from, G3D::Vector3 const& to, G3D::Vector3& hit);
#else // nobody follows without the engine: the plain door read is enough
inline bool FollowFindClosedDoorOnSegment(Player* bot, G3D::Vector3 const& from, G3D::Vector3 const& to, G3D::Vector3& hit)
{
    return bot->GetMap()->FindClosedDoorOnSegment(bot->GetPhaseShift(), from, to, hit);
}
#endif

inline TrailStep GroundFollowPoint(WorldObject const* object)
{
    return {object->GetPositionX(), object->GetPositionY(), object->GetPositionZ()};
}

inline bool GroundFollowOnFoot(Player* player, bool allowShallowWater = false)
{
    return player->IsAlive() && !player->IsBeingTeleported() && !player->GetTransport() && !player->GetVehicle() &&
        (allowShallowWater || (!player->IsInWater() && !player->IsUnderWater() &&
            !player->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING))) &&
        !player->IsFlying() && !player->IsInFlight();
}

inline dtQueryFilter GroundMeshFilter()
{
    dtQueryFilter filter;
    filter.setIncludeFlags(NAV_GROUND | NAV_ROAD | NAV_GROUND_STEEP);
    filter.setExcludeFlags(NAV_MAGMA_SLIME | NAV_WATER);
    return filter;
}

inline dtPolyRef GroundMeshNearFloor(dtNavMeshQuery const& query, TrailStep const& point, float* nearest,
    float horizontal = kGroundMeshHorizontalYd, float vertical = kGroundMeshVerticalYd)
{
    auto const filter = GroundMeshFilter();
    float const center[] = {point.y, point.z, point.x};
    float const extent[] = {horizontal, vertical, horizontal};
    dtPolyRef poly = 0;
    if (dtStatusFailed(query.findNearestPoly(center, extent, &filter, &poly, nearest)) ||
        !poly || std::fabs(nearest[1] - point.z) > vertical)
        return 0;
    return poly;
}

class GroundMeshProbe
{
public:
    explicit GroundMeshProbe(Player* bot, bool staticOnly = false) : bot_(bot), staticOnly_(staticOnly) {}

    float Height(float x, float y, float z, float depth) const
    {
        return staticOnly_ ? bot_->GetMap()->GetStaticHeight(bot_->GetPhaseShift(), x, y, z, true, depth)
            : bot_->GetMap()->GetHeight(bot_->GetPhaseShift(), x, y, z, true, depth);
    }

    // The caller holds the tile read lock through each use of the query.
    dtNavMeshQuery const* Query()
    {
        if (!query_)
        {
            query_.emplace();
            auto* const mesh = MMAP::MMapManager::instance()->GetNavMesh(bot_->GetMapId(), bot_->GetInstanceId());
            ready_ = mesh && !dtStatusFailed(query_->init(mesh, 16));
        }
        return ready_ ? &*query_ : nullptr;
    }

    std::optional<float> operator()(TrailStep const& point, float vertical = kGroundMeshVerticalYd,
        float horizontal = kGroundMeshHorizontalYd)
    {
        MMAP::NavMeshReadLock lock;
        auto const* query = Query();
        float nearest[3];
        if (query && GroundMeshNearFloor(*query, point, nearest, horizontal, vertical) &&
            std::hypot(nearest[2] - point.x, nearest[0] - point.y) <= horizontal)
            return nearest[1];
        return std::nullopt;
    }

private:
    Player* bot_;
    bool staticOnly_;
    std::optional<dtNavMeshQuery> query_;
    bool ready_ = false;
};

inline bool GroundFollowFloor(GroundMeshProbe& mesh, float x, float y, float z)
{
    return GroundFloorSupport(TrailStep{x, y, z}, [&](TrailStep const&) -> std::optional<float>
    {
        float const height = mesh.Height(x, y, z + 2.0f, 4.5f);
        return height > INVALID_HEIGHT && std::fabs(height - z) <= 2.5f ? std::optional<float>(height) : std::nullopt;
    }, mesh).has_value();
}

inline std::optional<float> GroundStopHeight(GroundMeshProbe const& mesh, TrailStep const& point)
{
    float const height = mesh.Height(point.x, point.y, point.z + kGroundMeshVerticalYd,
        2.0f * kGroundMeshVerticalYd + 0.5f);
    return height > INVALID_HEIGHT ? std::optional<float>(height) : std::nullopt;
}

inline bool GroundStopMeshSupport(GroundMeshProbe& mesh, TrailStep const& point)
{
    return GroundStopMeshSupport(point, [&](TrailStep const& p) { return GroundStopHeight(mesh, p); }, mesh);
}

inline bool GroundStopFloor(GroundMeshProbe& mesh, float x, float y, float z)
{
    // A spline sample can be counted near the deck after the bot has already passed underneath it.
    TrailStep const point{x, y, z};
    auto const height = GroundStopHeight(mesh, point);
    if (height && *height <= z + 0.1f && *height >= z - 0.5f)
        return true;
    return GroundStopMeshSupport(point, [&](TrailStep const&) { return height; }, mesh);
}

inline GroundAnchorSupport GroundAnchorFloor(GroundMeshProbe& mesh, TrailStep const& feet)
{
    float const height = mesh.Height(feet.x, feet.y, feet.z + kGroundStopNoPacketYd, 0.6f);
    if (height > INVALID_HEIGHT && GroundStopHeightInReach(feet.z, height))
        return GroundStopFloorNear(feet.z, height) ? GroundAnchorSupport{height} : GroundAnchorSupport{};
    return {std::nullopt, GroundStopMeshSupport(mesh, feet)};
}

inline bool GroundStopOnFoot(Player* bot, bool allowShallowWater = false)
{
    return GroundFollowOnFoot(bot, allowShallowWater) && !bot->IsFalling() &&
        !bot->HasUnitState(UNIT_STATE_JUMPING | UNIT_STATE_CHARGING) &&
        bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != EFFECT_MOTION_TYPE &&
        (!bot->movespline || !bot->movespline->isFalling() || bot->movespline->Finalized());
}

inline Position const* BoatPierAtStop(WorldObject const* boat)
{
    constexpr float kDockStopToleranceYd = 2.0f;
    static Position const bay(-14287.3f, 555.0f, 8.9f), ratchet(-996.2f, -3827.5f, 5.5f);
    if (boat && boat->GetMapId() == 0 && boat->GetExactDist2d(-14277.7f, 582.9f) <= kDockStopToleranceYd)
        return &bay;
    if (boat && boat->GetMapId() == 1 && boat->GetExactDist2d(-1005.6f, -3841.6f) <= kDockStopToleranceYd)
        return &ratchet;
    return nullptr;
}

inline bool DryPierPoint(Player* bot, Position const& point, bool staticOnly = false)
{
    GroundMeshProbe mesh(bot, staticOnly);
    float const x = point.GetPositionX(), y = point.GetPositionY(), z = point.GetPositionZ();
    return !TortoiseBots::run::liquid::PointRefusedOnMap(bot->GetMap(), x, y, z) && GroundStopFloor(mesh, x, y, z);
}

inline bool DryShipLanding(Player* player)
{
    // A player can lose the passenger flag while still over the hull, which also answers the dynamic height probe.
    return player->GetTransGUID().IsEmpty() &&
        GroundStopOnFoot(player) && DryPierPoint(player, player->GetPosition(), true);
}

inline bool RouteLeaveOnFoot(Player* bot, Player* player)
{
    return player && player->FindMap() == bot->FindMap() && DryShipLanding(player);
}

inline char const* PierGapRefusal(Player* bot, Unit const* guide, WorldObject const* ship, Position const& pier)
{
    constexpr float kPierBoardReachYd = 50.0f, kPierBoardLevelYd = 3.5f, kPierEdgeRadiusYd = 8.0f;
    // The pier's end may reach past its sampled point: measure to the line from that point to the stopped ship.
    float const dx = ship->GetPositionX() - pier.GetPositionX(), dy = ship->GetPositionY() - pier.GetPositionY();
    float const along = std::clamp(((bot->GetPositionX() - pier.GetPositionX()) * dx +
        (bot->GetPositionY() - pier.GetPositionY()) * dy) / std::max(dx * dx + dy * dy, 1.0f), 0.0f, 1.0f);
    if (!guide->IsPlayer() || bot->IsInCombat() || guide->IsInCombat())
        return "guide-or-combat";
    if (!GroundStopOnFoot(bot)) return "footing";
    if (!(bot->GetExactDist2d(pier.GetPositionX() + along * dx, pier.GetPositionY() + along * dy) <= kPierEdgeRadiusYd &&
        std::fabs(bot->GetPositionZ() - pier.GetPositionZ()) <= kPierBoardLevelYd &&
        bot->GetExactDist2d(guide) <= kPierBoardReachYd &&
        std::fabs(bot->GetPositionZ() - guide->GetPositionZ()) <= kPierBoardLevelYd))
        return "geometry";
    // No sight check: pier, stop, side and distances are fixed here, and hull or railing hide the player on deck.
    return DryPierPoint(bot, bot->GetPosition()) ? nullptr : "dry-floor";
}

inline bool DockWalkDue(Player* bot, Position const* pier, uint32 elapsed, unsigned& tries, float& closestPier)
{
    if (!pier)
        return tries < 4;
    float const pierDistance = bot->GetExactDist(pier->GetPositionX(), pier->GetPositionY(), pier->GetPositionZ());
    if (pierDistance + 1.0f <= closestPier || (pierDistance <= 1.0f && closestPier > 1.0f))
    {
        closestPier = pierDistance;
        tries = 0;
    }
    return !tries || elapsed >= 3000;
}

inline bool WalkToDock(Player* bot, Unit const* guide, std::tuple<ObjectGuid, Map const*, Position> const& ground,
    bool firstTry, Position const* approachPier = nullptr, bool requireFullPath = false)
{
    constexpr float kPierWalkLimitYd = 60.0f;
    auto const& [owner, map, pier] = ground;
    bool const hasPier = owner == guide->GetGUID() && map == guide->FindMap() &&
        guide->GetExactDist(pier.GetPositionX(), pier.GetPositionY(), pier.GetPositionZ()) <= 40.0f;
    bool const knownPier = firstTry && hasPier &&
        bot->GetExactDistSq(pier.GetPositionX(), pier.GetPositionY(), pier.GetPositionZ()) > 1.0f;
    Position const goal = approachPier ? *approachPier : (knownPier ? pier : guide->GetPosition());
    G3D::Vector3 const destination(goal.GetPositionX(), goal.GetPositionY(), goal.GetPositionZ());
    PathGenerator path(bot);
    if (!bot->GetTransGUID().IsEmpty() || !GroundStopOnFoot(bot) ||
        (approachPier && (bot->FindMap() != guide->FindMap() ||
            bot->GetExactDist(destination.x, destination.y, destination.z) > kPierWalkLimitYd)) ||
        !path.CalculatePath(destination.x, destination.y, destination.z))
        return false;
    auto const type = path.GetPathType();
    constexpr auto usable = PATHFIND_NORMAL | PATHFIND_INCOMPLETE;
    if (path.GetPath().size() < 2 || !(type & usable) || (type & ~(usable | PATHFIND_FARFROMPOLY_END)))
        return false;
    auto points = path.GetPath();
    points.front() = {bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
    GroundMeshProbe mesh(bot, requireFullPath);
    auto const unsafe = [&](float x, float y, float z)
        { return TortoiseBots::run::liquid::PointRefusedOnMap(bot->GetMap(), x, y, z) || !GroundStopFloor(mesh, x, y, z); };
    auto const blocked = std::adjacent_find(points.begin(), points.end(), [&](auto const& a, auto const& b)
        { return TortoiseBots::run::liquid::SegmentRefused(a.x, a.y, a.z, b.x, b.y, b.z, unsafe); });
    auto const end = blocked == points.end() ? blocked : std::next(blocked);
    auto const land = std::min_element(points.begin(), end, [&](auto const& a, auto const& b)
        { return (a - destination).squaredLength() < (b - destination).squaredLength(); });
    if (requireFullPath && (type != PATHFIND_NORMAL || blocked != points.end() ||
        (*land - destination).squaredLength() > 1.0f))
        return false;
    if ((points.front() - *land).squaredLength() <= 1.0f)
        return false;
    // An off-mesh goal can give a dry partial path around the whole shore; a corner or tower stairs stay allowed.
    float walked = 0.0f;
    for (auto point = points.begin(); point != land; ++point)
        walked += (*std::next(point) - *point).length();
    if (walked > (approachPier ? kPierWalkLimitYd : 3.0f * (points.front() - destination).length() + 15.0f))
        return false;
    constexpr float dockLevelYd = 2.5f;
    if (hasPier && std::fabs(land->z - guide->GetPositionZ()) > dockLevelYd &&
        std::fabs(land->z - pier.GetPositionZ()) > dockLevelYd)
        return false;
    // Already at deck height: a path that leads down (the foot of a zeppelin tower) is no way to the ship.
    constexpr float kDeckLevelBandYd = 6.0f;
    float const deckZ = guide->GetPositionZ();
    if (std::fabs(points.front().z - deckZ) <= kDeckLevelBandYd && std::any_of(points.begin(), std::next(land),
            [&](auto const& point) { return point.z < std::min(points.front().z, deckZ) - kDeckLevelBandYd; }))
        return false;
    points.erase(std::next(land), points.end());
    bot->GetMotionMaster()->Clear();
    if (bot->IsSitState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);
    Movement::MoveSplineInit init(bot);
    init.MovebyPath(points);
    init.SetWalk(false);
    return init.Launch() > 0;
}

inline void RememberGroundStop(Player* bot, GroundStopAnchor<TrailStep>& anchor)
{
    auto const feet = GroundFollowPoint(bot);
    GroundMeshProbe mesh(bot);
    anchor.Remember(feet, GroundAnchorFloor(mesh, feet));
}

inline bool RestoreGroundStop(Player* bot, GroundStopAnchor<TrailStep>& anchor, bool returnToAnchor = true)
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
    GroundMeshProbe mesh(bot);
    auto const support = GroundAnchorFloor(mesh, feet);
    anchor.Remember(feet, support);
    auto const safe = anchor.Correction(feet, bool(support));
    if (!returnToAnchor || !safe || !GroundAnchorFloor(mesh, *safe))
        return false;
    bot->NearTeleportTo(safe->x, safe->y, safe->z, bot->GetOrientation());
    return true;
}

inline std::optional<float> GroundFootHeight(GroundMeshProbe const& mesh, TrailStep const& point)
{
    float const floor = mesh.Height(point.x, point.y, point.z + 0.1f, kGroundDepartureYd + 0.1f);
    if (floor > INVALID_HEIGHT && floor <= point.z + 0.1f && point.z - floor <= kGroundDepartureYd)
        return floor;
    return std::nullopt;
}

inline std::optional<float> GroundFootFloor(GroundMeshProbe& mesh, TrailStep const& point)
{
    return GroundFloorSupport(point, [&](TrailStep const& p) { return GroundFootHeight(mesh, p); }, mesh);
}

inline bool GroundCoreStartBlocked(Player* bot)
{
    if (!GroundFollowOnFoot(bot) || bot->IsFalling() || bot->HasUnitState(UNIT_STATE_JUMPING | UNIT_STATE_CHARGING))
        return false;
    TrailStep const start = GroundFollowPoint(bot);
    GroundMeshProbe mesh(bot);
    auto const floor = GroundFootHeight(mesh, start);
    if (!floor)
        return false;
    MMAP::NavMeshReadLock lock;
    auto const* query = mesh.Query();
    float nearest[3];
    return !query || !GroundMeshNearFloor(*query, {start.x, start.y, *floor}, nearest, 1.0f, kGroundDepartureYd);
}

inline bool GroundFightHopTarget(Player* bot, Unit* target)
{
    GroundMeshProbe mesh(bot);
    return !target->IsFlying() && !target->HasUnitMovementFlag(MOVEMENTFLAG_FALLING) &&
        !target->HasUnitMovementFlag(MOVEMENTFLAG_FALLING_FAR) && bot->GetExactDist(target) <= kOwnerGapHopYd &&
        std::fabs(bot->GetPositionZ() - target->GetPositionZ()) <= kGroundWalkCheckDz &&
        GroundFollowFloor(mesh, target->GetPositionX(), target->GetPositionY(), target->GetPositionZ());
}

inline std::optional<float> GroundMeshLine(GroundMeshProbe& mesh, TrailStep const& start, TrailStep const& end, int samples);

inline std::optional<float> CompleteGroundPathFloor(TrailStep const& point, GroundMeshProbe& mesh, TrailStep const* start)
{
    auto const height = [&](TrailStep const& p, float z) { return mesh.Height(p.x, p.y, z + 0.1f, 30.1f); };
    auto const meshFloor = [&](TrailStep const& p) -> std::optional<float>
    {
        auto const beside = mesh(p, 1.5f);
        if (beside || !start || p.z - height(p, p.z) <= 30.0f || start->z - height(*start, start->z) <= 30.0f)
            return beside;
        // A smoothed stair path can run below its polygon. Edge projections can bridge a real gap.
        auto const above = mesh(p, 2.5f, 0.01f);
        return above && *above >= p.z ? above : std::nullopt;
    };
    return GroundPathFloor(point, height, meshFloor, true);
}

template <typename At>
int32 GroundWalkBlockedAt(Player* bot, OwnerTrail const* trail, int32 first, int32 end, At at,
    TrailStep const* legStart = nullptr, std::vector<int32> const& links = {},
    GroundWalkFailure<TrailStep>* failure = nullptr, GroundPathProof proof = GroundPathProof::Unchecked)
{
    TrailStep start = legStart ? *legStart : GroundFollowPoint(bot);
    auto const point = [&](int32 i)
    {
        auto const p = at(i);
        return TrailStep{p.x, p.y, p.z};
    };
    for (int32 link : links)
    {
        if (link < first || link >= end)
            continue;
        auto const blocked = GroundWalkBlockedAt(bot, trail, first, link, at, &start, {}, failure, proof);
        if (blocked != link)
            return blocked;
        start = point(link);
        first = link + 1;
    }
    GroundMeshProbe mesh(bot);
    auto const meshFloor = [&](TrailStep const& p) { return mesh(p, 1.5f); };
    GroundWalkFailure<TrailStep> meshFailure;
    int32 meshBlocked = end;
    if (first < end && proof == GroundPathProof::Complete && mesh(start) && meshFloor(point(end - 1)))
    {
        auto const* walkStart = GroundStopOnFoot(bot) ? &start : nullptr;
        meshBlocked = FirstGroundDeparture(start, first, end, point,
            [&](TrailStep const& p) { return CompleteGroundPathFloor(p, mesh, walkStart); },
            failure ? &meshFailure : nullptr, true);
        if (meshBlocked == end)
            return end;
        if (walkStart)
        {
            constexpr float stepDownYd = 3.0f;
            std::optional<TrailStep> previous;
            auto const stepFloor = [&](TrailStep const& p) -> std::optional<float>
            {
                auto const onMesh = mesh(p, stepDownYd);
                float const floor = mesh.Height(p.x, p.y, std::max(p.z, onMesh.value_or(p.z)) + 0.1f, 30.1f);
                if (floor <= INVALID_HEIGHT || floor > p.z + kGroundDepartureYd || p.z - floor > stepDownYd)
                    return std::nullopt;
                if (!onMesh || std::fabs(*onMesh - floor) > 0.5f)
                    return std::nullopt;
                TrailStep const atFloor{p.x, p.y, floor};
                // A nearby lower floor can belong to a different corridor below the route.
                if (previous && (floor > p.z + 0.1f || std::max(previous->z - floor, p.z - floor) > kGroundDepartureYd) &&
                    !GroundMeshLine(mesh, *previous, atFloor, 1))
                    return std::nullopt;
                previous = atFloor;
                return floor;
            };
            GroundWalkFailure<TrailStep> stepFailure;
            int32 const stepBlocked = FirstGroundDeparture(start, first, end, point,
                stepFloor, failure ? &stepFailure : nullptr, true, stepDownYd);
            if (stepBlocked == end)
                return end;
            if (stepFailure.walked > meshFailure.walked)
            {
                meshFailure = stepFailure;
                meshBlocked = stepBlocked;
            }
        }
    }
    int32 const departure = GroundTreadDeparture(start, first, end, point,
        [&](TrailStep const& p) { return GroundFootFloor(mesh, p); },
        [&](TrailStep const& p, float z) { return mesh.Height(p.x, p.y, z, kGroundTreadAboveYd); }, failure);
    bool const leftFloor = departure != end && !(trail && OwnerTrailFollowsDrop(*trail, start, point(departure)));
    if (leftFloor && !failure)
        return departure;
    GroundWalkFailure<TrailStep> steepFailure;
    int32 const steep = FirstUnsupportedGroundLeg(start, first, end, point,
        [&](float x, float y, float z) { return GroundFollowFloor(mesh, x, y, z); },
        [&](TrailStep const& from, TrailStep const& to, int32)
        {
            return trail && OwnerTrailFollowsDrop(*trail, from, to);
        }, failure ? &steepFailure : nullptr);
    if (failure && (!leftFloor || (steep != end && steepFailure.walked < failure->walked)))
        *failure = steep != end ? steepFailure : GroundWalkFailure<TrailStep>{};
    if (failure && (leftFloor || steep != end) && !GroundFootFloor(mesh, start))
        *failure = {start, 0.0f, "start floor"};
    if (failure && (leftFloor || steep != end) && meshFailure.walked > failure->walked)
    {
        *failure = meshFailure;
        failure->reason = std::string_view(meshFailure.reason) == "gap" ? "mesh gap" : "mesh step height";
        return meshBlocked;
    }
    return leftFloor ? departure : steep;
}

inline bool GroundFightNeedsPath(Player* bot, Unit* target)
{
    return std::fabs(bot->GetPositionZ() - target->GetPositionZ()) > kGroundWalkCheckDz;
}

inline bool GroundMeshChain(GroundMeshProbe& mesh, TrailStep const& start, TrailStep const& end, int samples,
    Movement::PointsArray& leg)
{
    MMAP::NavMeshReadLock lock;
    auto const* query = mesh.Query();
    float current[3];
    auto poly = query ? GroundMeshNearFloor(*query, start, current, 0.5f, 0.5f) : 0;
    if (!poly || !FollowFloorStep(start, start, {current[2], current[0], current[1]}))
        return false;
    auto const filter = GroundMeshFilter();
    auto previous = start;
    for (int i = 1; i <= samples * 2; ++i)
    {
        float const t = float(i) / (samples * 2);
        float const sample[] = {start.y + (end.y - start.y) * t, current[1], start.x + (end.x - start.x) * t};
        float next[3], height;
        dtPolyRef visited[16];
        int count = 0;
        auto const status = query->moveAlongSurface(poly, current, sample, &filter, next, visited, &count, 16);
        if (dtStatusFailed(status) || dtStatusDetail(status, DT_BUFFER_TOO_SMALL | DT_OUT_OF_NODES) || !count)
            return false;
        poly = visited[count - 1];
        if (dtStatusFailed(query->getPolyHeight(poly, next, &height)))
        {
            float edge[3];
            if (dtStatusFailed(query->closestPointOnPoly(poly, next, edge, nullptr)))
                return false;
            height = edge[1];
        }
        TrailStep const reached{next[2], next[0], height};
        if (!FollowFloorStep(previous, {sample[2], sample[0], sample[1]}, reached))
            return false;
        previous = reached;
        current[0] = next[0];
        current[1] = height;
        current[2] = next[2];
        if (i % 2 == 0 && i < samples * 2)
            leg.push_back({reached.x, reached.y, reached.z});
    }
    return FollowFloorEnd(previous, end);
}

inline bool GroundMapLink(GroundMeshProbe& mesh, TrailStep const& start, TrailStep const& end)
{
    MMAP::NavMeshReadLock lock;
    auto const* query = mesh.Query();
    if (!query)
        return false;
    // A lifted corner can be nearer to another floor piece than to the one the link leaves from: ask all of them.
    auto const filter = GroundMeshFilter();
    float const center[] = {start.y, start.z, start.x};
    float const extent[] = {0.25f, kFollowMapLinkHeightYd, 0.25f};
    dtPolyRef polys[32];
    int count = 0;
    if (dtStatusFailed(query->queryPolygons(center, extent, &filter, polys, &count, static_cast<int>(std::size(polys)))))
        return false;
    auto const* nav = query->getAttachedNavMesh();
    for (int p = 0; p < count; ++p)
    {
        dtMeshTile const* tile;
        dtPoly const* startPoly;
        if (dtStatusFailed(nav->getTileAndPolyByRef(polys[p], &tile, &startPoly)) ||
            startPoly->getType() == DT_POLYTYPE_OFFMESH_CONNECTION)
            continue;
        // Detour adds an outgoing link at the far end only for a two-way connection.
        for (auto i = startPoly->firstLink; i != DT_NULL_LINK; i = tile->links[i].next)
        {
            auto const ref = tile->links[i].ref;
            dtMeshTile const* linkTile;
            dtPoly const* poly;
            if (dtStatusFailed(nav->getTileAndPolyByRef(ref, &linkTile, &poly)) ||
                poly->getType() != DT_POLYTYPE_OFFMESH_CONNECTION ||
                !(poly->flags & filter.getIncludeFlags()) || (poly->flags & filter.getExcludeFlags()))
                continue;
            float from[3], to[3];
            if (dtStatusSucceed(nav->getOffMeshConnectionPolyEndPoints(polys[p], ref, from, to)) &&
                FollowMapLinkMatches(start, end, {from[2], from[0], from[1]}, {to[2], to[0], to[1]}))
                return true;
        }
    }
    return false;
}

inline std::optional<float> GroundMeshLine(GroundMeshProbe& mesh, TrailStep const& start, TrailStep const& end, int samples)
{
    MMAP::NavMeshReadLock lock;
    auto const* query = mesh.Query();
    if (!query)
        return std::nullopt;
    float from[3], to[3];
    auto const startPoly = GroundMeshNearFloor(*query, start, from);
    auto const endPoly = GroundMeshNearFloor(*query, end, to);
    if (!startPoly || !endPoly || !GroundMeshFloorNear(start, TrailStep{from[2], from[0], from[1]}) ||
        !GroundMeshFloorNear(end, TrailStep{to[2], to[0], to[1]}))
        return std::nullopt;
    auto const filter = GroundMeshFilter();
    dtPolyRef corridor[64];
    int count = 0;
    float hit = 0.0f, normal[3];
    auto const status = query->raycast(startPoly, from, to, &filter, &hit, normal,
        corridor, &count, static_cast<int>(std::size(corridor)));
    if (dtStatusFailed(status) || dtStatusDetail(status, DT_BUFFER_TOO_SMALL) ||
        hit < 1.0f || !count || corridor[count - 1] != endPoly)
        return std::nullopt;

    // A Detour ray follows the floor in XY. Check its height too so a lower corridor cannot stand in for a deck.
    int poly = 0;
    for (int i = 1; i < samples; ++i)
    {
        float const t = float(i) / samples;
        float const z = start.z + (end.z - start.z) * t;
        float const point[] = {from[0] + (to[0] - from[0]) * t, z, from[2] + (to[2] - from[2]) * t};
        float floor = 0.0f;
        while (poly < count && dtStatusFailed(query->getPolyHeight(corridor[poly], point, &floor)))
            ++poly;
        if (poly == count || std::fabs(floor - z) > kGroundMeshVerticalYd)
            return std::nullopt;
    }
    return to[1];
}

inline bool GroundDropLine(Player* bot, WorldObject const* target, G3D::Vector3 const& end, bool island = false)
{
    if (!target || !target->IsInWorld() || target->FindMap() != bot->FindMap() || !bot->InSamePhase(target) ||
        !GroundFollowOnFoot(bot) || bot->IsFalling())
        return false;
    if (Unit const* const unit = target->ToUnit(); unit && (unit->IsFlying() || unit->IsFalling()))
        return false;
    auto const start = GroundFollowPoint(bot);
    auto const goal = GroundFollowPoint(target);
    TrailStep const landing{end.x, end.y, end.z};
    if (!GroundDropAllowed(start, landing, goal, 0.0f, 0.0f, true, true, island))
        return false;

    Map* const map = bot->GetMap();
    auto const& phase = bot->GetPhaseShift();
    G3D::Vector3 const from(start.x, start.y, start.z), lift(0.0f, 0.0f, 1.0f);
    G3D::Vector3 door;
    if (FollowFindClosedDoorOnSegment(bot, from + lift, end + lift, door))
        return false;

    GroundMeshProbe mesh(bot);
    int const samples = std::max(1, static_cast<int>(std::ceil((end - from).length() * 2.0f)));
    bool const lineOfSight = map->isInLineOfSight(phase, start.x, start.y, start.z + lift.z, end.x, end.y, end.z + lift.z,
        LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing);
    auto const corridorFloor = lineOfSight ? std::nullopt : GroundMeshLine(mesh, start, landing, samples);
    if (!lineOfSight && !corridorFloor)
        return false;
    auto const floor = GroundFloorSupport(landing, [&](TrailStep const& p) -> std::optional<float>
    {
        float const height = mesh.Height(p.x, p.y, p.z + kGroundDropLandingFloorYd, 2.0f * kGroundDropLandingFloorYd);
        if (height > INVALID_HEIGHT && std::fabs(height - p.z) <= kGroundDropLandingFloorYd)
            return height;
        return std::nullopt;
    }, [&](TrailStep const& p) { return corridorFloor ? corridorFloor : mesh(p); });
    if (!floor)
        return false;

    float const horizontal = std::hypot(end.x - from.x, end.y - from.y);
    float firstUnsupported = 1.0f, lastUnsupported = 0.0f;
    for (int i = 0; i <= samples; ++i)
    {
        float const fraction = float(i) / samples;
        auto const point = from + (end - from) * fraction;
        LiquidData liquid{};
        float const z = i == samples ? std::min(point.z, *floor) : point.z;
        auto const status = map->GetLiquidStatus(phase, point.x, point.y, z, {}, &liquid);
        bool const magma = liquid.type_flags.HasFlag(map_liquidHeaderTypeFlags::Magma) &&
            TortoiseBots::run::liquid::PointRefused(static_cast<uint32>(status), liquid.level, z);
        if (magma ||
            TortoiseBots::h4::InExitTrigger(bot->GetMapId(), point.x, point.y, point.z, bot->GetCombatReach()))
            return false;
        if (lineOfSight && i < samples && !GroundFootFloor(mesh, {point.x, point.y, point.z}))
        {
            firstUnsupported = std::min(firstUnsupported, fraction);
            lastUnsupported = fraction;
            if (horizontal * (lastUnsupported - firstUnsupported) > kGroundDropMaxUnsupportedYd)
                return false;
        }
    }
    float const unsupported = horizontal * std::max(0.0f, lastUnsupported - firstUnsupported + 1.0f / samples);
    return GroundDropAllowed(start, landing, goal, unsupported, 0.0f, true, true, island);
}

inline bool GroundDropRoute(Player* bot, WorldObject const* target, Movement::PointsArray& points,
    bool pathReaches = false, bool island = false)
{
    if (points.size() < 2 || !GroundDropLine(bot, target, points.back(), island))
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
    float searchRange = std::numeric_limits<float>::max(), bool canDrop = false, bool requirePath = false)
{
    if (!requirePath && bot->IsWithinMeleeRange(target) && bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS))
        return true;
    if (!canWalk || bot->GetExactDist(target) > searchRange)
        return false;
    PathGenerator path(bot);
    if (!path.CalculatePath(target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()) ||
        path.GetPath().size() < 2)
        return false;
    auto const& points = path.GetPath();
    auto const& start = points.front();
    auto const& end = points.back();
    float const endGap = target->GetExactDist(end.x, end.y, end.z);
    if (path.GetPathType() == PATHFIND_NORMAL && endGap <= (requirePath ? 1.0f : bot->GetMeleeRange(target)) &&
        (!requirePath || bot->GetExactDist(start.x, start.y, start.z) <= 1.0f) &&
        GroundWalkBlockedAt(bot, nullptr, 1, points.size(), [&](int32 i) { return points[i]; }) == int32(points.size()))
        return true;
    return canDrop && GroundDropPathReaches(path.GetPathType(), endGap) && GroundDropLine(bot, target, end);
}

inline bool GroundSplineOnMapLink(Player* bot, std::vector<int32> const& links)
{
    auto const& move = *bot->movespline;
    return !move.Finalized() && std::binary_search(links.begin(), links.end(),
        move._currentSplineIdx() + 1 - move._Spline().first());
}

inline int32 GroundSplineBlockedAt(Player* bot, OwnerTrail const* trail, int32 first, int32 end,
    std::vector<int32> const& links = {})
{
    if (first >= end || GroundSplineOnMapLink(bot, links))
        return end;
    auto const& spline = bot->movespline->_Spline();
    auto const& point = spline.getPoint(first - 1);
    TrailStep const legStart{point.x, point.y, point.z};
    int32 const offset = spline.first();
    return offset + GroundWalkBlockedAt(bot, trail, first - offset, end - offset,
        [&](int32 i) { return spline.getPoint(i + offset); }, &legStart, links);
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

template <typename Point>
bool GroundTrailJoinNear(Point const& from, Point const& to)
{
    return std::fabs(from.z - to.z) <= 5.0f && std::hypot(to.x - from.x, to.y - from.y) <= 5.0f;
}

inline bool GroundTrailLineSupports(OwnerTrail const& trail, TrailStep const& p)
{
    for (std::size_t i = 1; i < trail.steps.size(); ++i)
    {
        auto const &a = trail.steps[i - 1], &b = trail.steps[i];
        float const dx = b.x - a.x, dy = b.y - a.y, lengthSquared = dx * dx + dy * dy;
        float const dot = (p.x - a.x) * dx + (p.y - a.y) * dy;
        float const t = lengthSquared > 0.0f ? std::clamp(dot / lengthSquared, 0.0f, 1.0f) : 0.0f;
        float const z = lengthSquared > 0.0f ? a.z + t * (b.z - a.z) :
            std::clamp(p.z, std::min(a.z, b.z), std::max(a.z, b.z));
        if (!b.jump && std::fabs(p.z - z) <= kGroundTrailHeightYd &&
            std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy)) <= 1.0f)
            return true;
    }
    return false;
}

template <typename Hazard>
bool GroundCrossingLineClear(Player* bot, G3D::Vector3 const& from, G3D::Vector3 const& to, Hazard hazard,
    bool checkedDrop = false, bool recorded = false, OwnerTrail const* trail = nullptr,
    GroundWalkFailure<TrailStep>* failure = nullptr, bool trailJoin = false, bool shortJoin = false)
{
    Map* const map = bot->GetMap();
    auto const& phase = bot->GetPhaseShift();
    auto const sees = [&](float height, VMAP::ModelIgnoreFlags ignore)
    {
        return map->isInLineOfSight(phase, from.x, from.y, from.z + height, to.x, to.y, to.z + height,
            LINEOFSIGHT_ALL_CHECKS, ignore);
    };
    auto const blocked = [&](char const* reason, G3D::Vector3 const& point)
    {
        if (failure)
            *failure = {{point.x, point.y, point.z}, 0.0f, reason};
        return false;
    };
    G3D::Vector3 const lift(0.0f, 0.0f, 1.0f);
    G3D::Vector3 door;
    if (!checkedDrop && FollowFindClosedDoorOnSegment(bot, from + lift, to + lift, door))
        return blocked("door", door);
    float const body = bot->GetCollisionHeight();
    bool const nearJoin = trailJoin && !recorded && GroundTrailJoinNear(from, to);
    bool const nearby = nearJoin && GroundTrailSupports(trail, {to.x, to.y, to.z});
    auto const ignore = (recorded && trail) || nearby ? VMAP::ModelIgnoreFlags::M2 : VMAP::ModelIgnoreFlags::Nothing;
    if (!checkedDrop && (recorded && trail ? !sees(0.5f, ignore) && !sees(body * 0.5f, ignore) && !sees(body, ignore) :
        !sees(0.5f, ignore) || !sees(body, ignore) || (nearby && !sees(0.05f, ignore))))
        return blocked(recorded ? "sight" : "join sight", to);
    float const drop = from.z - to.z;
    bool const trailLanding = nearby && GroundStopOnFoot(bot) && drop > 0.0f && (shortJoin ||
        (drop > kGroundTrailHeightYd && drop <= kTrailStepYd + 0.1f &&
            std::hypot(to.x - from.x, to.y - from.y) <= kTrailStepYd));
    if (shortJoin && !trailLanding)
        return blocked("join floor", to);
    GroundMeshProbe mesh(bot);
    float const lowest = to.z - 1.0f;
    int const samples = std::max(1, static_cast<int>(std::ceil((to - from).length())));
    bool previousUnsupported = false;
    for (int i = 0; i <= samples; ++i)
    {
        auto const p = from + (to - from) * (float(i) / samples);
        if (checkedDrop)
        {
            if (hazard(p))
                return false;
            continue;
        }
        float const ceiling = p.z + 0.1f;
        float floor = recorded ? p.z : trailLanding ? mesh.Height(p.x, p.y, ceiling, ceiling - lowest) :
            GroundCrossingFloor(bot, p.x, p.y, p.z);
        bool unsupported = false;
        if (trailLanding && (floor < lowest || floor > ceiling))
        {
            auto const meshFloor = mesh({p.x, p.y, (lowest + ceiling) * 0.5f}, (ceiling - lowest) * 0.5f);
            if (!meshFloor || *meshFloor < lowest || *meshFloor > ceiling)
                return blocked("join floor", p);
            floor = *meshFloor;
        }
        else if (!trailLanding && (floor <= INVALID_HEIGHT || std::fabs(floor - p.z) > 1.0f))
        {
            auto const meshFloor = trailJoin ? GroundFootFloor(mesh, {p.x, p.y, p.z}) : std::nullopt;
            if (!meshFloor && trailJoin && !recorded && trail)
                unsupported = (!nearJoin || std::hypot(p.x - from.x, p.y - from.y) > 1.0f) &&
                    !GroundTrailLineSupports(*trail, {p.x, p.y, p.z});
            else if (!meshFloor && !GroundTrailSupports(trail, {p.x, p.y, p.z}))
                return blocked("join floor", p);
            floor = meshFloor.value_or(p.z);
        }
        if (unsupported && previousUnsupported)
            return blocked("join floor", p);
        previousUnsupported = unsupported;
        float const z = std::min(floor, p.z);
        LiquidData liquid{};
        auto const status = map->GetLiquidStatus(phase, p.x, p.y, z, {}, &liquid);
        bool const dryRecordedFloor = recorded && trail && liquid.level <= z &&
            !TortoiseBots::run::liquid::InWaterBits(static_cast<uint32>(status)) &&
            !liquid.type_flags.HasFlag(map_liquidHeaderTypeFlags::Magma) &&
            !liquid.type_flags.HasFlag(map_liquidHeaderTypeFlags::Slime) &&
            !liquid.type_flags.HasFlag(map_liquidHeaderTypeFlags::DarkWater);
        if (!dryRecordedFloor && TortoiseBots::run::liquid::PointRefused(static_cast<uint32>(status), liquid.level, z))
            return blocked("liquid", p);
        if (hazard(p))
            return blocked("hazard", p);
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
    GroundMeshProbe mesh(bot);
    if (GroundFollowOnFoot(bot) && GroundFollowMoving(bot))
    {
        auto const& spline = bot->movespline->_Spline();
        int32 const first = std::max<int32>(spline.first(), bot->movespline->_currentSplineIdx());
        safe = LastGroundWalkPoint(GroundFollowPoint(bot), spline.first(), first + 1, [&](int32 i)
        {
            auto const& p = spline.getPoint(i);
            return TrailStep{p.x, p.y, p.z};
        }, [&](TrailStep const& p) { return GroundStopFloor(mesh, p.x, p.y, p.z); });
        if (!safe)
        {
            auto const& p = spline.getPoint(spline.first());
            TrailStep const start{p.x, p.y, p.z};
            if (auto const floor = GroundFootHeight(mesh, start))
                safe = TrailStep{start.x, start.y, *floor};
            else if (GroundStopMeshSupport(mesh, start))
                safe = start;
        }
    }
    stop();
    if (!safe)
        return false;
    auto const now = GroundFollowPoint(bot);
    auto const floor = GroundFootHeight(mesh, {now.x, now.y, std::max(now.z, safe->z)});
    if ((!floor || !GroundStopHeightInReach(now.z, *floor)) && GroundStopMeshSupport(mesh, now))
        return false;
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
    GroundMeshProbe mesh(bot);
    auto const floor = [&](TrailStep const& point) { return GroundStopFloor(mesh, point.x, point.y, point.z); };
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
            !GroundAnchorFloor(mesh, GroundFollowPoint(bot)))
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
