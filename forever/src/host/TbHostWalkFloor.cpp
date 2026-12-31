#include "host/TbCoreGlue.h"
#include "host/TbHostWalkFloor.h"

#include "Map.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "Player.h"
#include "host/TbGuidKey.h"
#include "host/run/TbRunPlan.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/policy/combat/RunnerLiquidPolicy.h"
#include "playerbot/strategy/values/LastMovementValue.h"
#include "runtime/DungeonRunTuning.h"

std::uint32_t ai::WalkFloorRun(int mode, Player* bot)
{
    if (!ai::WalkFloorEnabled(mode, bot->IsInCombat()) || !bot->IsAlive() || !bot->IsInWorld() ||
        bot->IsBeingTeleported() || bot->IsFlying() || bot->IsInFlight() || bot->GetTransport() ||
        bot->IsInWater() || bot->IsUnderWater() || bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING))
        return 0;
    return TortoiseBots::run::WalkFloorRunOfMember(bot);
}

ai::WalkFloorGoal ai::WalkFloorFollowGoal(int mode, Player* bot, Unit* target)
{
    if (!mode || !target || !target->IsInWorld() || target->GetMap() != bot->GetMap() || target->GetTransport() ||
        target->IsInWater() || target->IsUnderWater() || target->IsFlying() || target->IsInFlight())
        return {};
    return {ai::WalkFloorRun(mode, bot), TortoiseBots::guid::Key(target->GetGUID()),
        {target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()}};
}

namespace
{
template <typename At>
static bool WalkFloorRefused(int mode, Player* bot, ai::LastMovement& movement, ai::WalkFloorGoal const& goal,
    std::size_t count, At const& at)
{
    if (!mode || !goal.run || count < 2)
        return false;
    Map* const map = bot->GetMap();
    ai::WalkFloorClimb climb;
    bool const ledge = ai::JudgeWalkFloor(count, [&](std::size_t i) -> ai::WalkFloorPoint
        {
            if (i == 0)
                return {bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
            auto const& p = at(i);
            return {p.x, p.y, p.z};
        },
        [&](ai::WalkFloorPoint p, float ceiling, float& floor)
        {
            if (static_cast<uint32>(map->GetLiquidStatus(bot->GetPhaseShift(), p.x, p.y, p.z, {}, nullptr)) &
                ai::kLiquidInBits)
                return false;
            floor = map->GetHeight(bot->GetPhaseShift(), p.x, p.y, ceiling, true, 6.0f);
            return floor > INVALID_HEIGHT && floor <= ceiling;
        }, climb);
    uint32 const now = WorldTimer::getMSTime();
    bool const waiting = ai::WalkFloorWaiting(movement.walkFloorHold, goal, now);
    auto const decision = ai::DecideWalkFloor(mode, ledge, movement.walkFloorHold, goal, now);
    if (decision != ai::WalkFloorDecision::Walk && (decision != ai::WalkFloorDecision::Hold || !waiting))
    {
        if (!ledge)
        {
            auto const& end = at(count - 1);
            climb = {{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()}, {end.x, end.y, end.z}};
        }
        char const* const result = decision == ai::WalkFloorDecision::Log ? "would refuse" :
            decision == ai::WalkFloorDecision::Hold ? "held" : "released after 6 s";
        sLog.outString("TortoiseBots: walk-floor ledge %s map=%u instance=%u %s from %.1f %.1f %.1f to %.1f %.1f %.1f",
            result, bot->GetMapId(), bot->GetInstanceId(), goal.target ? "follow" : "point walk",
            climb.start.x, climb.start.y, climb.start.z, climb.end.x, climb.end.y, climb.end.z);
    }
    return decision == ai::WalkFloorDecision::Hold;
}
}

bool ai::WalkFloorRefused(Player* bot, LastMovement& movement, WalkFloorGoal const& goal,
    std::vector<G3D::Vector3> const& points)
{
    return goal.run && ::WalkFloorRefused(TortoiseBots::DungeonRun::Tuning().walkFloorCheck, bot, movement, goal,
        points.size(), [&](std::size_t i) -> auto const& { return points[i]; });
}

void ai::WalkFloorFollow(PlayerbotAI* ai, Player* bot)
{
    int const mode = TortoiseBots::DungeonRun::Tuning().walkFloorCheck;
    if (!mode || !bot->movespline ||
        bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != FOLLOW_MOTION_TYPE ||
        bot->movespline->Finalized())
        return;
    ai::WalkFloorGoal const goal = WalkFloorFollowGoal(mode, bot, sServerFacade.GetChaseTarget(bot));
    if (!goal.run)
        return;
    LastMovement& movement = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    uint32 const splineId = bot->movespline->GetId();
    if (movement.walkFloorFollowSpline == splineId)
        return;
    movement.walkFloorFollowSpline = splineId;
    auto const& spline = bot->movespline->_Spline();
    int32 const first = std::max(0, bot->movespline->_currentSplineIdx());
    int32 const end = std::min<int32>(spline.last() + 1, spline.getPointCount());
    if (end > first && ::WalkFloorRefused(mode, bot, movement, goal, end - first,
            [&](std::size_t i) { return spline.getPoint(first + i); }))
        ai->StopMoving();
}
