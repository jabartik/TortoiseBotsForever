#include "playerbot/playerbot.h"
#include "HunterCloseIn.h"
#include "HunterTriggers.h"
#include "MoveSpline.h"
#include "playerbot/FightTetherGlue.h"
#include "playerbot/FollowShutDoorGlue.h"
#include "playerbot/LedgeHoldGlue.h"
#include "playerbot/strategy/values/NearestGameObjects.h"
#include "playerbot/strategy/values/TargetValue.h"

using namespace ai;

namespace
{
bool CloseInWanted(PlayerbotAI* ai, Player* bot, Unit* target, HunterKitState const& state, bool walking, uint32 now)
{
    if (!HunterStuckMeleeEnabled(bot) || !bot->IsAlive() || !target || !target->IsInWorld() || !ai->IsSafe(target) ||
        !ai->HasStrategy("ranged", BotState::BOT_STATE_COMBAT) || !sServerFacade.IsAlive(target) || !target->IsInCombat())
        return false;
    Unit* const victim = target->GetVictim();
    if (!victim || !victim->IsAlive() || victim == bot)
        return false;
    Player* const owner = victim->GetCharmerOrOwnerPlayerOrPlayerItself();
    if (!owner || owner == bot || !bot->IsInSameRaidWith(owner))
        return false;

    HunterStepOutChoiceFacts facts;
    facts.inDeadZone = HunterTargetInDeadZone(ai, target);
    facts.episodeOpen = HunterStepOutEpisodeOpen(state, GuidKeyCompat(target->GetGUID()), now);
    facts.moving = !walking && (!bot->IsStopped() || sServerFacade.isMoving(bot));
    facts.attemptAgeMs = now - state.stepOutAttemptMs;
    facts.attempts = state.stepOutAttempt;
    facts.stuckMeleeAllowed = true;
    facts.inMeleeReach = bot->IsWithinMeleeRange(target);
    facts.targetInFight = true;
    facts.targetControlled = FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, target);
    return DecideHunterStepOut(facts) == HunterStepOutChoice::CloseIn &&
        !ai->HasStrategy("stay", ai->GetState()) && !ai->HasStrategy("hold position", ai->GetState()) &&
        !ai::HunterPlayerStepStandsBack(ai, target);
}
}

bool ai::HunterCloseInWalking(Player* bot, HunterKitState const& state)
{
    return state.closeInSplineId && bot->movespline && !bot->movespline->Finalized() &&
        bot->movespline->GetId() == state.closeInSplineId;
}

bool HunterCloseInTrigger::IsActive()
{
    HunterKitState* const state = GetHunterKitState(ai);
    if (!state)
        return false;
    bool const walking = HunterCloseInWalking(bot, *state);
    if (!walking && !HunterStuckMeleeEnabled(bot))
        return false;

    Unit* const target = AI_VALUE(Unit*, "current target");
    uint32 const now = WorldTimer::getMSTime();
    bool const wanted = CloseInWanted(ai, bot, target, *state, walking, now);
    if (walking)
    {
        if (wanted && state->closeInTarget == GuidKeyCompat(target->GetGUID()))
            return true;
        ai->StopMoving();
    }
    state->closeInSplineId = 0;
    return wanted && !HunterCloseInRetryWait(*state, now);
}

bool HunterCloseInAction::Execute(Event&)
{
    HunterKitState* const state = GetHunterKitState(ai);
    if (!state)
        return false;
    Unit* const target = AI_VALUE(Unit*, "current target");
    uint32 const now = WorldTimer::getMSTime();
    bool const walking = HunterCloseInWalking(bot, *state);
    if (!CloseInWanted(ai, bot, target, *state, walking, now) || HunterCloseInRetryWait(*state, now))
        return false;
    if (walking)
        return state->closeInTarget == GuidKeyCompat(target->GetGUID());

    if (!Walk(target))
    {
        state->closeInRefusedMs = WorldTimer::getMSTime();
        return false;
    }
    state->closeInTarget = GuidKeyCompat(target->GetGUID());
    state->closeInSplineId = bot->movespline->GetId();
    return true;
}

bool HunterCloseInAction::Walk(Unit* target)
{
    if (!ai->CanMove() || ExitLatchBlocks(ai, bot) || bot->GetTransport() || bot->IsFlying() ||
        bot->IsInWater() || bot->IsUnderWater() || bot->IsNonMeleeSpellCast(false, false, true))
        return false;

    float const meleeRange = bot->GetMeleeRange(target);
    G3D::Vector3 const from(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    // Leave room for the navmesh to snap the landing point while still reaching melee.
    AoePoint const aim = ReachEndpoint(target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(),
        from.x, from.y, from.z, meleeRange - 0.5f);
    uint32 const map = bot->GetMapId();
    WorldPosition destination(map, aim.x, aim.y, aim.z);
    float floor = aim.z;
    if (!destination.ResolveFloorHeight(aim.z, floor))
        return false;
    destination.setZ(floor);

    LaunchGuard const guard = [&](std::vector<G3D::Vector3> const& points)
    {
        G3D::Vector3 const& end = points.back();
        if (target->GetExactDist(end.x, end.y, end.z) >= meleeRange)
            return false;

        std::vector<WorldPosition> route{WorldPosition(bot)};
        route.reserve(points.size());
        float length = 0.0f;
        float const directLimit = std::min(kHunterCloseInMaxYd, (end - from).length() + 0.5f);
        float const eye = bot->GetCollisionHeight();
        G3D::Vector3 prev = from;
        for (std::size_t i = 1; i < points.size(); ++i)
        {
            G3D::Vector3 const& point = points[i];
            length += (point - prev).length();
            if (length > directLimit || !FightTetherAllowsPoint(ai, bot, point.x, point.y, point.z) ||
                !bot->GetMap()->isInLineOfSight(bot->GetPhaseShift(), prev.x, prev.y, prev.z + eye,
                    point.x, point.y, point.z + eye, LINEOFSIGHT_CHECK_GOBJECT, VMAP::ModelIgnoreFlags::Nothing))
                return false;
            prev = point;
            route.emplace_back(map, point.x, point.y, point.z);
        }

        WorldPosition const& landing = route.back();
        // RouteCrossesShutDoor reads the doors of a run; a group a player leads has its own check.
        if (RouteCrossesShutDoor(bot, route, landing) || PlayerDungeonFollowRouteBlocked(ai, bot, points, landing) ||
            LedgeHoldStepOutRefused(ai, bot, points) ||
            HealSightWalkWakes(ai, bot, landing, &points) || IsHazardNearPosition(landing) ||
            StandLeashJudgeDestination(ai, bot, StandLeashSource::PointMove, end.x, end.y, end.z).move !=
                StandLeashMove::Allow)
            return false;

        std::vector<AoeHazardCircle> hazards;
        CollectDamagingDynObjHazards(ai, bot, hazards);
        if (LandingInsideHazard(hazards, end.x, end.y, end.z, true))
            return false;
        CollectDamagingTrapHazards(ai, bot, hazards);
        return !LandingInsideHazard(hazards, end.x, end.y, end.z);
    };

    int32 launchMs = 0;
    return LaunchLandWalk(bot, destination, true, nullptr, "hunter close in", &launchMs, &guard) && launchMs > 0;
}
