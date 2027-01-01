// R2, see host/bg/TbBgObjective.h. World thread only.
#include "host/bg/TbBgObjective.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <map>
#include <optional>
#include <vector>

#include "host/TbGameObjectUse.h"
#include "TbBotMgr.h"

#include "ai/playerbot/policy/bg/BgHumanLikePolicy.h"
#include "ai/playerbot/policy/bg/BgIds.h"
#include "ai/playerbot/policy/bg/BgLimits.h"
#include "ai/playerbot/policy/bg/BgObjectiveMove.h"
#include "ai/playerbot/policy/bg/BgWayOutPolicy.h"

#include "GameObject.h"
#include "GameObjectData.h"
#include "Map.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "MoveSplineInit.h"
#include "ObjectGuid.h"
#include "PathGenerator.h"
#include "Player.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "Timer.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
#include "PlayerbotAIStorage.h"
#include "runtime/WhyTrace.h"
#include "playerbot/strategy/values/PositionValue.h"
#endif

namespace TortoiseBots
{
namespace bg
{
namespace
{

// A walk record outlives the walk by a minute: one is written when this layer launches a walk, and a bot that leaves the match
// mid-walk leaves one record behind that the next tick of any bot reaps.
constexpr std::uint32_t kObjectiveStateStaleMs = 60000;

// The leash key BG2's target order reads (ai/playerbot/strategy/values/EnemyPlayerValue.cpp, PickInBattleground).
constexpr char const* kObjectiveKey = "bg objective";
constexpr std::uint32_t kBgBannerLock = 1479, kBgBannerOpenSpell = 21651;

// What starting a walk came to: the bot walks the route, it already stands at the point (a zero-length route is not launched,
// the core would stop whatever movement it has), or there is no route to the point for now.
enum class WalkStart : std::uint8_t
{
    Started = 0,
    Arrived,
    Refused,
    IdleRejected,
};

// The walk this layer launched, per bot. The spline id (the core gives every launch a new one) proves the bot's movement is
// still ours, and the target lets a tick keep the walk instead of computing its path again every second. A failed route is
// remembered so the next ticks back off instead of running the same path search once a second.
struct ObjectiveState
{
    std::uint32_t lastMs = 0;
    std::uint32_t splineId = 0;
    BgPoint target{};
    BgPoint failedTarget{};
    std::uint32_t failedAtMs = 0;
    std::pair<ObjectGuid, std::uint32_t> bannerRefusal;
    bool routeFailed = false;
    bool carrying = false;
    bool walkMidfield = false;
    bool holdReleased = false;
    BgPoint sample{};
    std::uint32_t stillSince = 0;
    std::uint32_t traceSince = 0;
    std::uint32_t pathType = 0;
    char const* pathResult = "none";
    std::uint32_t wayOutSplineId = 0;
    BgWayOutMemory wayOut;
    bool idleWalk = false;
    std::optional<BgPoint> idleCentre;
    std::optional<BgPoint> idleTarget;
    std::uint32_t idleCycle = 0;
    std::uint32_t idleAtMs = 0;
};

std::map<std::uint32_t, ObjectiveState>& ObjectiveStates()
{
    static std::map<std::uint32_t, ObjectiveState> states;
    return states;
}

// Point walks launched directly by a player/console order (.tb go), by bot guid -> order time. CarryHome leaves such a walk
// running instead of clearing it as a stale queued point; the marker is dropped once the point generator is gone.
std::map<std::uint32_t, std::uint32_t>& PlayerPointOrders()
{
    static std::map<std::uint32_t, std::uint32_t> orders;
    return orders;
}

bool PlayerPointOrderActive(Player* bot, MotionMaster* mm)
{
    std::map<std::uint32_t, std::uint32_t>& orders = PlayerPointOrders();
    auto itr = orders.find(bot->GetGUID().GetCounter());
    if (itr == orders.end())
        return false;
    if (mm && mm->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE)
        return true;
    orders.erase(itr);
    return false;
}

std::uint32_t g_lastStatePruneMs = 0;

void PruneObjectiveStates(std::uint32_t now)
{
    if (now == g_lastStatePruneMs)
        return;
    g_lastStatePruneMs = now;
    std::map<std::uint32_t, ObjectiveState>& states = ObjectiveStates();
    for (auto itr = states.begin(); itr != states.end();)
        itr = getMSTimeDiff(itr->second.lastMs, now) > kObjectiveStateStaleMs ? states.erase(itr) : std::next(itr);
}

// The engine stores the objective as the bot's own position entry; without the engine there is no context to write it to, and no
// leash to read it (the option-OFF build has no bot brain).
void WriteObjective(Player* bot, BgPoint const& point)
{
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
    PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(bot);
    if (!ai || !ai->GetAiObjectContext())
        return;
    ai::Value<ai::PositionMap&>* positionsValue = ai->GetAiObjectContext()->GetValue<ai::PositionMap&>("position");
    if (!positionsValue)
        return;
    ai::PositionMap& positions = positionsValue->Get();
    positions[kObjectiveKey].Set(point.x, point.y, point.z, bot->GetMapId());
#else
    (void)bot;
    (void)point;
#endif
}

float Distance2d(Player* bot, BgPoint const& point)
{
    float const dx = bot->GetPositionX() - point.x;
    float const dy = bot->GetPositionY() - point.y;
    return std::sqrt(dx * dx + dy * dy);
}

float Distance2d(BgPoint const& from, BgPoint const& to)
{
    float const dx = from.x - to.x;
    float const dy = from.y - to.y;
    return std::sqrt(dx * dx + dy * dy);
}

float Distance3d(Player* bot, BgPoint const& point)
{
    float const dx = bot->GetPositionX() - point.x;
    float const dy = bot->GetPositionY() - point.y;
    float const dz = bot->GetPositionZ() - point.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

bool IsObjectiveWalkActive(Player* bot, ObjectiveState const& state)
{
    return state.splineId != 0 && bot->movespline && bot->movespline->GetId() == state.splineId &&
        !bot->movespline->Finalized();
}

bool LineClear(Player* bot, G3D::Vector3 const& from, G3D::Vector3 const& to, float height)
{
    return bot->GetMap()->isInLineOfSight(bot->GetPhaseShift(), from.x, from.y, from.z + height,
        to.x, to.y, to.z + height, LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing);
}

bool SnapGround(Player* bot, G3D::Vector3& point, bool openTerrain)
{
    Map* const map = bot->GetMap();
    auto const& phase = bot->GetPhaseShift();
    float const probeZ = point.z + kBgOwnLineGroundYd;
    float const depth = 2 * kBgOwnLineGroundYd;
    float const floor = map->GetHeight(phase, point.x, point.y, probeZ, true, depth);
    if (floor <= INVALID_HEIGHT || std::fabs(floor - point.z) > kBgOwnLineGroundYd)
        return false;
    if (openTerrain)
    {
        float const terrain = map->GetHeight(phase, point.x, point.y, probeZ, false, depth);
        if (terrain <= INVALID_HEIGHT || std::fabs(floor - terrain) > kMoveSampleYd)
            return false;
    }
    point.z = floor;
    return true;
}

G3D::Vector3 SegmentPoint(G3D::Vector3 const& from, G3D::Vector3 const& to, float fraction)
{
    return { from.x + (to.x - from.x) * fraction, from.y + (to.y - from.y) * fraction,
        from.z + (to.z - from.z) * fraction };
}

bool GroundLine(Player* bot, G3D::Vector3 const& from, G3D::Vector3 const& to, bool openTerrain)
{
    float const length = std::sqrt((to - from).squaredLength());
    if (length > kBgOwnLineMaxSegmentYd || !LineClear(bot, from, to, kMoveSampleYd) ||
        !LineClear(bot, from, to, kBgBodyClearanceYd))
        return false;
    int const samples = 1 + int(length / kBgGroundProbeStepYd);
    for (int index = 0; index <= samples; ++index)
    {
        G3D::Vector3 point = SegmentPoint(from, to, float(index) / samples);
        float const segmentZ = point.z;
        if (!SnapGround(bot, point, openTerrain) || std::fabs(point.z - segmentZ) > kMoveSampleYd)
            return false;
    }
    return true;
}

bool OpenGroundLine(Player* bot, G3D::Vector3 const& from, G3D::Vector3 const& to)
{
    return GroundLine(bot, from, to, true);
}

void OffsetRoute(Player* bot, Movement::PointsArray& route, Movement::PointsArray const& originalRoute, float sideYd)
{
    G3D::Vector3 const start(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    G3D::Vector3 const& destination = route.back();
    for (std::size_t index = 1; index + 1 < route.size(); ++index)
    {
        G3D::Vector3 const& original = originalRoute[index];
        G3D::Vector3 const& previous = index == 1 ? start : route[index - 1];
        G3D::Vector3 const direction = originalRoute[index + 1] - originalRoute[index - 1];
        float const length = std::hypot(direction.x, direction.y);
        float const yardsToDestination = std::hypot(original.x - destination.x, original.y - destination.y);
        if (length <= kMoveSampleYd || yardsToDestination <= kAbDefendStandYd)
            continue;
        G3D::Vector3 candidate(original.x - direction.y / length * sideYd, original.y + direction.x / length * sideYd,
            original.z);
        if (std::hypot(candidate.x - destination.x, candidate.y - destination.y) > kAbDefendStandYd &&
            SnapGround(bot, candidate, true) && OpenGroundLine(bot, original, candidate) &&
            OpenGroundLine(bot, previous, candidate) && OpenGroundLine(bot, candidate, route[index + 1]))
            route[index] = candidate;
    }
}

bool SeesIdleFlag(Player* bot, G3D::Vector3 const& point, BgPoint const& flag)
{
    return std::hypot(point.x - flag.x, point.y - flag.y) <= kBgIdleLimitYd &&
        LineClear(bot, point, { flag.x, flag.y, flag.z }, kBgBodyClearanceYd);
}

bool IdleSpot(Player* bot, G3D::Vector3 const& point, BgPoint const& flag)
{
    // Check both axes so a waypoint in a narrow opening is not used as a standing spot.
    return SeesIdleFlag(bot, point, flag) &&
        GroundLine(bot, point, { point.x + kBgIdleClearanceYd, point.y, point.z }, false) &&
        GroundLine(bot, point, { point.x - kBgIdleClearanceYd, point.y, point.z }, false) &&
        GroundLine(bot, point, { point.x, point.y + kBgIdleClearanceYd, point.z }, false) &&
        GroundLine(bot, point, { point.x, point.y - kBgIdleClearanceYd, point.z }, false);
}

bool IdleRoute(Player* bot, Movement::PointsArray const& route, BgPoint const& flag)
{
    if (!IdleSpot(bot, route.back(), flag))
        return false;
    // The trip to the post can start anywhere. Local idle walks must keep the flag in view from start to finish.
    G3D::Vector3 const start(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    if (std::hypot(start.x - flag.x, start.y - flag.y) > kBgIdleLimitYd)
        return true;
    if (!SeesIdleFlag(bot, start, flag))
        return false;
    for (std::size_t index = 1; index < route.size(); ++index)
    {
        G3D::Vector3 const& from = index == 1 ? start : route[index - 1];
        G3D::Vector3 const& to = route[index];
        if (!SeesIdleFlag(bot, to, flag) || !GroundLine(bot, from, to, false))
            return false;
        int const samples = 1 + int(std::hypot(to.x - from.x, to.y - from.y) / kBgGroundProbeStepYd);
        for (int sample = 1; sample < samples; ++sample)
            if (!SeesIdleFlag(bot, SegmentPoint(from, to, float(sample) / samples), flag))
                return false;
    }
    return true;
}

std::optional<BgPoint> IdleTarget(Player* bot, BgObjectiveStep const& step, std::uint32_t now)
{
    std::uint32_t const guid = bot->GetGUID().GetCounter();
    ObjectiveState& state = ObjectiveStates()[guid];
    state.lastMs = now;
    bool const newPost = !state.idleCentre || Distance2d(*state.idleCentre, step.idleCentre) > kMoveSampleYd;
    if (newPost || now - state.idleAtMs >= BgHumanIdleWait(guid, state.idleCycle))
    {
        state.idleCentre = step.idleCentre;
        state.idleAtMs = now;
        state.idleCycle = newPost ? 0 : state.idleCycle + 1;
        G3D::Vector3 candidate;
        BgHumanStep(step.idleCentre.x, step.idleCentre.y, step.idleCentre.z, guid, state.idleCycle,
            candidate.x, candidate.y, candidate.z);
        state.idleTarget.reset();
        if (SnapGround(bot, candidate, false) && IdleSpot(bot, candidate, step.idleCentre))
            state.idleTarget = BgPoint{ candidate.x, candidate.y, candidate.z };
    }
    return state.idleTarget;
}

bool IsWayOutActive(Player* bot, ObjectiveState const& state)
{
    return state.wayOutSplineId != 0 && bot->movespline && bot->movespline->GetId() == state.wayOutSplineId &&
        !bot->movespline->Finalized();
}

ObjectiveState* FindObjectiveState(Player* bot)
{
    std::map<std::uint32_t, ObjectiveState>& states = ObjectiveStates();
    auto found = states.find(bot->GetGUID().GetCounter());
    return found == states.end() ? nullptr : &found->second;
}

// Stops a spline while the record still names it and it is still running, so another layer's movement is never stopped.
void StopOwnedSpline(Player* bot, std::uint32_t& splineId)
{
    if (!splineId)
        return;
    if (bot->movespline && bot->movespline->GetId() == splineId && !bot->movespline->Finalized())
        bot->StopMoving();
    splineId = 0;
}

void StopObjectiveSpline(Player* bot, ObjectiveState& state)
{
    StopOwnedSpline(bot, state.splineId);
    state.idleWalk = false;
}

// Stops the objective walk and any active way-out step while either record still names the running spline.
void StopObjectiveWalk(Player* bot, ObjectiveState& state)
{
    StopObjectiveSpline(bot, state);
    StopOwnedSpline(bot, state.wayOutSplineId);
}

void ClearObjectiveMove(Player* bot)
{
    if (!bot)
        return;
    std::map<std::uint32_t, ObjectiveState>& states = ObjectiveStates();
    auto found = states.find(bot->GetGUID().GetCounter());
    if (found == states.end())
        return;
    StopObjectiveWalk(bot, found->second);
    states.erase(found);
}

// Drops the "bg objective" position BG2's target order reads (ai/playerbot/strategy/values/EnemyPlayerValue.cpp,
// PickInBattleground).
void ClearLeash(Player* bot)
{
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
    if (!bot)
        return;
    PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(bot);
    if (!ai || !ai->GetAiObjectContext())
        return;
    ai::Value<ai::PositionMap&>* positionsValue = ai->GetAiObjectContext()->GetValue<ai::PositionMap&>("position");
    if (!positionsValue)
        return;
    ai::PositionMap& positions = positionsValue->Get();
    auto found = positions.find(kObjectiveKey);
    if (found != positions.end())
        found->second.Reset();
#else
    (void)bot;
#endif
}

bool RouteBackedOff(ObjectiveState const& state, BgPoint const& target, std::uint32_t now)
{
    return state.routeFailed && Distance2d(state.failedTarget, target) <= kAvObjectiveMoveYd &&
        getMSTimeDiff(state.failedAtMs, now) < kAvObjectiveRouteRetryMs;
}

bool CarrierHoldReleased(ObjectiveState& state, std::uint32_t now)
{
    if (!state.holdReleased && state.routeFailed && getMSTimeDiff(state.stillSince, now) >= kWsgCarrierRouteReleaseMs)
        state.holdReleased = true;
    return state.holdReleased;
}

// Crowd control and an active charge/intercept own the body's movement: the core does not check a raw spline against a stun,
// a root, a fear, a confusion or a charge (which runs a highest-priority point generator holding UNIT_STATE_CHARGING /
// UNIT_STATE_CANNOT_AUTOATTACK), so a walk launched now would slide the bot through the control or strand the charge state.
bool CrowdControlled(Player* bot)
{
    return bot->HasUnitState(UNIT_STATE_CONTROLLED | UNIT_STATE_ROOT | UNIT_STATE_CHARGING) ||
        bot->IsCharmed() || bot->isPossessed();
}

bool OpenBanner(Player* bot, GameObject* target, std::uint32_t now)
{
    // Every hit breaks the cast: a bot in a fight ends the fight first.
    if (bot->IsInCombat() || bot->IsNonMeleeSpellCast(false, false, true) ||
        !bot->GetGameObjectIfCanInteractWith(target->GetGUID()))
        return false;
    ObjectiveState& state = ObjectiveStates()[bot->GetGUID().GetCounter()];
    if (state.bannerRefusal.first == target->GetGUID() && getMSTimeDiff(state.bannerRefusal.second, now) < 5000)
        return false;
    bot->StopMoving();
    bot->RemoveAurasByType(SPELL_AURA_MOUNTED);
    if (bot->CastSpell(target, kBgBannerOpenSpell, CastSpellExtraArgs(TRIGGERED_NONE)) != SPELL_CAST_OK)
    {
        state.bannerRefusal = { target->GetGUID(), now };
        state.lastMs = now;
        return false;
    }
    bot->GetMotionMaster()->Clear(MOTION_PRIORITY_NORMAL);
    bot->AttackStop();
    bot->InterruptSpell(CURRENT_AUTOREPEAT_SPELL);
    return true;
}

bool ShouldStartObjectiveMove(Player* bot, BgPoint const& target, bool crowdControlled, bool allowOverPoint, std::uint32_t now)
{
    MotionMaster* mm = bot->GetMotionMaster();
    if (!mm || crowdControlled)
        return false;
    // A point walk from another layer (the bot's own AI) is the bot's current business; the AV walk is not started over it.
    if (!allowOverPoint && mm->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE)
        return false;
    ObjectiveState* state = FindObjectiveState(bot);
    if (!state)
        return true;
    state->lastMs = now;
    if (RouteBackedOff(*state, target, now))
        return false;
    if (!IsObjectiveWalkActive(bot, *state))
        return true;
    return BgObjectiveMoved(Distance2d(state->target, target));
}

// There is no walk to this objective for now: remember the failure so the next ticks back off instead of running the same path
// search once a second. A walk this layer started to another point is still the bot's way to an objective it can reach, so it
// keeps that walk and its leash. A walk to this point belonged to the objective this step replaces: it is stopped while the
// record still names the spline, and the leash goes.
void RefuseObjectiveMove(Player* bot, ObjectiveState& state, BgPoint const& target, std::uint32_t now)
{
    if (BgStepKeepsObjectiveWalk(IsObjectiveWalkActive(bot, state), state.target, target))
        WriteObjective(bot, state.target);
    else
    {
        StopObjectiveWalk(bot, state);
        ClearLeash(bot);
    }
    state.routeFailed = true;
    state.failedTarget = target;
    state.failedAtMs = now;
}

// Launches the walk only on a route the core's path search completed on the terrain. A point move's own path fallback is a
// direct line (PointMovementGenerator::Initialize), so an unreachable banner or a missing navmesh tile would send the bot
// through a tower wall; this walk leaves the bot standing instead.
WalkStart StartObjectiveMove(Player* bot, BgPoint const& target, bool movesInCombat, bool midfield, std::uint32_t now,
    bool ownLine, BgPoint const* idleCentre = nullptr)
{
    ObjectiveState& state = ObjectiveStates()[bot->GetGUID().GetCounter()];
    state.lastMs = now;

    PathGenerator path(bot);
    bool const calculated = path.CalculatePath(target.x, target.y, target.z, false);
    state.pathType = static_cast<std::uint32_t>(path.GetPathType());
    bool const routed = calculated && path.GetPathType() == PATHFIND_NORMAL;
    if (!routed)
    {
        if (idleCentre)
            return WalkStart::IdleRejected;
        state.pathResult = "no-complete-path";
        RefuseObjectiveMove(bot, state, target, now);
        return WalkStart::Refused;
    }

    Movement::PointsArray const& originalRoute = path.GetPath();
    Movement::PointsArray offsetRoute;
    if (ownLine && !idleCentre && originalRoute.size() > 2)
    {
        std::uint32_t const trip = std::uint32_t(std::int32_t(target.x)) ^ (std::uint32_t(std::int32_t(target.y)) << 16);
        offsetRoute = originalRoute;
        OffsetRoute(bot, offsetRoute, originalRoute, BgHumanOwnLineYd(bot->GetGUID().GetCounter(), trip));
    }
    Movement::PointsArray const& route = offsetRoute.empty() ? originalRoute : offsetRoute;
    // A route that ends where it starts is not a walk: launching it would make the core end the spline the bot is on, which may
    // be another layer's movement (the search rounds the destination to the nearest point on its polygon). Far from the target,
    // a collapsed zero-length route is a failed path rather than an arrival, so backoff and the 10 s release still run.
    if (route.size() < 2 || (route.back() - route.front()).squaredLength() <= kMoveSampleYd * kMoveSampleYd)
    {
        if (idleCentre)
            return WalkStart::IdleRejected;
        if (Distance3d(bot, target) <= kAvObjectiveMoveYd)
        {
            state.pathResult = "zero-length";
            return WalkStart::Arrived;
        }
        state.pathResult = "collapsed";
        RefuseObjectiveMove(bot, state, target, now);
        return WalkStart::Refused;
    }
    if (idleCentre && !IdleRoute(bot, route, *idleCentre))
        return WalkStart::IdleRejected;

    // A combat walk starts over the engine's normal movement: a chase generator left active would re-launch its spline and cancel
    // this route on its next update. Only the normal priority goes: fear, confusion and the other highest-priority generators
    // keep their hold on the body, and the walk never starts under them anyway.
    if (movesInCombat)
        if (MotionMaster* mm = bot->GetMotionMaster())
            if (bot->IsInCombat() || mm->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE ||
                mm->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE)
                mm->Clear(MOTION_PRIORITY_NORMAL);

    Movement::MoveSplineInit init(bot);
    init.MovebyPath(route);
    if (!init.Launch())
    {
        if (idleCentre)
            return WalkStart::IdleRejected;
        state.pathResult = "launch-failed";
        // The core refused the route it just searched (an empty or invalid path): like no route at all, and never recorded as
        // this layer's walk, or a later cancel would stop whatever movement the bot has by then.
        RefuseObjectiveMove(bot, state, target, now);
        return WalkStart::Refused;
    }
    state.routeFailed = false;
    state.holdReleased = false;
    state.walkMidfield = midfield;
    state.target = target;
    state.idleWalk = idleCentre != nullptr;
    state.pathResult = "launched";
    state.splineId = bot->movespline ? bot->movespline->GetId() : 0;
    return state.splineId != 0 ? WalkStart::Started : WalkStart::Refused;
}

} // namespace

namespace
{

// The nearest ready game object among `entries` around the bot that `accept` takes. A banner mid-use is not used again: its spawn
// event is between states and the core would refuse the click anyway.
template <typename Accept>
GameObject* NearestReadyGameObject(Player* bot, std::uint32_t const* entries, std::size_t count, float searchYd, Accept accept)
{
    GameObject* nearest = nullptr;
    float nearestYd = 0;
    std::vector<GameObject*> reachable;
    for (std::size_t i = 0; i < count; ++i)
    {
        reachable.clear();
        bot->GetGameObjectListWithEntryInGrid(reachable, entries[i], searchYd);
        for (GameObject* object : reachable)
        {
            if (!object || !accept(object))
                continue;
            if (object->GetGoState() != GO_STATE_READY || object->getLootState() != GO_READY)
                continue;
            float const yd = bot->GetExactDist(object->GetPositionX(), object->GetPositionY(), object->GetPositionZ());
            if (!nearest || yd < nearestYd)
            {
                nearest = object;
                nearestYd = yd;
            }
        }
    }
    return nearest;
}

} // namespace

GameObject* NearestNodeBanner(Player* bot, std::int32_t node)
{
    if (!bot || !bot->IsInWorld() || node < 0 || node >= std::int32_t(kAvNodeCount))
        return nullptr;

    return NearestReadyGameObject(bot, kAvBanners, std::size(kAvBanners), kAvBannerSearchYd,
        [node](GameObject* banner)
        {
            if (!banner->GetGameObjectData() || !banner->GetGameObjectData()->spawnGroupData)
                return false;
            return AvNodeOfSpawnGroup(banner->GetGameObjectData()->spawnGroupData->groupId) == node;
        });
}

GameObject* NearestAbNodeBanner(Player* bot, std::int32_t node)
{
    if (!bot || !bot->IsInWorld() || node < 0 || node >= std::int32_t(kAbNodeBannerCount))
        return nullptr;
    BgMapInfo const* map = BgMapByMapId(kAbMapId);
    if (!map || map->kind != BgMapKind::Ab)
        return nullptr;

    BgPoint const& centre = map->nodes[std::size_t(node)];
    std::uint32_t entries[kAbNodeBannerCount + 4];
    for (std::size_t i = 0; i < std::size(kAbNodeBanners); ++i)
        entries[i] = kAbNodeBanners[i];
    for (std::size_t i = 0; i < std::size(kAbOtherBanners); ++i)
        entries[std::size(kAbNodeBanners) + i] = kAbOtherBanners[i];

    // The neutral banner names its own node by entry; the faction and contested banners are shared entries and are the node's
    // by standing where the core's GetNodeForBanner looks (within kAbBannerMatchYd of the neutral point).
    return NearestReadyGameObject(bot, entries, std::size(entries), kBgClickSearchYd,
        [node, &centre](GameObject* banner)
        {
            if (banner->GetEntry() == kAbNodeBanners[std::size_t(node)])
                return true;
            BgPoint at;
            at.x = banner->GetPositionX();
            at.y = banner->GetPositionY();
            at.z = banner->GetPositionZ();
            return Distance2d(at, centre) <= kAbBannerMatchYd;
        });
}

GameObject* NearestGameObjectEntry(Player* bot, std::uint32_t entry, float searchYd)
{
    if (!bot || !bot->IsInWorld() || entry == 0 || searchYd <= 0)
        return nullptr;
    std::uint32_t const one = entry;
    return NearestReadyGameObject(bot, &one, 1, searchYd, [](GameObject*) { return true; });
}

void PauseBgObjectiveWalk(Player* bot)
{
    if (ObjectiveState* state = FindObjectiveState(bot))
        StopObjectiveWalk(bot, *state);
}

bool BgObjectiveWalkHolds(Player* bot)
{
    if (!bot || bot->GetMapId() != kWsgMapId || !bot->InBattleground() || !bot->IsInWorld() || !bot->IsAlive())
        return false;
    ObjectiveState* state = FindObjectiveState(bot);
    return state && state->carrying && !CrowdControlled(bot) && !CarrierHoldReleased(*state, getMSTime()) &&
        (bot->HasAura(kWsgCarrierAuraWarsong) || bot->HasAura(kWsgCarrierAuraSilverwing)) &&
        BotMgr::Instance().IsFreeBot(bot->GetGUID());
}

bool BgCarrierPlayerOrderActive(Player* bot)
{
    if (!bot || bot->GetMapId() != kWsgMapId || !bot->InBattleground() || !bot->IsInWorld() || !bot->IsAlive() ||
        !BotMgr::Instance().IsFreeBot(bot->GetGUID()) ||
        (!bot->HasAura(kWsgCarrierAuraWarsong) && !bot->HasAura(kWsgCarrierAuraSilverwing)))
        return false;
    ObjectiveState* state = FindObjectiveState(bot);
    return state && state->carrying && CarrierHoldReleased(*state, getMSTime()) &&
        PlayerPointOrderActive(bot, bot->GetMotionMaster());
}

bool BgCarrierWalkActive(Player* bot)
{
    if (!BgObjectiveWalkHolds(bot))
        return false;
    return IsObjectiveWalkActive(bot, *FindObjectiveState(bot));
}

void ClearBgObjective(Player* bot)
{
    ClearObjectiveMove(bot);
    ClearLeash(bot);
    if (bot)
        PlayerPointOrders().erase(bot->GetGUID().GetCounter());
}

void NoteBgObjectivePlayerOrder(Player* bot)
{
    if (bot)
        PlayerPointOrders()[bot->GetGUID().GetCounter()] = getMSTime();
}

bool BgObjectiveCastHolds(Player* bot)
{
    Spell const* cast = bot->InBattleground() ? bot->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    if (!cast || cast->GetSpellInfo()->Id != kBgBannerOpenSpell || !bot->IsNonMeleeSpellCast(false, false, true))
        return false;
    GameObject const* target = bot->GetMap()->GetGameObject(cast->m_targets.GetGOTargetGUID());
    if (target && target->IsInWorld() && target->isSpawned() && !target->HasFlag(GO_FLAG_NOT_SELECTABLE))
        return true;
    bot->InterruptSpell(CURRENT_GENERIC_SPELL);
    return false;
}

namespace
{

std::uint32_t g_lastWayOutProbeMs = 0;
bool g_haveWayOutProbe = false;

bool WayOutProbeTurn(std::uint32_t now)
{
    if (g_haveWayOutProbe && getMSTimeDiff(g_lastWayOutProbeMs, now) < kBgWayOutProbeGapMs)
        return false;
    g_haveWayOutProbe = true;
    g_lastWayOutProbeMs = now;
    return true;
}

bool WayOutGroundAt(Player* bot, Map* map, float x, float y, float refZ, float& outZ)
{
    if (!bot || !map)
        return false;
    float const groundZ = map->GetHeight(bot->GetPhaseShift(), x, y, refZ + kBgWayOutProbeUpYd, true,
        kBgWayOutProbeUpYd + kBgWayOutMaxHeightYd);
    if (!std::isfinite(groundZ) || groundZ <= INVALID_HEIGHT)
        return false;
    if (std::fabs(groundZ - refZ) > kBgWayOutMaxHeightYd)
        return false;
    if (map->IsInWater(bot->GetPhaseShift(), x, y, groundZ))
        return false;
    outZ = groundZ;
    return true;
}

bool WayOutStraightClear(Player* bot, Map* map, BgPoint const& from, BgPoint const& to)
{
    if (!bot->IsWithinLOS(to.x, to.y, to.z))
        return false;
    for (int step = 1; step < 4; ++step)
    {
        float const t = float(step) / float(4);
        float const x = from.x + (to.x - from.x) * t;
        float const y = from.y + (to.y - from.y) * t;
        float const z = from.z + (to.z - from.z) * t;
        float ground = 0;
        if (!WayOutGroundAt(bot, map, x, y, z, ground))
            return false;
    }
    return true;
}

bool WayOutCompletePath(Player* bot, BgPoint const& to, Movement::PointsArray& out)
{
    PathGenerator path(bot);
    if (!path.CalculatePath(to.x, to.y, to.z, false) || path.GetPathType() != PATHFIND_NORMAL)
        return false;
    Movement::PointsArray const& points = path.GetPath();
    if (points.size() < 2 || (points.back() - points.front()).squaredLength() <= kMoveSampleYd * kMoveSampleYd)
        return false;
    out = points;
    return true;
}

bool WayOutOrderRouteComplete(Player* bot, BgPoint const& from, BgPoint const& order)
{
    PathGenerator path(bot);
    bool const calculated = path.CalculatePath(from.x, from.y, from.z, order.x, order.y, order.z, false);
    return calculated && path.GetPathType() == PATHFIND_NORMAL;
}

void TryWayOut(Player* bot, ObjectiveState& state, BgPoint const& order)
{
    Map* map = bot->GetMap();
    if (!map)
        return;
    BgPoint const from = { bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ() };
    BgWayOutPoint const orderPoint = { order.x, order.y, order.z };
    auto const ring = BgWayOutRing({ from.x, from.y, from.z }, orderPoint);
    std::array<BgWayOutCandidate, kBgWayOutDirections> candidates{};
    std::array<Movement::PointsArray, kBgWayOutDirections> routes{};
    std::array<bool, kBgWayOutDirections> direct{};
    for (std::size_t i = 0; i < ring.size(); ++i)
    {
        BgWayOutCandidate& candidate = candidates[i];
        candidate.ring = ring[i];
        float ground = 0;
        if (!WayOutGroundAt(bot, map, candidate.ring.point.x, candidate.ring.point.y, from.z, ground))
            continue;
        candidate.groundOk = true;
        candidate.ring.point.z = ground;
        BgPoint const point = { candidate.ring.point.x, candidate.ring.point.y, ground };
        if (!bot->IsWithinLOS(point.x, point.y, point.z))
            continue;
        candidate.lineOk = true;
        Movement::PointsArray pathPoints;
        bool const complete = WayOutCompletePath(bot, point, pathPoints);
        bool const straight = !complete && WayOutStraightClear(bot, map, from, point);
        if (!complete && !straight)
            continue;
        candidate.reachable = true;
        direct[i] = !complete;
        if (complete)
            routes[i] = std::move(pathPoints);
        candidate.orderRoute = WayOutOrderRouteComplete(bot, point, order);
        if (candidate.orderRoute)
            break;
    }
    int const chosen = BgWayOutPick(candidates);
    if (chosen < 0)
        return;
    BgWayOutPoint const chosenPoint = candidates[std::size_t(chosen)].ring.point;
    BgPoint const to = { chosenPoint.x, chosenPoint.y, chosenPoint.z };
    Movement::PointsArray route;
    if (direct[std::size_t(chosen)])
        route = { { from.x, from.y, from.z }, { to.x, to.y, to.z } };
    else
        route = routes[std::size_t(chosen)];
    if (route.size() < 2)
        return;
    Movement::MoveSplineInit init(bot);
    init.MovebyPath(route);
    if (!init.Launch())
        return;
    state.wayOutSplineId = bot->movespline ? bot->movespline->GetId() : 0;
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
    if (WhyTraceService::Instance().Active())
    {
        PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(bot);
        if (ai && WhyTraceService::Instance().Traces(ai))
        {
            char line[192];
            std::snprintf(line, sizeof(line), "from=(%.1f, %.1f, %.1f) to=(%.1f, %.1f, %.1f) try=%u",
                from.x, from.y, from.z, to.x, to.y, to.z, unsigned(state.wayOut.tries));
            WhyTraceService::Instance().Note(ai, "wsg-wayout", line);
        }
    }
#endif
}

} // namespace

bool ApplyBgObjective(Player* bot, BgObjectiveStep const& step)
{
    if (step.result)
        *step.result = BgObjectiveResult{};
    if (!bot || !bot->IsInWorld() || !bot->IsAlive())
    {
        if (bot && (!bot->IsInWorld() || !bot->IsAlive()))
            if (ObjectiveState* state = FindObjectiveState(bot))
                StopOwnedSpline(bot, state->wayOutSplineId);
        return false;
    }
    if (BgObjectiveCastHolds(bot))
        return false;

    std::uint32_t const now = getMSTime();
    PruneObjectiveStates(now);

    bool acted = false;
    bool objectiveRouteGood = false;
    BgPoint moveTarget = step.point;
    bool approachBanner = false;
    bool const playerWalk = PlayerPointOrderActive(bot, bot->GetMotionMaster());

    // A bot under crowd control can only fight where it stands: no walk starts under it, and one this layer already had is
    // dropped so it never holds the engine's chase off the bot.
    bool const crowdControlled = CrowdControlled(bot);
    bool const humanLike = step.humanLike && BgHumanLikeMap(bot->GetMapId()) && !playerWalk &&
        !step.movesInCombat && !step.midfield && !step.orderHolds && !step.deferWalk;
    bool const idle = humanLike && step.idle && step.click.kind == BgClickKind::None &&
        !crowdControlled && !bot->IsInCombat();
    if (ObjectiveState* walk = FindObjectiveState(bot); walk && walk->idleCentre)
    {
        if (!idle || Distance2d(*walk->idleCentre, step.idleCentre) > kMoveSampleYd)
        {
            if (walk->idleWalk)
                StopObjectiveSpline(bot, *walk);
            walk->idleCentre.reset();
            walk->idleTarget.reset();
        }
    }
    if (idle)
    {
        std::optional<BgPoint> const target = IdleTarget(bot, step, now);
        if (target && Distance3d(bot, *target) > kMoveSampleYd)
        {
            if (!ShouldStartObjectiveMove(bot, *target, crowdControlled, false, now))
                return false;
            WalkStart const started = StartObjectiveMove(bot, *target, false, false, now, false, &step.idleCentre);
            if (started == WalkStart::Started)
            {
                WriteObjective(bot, step.idleCentre);
                if (step.result)
                    step.result->acted = true;
                return true;
            }
            FindObjectiveState(bot)->idleTarget.reset();
        }
        ObjectiveState* walk = FindObjectiveState(bot);
        if (walk->idleWalk && IsObjectiveWalkActive(bot, *walk))
            return false;
        G3D::Vector3 const position(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        if (IdleSpot(bot, position, step.idleCentre))
        {
            StopObjectiveSpline(bot, *walk);
            WriteObjective(bot, step.idleCentre);
            float const facing = std::atan2(step.enemyStart.y - position.y, step.enemyStart.x - position.x);
            if ((!bot->movespline || bot->movespline->Finalized()) &&
                std::fabs(std::remainder(facing - bot->GetOrientation(), kBgIdleTurnRad)) > kBgIdleFacingToleranceRad)
                bot->SetFacingTo(facing);
            return false;
        }
    }

    // CarryHome owns movement even while waiting for our flag or retrying a route.
    // Drop the previous order before a failed search can preserve its unrelated walk.
    bool const carrying = step.movesInCombat && bot->GetMapId() == kWsgMapId;
    ObjectiveState* previous = FindObjectiveState(bot);
    if (previous && previous->carrying != carrying)
        ClearObjectiveMove(bot);
    if (carrying)
    {
        ObjectiveState& home = ObjectiveStates()[bot->GetGUID().GetCounter()];
        home.lastMs = now;
        // Latch an elapsed 10 s release before a newly launched escape walk's motion resets stillSince.
        if (home.carrying && !crowdControlled)
            CarrierHoldReleased(home, now);
        if (!home.carrying || Distance3d(bot, home.sample) > kMoveSampleYd)
        {
            home.sample = {bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
            home.stillSince = now;
            home.traceSince = now;
        }
        home.carrying = true;
        if (Distance3d(bot, step.point) <= kAvObjectiveMoveYd)
        {
            home.routeFailed = false;
            home.holdReleased = false;
            objectiveRouteGood = true;
        }
        if (crowdControlled || !home.routeFailed)
            home.stillSince = now;
        else
            CarrierHoldReleased(home, now);
        MotionMaster* mm = bot->GetMotionMaster();
        if (!crowdControlled && mm && !home.holdReleased && !playerWalk)
        {
            // A queued point can survive the pickup or replace our spline between ticks.
            if (mm->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE ||
                mm->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE)
                mm->Clear(MOTION_PRIORITY_NORMAL);
            if (!IsObjectiveWalkActive(bot, home) && bot->movespline && !bot->movespline->Finalized() &&
                mm->GetCurrentMovementGeneratorType() == IDLE_MOTION_TYPE)
                bot->StopMoving();
        }
    }

    if (step.click.kind != BgClickKind::None)
    {
        GameObject* target = nullptr;
        switch (step.click.kind)
        {
            case BgClickKind::AvNode: target = NearestNodeBanner(bot, step.click.node); break;
            case BgClickKind::AbNode: target = NearestAbNodeBanner(bot, step.click.node); break;
            case BgClickKind::Entry: target = NearestGameObjectEntry(bot, step.click.entry, step.click.searchYd); break;
            default: break;
        }

        bool const nearPoint = Distance2d(bot, step.point) <= kAvClickYd;
        if (target)
        {
            bool const locked = target->GetGOInfo()->GetLockId() == kBgBannerLock;
            bool const blocked = locked && (!bot->CanUseBattlegroundObject(target) || target->HasFlag(GO_FLAG_NOT_SELECTABLE) ||
                !target->IsInWorld() || !target->isSpawned());
            if (!blocked && (locked ? !crowdControlled && OpenBanner(bot, target, now) : tbhost::UseGameObject(bot, target)))
            {
                ClearObjectiveMove(bot);
                WriteObjective(bot, step.point);
                if (step.result)
                {
                    step.result->acted = true;
                    step.result->atNode = true;
                    step.result->clickSent = true;
                }
                return true;
            }
            // The core checks interaction against the live object, which can sit slightly offset from the static node point.
            moveTarget = { target->GetPositionX(), target->GetPositionY(), target->GetPositionZ() };
            approachBanner = true;
            if (step.result)
            {
                step.result->atNode = nearPoint ||
                    bot->GetExactDist(target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()) <= kAvClickYd;
            }
            if (blocked)
                return false;
        }
        else if (step.result)
        {
            step.result->atNode = nearPoint;
        }
    }

    if (ObjectiveState* state = FindObjectiveState(bot))
    {
        BgWayOutPoint const orderPoint = { moveTarget.x, moveTarget.y, moveTarget.z };
        bool const sameOrder = state->wayOut.hasOrder &&
            !BgObjectiveMoved(BgWayOutDistance2d(state->wayOut.order, orderPoint));
        if ((!sameOrder || step.orderHolds || step.deferWalk) && IsWayOutActive(bot, *state))
            StopOwnedSpline(bot, state->wayOutSplineId);
    }
    if (ObjectiveState* held = crowdControlled ? FindObjectiveState(bot) : nullptr)
        StopObjectiveWalk(bot, *held);
    // A WSG bot that changes to the midfield order stops the walk this layer launched for another plan before either refusal
    // path. A same-plan retarget, such as a chase moving to a new carrier point, leaves its walk alone.
    if (step.midfield)
        if (ObjectiveState* changed = FindObjectiveState(bot))
            if (!changed->walkMidfield && IsObjectiveWalkActive(bot, *changed))
                StopObjectiveWalk(bot, *changed);
    // Nothing to walk when the bot already stands at the point: a route of zero length would only make the core stop whatever
    // movement the bot has.
    bool const atTarget = Distance3d(bot, moveTarget) <= kMoveSampleYd;
    bool const wantsMove = !step.deferWalk && BgStepWantsMove(atTarget, bot->IsInCombat(), step.movesInCombat, approachBanner,
        Distance3d(bot, moveTarget));
    ObjectiveState const* state = FindObjectiveState(bot);
    bool const refused = wantsMove && state && RouteBackedOff(*state, moveTarget, now);

    // The leash is the step's point only while the layer has a walk to it or the bot already stands there: a target with no
    // walkable route keeps none, and a walk to another point keeps its own leash.
    if (refused)
    {
        // A backed-off target does not take a walk to another point away either: that walk is the way to an objective the bot can
        // reach, and the selector takes that objective again on the next tick.
        if (state && BgStepKeepsObjectiveWalk(IsObjectiveWalkActive(bot, *state), state->target, moveTarget))
            WriteObjective(bot, state->target);
        else
        {
            if (ObjectiveState* refusedState = FindObjectiveState(bot))
            {
                if (IsWayOutActive(bot, *refusedState))
                    StopObjectiveSpline(bot, *refusedState);
                else
                    StopObjectiveWalk(bot, *refusedState);
            }
            ClearLeash(bot);
        }
    }
    else
        WriteObjective(bot, step.point);

    bool routeRefused = refused;
    // One walk at a time: a bot already walking to the same objective keeps its path, unrelated movement stays, and a rejected
    // banner interaction approaches the live banner until the core accepts it.
    if (wantsMove && !refused && !playerWalk && ShouldStartObjectiveMove(bot, moveTarget, crowdControlled, carrying, now))
    {
        WalkStart const started = StartObjectiveMove(bot, moveTarget, step.movesInCombat, step.midfield, now, humanLike);
        acted = started == WalkStart::Started;
        routeRefused = started == WalkStart::Refused;
        objectiveRouteGood = started == WalkStart::Started || started == WalkStart::Arrived;
        if (started == WalkStart::Arrived)
            if (ObjectiveState* arrived = FindObjectiveState(bot))
            {
                arrived->routeFailed = false;
                arrived->holdReleased = false;
            }
    }

    // No new walk was launched, but the bot may still be on one this layer started for the objective it had before: a step that
    // needs no walk (a hold point the bot already stands by) ends that walk instead of letting it carry on.
    if (ObjectiveState* walk = FindObjectiveState(bot))
        if (BgStepEndsOtherWalk(acted, routeRefused, IsObjectiveWalkActive(bot, *walk), Distance2d(walk->target, moveTarget)))
            StopObjectiveWalk(bot, *walk);

    if (ObjectiveState* state = FindObjectiveState(bot))
    {
        BgPoint const here = { bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ() };
        bool const ownStep = state->wayOutSplineId != 0 && bot->movespline &&
            bot->movespline->GetId() == state->wayOutSplineId;
        BgWayOutPreconditions gate;
        gate.inWsg = bot->GetMapId() == kWsgMapId;
        gate.freeBot = BotMgr::Instance().IsFreeBot(bot->GetGUID());
        gate.alive = bot->IsAlive();
        gate.crowdControlled = crowdControlled;
        gate.inCombat = bot->IsInCombat();
        gate.casting = bot->IsNonMeleeSpellCast(false, false, true);
        gate.onTransport = bot->GetTransport() != nullptr;
        gate.holdOrder = step.orderHolds || playerWalk;
        gate.atPoint = Distance3d(bot, moveTarget) <= kAvObjectiveMoveYd;
        gate.carrierAtScoringSpot = carrying &&
            Distance2d(bot, step.point) <= kWsgCaptureRadiusYd &&
            std::fabs(bot->GetPositionZ() - step.point.z) <= kWsgCaptureRadiusYd;
        gate.carrierHeld = carrying && !state->holdReleased;
        gate.moving = bot->movespline && !bot->movespline->Finalized();
        bool const canStepNow = BgWayOutEligible(gate);
        gate.moving = false;
        gate.carrierHeld = false;
        bool const paused = !BgWayOutEligible(gate);
        bool const routeFailed = state->routeFailed && !objectiveRouteGood && wantsMove && !step.deferWalk;
        BgWayOutPoint const herePoint = { here.x, here.y, here.z };
        BgWayOutPoint const orderPoint = { moveTarget.x, moveTarget.y, moveTarget.z };
        bool const due = BgWayOutObserve(state->wayOut, herePoint, orderPoint, routeFailed, objectiveRouteGood, ownStep,
            paused, now);
        if (objectiveRouteGood)
            StopOwnedSpline(bot, state->wayOutSplineId);
        if (due && canStepNow && WayOutProbeTurn(now))
        {
            BgWayOutRecordTry(state->wayOut, now);
            TryWayOut(bot, *state, moveTarget);
        }
    }

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
    if (carrying && WhyTraceService::Instance().Active())
    {
        ObjectiveState& home = ObjectiveStates().at(bot->GetGUID().GetCounter());
        PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(bot);
        if (getMSTimeDiff(home.traceSince, now) >= 20000 && WhyTraceService::Instance().Traces(ai))
        {
            home.traceSince = now;
            MotionMaster* mm = bot->GetMotionMaster();
            char const* veto = crowdControlled ? "control" : !wantsMove ? "stand" : refused ? "backoff" :
                routeRefused ? "route" : !mm ? "no-motion" : acted ? "none" :
                IsObjectiveWalkActive(bot, home) ? "walking" : "no-start";
            char ptypeBuf[16];
            std::snprintf(ptypeBuf, sizeof(ptypeBuf), "0x%x", home.pathType);
            WhyTraceService::Instance().Note(ai, "wsg-carrier", "order=carry-home generator=" +
                std::to_string(mm ? int(mm->GetCurrentMovementGeneratorType()) : -1) +
                " spline=" + std::to_string(home.splineId) + " path=" + home.pathResult +
                " ptype=" + ptypeBuf + " veto=" + veto);
        }
    }
#endif
    if (step.result)
    {
        step.result->acted = acted;
        step.result->routeRefused = routeRefused;
    }
    return acted;
}

} // namespace bg
} // namespace TortoiseBots
