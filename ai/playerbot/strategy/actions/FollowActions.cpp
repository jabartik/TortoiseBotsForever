#include <algorithm>
#include <cmath>
#include <tuple>
#include "playerbot/playerbot.h"
#include "FollowActions.h"
#include "ReachTargetActions.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/values/Formations.h"
#include "playerbot/strategy/values/FreeMoveValues.h"
#include "playerbot/strategy/values/LastMovementValue.h"
#include "../../../../runtime/RemoteCommanderPolicy.h"
#include "playerbot/FormationStationPolicy.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/LootObjectStack.h"
#include "playerbot/JumpPolicy.h"
#include "playerbot/CastKeepsRunningPolicy.h"
#include "playerbot/DungeonFollowHoldPolicy.h"
#include "playerbot/policy/combat/LeaderFightJoinPolicy.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/DungeonFollowStallPolicy.h"
#include "playerbot/SwimPathPolicy.h"
#include "playerbot/policy/move/BotSwimPolicy.h"
#include "playerbot/policy/move/RunFollowTrailPolicy.h"
#include "playerbot/policy/move/UnderwaterShorePolicy.h"
#include "playerbot/policy/travel/MountFollowPolicy.h"
#include "playerbot/policy/travel/TravelRoutePolicy.h"
#include "playerbot/FollowShutDoorGlue.h"
#include "host/run/TbRunPlan.h"      // RunRoleOf
#include "host/TbGroundFollowWalk.h"
#include "host/TbPlayerSwimFollow.h"
#include "host/TbSwimState.h"
#include "host/TbAoeKeepLanding.h"
#include "host/run/TbRunHooks.h"
#include "host/run/TbRunTuning.h"
#include "../../../../runtime/RunTrace.h"
#include "ObjectAccessor.h"
#include "Map.h"
#include "MoveSplineInit.h"
#include "Phasing/PhasingHandler.h"
namespace ai
{
    // Defined in ReachTargetActions.cpp.
    bool FormationPlayerLedApplies(PlayerbotAI* ai, Player* bot);
}
using namespace ai;

namespace
{
    // Follow range plus this is the farthest a core follow of a formation spot reaches from its target.
    constexpr float kExitFollowSlackYd = 6.0f;

    // The walk on the player's way is looked at this often: a jump is a second of air, a step a few yards.
    constexpr uint32 kOwnerStepsTickMs = 100;

    // The map's own height at the reference level (no 10000 yd retry into subterranean floors).
    float FollowGroundHeight(Map* map, float x, float y, float z)
    {
        PhaseShift const& phaseShift = PhasingHandler::GetEmptyPhaseShift();
        return map->GetHeight(phaseShift, x, y, z + 2.0f, true, DEFAULT_HEIGHT_SEARCH);
    }

    bool FollowLineOfSight(Map const* map, float x1, float y1, float z1, float x2, float y2, float z2)
    {
        return map->isInLineOfSight(PhasingHandler::GetEmptyPhaseShift(), x1, y1, z1, x2, y2, z2,
            LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing);
    }

    // #1265: the NoSpot stop for a player-led member: the formation slot was refused with no place to replace it, the
    // player stands and the bot is inside station reach. False for bot-led runs, a walking player, another formation, a
    // far bot and a fight (FormationStationStopsPlayerLedFollow).
    bool PlayerLedFormationStop(PlayerbotAI* ai, Player* bot, Unit* followTarget, Formation* formation)
    {
        if (!ai || !bot || !formation || !followTarget || !ai->IsSafe(followTarget))
            return false;
        FormationStationMemory const& station =
            ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().formationStation;
        if (station.trackRefused || station.slotRead != FormationSlotRead::NoSpot ||
            station.formation != formation->GetSerial())
            return false;
        WorldPosition const loc = formation->GetLocation();
        if (Formation::IsNullLocation(loc) || loc.mapId == -1)
            return false;
        return ai::FormationStationStopsPlayerLedFollow(station.slotRead, station.formation,
            formation->GetSerial(), ai::FormationPlayerLedApplies(ai, bot), station.leaderStands,
            sServerFacade.GetDistance2d(bot, followTarget),
            ai::FormationStationDistance(loc.x, loc.y, followTarget->GetPositionX(), followTarget->GetPositionY()));
    }
}

bool FollowAction::Execute(Event&)
{
    if (SurfacingForBreath(ai))
        return false;

    if (Player* const healer = ai->PartyRaiseCompanyHealer())
    {
        if (healer == bot || ai->HasStrategy("stay", ai->GetState()) || ai->PartyReturnHoldsMovement(true))
            return false;
        SetDuration(sPlayerbotAIConfig.reactDelay);
        if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
            ai->StopMoving();
        auto const route = RaiseCompanyLegFor(ai, bot, healer);
        if (route.empty())
            ai->StopPartyRaiseMove();
        return WalkPartyRaiseLeg(route);
    }
    Unit* const followTarget = AI_VALUE(Unit*, "follow target");
    PlayerSwimTrail* const trail = ai->GetPlayerSwimTrail(followTarget, true);
    bool const swimWater = trail && (trail->swimSpline == bot->movespline->GetId() || InSwimmableWater(bot, true));
    bool const wet = InWaterForApproach(bot);
    if (!wet && !swimWater)
        return trail ? ExecuteFollow(followTarget) : ExecuteDryFollow(followTarget);
    uint32 const splineBefore = bot->movespline->GetId();
    bool const moved = ExecuteFollow(followTarget);
    if (moved && ai->OwnerShoreReady())
        return moved;
    if (moved && bot->IsBeingTeleported())
        return moved;
    return WaterMovementResult(moved, splineBefore, followTarget, true);
}

bool FollowAction::ExecuteDryFollow(Unit* target, bool observeOnly)
{
    if (getName() != "follow")
        return !observeOnly && ExecuteFollow(target);
    auto& watch = ai->RunFollowUnstick();
    bool waiting = false;
    char const* block = nullptr;
    bool const candidate = target && target != bot && target->IsPlayer() &&
        ai->IsSafe(target) && bot->IsAlive() && target->IsAlive() && target->FindMap() == bot->FindMap() &&
        !bot->IsInCombat() && !target->IsInCombat() && !ai->IsStateActive(BotState::BOT_STATE_COMBAT);
    auto const runId = candidate ? TortoiseBots::run::BotRunFollowUnstickId(bot, target, waiting, block) : std::nullopt;
    if (!runId)
    {
        watch.ResetWindow();
        if (observeOnly)
            return false;
        return ExecuteFollow(target);
    }
    bool const newRun = watch.Bind(*runId, bot->GetMapId(), bot->GetInstanceId());
    uint32 const now = WorldTimer::getMSTime();
    float const distance = bot->GetExactDist(target);
    bool const behind = distance > 15.0f;
    if (watch.Observe(now, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), behind) || newRun)
        runFollowLaunch = {};
    if (!block)
        block = ai::RunFollowUnstickPause(distance, waiting, target->isMoving() || !target->movespline->Finalized(),
            bot->IsSitState() && (ai->HasSeatedMeal(true) || ai->HasSeatedMeal(false)));
    if (!block && (bot->HasUnitMovementFlag(MOVEMENTFLAG_ROOT) || bot->HasUnitState(UNIT_STAT_NO_FREE_MOVE)))
        block = "movement-control";
    if (!block && (ai->HasStrategy("stay", ai->GetState()) || ai->RunHoldActive() || holdStanding ||
        ai->SightHoldActive() || ai::StandLeashHoldsMember(ai, bot) || ai::ExitLatchBlocks(ai, bot) ||
        ai::FollowShutDoorRoundHasPriority(ai, bot) || ai->PartyHoldFollow(target) || ai->KeepTrackedShore()))
        block = "hold";
    if (!block && (observeOnly || !ai->CanMove() || !ai::GroundFollowOnFoot(bot) || bot->IsMounted() ||
        bot->HasAuraType(SPELL_AURA_MOD_STEALTH) || bot->IsNonMeleeSpellCast(true, false, true)))
        block = "not-free-on-foot";

    bool const trace = TortoiseBots::RunTraceService::Instance().Active();
    recordRunFollowLaunch = trace && behind;
    if (!block && !observeOnly && watch.TakeAttempt(now))
    {
        bool const moved = WalkRunFollowUnstick(target, watch.retryPoint);
        recordRunFollowLaunch = false;
        return moved;
    }
    if (recordRunFollowLaunch && watch.TakeStallReport(now, block != nullptr))
    {
        char const* const reason = watch.AttemptLimit() ? "attempt-limit" : "too-few-follow-ok";
        NoteRunFollowStall(target, WorldPosition(bot), "follow-stall", block ? block : reason);
    }
    if (observeOnly)
    {
        recordRunFollowLaunch = false;
        return false;
    }
    bool const moved = ExecuteFollow(target);
    recordRunFollowLaunch = false;
    if (moved && behind)
        watch.NoteSuccess(now);
    return moved;
}

bool FollowAction::ExecuteFollow(Unit* followTarget)
{
    if (uint32 const waitMs = ai->HumanFollowStartWaitMs())
    {
        SetDuration(waitMs);
        return true;
    }
    SetDuration(sPlayerbotAIConfig.reactDelay);
    if (ai::FollowShutDoorRoundHasPriority(ai, bot))
        return true;
    if (ai->IsSafe(followTarget) && (TransportOfCompat(bot) || TransportOfCompat(followTarget) ||
        ai->GetFollowShipLanding().first) &&
        !ai::ExitLatchBlocks(ai, bot) && !ai::StandLeashHoldsMember(ai, bot) && FollowOnTransport(followTarget))
        return true;
    auto* const wetTrail = ai->GetPlayerSwimTrail(followTarget, true);
    bool const liveSwim = wetTrail && wetTrail->swimSpline == bot->movespline->GetId() && !bot->movespline->Finalized();
    bool const playerLedDungeon = wetTrail && TortoiseBots::aoe::PlayerLedDungeon(bot);
    // A direct step's follower crosses on one spline across the hole: the
    // follow that wakes after the order's sleep must not clear it before the
    // follower lands (Follow() would clear the spline and plan a navmesh route).
    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
    auto const held = [&](MoveFailReason reason) { lastMove.heldReason = reason; return false; };
    bool const directStep = TortoiseBots::RemoteCommander::DirectFollowerSplineRunning(
        bot->movespline && bot->movespline->Initialized(),
        !bot->movespline || bot->movespline->Finalized(),
        bot->movespline ? bot->movespline->GetId() : 0,
        lastMove.directFollowerSplineId);
    if (wetTrail && (!playerLedDungeon || liveSwim || !directStep) &&
        (liveSwim || (playerLedDungeon && (wetTrail->breathReturn || PlayerSwimInLiquid(bot))) ||
        InWaterForApproach(bot) || InSwimmableWater(bot, true)))
    {
        if (ai->KeepTrackedShore())
            return true;
        if (playerLedDungeon)
            UseHoldBeforePacks(followTarget);
        return FollowPlayerSwim(followTarget, *wetTrail, liveSwim, playerLedDungeon);
    }
    if (directStep)
        return true;
    if (ai->IsFollowDrinkHold() && bot->IsSitState() && ai->HasSeatedMeal(true))
        return held(MOVE_FAIL_HELD_STAND);
    if (ai->KeepTrackedShore())
        return true;
    if (wetTrail && TryPlayerSwimEntry(followTarget))
        return true;
    if (ai->OwnerShoreReady() && FollowOwnerShore(followTarget))
        return true;
    if (SwimStalledRunFollow(followTarget))
        return true;
    if (FollowClimbOut(followTarget)) return true;
    bool moved = false;
    bool const returning = followTarget && followTarget == ai->GetLiveMaster() && ai->PartyReturnMarkActive();
    if (returning && FollowOwnerLegs(followTarget, moved))
        return moved;
    Formation* formation = wetTrail ? nullptr : AI_VALUE(Formation*, "formation");
    bool const retryHeld = ai::GroundFollowCatchUpNeeded(ai, bot, followTarget);
    if (!retryHeld && formation && !ai->OwnerStepsWalking() &&
        (lastMove.formationStand.placed || lastMove.gapFloorBlocked ||
            (lastMove.formationStation.formation == formation->GetSerial() &&
                lastMove.formationStation.slotRead != FormationSlotRead::Clear)) &&
        ai::HoldRefusedDungeonFormation(ai, bot, followTarget))
        return held(MOVE_FAIL_HELD_STAND);
    bool const checkedStation = ai::RunFormationStationApplies(bot, followTarget);
    // #1265: the NoSpot stop, read once for the stand-up and the follow step below.
    bool const stationStop = !retryHeld && PlayerLedFormationStop(ai, bot, followTarget, formation);
    if (followTarget && followTarget != bot && followTarget->IsInWorld() && followTarget->GetMapId() == bot->GetMapId())
    {
        float destX = followTarget->GetPositionX(), destY = followTarget->GetPositionY(), destZ = followTarget->GetPositionZ();
        FormationStationMemory const& station = lastMove.formationStation;
        if (checkedStation && formation && station.slotFresh && station.formation == formation->GetSerial() &&
            (station.slotRead == FormationSlotRead::Clear || station.slotRead == FormationSlotRead::Replaced))
        {
            destX = station.slotX;
            destY = station.slotY;
            destZ = station.slotZ;
        }
        else if (formation && !checkedStation)
        {
            WorldPosition const loc = formation->GetLocation();
            if (!Formation::IsNullLocation(loc) && loc.mapId != -1)
            {
                destX = loc.x;
                destY = loc.y;
                destZ = loc.z;
            }
        }
        CorrectRunFollowGoal(followTarget, destX, destY, destZ);
        if (ai::FollowShutDoorWaitBeforeFollow(ai, bot, destX, destY, destZ))
            return true;
    }
    // Follow-first: a catch-up follow breaks downtime at once (drink/food
    // auras drop on standing, casts stop below). Follow() stands the bot up
    // and interrupts itself, but only after the rescue/safety branches; do
    // it here so every follow path starts moving this tick. The NoSpot stop
    // moves nothing, so it does not stand a drinking or eating bot up.
    bool const resting = bot->IsSitState();
    if (ai::FormationStationStandsForFollow(stationStop, followTarget && followTarget != bot, bot->IsInCombat(),
            bot->GetStandState() == UNIT_STAND_STATE_STAND))
        bot->SetStandState(UNIT_STAND_STATE_STAND);

    // dmn-r10: the follow family (the core follow, the trail walk, both stall rescues) is the stand-leash policy's Follow source: a
    // member holds the stand while the pack comes to it and does not follow its target out of the edge (the policy decides which).
    if (followTarget && followTarget != bot && followTarget->IsInWorld() && followTarget->GetMapId() == bot->GetMapId())
    {
        StandLeashMoveVerdict const leashVerdict = StandLeashJudgeDestination(ai, bot, StandLeashSource::Follow,
            followTarget->GetPositionX(), followTarget->GetPositionY(), followTarget->GetPositionZ());
        if (leashVerdict.move == StandLeashMove::Hold)
            return held(MOVE_FAIL_HELD_STAND);
        if (leashVerdict.move == StandLeashMove::ToEdge)
        {
            if (ai::OwnStepShutDoorPathVetoed(ai, bot, leashVerdict.x, leashVerdict.y,
                    leashVerdict.z, "follow stand edge"))
                return held(MOVE_FAIL_HELD_SHUT_DOOR);
            LeashSourceScope const leashScope(*this, StandLeashSource::Follow);
            // TortoiseBots.Run.FollowShutDoorWaitSec: a follow walk, so the periodic shut-door check sees it.
            if (TortoiseBots::run::tuning::FollowShutDoorWaitSec() > 0 && !bot->GetMap()->IsRaid() &&
                TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed)
                return MoveTo(bot->GetMapId(), leashVerdict.x, leashVerdict.y, leashVerdict.z, false, false, false, false,
                    "move_follow");
            return MoveTo(bot->GetMapId(), leashVerdict.x, leashVerdict.y, leashVerdict.z);
        }
    }

    if (bot->IsMounted() && followTarget && ai::RunFollowRequiresFoot(ai, bot, followTarget))
    {
        ai->Unmount();
        if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
            ai->StopMoving();
        return true;
    }

    // BoostFollow: match the mount state instead of speed-hacking. A mounted
    // master outruns an unmounted bot at any speed multiplier, and UpdateSpeed
    // cheats leak into combat. The mount action already owns mounting rules;
    // here we only make sure a far-behind bot is eligible to mount up.
    if (sPlayerbotAIConfig.boostFollow && followTarget && followTarget != bot &&
        !bot->IsMounted() && !bot->IsInCombat() &&
        sServerFacade.IsDistanceGreaterThan(sServerFacade.GetDistance2d(bot, followTarget), sPlayerbotAIConfig.reactDistance))
    {
        bool const acted = ai->DoSpecificAction("check mount state", Event(), true);
        if (ai::FollowYieldsToMountCast(acted, bot->IsNonMeleeSpellCast(false, true, true)))
        {
            SetDuration(ai->GetAIInternalUpdateDelay());
            return true;
        }
    }

    if (retryHeld && ai::GroundFollowCatchUpNeeded(ai, bot, followTarget, true))
    {
        if ((RescueStalledDungeonFollow(followTarget, moved, true) && moved) || TryFollowRescueDrop(followTarget))
            return true;
        ai::NoteFollowPlace(bot, followTarget, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
            "follow-retry-refused");
    }

    bool const refusedWalk = RefusedFollowWalkPending(followTarget);
    // The player's own way, his jumps included, where the navmesh has no route to him: a walk the bot's own update started.
    if (!refusedWalk && FollowOwnerSteps(followTarget, moved))
        return moved;

    if (ai::GroundFollowTrailDue(ai, bot, followTarget))
    {
        std::optional<bool> floorReaches;
        if (TryFollowGroundTrail(followTarget->ToPlayer(), floorReaches))
            return true;
    }

    if (refusedWalk && lastMove.gapBlocked == followTarget->GetGUID() && !ai::GroundFollowRetryDue(ai, bot, followTarget))
        return held(MOVE_FAIL_FOLLOW_RETRY);

    if (!refusedWalk && !stationStop && lastMove.gapBlocked.IsEmpty() && TryFollowFromOffMesh(followTarget))
        return true;

    if (!returning && !refusedWalk && FollowOwnerLegs(followTarget, moved))
        return moved;

    if (FollowHoldingBeforePacks(followTarget, moved))
        return moved;

    if (refusedWalk && lastMove.gapBlocked == followTarget->GetGUID() && !stationStop && !resting && !launchGuard &&
        !ai->IsFollowDrinkHold() && !ai->RunHoldActive() && !ai->SightHoldActive() && !ai::StandLeashHoldsMember(ai, bot) &&
        !AI_VALUE(bool, "can free move") && !followTarget->isMoving() && followTarget->movespline->Finalized())
    {
        WorldPosition const goal(followTarget);
        lastMove.followRefusal.Probed(WorldTimer::getMSTime(), goal.x, goal.y, goal.z);
        LeashSourceScope const leashScope(*this, StandLeashSource::Follow);
        launchGuard = [&](Movement::PointsArray const& points) { return !HealSightWalkWakes(ai, bot, goal, &points, true); };
        moved = MoveTo2(goal, false, false, false, false, nullptr, "move_follow", nullptr, false, false, followTarget);
        launchGuard = {};
        return moved;
    }
    if (RescueStalledOpenFollow(followTarget, moved))
        return moved;
    if (RescueStalledDungeonFollow(followTarget, moved))
        return moved;
    if (lastMove.gapFloorBlocked && ai::GroundFollowRetryDue(ai, bot, followTarget))
        return RecoverPlayerFollow(followTarget).value_or(false);

    if (!refusedWalk && WalkLeadTrail(followTarget, moved))
        return moved;

    if (ai->IsSafe(followTarget))
    {
        if (formation)
        {
            WorldPosition loc = formation->GetLocation();
            if (!Formation::IsNullLocation(loc) && loc.mapId != -1)
            {
                // #1265: a slot the station refused (an idle enemy would wake at it) is no follow spot either: beside a
                // standing player with the bot in station reach a player-led bot stops and looks again soon; otherwise
                // it follows behind the leader (angle pi; 0 is in front of him, toward the next pack) at the ordinary
                // follow distance.
                FormationStationMemory const& station = AI_VALUE(LastMovement&, "last movement").formationStation;
                if (stationStop)
                {
                    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
                        ai->StopMoving();
                    moved = true;
                    SetDuration(ai->GetAIInternalUpdateDelay());
                }
                else if (checkedStation && (!ai::FormationStationSameFloor(followTarget->GetPositionZ(), loc.z) ||
                    (station.slotRead != FormationSlotRead::Clear && station.formation == formation->GetSerial())))
                    moved = Follow(followTarget, 0.0f, 0.0f);
                else if (ai::PlayerDungeonFormationSpot(ai, bot, followTarget, loc) == FormationSlotRead::Replaced)
                {
                    LeashSourceScope const leashScope(*this, StandLeashSource::Follow);
                    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
                        ai->StopMoving();
                    moved = MoveTo2(loc, false, false, false, false, nullptr, "move_follow",
                        nullptr, false, false, followTarget);
                }
                else if (station.slotRead != FormationSlotRead::Clear && station.formation == formation->GetSerial())
                {
                    // The spot behind a standing player asks the same pack check, also from far behind him: with no free
                    // place the bot stands where it is and looks again soon. A walking or fighting player is followed.
                    ai::FormationPackRead const& read = AI_VALUE(LastMovement&, "last movement").formationPacks;
                    bool backClear = true;
                    if (!read.packs.empty() && !sServerFacade.isMoving(followTarget) &&
                        !ai->IsStateActive(BotState::BOT_STATE_COMBAT) &&
                        ai::FormationPackReadLive(read, WorldTimer::getMSTime(), bot->GetMapId(), bot->GetInstanceId()))
                    {
                        float bx = followTarget->GetPositionX();
                        float by = followTarget->GetPositionY();
                        float bz = followTarget->GetPositionZ();
                        followTarget->GetNearPoint(bot, bx, by, bz, ai->GetRange("follow"),
                            followTarget->ToAbsoluteAngle(static_cast<float>(M_PI)));
                        backClear = ai::FormationFallbackClear(bx, by, bz, read.packs.data(), read.packs.size(),
                            [&](ai::StandPullIdlePack const& pack, float px, float py, float pz) {
                                return ai::FormationPackSeen(bot, px, py, pz, pack);
                            });
                    }
                    if (backClear)
                        moved = Follow(followTarget, ai->GetRange("follow"), static_cast<float>(M_PI));
                    else
                    {
                        if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
                            ai->StopMoving();
                        moved = true;
                        SetDuration(ai->GetAIInternalUpdateDelay());
                    }
                }
                else
                    moved = Follow(followTarget, formation->getOffset(), formation->GetAngle());
            }
            else if (checkedStation)
                moved = Follow(followTarget, 0.0f, 0.0f);
            else if (InWaterForApproach(bot) && InWaterForApproach(followTarget))
                moved = Follow(followTarget, ai->GetRange("follow"), formation->GetAngle());
            else if (ai::FollowNearExit(bot, followTarget, ai->GetRange("follow") + kExitFollowSlackYd))
            {
                // No spot beside an exit: he stays where he is and no core follow goes on. Asked again each tick.
                if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
                    ai->StopMoving();
                moved = true;
            }
        }
        else if (InWaterForApproach(bot) && InWaterForApproach(followTarget))
            moved = Follow(followTarget);
        else if (!lastMove.heldReason)
            lastMove.heldReason = MOVE_FAIL_NO_FORMATION;
    }
    else
        moved = Follow(followTarget, 0, 0);

    // While tracking a swimmer, only the breath watch should send the follower to the surface.
    if (!moved && followTarget && !(ai->OwnerShoreReady() && ai->GetOwnerShoreTrail().Wet() &&
        InSwimmableWater(bot, true) && InSwimmableWater(followTarget)))
        moved = SettleSwimZ(ai, bot, followTarget, ai->GetRange("follow"));

    // Beyond sight range in a dungeon Follow's MoveTo can fail without a
    // word; arm the stall rescue then (DungeonFollowStallWatch::ArmFar).
    if (!refusedWalk && !moved && ArmFarDungeonFollowRescue(followTarget))
        RescueStalledDungeonFollow(followTarget, moved);

    return moved;
}

bool FollowAction::FollowOwnerShore(Unit* followTarget)
{
    if (ai->KeepTrackedShore())
        return true;
    OwnerShoreTrail& shore = ai->GetOwnerShoreTrail();
    if (ai->LiquidEscapeRunning())
        return true;
    bool const live = shore.spline == bot->movespline->GetId() && !bot->movespline->Finalized();
    auto const inRange = [&] { return followTarget && bot->IsWithinDistInMap(followTarget, ai->GetRange("follow")); };
    uint32 const now = WorldTimer::getMSTime();
    bool const wet = shore.Wet();
    if (wet && !live && FollowWaterDepth(followTarget, shore, now))
        return true;
    if (!shore.ProbeDue(now))
        return live || inRange();
    shore.lastProbe = now;

    WorldPosition const start(bot);
    std::vector<WorldPosition> route{start};
    TravelPath path;
    PackHoldResult pack;
    auto const checkPack = [&]
    {
        path.addPath(std::vector<WorldPosition>(route.begin() + 1, route.end()));
        path.ClipBeforePack(ai, bot, false, pack, true);
    };
    if (live)
    {
        auto const& spline = bot->movespline->_Spline();
        for (int32 i = std::max(0, bot->movespline->_currentSplineIdx()) + 1;
            i <= spline.last() && i < spline.getPointCount(); ++i)
        {
            auto const& point = spline.getPoint(i);
            route.emplace_back(start.GetMapId(), point.x, point.y, point.z);
        }
        checkPack();
        if (pack.hold && pack.point.distance(route.back()) > 0.5f)
        {
            shore.resume = true;
            ai->StopMoving();
            return inRange();
        }
        return true;
    }

    if (!wet && !shore.DrySettled(now))
        return false;
    auto const track = shore.ReplayPoints();
    if (track.empty())
        return false;
    FollowTrailPoint const here{start.x, start.y, start.z};
    auto const join = OwnerShoreJoin(track, here, wet || shore.nearest, [&](FollowTrailPoint const& p)
    {
        if (OwnerShoreTrail::Distance(p, here) < 0.05f)
            return true;
        auto const sees = [&](float height)
        {
            return bot->GetMap()->isInLineOfSight(bot->GetPhaseShift(), start.x, start.y, start.z + height,
                p.x, p.y, p.z + height, LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing);
        };
        return sees(0.5f) && sees(bot->GetCollisionHeight());
    });
    bool const surface = join == track.size();
    if (surface)
    {
        if (wet || !shore.TrySurface())
            return false;
        float level = 0.0f, floor = 0.0f;
        bool hazard = false;
        bool const haveLevel = DeepWaterUnder(bot, level, floor) ||
            (BotLiquidRead(bot, level, floor, hazard) && level > start.z);
        float const z = haveLevel || bot->IsUnderWater() ?
            std::max(start.z, BotSwimPolicy::SurfaceTargetZ(haveLevel, level, start.z)) : start.z;
        route.emplace_back(start.GetMapId(), start.x, start.y, z);
    }
    else
    {
        shore.surfaces = 0;
        auto const endPoint = wet ? OwnerShoreWetGoal(track, join, shore.nearest) : std::optional{track.size() - 1};
        if (!endPoint)
            return false;
        for (std::size_t i = join; i <= *endPoint; ++i)
            route.emplace_back(start.GetMapId(), track[i].x, track[i].y, track[i].z);
    }

    auto const openCount = OwnerShoreOpenPrefix(route.size(), [&](std::size_t count)
    {
        std::vector<WorldPosition> const prefix(route.begin(), route.begin() + count);
        return ai::PlayerDungeonShutDoorOnWay(ai, bot, prefix, followTarget);
    });
    bool const door = openCount < route.size();
    route.resize(openCount);
    checkPack();
    shore.resume = surface || door || pack.hold;
    std::vector<G3D::Vector3> points{start.getVector3()};
    for (auto const& step : path.GetPath())
        if ((step.point.getVector3() - points.back()).length() > 0.05f)
            points.push_back(step.point.getVector3());
    if (points.size() < 2)
    {
        if (!shore.resume)
            shore.nearest = false;
        return inRange();
    }
    if (ai::PathCrossesExit(bot, points))
    {
        shore.Exhaust();
        return false;
    }
    ai->StopMoving();
    bot->GetMotionMaster()->Update(0); // Let idle stop the previous move before launching this spline.
    if (bot->IsSitState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);
    Movement::MoveSplineInit init(bot);
    init.MovebyPath(points);
    init.SetUncompressed();
    init.SetWalk(false);
    if (InWaterForApproach(bot))
        init.SetVelocity(TortoiseBots::swim::SplineSpeed(*bot));
    if (init.Launch() <= 0)
        return inRange();
    shore.ResetStall();
    shore.spline = bot->movespline->GetId();
    shore.swimming = wet;
    if (!surface)
        shore.nearest = false;
    auto const& end = points.back();
    shore.goal = {end.x, end.y, end.z};
    AI_VALUE(LastMovement&, "last movement").playerDungeonDoors.splineId = *shore.spline;
    ai::NoteFollowPlace(bot, followTarget, end.x, end.y, end.z, "follow owner shore");
    return true;
}

// True while a running climb-out owns the bot (UnderwaterShorePolicy.h).
bool ai::UnderwaterClimbHolds(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot || !bot->movespline || !ai->GetAiObjectContext())
        return false;
    if (ai->TrackedShoreRunning())
        return true;
    LastMovement const& lastMove =
        ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    return ai::UnderwaterShortcutClimbRunning(lastMove.underwaterClimb.spline, bot->movespline->GetId(),
        bot->movespline->Finalized(), lastMove.underwaterClimb.startMs, WorldTimer::getMSTime());
}

// A dry edge above the water is walked to after surfacing. True while the walk runs; false lets the caller move.
bool MovementAction::FollowClimbOut(Unit* followTarget)
{
    if (ai->KeepTrackedShore())
        return true;
    ai::UnderwaterClimbMemory& climb = AI_VALUE(LastMovement&, "last movement").underwaterClimb;
    uint32 const now = WorldTimer::getMSTime();
    bool const live = ai::UnderwaterShortcutClimbRunning(climb.spline, bot->movespline->GetId(),
        bot->movespline->Finalized(), climb.startMs, now);
    Player* const guide = followTarget && followTarget != bot && ai->IsRealPlayer(followTarget) ?
        followTarget->ToPlayer() : nullptr;
    bool const fighting = bot->IsInCombat() || (guide && guide->IsInCombat()) ||
        ai->IsStateActive(BotState::BOT_STATE_COMBAT);
    bool const botLed = !ai::OwnerFollowRoleAllowed(TortoiseBots::run::RunRoleOf(bot));
    bool const allowed = bot->IsAlive() && !fighting && !botLed && ai->CanMove() &&
        !bot->GetTransport() && !bot->GetVehicle() && !bot->IsFlying() && !bot->IsBeingTeleported() &&
        !ai::ExitLatchBlocks(ai, bot) && !ai::StandLeashHoldsMember(ai, bot) && !ai->LiquidEscapeRunning();
    if (!allowed)
    {
        if (live)
        {
            ai->StopMoving();
            climb.spline = 0;
        }
        return false;
    }
    if (live) return true;
    if (!bot->IsUnderWater()) return false;
    if (!guide || !guide->IsInWorld() || !guide->IsAlive() || InWaterForApproach(guide) ||
        guide->GetTransport() || guide->GetVehicle() || guide->IsFlying() || guide->IsInFlight() ||
        guide->IsBeingTeleported() || bot->FindMap() != guide->FindMap())
        return false;
    if (!ai::UnderwaterShortcutWaitOver(climb.watch, now)) return false;
    float level = 0.0f, floor = 0.0f; bool hazard = false;
    if (!BotLiquidRead(bot, level, floor, hazard) || hazard || level <= bot->GetPositionZ()) return false;
    Unit* goal = nullptr;
    float straight = ai::kUnderwaterShortcutMaxStraightYd;
    auto const consider = [&](Unit* unit)
    {
        if (!unit || unit == bot || !unit->IsAlive() || unit->GetMapId() != bot->GetMapId() ||
            unit->GetInstanceId() != bot->GetInstanceId() || InWaterForApproach(unit) || unit->IsUnderWater()) return;
        float const d = WorldPosition(bot).distance(WorldPosition(unit));
        if (d <= straight) straight = d, goal = unit;
    };
    consider(guide);
    if (Group* group = bot->GetGroup(); group && guide->GetGroup() == group)
        for (Player* member : LiveGroupMembers(group)) consider(member);
    if (!goal) return false;
    WorldPosition const here(bot), goalPos(goal);
    if (!ai::UnderwaterShortcutRetryDue(climb.watch, now, here.x, here.y, here.z,
            goalPos.x, goalPos.y, goalPos.z)) return false;
    ai::UnderwaterShortcutRecordAttempt(climb.watch, now, here.x, here.y, here.z,
        goalPos.x, goalPos.y, goalPos.z);
    Map* const map = bot->GetMap();
    WorldPosition const rise(bot->GetMapId(), here.x, here.y, BotSwimPolicy::SurfaceTargetZ(true, level, here.z));
    auto const clear = [&](WorldPosition const& a, WorldPosition const& b)
    {
        return FollowLineOfSight(map, a.x, a.y, a.z + 0.5f, b.x, b.y, b.z + 0.5f) &&
            FollowLineOfSight(map, a.x, a.y, a.z + bot->GetCollisionHeight(), b.x, b.y, b.z + bot->GetCollisionHeight());
    };
    if (!clear(here, rise)) return false;
    WorldPosition edge; bool found = false;
    auto const bottomPath = [&]()
    {
        auto const path = goalPos.getPathStepFrom(here, bot);
        float pathYd = 0.0f;
        WorldPosition prev(here);
        for (auto const& p : path) { pathYd += prev.distance(p); prev = p; }
        return pathYd;
    };
    auto const tryPlace = [&](ai::UnderwaterShortcutPlace const& place) -> ai::UnderwaterPlaceVerdict
    {
        float const z = FollowGroundHeight(map, place.x, place.y, level);
        if (!MaNGOS::IsValidMapCoord(place.x, place.y, z) || !ai::UnderwaterEdgeInBand(z, level))
            return ai::UnderwaterPlaceVerdict::Skip;
        WorldPosition const candidate(bot->GetMapId(), place.x, place.y, z);
        if (!clear(rise, candidate)) return ai::UnderwaterPlaceVerdict::Skip;
        LiquidData liquid{};
        ZLiquidStatus const status = map->GetLiquidStatus(bot->GetPhaseShift(), place.x, place.y, z + 0.5f, {}, &liquid);
        if (status != LIQUID_MAP_NO_WATER && (liquid.level > z || liquid.type_flags.HasFlag(
                map_liquidHeaderTypeFlags::Magma) || liquid.type_flags.HasFlag(map_liquidHeaderTypeFlags::Slime)))
            return ai::UnderwaterPlaceVerdict::Skip;
        auto const onFoot = goalPos.getPathStepFrom(candidate, bot);
        bool const dry = std::all_of(onFoot.begin(), onFoot.end(),
            [level](WorldPosition const& p) { return p.z >= level - 0.5f; });
        if (!dry || onFoot.empty() || onFoot.back().distance(goalPos) > 2.0f ||
            ai::PlayerDungeonShutDoorOnWay(ai, bot, {here, rise, candidate}, guide))
            return ai::UnderwaterPlaceVerdict::Searched;
        edge = candidate;
        return ai::UnderwaterPlaceVerdict::Found;
    };
    found = ai::UnderwaterShortcutAttempt(true, true, fighting, botLed, here.x, here.y,
        goalPos.x, goalPos.y, straight, bottomPath, tryPlace);
    if (!found) return false;
    std::vector<WorldPosition> const route{here, rise, edge};
    if (!MoveTo2(edge, false, false, true, false, nullptr, "move_follow", &route, false, false, nullptr, true, true))
        return false;
    climb.spline = bot->movespline->GetId();
    climb.startMs = WorldTimer::getMSTime();
    ai::NoteFollowPlace(bot, guide, edge.x, edge.y, edge.z, "follow-climb-out");
    return true;
}

bool FollowAction::FollowWaterDepth(Unit* followTarget, OwnerShoreTrail& shore, uint32 now)
{
    if (!ai->IsSafe(followTarget) || !followTarget->IsUnderWater() || ai::ExitLatchBlocks(ai, bot))
        return false;
    WorldPosition const start(bot), goal(followTarget);
    float const stop = std::max(5.0f, ai->GetRange("follow") + bot->GetCombatReach() + followTarget->GetCombatReach());
    float const distance = start.distance(goal);
    bool const isClose = distance <= stop + 0.05f;
    if ((!isClose && !shore.ProbeDue(now)) || !InSwimmableWater(bot, true) || !InSwimmableWater(followTarget))
        return false;
    if (isClose)
    {
        if (!bot->IsWithinLOSInMap(followTarget, LINEOFSIGHT_ALL_CHECKS))
            return false;
        if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
            ai->StopMoving();
        return true;
    }

    bool const direct = SwimLegClear(start, goal, true, true) &&
        !ai::PlayerDungeonShutDoorOnWay(ai, bot, {start, goal}, followTarget);
    if (direct && start.z <= goal.z)
        return false;

    float const fraction = (distance - stop) / distance;
    WorldPosition end(start.GetMapId(), start.x + (goal.x - start.x) * fraction,
        start.y + (goal.y - start.y) * fraction, start.z + (goal.z - start.z) * fraction);
    if (!direct)
    {
        auto const track = shore.ReplayPoints();
        FollowTrailPoint const here{start.x, start.y, start.z};
        auto const position = [&](FollowTrailPoint const& p) { return WorldPosition(start.GetMapId(), p.x, p.y, p.z); };
        // A corner can leave the only reachable point inside the last five yards of the recorded route.
        auto const join = OwnerShoreJoin(track, here, false, [&](FollowTrailPoint const& p)
        {
            WorldPosition const point = position(p);
            return SwimLegClear(start, point, true, true) &&
                !ai::PlayerDungeonShutDoorOnWay(ai, bot, {start, point}, followTarget);
        });
        if (join == track.size())
            return false;
        end = position(track[join]);
        if (start.distance(end) < sPlayerbotAIConfig.targetPosRecalcDistance)
            return false;
        TravelPath path;
        path.addPath(std::vector<WorldPosition>{end});
        PackHoldResult pack;
        path.ClipBeforePack(ai, bot, false, pack, true);
        if (pack.hold)
            return false;
    }

    float const diveYd = start.distance(end);
    int32 const breath = bot->GetMirrorTimerLeft(BREATH_TIMER);
    float const speed = bot->GetSpeed(MOVE_SWIM);
    // Keep five seconds in reserve after the swim before the breath watch takes over.
    if (breath >= 0 && (speed <= 0.0f || breath < BotSwimPolicy::kBreathLowMs + 5000.0f + 1000.0f * diveYd / speed))
        return true;
    LeashSourceScope const leashScope(*this, StandLeashSource::Follow);
    uint32 const before = bot->movespline->GetId();
    if (ai::FormationWalkRefused(ai, bot, end.x, end.y, end.z) ||
        !TrySwimLeg(end, "move_follow", true, true).value_or(false) || bot->movespline->GetId() == before)
        return false;

    auto const& landed = bot->movespline->FinalDestination();
    shore.ResetStall();
    shore.lastProbe = now;
    shore.spline = bot->movespline->GetId();
    shore.swimming = true;
    shore.resume = shore.nearest = false;
    shore.goal = {landed.x, landed.y, landed.z};
    AI_VALUE(LastMovement&, "last movement").playerDungeonDoors.splineId = *shore.spline;
    ai::NoteFollowPlace(bot, followTarget, landed.x, landed.y, landed.z, direct ? "follow-swim-depth" : "follow-swim-track");
    return true;
}

bool FollowAction::FollowPlayerSwim(Unit* followTarget, PlayerSwimTrail& trail, bool continuingSwim,
    bool playerLedDungeon)
{
    if (!ai->PlayerDungeonSwimFollow(followTarget) || ai->HasStrategy("stay", ai->GetState()) ||
        !ai->CanMove() || ai::ExitLatchBlocks(ai, bot) || ai::StandLeashHoldsMember(ai, bot) ||
        (ai->IsFollowDrinkHold() && bot->IsSitState() && ai->HasSeatedMeal(true)))
    {
        trail.ResetProgress();
        return false;
    }
    if (continuingSwim)
        return true;
    if (playerLedDungeon && ai->LiquidEscapeRunning())
        return false;
    auto const directStart = std::exchange(trail.directSwimStart, std::nullopt);
    auto const* swumFrom = directStart && trail.swimSpline == bot->movespline->GetId() ? &*directStart : nullptr;
    auto const swimEnd = swumFrom ? std::optional{bot->movespline->FinalDestination()} : std::nullopt;
    bool const fromShore = !InSwimmableWater(bot) && InSwimmableWater(bot, true);
    if (!bot->movespline->Finalized() || bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
        ai->StopMoving(false);

    WorldPosition const start(bot), goal(followTarget);
    LeashSourceScope const leashScope(*this, StandLeashSource::Follow);
    bool recorded = false;
    char const* refusal = "swim-leg-refused: no waypoint";
    auto const clear = [&](WorldPosition const& end, bool joining = false, WorldPosition const* from = nullptr)
    {
        WorldPosition const& begin = from ? *from : start;
        refusal = "swim-leg-refused: line or hazard";
        if (!SwimLegClear(begin, end, false, true, !from && fromShore, false, !from && recorded,
                playerLedDungeon ? &refusal : nullptr, joining))
            return false;
        bool const door = ai::PlayerDungeonShutDoorOnWay(ai, bot, {begin, end}, followTarget);
        bool const exit = !door && ai::PathCrossesExit(bot, {begin.getVector3(), end.getVector3()});
        if (!door && !exit && playerLedDungeon)
        {
            PackHoldResult pack;
            TravelPath(std::vector<WorldPosition>{begin, end}).ClipBeforePack(ai, bot, false, pack, true);
            if (pack.hold)
            {
                refusal = "swim-leg-refused: idle pack";
                return false;
            }
        }
        refusal = door ? "swim-leg-refused: door" : exit ? "swim-leg-refused: exit" : "swim-leg-refused: movement";
        return !door && !exit;
    };
    auto const swim = [&](WorldPosition const& end, bool joining = false)
    {
        if (holdGateOpen && !recorded && !playerLedDungeon)
        {
            PackHoldResult pack;
            TravelPath route(std::vector<WorldPosition>{start, end});
            route.ClipPath(ai, bot, false, &pack);
            if (pack.hold)
            {
                refusal = "swim-leg-refused: idle pack";
                return false;
            }
        }
        uint32 const before = bot->movespline->GetId();
        if ((!playerLedDungeon && !recorded && ai::FormationWalkRefused(ai, bot, end.x, end.y, end.z)) ||
            !TrySwimLeg(end, "move_follow", false, true, fromShore, recorded, joining).value_or(false) ||
            bot->movespline->GetId() == before)
            return false;
        trail.swimSpline = bot->movespline->GetId();
        if (playerLedDungeon)
            trail.failedSince.reset();
        ai::NoteFollowPlace(bot, followTarget, end.x, end.y, end.z, "follow-swim");
        return true;
    };

    auto const position = [&](FollowTrailPoint const& p) { return WorldPosition(start.GetMapId(), p.x, p.y, p.z); };
    FollowTrailPoint const here{start.x, start.y, start.z};
    float const arrival = std::max(sPlayerbotAIConfig.targetPosRecalcDistance, 0.01f);
    uint32 const now = WorldTimer::getMSTime();
    // Before he has joined the recorded way he keeps the way back down until he is beside the player or can swim straight to him.
    if (trail.breathReturn && (!trail.swimWaypoint || !trail.swimOnTrail) && (clear(goal) ||
        (start.distance(goal) <= ai->GetRange("follow") + bot->GetCombatReach() + followTarget->GetCombatReach() &&
            bot->IsWithinLOSInMap(followTarget, LINEOFSIGHT_ALL_CHECKS))))
        trail.breathReturn.reset();
    if (trail.breathReturn)
    {
        recorded = true;
        WorldPosition const back = position(*trail.breathReturn);
        float const gap = start.distance(back);
        if (gap > arrival && gap <= kPlayerSwimBreathReturnYd && trail.breathReturn->dives < 3 &&
            !trail.breathReturn->progress.Stalled(now, gap) && clear(back) && swim(back))
        {
            ++trail.breathReturn->dives;
            return true;
        }
        if (gap <= arrival)
        {
            AI_VALUE(LastMovement&, "last movement").groundFollowStall.Reset();
            trail.breathReturned = *trail.breathReturn;
        }
        trail.breathReturn.reset();
        recorded = false;
    }
    if (playerLedDungeon)
        trail.AdvanceReached(here, arrival * arrival, trail.Begin(), swumFrom, [&](FollowTrailPoint const& p) {
            return swimEnd && bot->GetExactDist(swimEnd->x, swimEnd->y, swimEnd->z) <= arrival &&
                bot->IsWithinLOS(p.x, p.y, p.z, LINEOFSIGHT_ALL_CHECKS);
        });
    float const stop = ai->GetRange("follow") + bot->GetCombatReach() + followTarget->GetCombatReach();
    float const distance = start.distance(goal);
    bool const inSight = (playerLedDungeon || distance <= stop) &&
        bot->IsWithinLOSInMap(followTarget, LINEOFSIGHT_ALL_CHECKS);
    if (distance <= stop && inSight)
    {
        if (playerLedDungeon && TryPlayerSwimEntry(followTarget))
            return true;
        trail.ResetProgress();
        trail.breathReturned.reset();
        return false;
    }
    bool const retryHeld = playerLedDungeon && ai::GroundFollowCatchUpNeeded(ai, bot, followTarget, true);
    auto const previousWaypoint = trail.swimWaypoint;
    bool const resumingJoin = playerLedDungeon && previousWaypoint &&
        trail.swimJoin == previousWaypoint && *previousWaypoint >= trail.Begin() &&
        trail.NotBehind(trail.At(*previousWaypoint).ms);
    if (retryHeld)
    {
        trail.ResetProgress();
        auto& movement = AI_VALUE(LastMovement&, "last movement");
        movement.ClearFollowRefusal();
        movement.refusedFollowWalk = {};
        holdGateOpen = holdStanding = holdFollowActive = false;
    }
    if (trail.failedSince && !trail.FailureReady(now))
        return false;

    float const maxLeg = std::min(sPlayerbotAIConfig.reactDistance, 12.0f);
    auto const swimJoin = [&](WorldPosition const& waypoint, bool capped) {
        float const step = SwimApproachFraction(start.distance(waypoint), 0.0f, maxLeg);
        return clear(waypoint, true) && swim(capped ? start + (waypoint - start) * step : waypoint, true);
    };
    if (resumingJoin)
    {
        auto const& point = trail.At(*previousWaypoint);
        bool const arrived = SwimTrailDistanceSq(here, point) <= arrival * arrival;
        if (arrived || swimJoin(position(point), true))
        {
            trail.swimWaypoint = previousWaypoint;
            trail.swimJoin = arrived ? std::nullopt : previousWaypoint;
            trail.swimOnTrail = arrived;
            if (!arrived)
                return true;
        }
    }
    else
        trail.swimJoin.reset();

    float const fraction = SwimApproachFraction(distance, stop, maxLeg);
    WorldPosition const end = start + (goal - start) * fraction;
    bool const wetAhead = playerLedDungeon && trail.HasPendingWet();
    bool const resumeWetTrack = wetAhead && trail.reached;
    if ((retryHeld || (resumeWetTrack && !trail.failedSince)) && (!wetAhead || inSight) && clear(goal) && swim(end))
    {
        trail.swimWaypoint.reset();
        if (playerLedDungeon)
            trail.directSwimStart = here;
        return true;
    }

    std::size_t first = trail.Begin();
    if (retryHeld && previousWaypoint && *previousWaypoint >= first)
    {
        // A refused leg leaves the waypoint at or before the point it was trying to reach.
        first = *previousWaypoint;
        while (first < trail.end && SwimTrailDistanceSq(here, trail.At(first)) <= arrival * arrival)
            ++first;
        first = std::min(first + 1, trail.end);
    }
    if (playerLedDungeon && (!trail.swimWaypoint || *trail.swimWaypoint < trail.Begin()))
    {
        std::size_t index = 0;
        auto const* refusedPoint = first > trail.Begin() ? &trail.At(first - 1) : nullptr;
        bool const wideJoin = retryHeld || resumeWetTrack;
        auto const* point = trail.Waypoint(here, 0.0f, [&](PlayerSwimTrail::Sample const& p) {
            return (!resumeWetTrack || (p.wet && trail.reached != p.ms && &p != refusedPoint)) &&
                (SwimTrailDistanceSq(here, p) <= arrival * arrival || swimJoin(position(p), wideJoin));
        }, nullptr, &index, wideJoin ? kSwimMaxLineYd : kPlayerSwimJoinYd, resumeWetTrack ? trail.Begin() : first,
            resumeWetTrack);
        if (point)
        {
            trail.swimWaypoint = index;
            float const gapSq = SwimTrailDistanceSq(here, *point);
            trail.swimOnTrail = gapSq <= arrival * arrival;
            if (wideJoin && !trail.swimOnTrail && gapSq > maxLeg * maxLeg)
                trail.swimJoin = index;
            if (!trail.swimOnTrail)
                return true;
        }
    }
    bool const pending = playerLedDungeon && trail.swimWaypoint && *trail.swimWaypoint < trail.end &&
        (*trail.swimWaypoint + 1 < trail.end || SwimTrailDistanceSq(here, *trail.Last()) > arrival * arrival);
    if (!retryHeld && !pending && (!wetAhead || inSight) && clear(goal) && swim(end))
    {
        trail.swimWaypoint.reset();
        if (playerLedDungeon)
            trail.directSwimStart = here;
        return true;
    }

    std::optional<float> const forwardArrival = playerLedDungeon ? std::optional<float>{arrival} : std::nullopt;
    auto const leg = (trail.swimJoin || (retryHeld && !trail.swimWaypoint)) ? std::nullopt :
        trail.SwimLeg(here, 1.5f, [&](FollowTrailPoint const& p) {
            return clear(position(p)) && (!recorded || swim(position(p)));
        }, &recorded, forwardArrival, [&](FollowTrailPoint const& p, FollowTrailPoint const& next) {
            WorldPosition const from = position(p);
            return !playerLedDungeon || clear(position(next), true, &from);
        });
    bool const moved = (leg && (recorded || swim(position(*leg)))) ||
        ((retryHeld || !pending) && (playerLedDungeon || !InSwimmableWater(bot, true)) &&
            TryPlayerSwimEntry(followTarget, first));
    if (moved)
        return true;
    if (wetAhead && !retryHeld && recorded && trail.swimWaypoint && !trail.swimJoin && !holdStanding &&
        !ai->HasStrategy("guard", ai->GetState()) && !ai->RunHoldActive() && !ai->SightHoldActive() &&
        !bot->IsFalling() && !ai->IsJumping() && InSwimmableWater(bot) &&
        !followTarget->IsInCombat() && !ai->IsGroupMemberNearInCombat())
    {
        // The line to a later point leaves the recorded segment and must stay in water throughout.
        recorded = false;
        char const* const legRefusal = refusal;
        if (TryRejoinWetTrail(trail, here, arrival, maxLeg, [&](FollowTrailPoint const& point) {
            WorldPosition const waypoint = position(point);
            return clear(waypoint) && swim(waypoint);
        }))
            return true;
        refusal = legRefusal;
    }
    if (retryHeld)
        trail.ResetProgress();
    trail.failedSince = now;
    ai::NoteFollowPlace(bot, followTarget, goal.x, goal.y, goal.z, refusal);
    return false;
}

// One step of the walk on the player's own way (the bot's own update joined it: PlayerbotAI::UpdateOwnerSteps). A step is walked as a
// straight move (the navmesh has no link there), a jump is made from where he took off to where he came down in as long as he was in the air
// (his landing is the move's target, fall damage is the core's), and the walk ends at his latest step, when the bot does not get to a step in
// time or comes down short of his landing. Returns true while the walk holds the bot, so the normal follow does not pull it off the way.
// A walk that ends gives the bot back to the follow (and, if it is still apart from him, to the catch-up's 15 s count).
bool FollowAction::FollowOwnerSteps(Unit* followTarget, bool& moved)
{
    moved = false;
    ai::OwnerStepsState& st = ai->GetOwnerSteps();
    if (!st.walk.active)
        return false;
    uint32 const nowMs = WorldTimer::getMSTime();
    if (!ai::OwnerStepsWanted(sPlayerbotAIConfig.followOwnerSteps, sPlayerbotAIConfig.dungeonFollowHoldBeforePacks,
            bot->GetMap() && bot->GetMap()->IsDungeon()) || !followTarget || !followTarget->IsPlayer() || !bot->IsAlive() ||
        bot->IsInCombat() || bot->IsInFlight() || bot->GetTransport())
    {
        st.ResetWalk();
        return false;
    }

    ai::TrailReindex(st.trail, st.walk, st.nextStepMs);
    ai::TrailStep target;
    ai::TrailAction const action = st.walk.active
        ? ai::TrailStepFor(st.trail, st.walk, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), nowMs, target)
        : ai::TrailAction::Lost;
    if (action == ai::TrailAction::Done)
    {
        sLog.outString("TortoiseBots: owner steps: %s finished %s's way at %.0f %.0f %.0f, ordinary follow resumes",
            bot->GetName().c_str(), followTarget->GetName().c_str(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        st.ResetWalk();
        return false;
    }
    if (action != ai::TrailAction::Walk && action != ai::TrailAction::Jump && action != ai::TrailAction::Wait)
    {
        sLog.outString("TortoiseBots: owner steps: %s dropped %s's way at %.0f %.0f %.0f; the catch-up applies if it stays far off",
            bot->GetName().c_str(), followTarget->GetName().c_str(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        ai::StopPlayerGroundWalk(ai);
        st.ResetWalk();
        st.probeMs = nowMs + ai::kOwnerStepsLostPauseMs;   // leave the way alone for a moment before the next probe can join it again
        return false;
    }
    moved = true;
    LastMovement const& movement = AI_VALUE(LastMovement&, "last movement");
    bool const checkedWalk = !bot->movespline->Finalized() &&
        movement.playerDungeonDoors.splineId == bot->movespline->GetId();
    if (action == ai::TrailAction::Wait)
    {
        // Still in the air from the last jump.
    }
    else if (action == ai::TrailAction::Jump)
    {
        // The landing he used, flown in the time he spent in the air (the same flight time gives the same arc).
        uint32 const airMs = target.air_ms ? target.air_ms : 600u;
        float const dx = target.x - bot->GetPositionX();
        float const dy = target.y - bot->GetPositionY();
        float const speed = std::max(4.0f, std::min(30.0f, std::sqrt(dx * dx + dy * dy) / (float(airMs) / 1000.0f)));
        WorldPosition const landing(bot->GetMapId(), target.x, target.y, target.z);
        if (ai::PlayerDungeonFollowRouteBlocked(ai, bot, {}, landing))
        {
            st.ResetWalk();
            return false;
        }
        if (ai::OwnStepShutDoorVetoed(ai, bot, {WorldPosition(bot), landing}, getName().c_str()))
            return true;
        ai->InterruptSpell(false, "jump");
        ai->StopMoving();
        bot->SetFacingTo(std::atan2(dy, dx));
        bot->GetMotionMaster()->MoveJump(EVENT_JUMP, Position(target.x, target.y, target.z), speed, {}, {}, {}, false, true);
        st.issuedStepMs = target.ms;
        sLog.outString("TortoiseBots: owner steps: %s repeats %s's jump, %.1f %.1f %.1f to %.1f %.1f %.1f, %u ms of air",
            bot->GetName().c_str(), followTarget->GetName().c_str(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
            target.x, target.y, target.z, airMs);
    }
    else if (st.issuedStepMs != target.ms ||
        (!checkedWalk && bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != POINT_MOTION_TYPE))
    {
        // The first step is where the navmesh route the probe checked ends, so it is walked on that route. The steps after it are where he
        // ran, with no link on the mesh: straight moves.
        if (ai::PlayerDungeonHasShutDoor(ai, bot))
        {
            WorldPosition const end(bot->GetMapId(), target.x, target.y, target.z);
            std::vector<WorldPosition> const straight{WorldPosition(bot), end};
            auto const* route = target.ms == st.joinStepMs ? nullptr : &straight;
            if (!MoveTo2(end, false, false, false, false, nullptr, "move_follow", route))
            {
                st.ResetWalk();
                return false;
            }
        }
        else if (!ai::RunDoorPoint(ai, bot, 0, target.x, target.y, target.z, target.ms == st.joinStepMs, getName().c_str()))
            return true;
        LogMovementReason(ai, bot, getName().c_str(), "MovePoint", bot->GetMapId(), target.x, target.y, target.z);
        st.issuedStepMs = target.ms;
    }
    st.nextStepMs = st.walk.active && st.walk.next < st.trail.steps.size() ? st.trail.steps[st.walk.next].ms : 0u;
    SetDuration(kOwnerStepsTickMs);
    return true;
}

bool FollowAction::FollowOwnerLegs(Unit* followTarget, bool& moved)
{
    moved = false;
    Player* const owner = followTarget ? followTarget->ToPlayer() : nullptr;
    if (!owner || !bot->IsAlive() || !owner->IsAlive() || bot->IsInCombat() || owner->IsInCombat() ||
        bot->GetMapId() != owner->GetMapId() || bot->GetInstanceId() != owner->GetInstanceId() ||
        bot->GetTransport() || owner->GetTransport() || bot->IsBeingTeleported() || owner->IsBeingTeleported() ||
        ai::ExitLatchBlocks(ai, bot))
        return false;
    float const ownerYd = bot->GetExactDist(owner);
    bool const returning = ai->PartyReturnWaitMarked() && owner == ai->GetLiveMaster();
    bool const completeFollow = !returning && ownerYd <= ai::kMaxTravelPathSearchYd;
    if (completeFollow ? (!bot->GetMap()->IsNonRaidDungeon() || ai::GroundDropLeader(ai, bot) != owner ||
            bot->GetGroup()->isRaidGroup() || !ai::GroundFollowOnFoot(owner) || owner->IsFalling() ||
            ai->IsStateActive(BotState::BOT_STATE_COMBAT)) : (owner != ai->GetLiveMaster() || !ai->InPlayerLedDungeon()))
        return false;
    ai::RaiseWalkLeg const leg = ai::RaiseWalkLegFor(ai, bot, owner, ai->GetRange("follow"), nullptr, 0, completeFollow);
    if (!returning && leg.hasLeg && ownerYd <= ai::kPlayerFollowDetourSpotYd && bot->GetGroup()->GetMembersCount() <= 5)
    {
        Movement::PointsArray way;
        way.reserve(leg.way.size());
        for (auto const& point : leg.way)
            way.emplace_back(point.x, point.y, point.z);
        if (TryFollowDetour(owner, way))
            return moved = true;
    }
    if (!completeFollow && leg.hasLeg && bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
        ai->StopMoving();
    auto& move = AI_VALUE(LastMovement&, "last movement");
    bool const trackLeg = completeFollow || returning;
    auto saved = std::make_tuple(move.moveFailReason, move.movePathType, move.cachedMovePathType,
        trackLeg && leg.hasLeg ? move.lastPath : TravelPath{});
    uint32 const before = bot->movespline->GetId();
    moved = leg.hasLeg && WalkPartyRaiseLeg(leg.route, nullptr, false);
    moved = moved && (!trackLeg || (before != bot->movespline->GetId() && !bot->movespline->Finalized()));
    if (trackLeg && moved)
        move.directFollowerSplineId = bot->movespline->GetId();
    else if (trackLeg && leg.hasLeg)
        std::tie(move.moveFailReason, move.movePathType, move.cachedMovePathType, move.lastPath) = std::move(saved);
    if (returning && moved && move.gapBlocked == owner->GetGUID())
        move.ClearFollowRefusal();
    if (returning && moved && move.refusedFollowLeader == owner->GetGUID())
        move.refusedFollowWalk = {};
    if (moved)
        ai::NoteFollowPlace(bot, owner, leg.x, leg.y, leg.z, "follow-owner-legs");
    if (returning && !moved)
        return leg.blocked || leg.pending;
    return moved || (!completeFollow && (leg.hasLeg || leg.blocked || leg.pending || leg.unreachable));
}

// Records the leader's positions and, when the follower is far behind with
// nobody fighting, walks the recorded trail (FollowTrailPolicy.h). Returns true
// only when a trail walk launched, so the normal follow keeps the tick
// otherwise. Off outside the raid/dungeon wedge, and the trail is dropped when
// the pair leaves the instance or the leader stops being a valid follow target.
bool FollowAction::WalkLeadTrail(Unit* followTarget, bool& moved)
{
    moved = false;
    if (!UsesRaidFollowWedge(ai) || !followTarget || followTarget == bot || !followTarget->IsPlayer())
        return false;
    if (!bot->IsAlive() || !followTarget->IsAlive() || !ai->IsSafe(followTarget) ||
        bot->GetMapId() != followTarget->GetMapId() || bot->GetTransport() ||
        followTarget->GetTransport() || bot->IsInFlight())
        return false;
    if (bot->IsInCombat() || followTarget->IsInCombat())
        return false;
    if (!sServerFacade.IsDistanceGreaterThan(sServerFacade.GetDistance2d(bot, followTarget),
            ai::kRaidFollowCatchUpDistanceYd))
        return false;

    std::vector<ai::FollowTrailPoint> const& trail = ai->GetLeadTrail();
    int const index = ai::FollowTrailWaypoint(trail, bot->GetPositionX(), bot->GetPositionY());
    if (index < 0 || static_cast<std::size_t>(index) >= trail.size())
        return false;

    ai::FollowTrailPoint const& point = trail[static_cast<std::size_t>(index)];
    ai::NoteFollowPlace(bot, followTarget, point.x, point.y, point.z, "follow-trail");
    moved = MoveTo2(WorldPosition(bot->GetMapId(), point.x, point.y, point.z), false, false, false, false,
        nullptr, "move_follow");
    return moved;
}

// A follow past sight range that did not start moving, inside a dungeon and
// out of combat: latch the stall rescue (ledge step-down, then the paced
// MoveTo2 walks, bounded by the watch's give-up). Cheap: one distance.
bool FollowAction::ArmFarDungeonFollowRescue(Unit* followTarget)
{
    Map* map = bot->GetMap();
    if (!followTarget || followTarget == bot || !map || !followTarget->IsPlayer() || !bot->IsAlive() ||
        !followTarget->IsAlive() || !ai->IsSafe(followTarget) || bot->GetTransport() ||
        followTarget->GetTransport() || bot->IsInFlight() || bot->GetMapId() != followTarget->GetMapId())
        return false;
    bool const inCombat = bot->IsInCombat() || ai->IsStateActive(BotState::BOT_STATE_COMBAT);
    bool const held = bot->m_movementInfo.HasMovementFlag(MOVEMENTFLAG_ROOT) || bot->HasUnitState(UNIT_STAT_NO_FREE_MOVE) ||
        bot->GetStandState() != UNIT_STAND_STATE_STAND || bot->IsNonMeleeSpellCast(true, false, true);
    if (!UseFarFollowRescue(map->IsDungeon(), inCombat, bot->GetDistance(followTarget),
            sPlayerbotAIConfig.sightDistance, false, held))
        return false;
    return followStallWatch.ArmFar(WorldTimer::getMSTime());
}

bool FollowAction::isUseful()
{
    // Even a follow that stays in place can break a gathering cast.
    if (ai->HasStrategy("stay", ai->GetState()) || ai::FollowBlockedByCast(bot->IsNonMeleeSpellCast(false, true, true)) ||
        !ai->CanMove())
    {
        if (TortoiseBots::RunTraceService::Instance().Active())
            ExecuteDryFollow(AI_VALUE(Unit*, "follow target"), true);
        return false;
    }
    // Player-led drink hold: a drinking healer/other mana user finishes its
    // drink while the real player stays near (FollowDrinkHoldPolicy.h).
    if (ai->IsFollowDrinkHold() && bot->IsSitState() && ai->HasSeatedMeal(true))
        return false;
    if (Player* const healer = ai->PartyRaiseCompanyHealer(); healer && healer != bot)
        return ai->PartyRaiseCompanyFollowNeeded(healer);
    // R1/R3: one shared hold for a raiser at its body, a bot returning at the
    // entrance, and a living bot that would follow a dead player through a pack.
    Unit* followTarget = AI_VALUE(Unit*, "follow target");
    if (ai->PartyHoldFollow(followTarget))
        return false;
    TravelTarget* travelTarget = AI_VALUE(TravelTarget*, "travel target");
    if (travelTarget && ai::TbTravelSuppressesGroupMovement(travelTarget->IsTbPinned()))
        return false;
    // The portal-follow episode owns movement while it runs: it walks to the
    // portal, not to the master, and both would re-issue a MovePoint each tick.
    if (ai->PortalFollowActive())
        return false;
    if (ai->PartyFlightActive())
        return false;
    if (ai->IsSafe(followTarget) &&
        (TransportOfCompat(bot) || TransportOfCompat(followTarget) || ai->GetFollowShipLanding().first))
        return CanDeadFollow(followTarget);
    if (ai->PartyReturnWaitMarked() && followTarget && followTarget == ai->GetLiveMaster() &&
        followTarget->FindMap() == bot->FindMap() && !bot->IsInCombat() && !followTarget->IsInCombat())
        return true;
    if (rescueSwim.spline && bot->movespline->GetId() == rescueSwim.spline && WaterMovementLive(followTarget, true))
        return true;
    // The walk on the player's own way holds the bot: the follow below would pull it off the way, and the core follow that is "trusted"
    // while it runs does not exist for a bot with no route.
    if (ai->OwnerShoreReady() || ai->OwnerStepsWalking() || ai->GetPlayerSwimTrail(followTarget, true))
        return true;
    if (SwimStalledRunFollow(followTarget, true))
        return true;
    if (RefusedFollowWalkPending(followTarget) || ai::GroundFollowTrailDue(ai, bot, followTarget) ||
        ai::GroundFollowCatchUpNeeded(ai, bot, followTarget) ||
        ai::GroundFollowRetryDue(ai, bot, followTarget))
        return true;
    float distance = 0;
    Formation* formation = AI_VALUE(Formation*, "formation");

    // The formation station owns a bot that stands off its slot: it walks to
    // the slot itself, while this follow generator's dead zone (the combat
    // reaches plus the asked range) would park the bot out of formation.
    if (formation && followTarget && !ai->IsStateActive(BotState::BOT_STATE_COMBAT) &&
        FormationStationOwns(AI_VALUE(LastMovement&, "last movement").formationStation, formation->GetSerial()))
        return false;
    // #1265: nor off the spot that replaced a refused slot, while the leader stands.
    if (formation && followTarget && !ai->IsStateActive(BotState::BOT_STATE_COMBAT) &&
        FormationStationKeepsRefusedSpot(AI_VALUE(LastMovement&, "last movement").formationStation, formation->GetSerial(),
            bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), followTarget->GetPositionX(),
            followTarget->GetPositionY(), followTarget->GetOrientation()))
        return false;
    // #1265 review (MEDIUM 1): the NoSpot stop yields the follow while no core follow is still running, so a drinking
    // or eating bot keeps its meal and buffs at lower priority run; a running core follow is still ended once.
    if (formation && followTarget && !ai->IsStateActive(BotState::BOT_STATE_COMBAT) &&
        ai::FormationStationStopHoldsFollow(PlayerLedFormationStop(ai, bot, followTarget, formation),
            bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE))
        return false;

    if (followTarget && followTarget->IsPlayer())
    {
        if (AI_VALUE(GuidPosition, "rpg target") && CanFreeMoveValue::CanFreeMoveTo(ai, AI_VALUE(GuidPosition, "rpg target")))
        {
            return false;
        }
    }

    if (followTarget)
    {
        if (followTarget->IsInFlight() || !CanDeadFollow(followTarget) || followTarget->GetGUID().GetCounter() == bot->GetGUID().GetCounter())
        {
            return false;
        }
    }

    if (followTarget)
    {
        distance = sServerFacade.GetDistance2d(bot, followTarget);
    }
    else
    {
        WorldPosition loc = formation->GetLocation();
        if (Formation::IsNullLocation(loc) || bot->GetMapId() != loc.mapId)
        {
            return false;
        }

        distance = sServerFacade.GetDistance2d(bot, loc.x, loc.y);
    }

    if (sServerFacade.IsDistanceGreaterThan(distance, sPlayerbotAIConfig.sightDistance))
    {
        return true;
    }

    // maybe jump is faster?
    if (ai->HasStrategy("follow jump", BotState::BOT_STATE_NON_COMBAT) && ai->AllowActivity() &&
        ai::JumpAllowedOnMap(bot->GetMap() && bot->GetMap()->IsDungeon(), false))
    {
        return true;
    }

    // The core follow never re-checks its route: while the hold-before-pack walk
    // applies, keep the action live so it can take over from a running core follow.
    if (UseHoldBeforePacks(followTarget))
        return true;

    // A master on a platform the bot is not on needs the follow step's own
    // boarding: the core follow cannot path onto a moving transport, and no
    // rescue runs while either side rides one. Only a real transport counts, so
    // a stale pointer cannot keep the action awake.
    if (followTarget && PlatformOfCompat(followTarget) != PlatformOfCompat(bot))
        return true;

    if (followTarget && bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE &&
        sServerFacade.GetChaseTarget(bot) &&
        sServerFacade.GetChaseTarget(bot)->GetGUID() == followTarget->GetGUID())
    {
        if (InWaterForApproach(bot) && !WaterMovementLive(followTarget, true))
            return true;
        // Not beside an instance exit: Follow() replaces it there (the radius covers the widest formation spot).
        if (ai::FollowNearExit(bot, followTarget, ai->GetRange("follow") + kExitFollowSlackYd))
            return true;
        // A running core follow is trusted, except where it can stand still
        // for good: inside a dungeon (partial path, DungeonFollowStallPolicy.h)
        // or in the open world on a navmesh gap (OpenFollowStepPolicy.h).
        if (ObserveDungeonFollowStall(followTarget))
            return true;
        return ObserveOpenFollowStall(followTarget);
    }

    return true;
}

// Feeds the dungeon stall watch; true while the rescue is on. Cheap: member
// reads and one distance, and only inside a dungeon out of combat.
bool FollowAction::ObserveDungeonFollowStall(Unit* followTarget)
{
    bool const catchUp = ai::GroundFollowCatchUpNeeded(ai, bot, followTarget);
    if (AI_VALUE(LastMovement&, "last movement").groundFollowStall.ground)
    {
        followStallWatch.Reset();
        return catchUp;
    }
    Map* map = bot->GetMap();
    bool const inCombat = bot->IsInCombat() || ai->IsStateActive(BotState::BOT_STATE_COMBAT);
    if (!followTarget || followTarget == bot || !map || !followTarget->IsPlayer() ||
        !UseDungeonFollowWatch(map->IsDungeon(), inCombat) ||
        !bot->IsAlive() || !followTarget->IsAlive() || !ai->IsSafe(followTarget) ||
        bot->GetTransport() || followTarget->GetTransport() || bot->IsInFlight())
    {
        followStallWatch.Reset();
        return false;
    }

    bool const held = bot->m_movementInfo.HasMovementFlag(MOVEMENTFLAG_ROOT) || bot->HasUnitState(UNIT_STAT_NO_FREE_MOVE) ||
        bot->GetStandState() != UNIT_STAND_STATE_STAND || bot->IsNonMeleeSpellCast(true, false, true);

    if (followStallTarget != followTarget->GetGUID() || followStallInstance != bot->GetInstanceId())
    {
        followStallWatch.Reset();
        followStallTarget = followTarget->GetGUID();
        followStallInstance = bot->GetInstanceId();
    }
    return followStallWatch.Observe(WorldTimer::getMSTime(), bot->GetPositionX(), bot->GetPositionY(),
        bot->GetDistance(followTarget), ai->GetRange("follow"), held);
}

bool FollowAction::RunTrackStalled(Unit const* target) const
{
    return followStallTarget == target->GetGUID() && followStallInstance == bot->GetInstanceId() &&
        followStallWatch.TrackStalled(WorldTimer::getMSTime()) &&
        std::hypot(bot->GetPositionX() - followStallWatch.anchorX, bot->GetPositionY() - followStallWatch.anchorY) <=
            ai::kDungeonFollowStallMoveYd;
}

void FollowAction::RestartRunTrackStall()
{
    auto const* trail = TortoiseBots::run::BotRunStalledFollowTrail(bot);
    if (trail && trail->botsOnly)
        followStallWatch.trackAnchorMs = WorldTimer::getMSTime();
}

// Inside a dungeon the core follow can stand still for good: with a partial
// path (a navmesh island, a raised step the mesh does not link to the floor)
// it stops while the leader is in sight and otherwise walks to the end of the
// partial path, which is where the bot already stands. Uldaman 2026-10-12:
// four bots stood 50 s at the edge of such an island, "moving" with no motion,
// 34-36 yd from the leader. Once the watch has seen that (DungeonFollowStallPolicy.h),
// the rescue tries a short step up when the leader is close and in sight on a
// nearby floor, then the ledge step-down, else the navmesh walk below.
bool FollowAction::RescueStalledDungeonFollow(Unit* followTarget, bool& moved, bool retryHeld)
{
    if (!retryHeld && RefusedFollowWalkPending(followTarget))
        return false;
    bool const stalled = retryHeld || ObserveDungeonFollowStall(followTarget);
    auto& groundWatch = AI_VALUE(LastMovement&, "last movement").groundFollowStall;
    bool const ground = retryHeld || groundWatch.ground;
    auto& watch = ground ? groundWatch : followStallWatch;
    if (ground && watch.groundSpline && watch.groundSpline == bot->movespline->GetId() && !bot->movespline->Finalized())
    {
        moved = true;
        return true;
    }
    if (!stalled)
        return false;

    bool const inWater = InWaterForApproach(bot);
    bool const swimming = inWater && bot->GetMap() == followTarget->FindMap() && InWaterForApproach(followTarget);
    bool const swimmable = InSwimmableWater(bot, true);
    bool const playerFollow = (swimmable || rescueSwim.spline) && ai->PlayerDungeonSwimFollow(followTarget);
    uint32 const nowMs = WorldTimer::getMSTime();
    uint32 const splineBefore = bot->movespline->GetId();
    float const distance = playerFollow ? WorldPosition(bot).distance(WorldPosition(followTarget)) : 0.0f;
    if (rescueSwim.spline)
    {
        if (playerFollow && rescueSwim.spline == splineBefore && WaterMovementLive(followTarget, true))
        {
            if (!rescueSwim.Reconsider(nowMs, distance))
            {
                SetDuration(kDungeonRescueSwimCheckMs - (nowMs - rescueSwim.checkedMs));
                moved = true;
                return true;
            }
            ai->StopMoving();
            ai::NoteFollowPlace(bot, followTarget, followTarget->GetPositionX(), followTarget->GetPositionY(),
                followTarget->GetPositionZ(), "follow-swim-recheck");
        }
        rescueSwim = {};
    }
    auto const watchSwim = [&]
    {
        if (swimmable && playerFollow && bot->movespline->GetId() != splineBefore &&
            WaterMovementResult(moved, splineBefore, followTarget, true))
        {
            rescueSwim = {bot->movespline->GetId(), nowMs, distance};
            SetDuration(kDungeonRescueSwimCheckMs);
        }
    };
    if (swimming && WaterMovementLive(followTarget, true))
    {
        moved = true;
        return true;
    }
    float level = 0.0f, floor = 0.0f;
    bool hazard = false;
    bool const deepWater = inWater && BotLiquidRead(bot, level, floor, hazard) && !hazard &&
        BotSwimPolicy::IsDeep(level, floor, bot->GetCollisionHeight());
    if (!ground && !inWater && watch.WalkDue(nowMs) && watch.TrackStalled(nowMs))
    {
        if (auto const track = WalkStalledRunFollow(followTarget))
        {
            moved = *track;
            watch.Walked(nowMs, moved);
            return true;
        }
    }
    if (!deepWater)
    {
        auto const& movement = AI_VALUE(LastMovement&, "last movement");
        if (movement.gapBlocked.IsEmpty() && StepUpToLeaderInDungeon(followTarget, moved, watch))
            return true;

        // Own clock and throttle (LedgeStepDownPolicy.h): only fires on an island edge.
        if (!ground && movement.gapBlocked.IsEmpty() &&
            (TryFollowFromOffMesh(followTarget, true) || StepDownOffLedge(followTarget)))
        {
            moved = true;
            return true;
        }
    }

    if (!ground && !watch.WalkDue(nowMs))
        return false;

    // MoveTo2 walks the navmesh route, complete or partial, and clears the
    // stalled core follow when it launches. The destination is the leader's
    // follow spot, not the leader's feet: MoveTo2 reuses the cached route
    // unless the destination moved 10% of the way, so feet would be re-walked
    // every 2 s for a moving leader; the spot only moves with it.
    WorldPosition destination(followTarget);
    if (Formation* formation = AI_VALUE(Formation*, "formation");
        !retryHeld && formation && !ai->GetPlayerSwimTrail(followTarget, true))
    {
        WorldPosition loc = formation->GetLocation();
        FormationStationMemory const& station = AI_VALUE(LastMovement&, "last movement").formationStation;
        bool const refused = station.slotRead != FormationSlotRead::Clear && station.formation == formation->GetSerial();
        if (!refused && !Formation::IsNullLocation(loc) && loc.mapId != -1 && (!swimming || loc.mapId == bot->GetMapId()) &&
            (!ground || ai::FormationStationSameFloor(followTarget->GetPositionZ(), loc.z)))
        {
            destination = WorldPosition(loc);
            if (ai::PlayerDungeonFormationSpot(ai, bot, followTarget, destination) == FormationSlotRead::Waiting)
                return true;
        }
    }
    CorrectRunFollowGoal(followTarget, destination.x, destination.y, destination.z);
    auto const refused = [&](WorldPosition const& point)
    {
        if (!ai::FormationWalkRefused(ai, bot, point.x, point.y, point.z))
            return false;
        if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
            ai->StopMoving();
        moved = false;
        if (swimming)
            watch.Walked(nowMs, false);
        return true;
    };
    if (swimming)
    {
        WorldPosition const start(bot), leader(followTarget);
        WorldPosition const& slot = start.distance(destination) < sPlayerbotAIConfig.targetPosRecalcDistance ?
            leader : destination;
        auto const failed = watch.failedWalks;
        WorldPosition const& goal = failed ? leader : slot;
        float const maxLeg = std::min(sPlayerbotAIConfig.reactDistance, kSwimMaxLineYd);
        float const slotDistance = failed ? std::min(start.distance(slot), start.distance(leader)) : start.distance(slot);
        float const limit = SwimRescueLegLimit(slotDistance, maxLeg, failed);
        float const fraction = SwimApproachFraction(start.distance(goal), 0.0f, limit);
        WorldPosition const end(start.GetMapId(), start.x + (goal.x - start.x) * fraction,
            start.y + (goal.y - start.y) * fraction, start.z + (goal.z - start.z) * fraction);
        if (refused(end))
            return true;
        if (auto const swim = TrySwimLeg(end, "move_follow", false, playerFollow))
        {
            moved = *swim;
            watch.Walked(nowMs, moved);
            watchSwim();
            ai::NoteFollowPlace(bot, followTarget, end.x, end.y, end.z, "follow-rescue");
            return true;
        }
    }
    if (ground)
    {
        // No answer (a mounted bot, for example) means that the recovery is not for this bot: the walk below gets its turn.
        auto const recovered = retryHeld ? RecoverPlayerFollow(followTarget, &destination, true) :
            RecoverPlayerFollow(followTarget, &destination);
        if (recovered)
        {
            moved = *recovered;
            if (moved)
                watch.groundSpline = bot->movespline->GetId();
            return true;
        }
    }
    auto const doorRead = ai::PlayerDungeonFollowSpot(ai, bot, destination, false);
    bool const doorHeld = doorRead == FormationSlotRead::Waiting || doorRead == FormationSlotRead::NoSpot;
    if (doorHeld || refused(destination))
        return !doorHeld;
    ai::NoteFollowPlace(bot, followTarget, destination.getX(), destination.getY(), destination.getZ(), "follow-rescue");
    moved = MoveTo2(destination, false, false, false, false, nullptr, "move_follow",
        nullptr, false, false, followTarget);
    if (!moved && !inWater)
        moved = RetryRunFollowAfterMagma(followTarget, destination);
    if (!moved && !deepWater)
        moved = TryPlayerSwimEntry(followTarget);
    if (ground && moved)
        watch.groundSpline = bot->movespline->GetId();
    watch.Walked(nowMs, moved);
    watchSwim();
    if (!moved)
        moved = RecoverPlayerFollow(followTarget).value_or(false);
    else
        ai->TellDebug(GetMaster(), "Core follow stood still in a dungeon - walking the path to you", "debug move");
    return true;
}

// Same shape as the open-world step, with dungeon caps
// (OpenFollowStepPolicy.h): toward a close sighted leader whose height
// differs by a walkable stair, and only when floor runs along the whole
// segment near the walked line. A launched step counts as a walk of the
// rescue watch, so its pacing and give-up bound the episode. A refused step
// is only re-checked every kDungeonFollowStepRecheckMs and leaves the watch
// alone: the ledge step-down and the navmesh walk below still run. True
// only when a step launched; `moved` mirrors it.
bool FollowAction::StepUpToLeaderInDungeon(Unit* followTarget, bool& moved, DungeonFollowStallWatch& watch)
{
    moved = false;
    Map* map = bot->GetMap();
    if (!followTarget || followTarget == bot || !map || !map->IsDungeon() ||
        !followTarget->IsPlayer() || !followTarget->IsInWorld() ||
        !bot->IsAlive() || !followTarget->IsAlive() || !ai->IsSafe(followTarget) ||
        bot->GetTransport() || followTarget->GetTransport() || bot->IsInFlight())
        return false;

    uint32 const nowMs = WorldTimer::getMSTime();
    if (!watch.WalkDue(nowMs) || nowMs - dungeonStepCheckedMs < ai::kDungeonFollowStepRecheckMs)
        return false;
    dungeonStepCheckedMs = nowMs;

    float const dx = followTarget->GetPositionX() - bot->GetPositionX();
    float const dy = followTarget->GetPositionY() - bot->GetPositionY();
    float const dz = followTarget->GetPositionZ() - bot->GetPositionZ();
    float const horizontal = std::sqrt(dx * dx + dy * dy);
    if (!ai::DungeonFollowStepLeaderNear(horizontal, dz))
        return false;

    ai::OpenFollowStep step = ai::DungeonFollowStepToward(bot->GetPositionX(), bot->GetPositionY(),
        followTarget->GetPositionX(), followTarget->GetPositionY());
    float const h = 2.0f;
    bool const seesLeader = FollowLineOfSight(map, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ() + h,
        followTarget->GetPositionX(), followTarget->GetPositionY(), followTarget->GetPositionZ() + h);
    if (!ai::DungeonFollowStepAllowed(horizontal, dz, seesLeader))
        return false;

    float groundZ = FollowGroundHeight(map, step.x, step.y, followTarget->GetPositionZ() + 0.5f);
    if (!MaNGOS::IsValidMapCoord(step.x, step.y, groundZ) ||
        !ai::DungeonFollowStepGroundNearLeader(groundZ, followTarget->GetPositionZ()))
        return false;

    // Floor must run along the whole straight segment: sample ground every
    // ~1.5 yd and require each sample near the line from the bot's feet to
    // the step target. A stair hugs the line; a pit or the void between
    // balconies drops off it, and the step is refused.
    float const botZ = bot->GetPositionZ();
    float const sdx = step.x - bot->GetPositionX();
    float const sdy = step.y - bot->GetPositionY();
    int const samples = (int)std::ceil(std::sqrt(sdx * sdx + sdy * sdy) / ai::kDungeonFollowStepSampleYd);
    for (int i = 1; i < samples; ++i)
    {
        float const t = (float)i / (float)samples;
        float const sx = bot->GetPositionX() + sdx * t;
        float const sy = bot->GetPositionY() + sdy * t;
        float const sampleZ = FollowGroundHeight(map, sx, sy, ai::DungeonFollowStepLineZ(botZ, groundZ, t) + 0.5f);
        if (!MaNGOS::IsValidMapCoord(sx, sy, sampleZ) ||
            !ai::DungeonFollowStepSampleOk(true, sampleZ, ai::DungeonFollowStepLineZ(botZ, groundZ, t)))
            return false;
    }

    // The sampled floor along the whole segment already proved a walkable
    // stair; WalkChecked still asks the navmesh (steep excluded) and refuses
    // a NOPATH/shortcut instead of walking the core's straight line.
    WorldPosition const stepPos(bot->GetMapId(), step.x, step.y, groundZ);
    float const startDist = bot->GetDistance(followTarget);
    if (!WalkChecked(stepPos))
        return false;
    moved = true;
    if (watch.ground)
        watch.groundSpline = bot->movespline->GetId();
    else
    {
        watch.Walked(nowMs, true);
        if (WorldPosition(bot->GetMapId(), step.x, step.y, groundZ).distance(WorldPosition(followTarget)) >
            startDist - ai::kDungeonFollowStepHeadwayYd)
            watch.Reset();
    }
    return true;
}

// Feeds the open-world stall watch; true while the rescue is on. Cheap:
// member reads and one distance, and only outside instances out of combat.
// Unlike the dungeon watch the leader may be a bot (a hire following its
// lead bot), and a mounted leader outruns steps: only an unmounted pair.
bool FollowAction::ObserveOpenFollowStall(Unit* followTarget)
{
    Map* map = bot->GetMap();
    bool const inCombat = bot->IsInCombat() || ai->IsStateActive(BotState::BOT_STATE_COMBAT);
    if (!followTarget || followTarget == bot || !map || map->IsDungeon() || inCombat ||
        bot->InBattleground() || !followTarget->IsInWorld() ||
        !bot->IsAlive() || !followTarget->IsAlive() || !ai->IsSafe(followTarget) ||
        bot->GetTransport() || followTarget->GetTransport() || bot->IsInFlight() ||
        bot->IsMounted() || followTarget->IsMounted())
    {
        openFollowStallWatch.Reset();
        openFollowStepHeadway.Reset();
        return false;
    }

    bool const held = bot->m_movementInfo.HasMovementFlag(MOVEMENTFLAG_ROOT) || bot->HasUnitState(UNIT_STAT_NO_FREE_MOVE) ||
        bot->GetStandState() != UNIT_STAND_STATE_STAND || bot->IsNonMeleeSpellCast(true, false, true);

    return openFollowStallWatch.Observe(WorldTimer::getMSTime(), bot->GetPositionX(), bot->GetPositionY(),
        bot->GetDistance(followTarget), ai->GetRange("follow"), held);
}

// In the open world the core follow can stand still for good on a navmesh gap
// (Windhorn Canyon entrance 2026-10: a missing vmap tile leaves NOPATH while
// the leader is in sight, so no spline launches). Once the watch has seen 2 s
// of that, walk short straight steps toward the leader the way `.bot cmd move
// ... direct` does: a MovePoint without pathfinding, at most 25 yd per step
// while the leader is seen and on the same floor. A navmesh walk would fail
// the same way the core follow did, so none is planned. Each step must close
// the gap by 5 yd or the rescue stops after three flat steps; the watch's
// give-up still bounds the whole episode. Returns false when the normal
// follow should run.
bool FollowAction::RescueStalledOpenFollow(Unit* followTarget, bool& moved)
{
    if (!ObserveOpenFollowStall(followTarget))
        return false;

    // Between steps the normal follow runs (it does not re-issue a core
    // follow that is already running).
    uint32 const nowMs = WorldTimer::getMSTime();
    if (!openFollowStallWatch.WalkDue(nowMs))
        return false;

    float const dx = followTarget->GetPositionX() - bot->GetPositionX();
    float const dy = followTarget->GetPositionY() - bot->GetPositionY();
    float const dz = followTarget->GetPositionZ() - bot->GetPositionZ();
    float const horizontal = std::sqrt(dx * dx + dy * dy);
    if (!ai::OpenFollowStepLeaderNear(horizontal, dz))
    {
        openFollowStallWatch.Reset();
        openFollowStepHeadway.Reset();
        return false;
    }

    Map* map = bot->GetMap();
    float const h = 2.0f; // both ends raised, as in `.bot cmd move ... direct`
    bool const seesLeader = map && FollowLineOfSight(map, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ() + h,
        followTarget->GetPositionX(), followTarget->GetPositionY(), followTarget->GetPositionZ() + h);
    if (!ai::OpenFollowStepAllowed(horizontal, dz, seesLeader))
        return true; // stalled but no step fits: hold the rescue, keep watching

    ai::OpenFollowStep step = ai::OpenFollowStepToward(bot->GetPositionX(), bot->GetPositionY(),
        followTarget->GetPositionX(), followTarget->GetPositionY());
    // The segment must have continuous floor near the line between the two
    // feet: sample the ground along it (missing ground, a drop off a ledge or
    // a height change refuses the step). A navmesh gap stalled the core
    // follow, so the mesh cannot clear this step either; the short
    // floor-probed straight walk stays by design.
    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();
    float const botZ = bot->GetPositionZ();
    float const leaderZ = followTarget->GetPositionZ();
    float const sdx = step.x - botX;
    float const sdy = step.y - botY;
    float const stepDist = std::sqrt(sdx * sdx + sdy * sdy);
    auto const groundAt = [map, botZ, leaderZ](float x, float y, float lineT, float& outZ)
    {
        float const lineZ = ai::OpenFollowStepLineZ(botZ, leaderZ, lineT);
        float const groundZ = FollowGroundHeight(map, x, y, lineZ + 0.5f);
        if (!MaNGOS::IsValidMapCoord(x, y, groundZ) || !ai::OpenFollowStepSampleOk(true, groundZ, lineZ))
            return false;
        outZ = groundZ;
        return true;
    };
    float const stepT = horizontal > 0.0f ? stepDist / horizontal : 0.0f;
    float stepGroundZ = 0.0f;
    if (stepDist <= 0.0f || !groundAt(step.x, step.y, stepT, stepGroundZ))
        return true; // stalled but no continuous floor along the step: hold the rescue, keep watching
    int const samples = (int)std::ceil(stepDist / ai::kOpenFollowStepSampleYd);
    for (int i = 1; i < samples; ++i)
    {
        float const t = (float)i / (float)samples;
        float sampleZ = 0.0f;
        if (!groundAt(botX + sdx * t, botY + sdy * t, stepT * t, sampleZ))
            return true;
    }
    float const startDist = bot->GetDistance(followTarget);
    if (!ai::RunDoorPoint(ai, bot, bot->GetMapId(), step.x, step.y, stepGroundZ, false, "follow rescue",
            MovementWalkRunSpeedSelectionMode::ForceRun))
        return true;
    LogMovementReason(ai, bot, getName().c_str(), "MovePoint", bot->GetMapId(), step.x, step.y, stepGroundZ);
    WaitForReach(bot->GetDistance(step.x, step.y, stepGroundZ));
    moved = true;
    openFollowStallWatch.Walked(nowMs, true);
    if (!openFollowStepHeadway.Stepped(startDist, WorldPosition(bot->GetMapId(), step.x, step.y, stepGroundZ).distance(WorldPosition(followTarget))))
    {
        openFollowStallWatch.Reset();
        openFollowStepHeadway.Reset();
    }
    return true;
}

bool FollowAction::UseHoldBeforePacks(Unit* followTarget)
{
    if (!sPlayerbotAIConfig.dungeonFollowHoldBeforePacks)
    {
        holdGateOpen = false;
        holdStanding = false;
        return false;
    }

    bool open = followTarget && followTarget != bot && followTarget->IsPlayer() &&
        bot->IsAlive() && followTarget->IsAlive() && followTarget->GetMapId() == bot->GetMapId() &&
        bot->IsInWorld() && !bot->IsBeingTeleported() && !bot->IsInFlight() && !bot->GetTransport() &&
        !followTarget->GetTransport();

    // On beyond 30 yd, kept on until the leader is within 25 yd. A stay or
    // passive order closes it: the player's order wins over joining the fight.
    bool const orderAllows = ai::LeaderFightJoinAllowed(
        ai->HasStrategy("stay", ai->GetState()), ai->HasStrategy("passive", ai->GetState()));
    open = open && UseDungeonFollowHold(true, bot->GetMap()->IsDungeon(), bot->IsInCombat(),
        followTarget->IsInCombat(), bot->GetDistance(followTarget), holdGateOpen, orderAllows);

    holdGateOpen = open;
    if (!open)
        holdStanding = false;
    return open;
}

// Walk to a checked point whenever the party needs a pack guard. Native follow can re-aim when the leader turns.
bool FollowAction::FollowHoldingBeforePacks(Unit* followTarget, bool& moved)
{
    Player* const player = followTarget ? ai::DungeonFollowGuardLeader(ai, bot, followTarget) : nullptr;
    bool const farHold = UseHoldBeforePacks(followTarget);
    if (!farHold && !player)
    {
        if (holdFollowActive)
        {
            // Back to the core follow: drop the short re-check wait set below.
            holdFollowActive = false;
            holdToldPack = ObjectGuid();
            SetDuration(sPlayerbotAIConfig.reactDelay);
        }
        return false;
    }

    holdFollowActive = true;

    PackHoldResult packHold;
    packHold.reuseTargets = holdStanding;
    auto const& lastMove = AI_VALUE(LastMovement&, "last movement");
    bool const standing = player && lastMove.formationStand.stands;
    float const startGap = player ? bot->GetExactDist(player) : 0.0f;
    if (!lastMove.gapFloorBlocked && standing && ai::HoldRefusedDungeonFormation(ai, bot, followTarget))
        return true;
    // The destination is the leader's follow spot, not the leader's feet:
    // MoveTo2 reuses the cached route unless the destination moved 10% of
    // the way, so feet would re-plan every second for a moving leader.
    WorldPosition destination(followTarget);
    if (Formation* formation = AI_VALUE(Formation*, "formation"))
    {
        WorldPosition loc = formation->GetLocation();
        FormationStationMemory const& station = lastMove.formationStation;
        bool const refused = station.slotRead != FormationSlotRead::Clear && station.formation == formation->GetSerial();
        if (!refused && !Formation::IsNullLocation(loc) && loc.mapId != -1)
            destination = loc;
    }
    auto const doorRead = ai::PlayerDungeonFollowSpot(ai, bot, destination, false);
    if (doorRead == FormationSlotRead::Waiting || doorRead == FormationSlotRead::NoSpot)
        return true;
    auto read = ai::PlayerDungeonFormationSpot(ai, bot, followTarget, destination);
    std::optional<bool> floorReaches;
    if (read == FormationSlotRead::Waiting || (read == FormationSlotRead::Replaced && player &&
        (ai::HoldRefusedDungeonFormation(ai, bot, followTarget) || (moved = TryFollowGroundTrail(player, floorReaches)))))
        return true;
    std::vector<ai::StandPullIdlePack> packs;
    if (player)
    {
        ai::CollisionIdlePacksRead(ai, bot, packs);
        if (ai::DungeonFollowPointRefused(player, destination, standing && startGap <= 10.0f, packs))
        {
            if (ai::HoldRefusedDungeonFormation(ai, bot, followTarget))
                return true;
            destination = WorldPosition(player);
        }
        launchGuard = [&](Movement::PointsArray const& points) {
            if (points.empty())
                return false;
            auto const& end = points.back();
            WorldPosition landing(bot->GetMapId(), end.x, end.y, end.z);
            if (ai::DungeonFollowPointRefused(player, landing, standing && startGap <= 10.0f, packs))
                return false;
            float const gap = landing.distance(destination);
            if (gap > 0.1f && (startGap <= 10.0f || gap <= 2.0f))
                read = ai::PlayerDungeonFormationSpot(ai, bot, followTarget, landing, true);
            else
                read = ai::FormationSpotRiseAllowed(ai, bot, player, end.x, end.y, end.z) ?
                    FormationSlotRead::Clear : FormationSlotRead::Replaced;
            if (read != FormationSlotRead::Clear)
                return false;
            if (!standing || startGap <= 10.0f || packs.empty())
                return true;
            std::vector<ai::StandPullWalkPoint> route{{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()}};
            route.reserve(points.size() + 1);
            for (auto const& point : points)
                route.push_back({point.x, point.y, point.z});
            return !ai::WalkWakesPlayerDungeonIdlePack(bot, route, packs);
        };
    }
    read = FormationSlotRead::Clear;
    ai::NoteFollowPlace(bot, followTarget, destination.getX(), destination.getY(), destination.getZ(), "follow-hold");
    moved = MoveTo2(destination, false, false, false, false, farHold ? &packHold : nullptr, "move_follow",
        nullptr, false, false, followTarget);
    if (player)
        launchGuard = {};

    // MoveTo2 can return without launching a move (path collapsed, no route, a
    // clip that left nothing). A core follow started before the gate opened would
    // then keep walking past the margin: stop it, the module walk owns the bot now.
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
        ai->StopMoving();

    if (!packHold.hold)
    {
        if (!moved)
        {
            WorldPosition const feet(followTarget);
            if (auto const recovered = RecoverPlayerFollow(followTarget,
                    read == FormationSlotRead::Replaced ? &feet : nullptr))
            {
                SetDuration(kDungeonFollowHoldRecheckMs);
                moved = *recovered;
                return true;
            }
        }
        holdStanding = false;
        holdToldPack = ObjectGuid();
        // While the leader fights, a walk that could not launch and holds no
        // pack hands the tick back to the ordinary follow/combat movement.
        if (!ai::DungeonFollowHoldOwnsTick(followTarget->IsInCombat(), moved))
        {
            holdFollowActive = false;
            SetDuration(sPlayerbotAIConfig.reactDelay);
            return false;
        }
        // Re-check the route at least once a second: a pack that only comes into
        // sight mid-walk must still stop the bot before it is in aggro range.
        if (!moved || GetDuration() > kDungeonFollowHoldRecheckMs)
            SetDuration(kDungeonFollowHoldRecheckMs);
        return true;
    }

    if (moved)
    {
        // Walking to the hold point.
        holdStanding = false;
        if (GetDuration() > kDungeonFollowHoldRecheckMs)
            SetDuration(kDungeonFollowHoldRecheckMs);
    }
    else
    {
        // At the hold point (nothing left to walk): stand still and re-check the
        // route once a second. The follow action keeps the bot while it holds;
        // it rests through the normal out-of-combat flow once the hold ends.
        if (sServerFacade.isMoving(bot))
            ai->StopMoving();
        holdStanding = true;
        SetDuration(kDungeonFollowHoldRecheckMs);
        moved = true;
    }

    Unit* pack = ai->GetUnit(packHold.pack);
    time_t const now = time(nullptr);
    if (pack && packHold.pack != holdToldPack &&
        (!holdToldAt || now - holdToldAt >= (time_t)kDungeonFollowHoldTellCooldownSec))
    {
        if (Player* master = GetMaster())
        {
            std::ostringstream out;
            out << "Pack in the way: " << pack->GetName() << ". Waiting here - pull it or come back for me.";
            ai->TellPlayerNoFacing(master, out.str(), PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, !player, false);
        }
        holdToldPack = packHold.pack;
        holdToldAt = now;
    }

    return true;
}

bool FollowAction::CanDeadFollow(Unit* target)
{
    //Move to corpse when dead and player is alive or not a ghost.
    Player* targetPlayer = target ? target->ToPlayer() : nullptr;
    if (!sServerFacade.IsAlive(bot) && (sServerFacade.IsAlive(target) || !targetPlayer || !targetPlayer->HasPlayerFlag(PLAYER_FLAGS_GHOST)))
    {
        return false;
    }

    return true;
}

bool StopFollowAction::isUseful()
{
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != FOLLOW_MOTION_TYPE)
        return false;

    if (sServerFacade.GetChaseTarget(bot) && !sServerFacade.GetChaseTarget(bot)->IsPlayer() && sServerFacade.GetChaseTarget(bot)->isMoving())
        return false;

    return true;
}

Unit* ReachLeaderFightAction::FindAnchor(bool hasTarget)
{
    bool const joinAllowed = !ai->IsWaitingForOwner() && ai::LeaderFightJoinAllowed(
        ai->HasStrategy("stay", ai->GetState()), ai->HasStrategy("passive", ai->GetState()));
    bool const inCombatState = ai->IsStateActive(BotState::BOT_STATE_COMBAT);
    bool const alive = bot->IsAlive();
    if (!inCombatState || !alive || hasTarget || !joinAllowed ||
        bot->IsInFlight() || bot->GetTransport())
        return nullptr;

    auto usable = [&](Player* member, bool leaderMasterOrTank) -> bool
    {
        if (!member)
            return false;
        bool const sameMapAndInstance = member->GetMapId() == bot->GetMapId() &&
            member->GetInstanceId() == bot->GetInstanceId();
        if (!ai::LeaderFightAnchorEligible(leaderMasterOrTank, member == bot, member->IsAlive(),
                member->IsInWorld(), member->IsBeingTeleported(), member->IsInCombat(), sameMapAndInstance))
            return false;
        float const distance = InWaterForApproach(bot) && InWaterForApproach(member) ?
            WorldPosition(bot).distance(WorldPosition(member)) : sServerFacade.GetDistance2d(bot, member);
        return ai::LeaderFightApproachWanted(inCombatState, alive, hasTarget, joinAllowed,
            member->IsInCombat(), sameMapAndInstance, distance, sPlayerbotAIConfig.reactDistance);
    };

    Player* const master = ai->GetMaster();
    if (usable(master, true))
        return master;
    Group* const group = bot->GetGroup();
    Player* const leader = group ? ObjectAccessor::FindPlayer(group->GetLeaderGUID()) : nullptr;
    if (leader && leader != master && usable(leader, true))
        return leader;
    if (group)
    {
        Player* best = nullptr;
        float bestDistance = 0.0f;
        for (Player* member : LiveGroupMembers(group))
        {
            if (!member || member == master || member == leader || !PlayerbotAI::IsTank(member))
                continue;
            if (!usable(member, true))
                continue;
            float const distance = sServerFacade.GetDistance2d(bot, member);
            if (!best || distance < bestDistance)
            {
                best = member;
                bestDistance = distance;
            }
        }
        if (best)
            return best;
    }
    return nullptr;
}

bool ReachLeaderFightAction::isUseful()
{
    if (!ai::LeaderFightJoinAllowed(ai->HasStrategy("stay", ai->GetState()),
            ai->HasStrategy("passive", ai->GetState())))
        return false;
    if (!ai->IsStateActive(BotState::BOT_STATE_COMBAT) || !bot->IsAlive() || !ai->CanMove())
        return false;
    if (ai::FollowBlockedByCast(bot->IsNonMeleeSpellCast(false, true, true)))
        return false;
    if (AI_VALUE(Unit*, "current target") || bot->GetVictim())
        return false;
    Unit* const anchor = FindAnchor(false);
    if (!anchor)
        return false;
    // A ranged hunter who just stood up from his own Feign Death has no target for a moment; in range and sight of
    // the fight he stays and picks one from where he stands.
    bool const rangedHunter = bot->GetClass() == CLASS_HUNTER &&
        ai->HasStrategy("ranged", BotState::BOT_STATE_COMBAT);
    ai::HunterKitState const* const kit = rangedHunter ? ai::GetHunterKitState(ai) : nullptr;
    if (!kit || !kit->feignStandMs)
        return true;
    return !ai::LeaderFightFeignStandHolds(ai->InPlayerLedDungeon(), rangedHunter, kit->feignStandMs,
        WorldTimer::getMSTime(), tbhost::Distance(bot, anchor, SizeFactor::CombatReach),
        [&]
        {
            float shotMax = 0.0f, shotMin = 0.0f;
            return ai->GetSpellRange("auto shot", &shotMax, &shotMin) ? shotMax : 0.0f;
        },
        [&] { return bot->IsWithinLOSInMap(anchor, LINEOFSIGHT_ALL_CHECKS); });
}

bool ReachLeaderFightAction::Execute(Event& event)
{
    if (ai::FollowShutDoorRoundHasPriority(ai, bot))
        return false;
    auto const& lastMove = AI_VALUE(LastMovement&, "last movement");
    if (!bot->movespline->Finalized() && bot->movespline->GetId() == lastMove.directFollowerSplineId)
        return true;
    bool const hasTarget = AI_VALUE(Unit*, "current target") != nullptr || bot->GetVictim() != nullptr;
    Unit* anchor = FindAnchor(hasTarget);
    if (!anchor)
        return false;
    bool const water = InWaterForApproach(bot) || InWaterForApproach(anchor);
    uint32 const splineBefore = bot->movespline->GetId();
    if (water && SurfacingForBreath(ai))
        return false;
    float const stop = ai::kLeaderFightApproachStopYd;
    LeashSourceScope const leashScope(*this, water ? StandLeashSource::Follow : leashSource);
    // A complete navmesh path to the anchor can still leave a swimmer stuck when the point walk is planned.
    if (auto const swim = TrySwimApproach(anchor, stop, "reach leader", false, {}, true))
        return WaterMovementResult(*swim, splineBefore, anchor);
    float const dx = bot->GetPositionX() - anchor->GetPositionX();
    float const dy = bot->GetPositionY() - anchor->GetPositionY();
    float const distance = std::sqrt(dx * dx + dy * dy);
    if (distance <= stop)
        return false;
    float const t = stop / distance;
    float const x = anchor->GetPositionX() + dx * t;
    float const y = anchor->GetPositionY() + dy * t;
    float const z = anchor->GetPositionZ() + (bot->GetPositionZ() - anchor->GetPositionZ()) * t;
    bool const moved = MoveTo2(WorldPosition(bot->GetMapId(), x, y, z), false, false, false, false, nullptr, "reach leader",
        nullptr, false, false, anchor);
    return water ? WaterMovementResult(moved, splineBefore, anchor) :
        (moved || RecoverPlayerFollow(anchor).value_or(false));
}

bool FleeToMasterAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    Unit* fTarget = AI_VALUE(Unit*, "master target");
    if (FollowClimbOut(fTarget))
        return true;
    bool canFollow = Follow(fTarget);
    if (!canFollow)
    {
        //SetDuration(5000);
        return false;
    }

    WorldPosition targetPos(fTarget);
    WorldPosition bosPos(bot);
    float distance = bosPos.fDist(targetPos);


    uint32 scale = 5;
    if (bot->GetGroup() && bot->GetGroup()->GetMembersCount() > 5)
        scale = bot->GetGroup()->GetMembersCount();


    if (distance > sPlayerbotAIConfig.reactDistance && bot->IsInCombat())
    {
        if (!urand(0, scale))
            ai->TellPlayerNoFacing(requester, "I'm heading to your location but I'm in combat", PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
            //ai->TellPlayer(BOT_TEXT("wait_travel_combat"), PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
    }
    else if (distance < sPlayerbotAIConfig.reactDistance * 3)
    {
        if (!urand(0, scale))
            if (std::string const text = BOT_TEXT("wait_travel_close"); !text.empty())   // no text table: say nothing
                ai->TellPlayerNoFacing(requester, text, PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
    }
    else if (distance < 1000)
    {
        if (!urand(0, scale*4))
            if (std::string const text = BOT_TEXT("wait_travel_medium"); !text.empty())   // no text table: say nothing
                ai->TellPlayerNoFacing(requester, text, PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
    }
    else
        if (!urand(0, scale*6))
            if (std::string const text = BOT_TEXT("wait_travel_medium"); !text.empty())   // no text table: say nothing
                ai->TellPlayerNoFacing(requester, text, PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);

    SetDuration(3000U);
    return true;
}

bool FormationStationAction::Execute(Event& event)
{
    if (ai->OwnerShoreReady())
        return false;
    if (ai::FollowShutDoorRoundHasPriority(ai, bot))
        return false;
    if (SurfacingForBreath(ai))
        return false;
    Unit* const leader = AI_VALUE(Unit*, "follow target");
    if (ai::GroundFollowTrailDue(ai, bot, leader))
        return false;
    auto const* wetTrail = ai->GetPlayerSwimTrail(leader, true);
    if (wetTrail && TortoiseBots::aoe::PlayerLedDungeon(bot))
        return false;
    if (ai->KeepTrackedShore())
        return true;
    auto& lastMove = AI_VALUE(LastMovement&, "last movement");
    if (!bot->movespline->Finalized() && bot->movespline->GetId() == lastMove.directFollowerSplineId)
        return true;
    if (wetTrail)
        return false;
    if (SwimStalledRunFollow(leader))
        return true;
    if (FollowClimbOut(leader))
        return true;
    Formation* formation = AI_VALUE(Formation*, "formation");
    if (!formation)
        return false;

    // The trigger stamped this tick's slot and the walk verdict; the action
    // only sends it (one formation location per tick).
    FormationStationMemory& memory = AI_VALUE(LastMovement&, "last movement").formationStation;
    if (memory.formation != formation->GetSerial() || !memory.slotFresh || !memory.wantWalk)
        return false;
    bool const holding = memory.slotRead == FormationSlotRead::Replaced && ai::HoldRefusedDungeonFormation(ai, bot, leader);
    if (holding || ai::FormationWalkRefused(ai, bot, memory.slotX, memory.slotY, memory.slotZ))
    {
        if (memory.trackRefused || holding || ai::HoldRefusedDungeonFormation(ai, bot, leader))
            memory.slotRead = FormationSlotRead::NoSpot;
        if (memory.trackRefused)
            memory.settled = false;
        memory.walking = false;
        memory.wantWalk = false;
        if (!holding && !bot->IsStopped())
            ai->StopMoving();
        return false;
    }
    // TortoiseBots.Run.FollowShutDoorWaitSec: the station walk of a bot-led run obeys the follow's wait, whatever
    // OwnStepsShutDoors says. Asked before the veto: a refused walk alone would leave him at the gate with no clock, no
    // event and the lead not told.
    if (memory.slotMap == bot->GetMapId() &&
        ai::FollowShutDoorWaitBeforeFollow(ai, bot, memory.slotX, memory.slotY, memory.slotZ))
    {
        memory.wantWalk = false;
        return false;
    }
    WorldPosition const slot(memory.slotMap, memory.slotX, memory.slotY, memory.slotZ);
    auto const swim = TrySwimLeg(slot, "move_follow");
    if (!swim && memory.slotMap == bot->GetMapId() &&
        ai::OwnStepShutDoorPathVetoed(ai, bot, memory.slotX, memory.slotY, memory.slotZ, "formation station"))
        return false;

    Player* const floorLeader = ai::DungeonFormationLeader(ai, bot, leader, true);
    std::optional<bool> floorReaches;
    std::optional<G3D::Vector3> checkedLanding;
    uint32 const now = WorldTimer::getMSTime();
    if (floorLeader)
    {
        uint32 doorRevision = 0;
        ai::PlayerDungeonHasShutDoor(ai, bot, &doorRevision, floorLeader);
        memory.floorChecks.Refresh({floorLeader->GetPositionX(), floorLeader->GetPositionY(), floorLeader->GetPositionZ(),
            bot->GetMapId(), bot->GetInstanceId(), floorLeader->GetGUID().GetCounter(), doorRevision, {},
            ai->GetTransitionGeneration()}, memory.floorChecks.leader ? memory.floorChecks.original : memory.floorSlot,
            bot->GetPositionZ());
    }
    auto const checkFloor = [&](G3D::Vector3 const& end, bool atFeet = false) {
        checkedLanding = end;
        ai::LeaderFloorPoint const point{end.x, end.y, end.z};
        if (atFeet || ai::FormationSpotRiseAllowed(ai, bot, floorLeader, end.x, end.y, end.z))
            floorReaches = memory.floorChecks.Reaches(atFeet ? point : memory.floorSlot, point, now, [&] {
                return ai::DungeonFollowFloorReaches(ai, bot, end, floorLeader, true);
            }, atFeet);
        else
            floorReaches = false;
        return floorReaches.value_or(false);
    };
    if (ai::RunFormationStationApplies(bot, leader))
    {
        launchGuard = [&](std::vector<G3D::Vector3> const& points) {
            WorldPosition const goal(memory.slotMap, memory.slotX, memory.slotY, memory.slotZ);
            bool const toLeader = goal.distance(WorldPosition(leader)) == 0.0f;
            std::vector<WorldPosition> route{WorldPosition(bot)};
            for (std::size_t i = 1; i < points.size(); ++i)
                route.emplace_back(memory.slotMap, points[i].x, points[i].y, points[i].z);
            bool const shortWalk = !points.empty() &&
                ai::FormationStationSameFloor(leader->GetPositionZ(), points.back().z) &&
                ai::FormationStationRouteShort(route.front().distance(goal), route.front().GetPathLength(route));
            bool const blocked = ai::RouteCrossesShutDoor(bot, route, goal);
            if (blocked && toLeader)
                ai::RunWalkDoorVetoed(ai, bot, points, "formation station");
            bool const clear = (toLeader || shortWalk) && !blocked;
            if (!clear)
                memory.slotRead = FormationSlotRead::NoSpot;
            return clear;
        };
    }
    else if (floorLeader)
    {
        bool const playerLedDungeon = TortoiseBots::aoe::PlayerLedDungeon(bot);
        launchGuard = [&, playerLedDungeon](std::vector<G3D::Vector3> const& points) {
            return !points.empty() && checkFloor(points.back()) &&
                ((points.back() - slot.getVector3()).length() < 0.01f ||
                    !ai::FormationWalkRefused(ai, bot, points.back().x, points.back().y, points.back().z)) &&
                (!playerLedDungeon || !ai::HealSightWalkWakes(ai, bot, slot, &points, true));
        };
    }
    bool const moved = swim ? *swim : MoveTo(memory.slotMap, memory.slotX, memory.slotY, memory.slotZ,
        true, false, false, false, "move_follow");
    launchGuard = {};
    bool const noRoute = floorLeader && !moved && !swim && !checkedLanding &&
        (lastMove.moveFailReason == MOVE_FAIL_NO_LAND_PATH || lastMove.moveFailReason == MOVE_FAIL_EMPTY_ROUTE ||
            lastMove.moveFailReason == MOVE_FAIL_DISPATCH_SHORT || lastMove.moveFailReason == MOVE_FAIL_SHORTCUT_EMPTY);
    if (noRoute)
        checkFloor(WorldPosition(bot).getVector3(), true);
    if (noRoute || moved || !checkedLanding || floorReaches == true)
        FormationStationAimed(memory, bot->GetPositionX(), bot->GetPositionY(), WorldTimer::getMSTime(), moved);
    if (moved && lastMove.formationStand.stands && floorLeader && bot->GetExactDist(floorLeader) <= 10.0f)
        lastMove.formationStand.placed = true;
    memory.wantWalk = false;
    if (!moved && checkedLanding && !floorReaches.value_or(false))
    {
        if (!floorReaches)
            return false;
        auto const& end = *checkedLanding;
        ai::NoteFollowPlace(bot, floorLeader, end.x, end.y, end.z, "station-floor-refused");
        if (!noRoute)
        {
            memory.slotRead = FormationSlotRead::NoSpot;
            memory.walking = memory.settled = false;
        }
        lastMove.moveFailReason = MOVE_FAIL_DISCONNECTED_LANDING;
        lastMove.BlockFollow(floorLeader->GetGUID(), true);
        return RecoverPlayerFollow(leader).value_or(false);
    }
    return moved || (!swim && RecoverPlayerFollow(leader).value_or(false));
}

bool FormationStationAction::isUseful()
{
    if (ai->OwnerShoreReady())
        return false;
    if (ai::FollowBlockedByCast(bot->IsNonMeleeSpellCast(false, true, true)))
        return false;
    if (!ai->CanMove())
        return false;
    // A held drinker keeps his seat: the slot walk would stand him and end the drink (FollowDrinkHoldPolicy.h).
    if (ai->IsFollowDrinkHold())
        return false;
    Unit* const leader = AI_VALUE(Unit*, "follow target");
    if (ai->PartyHoldFollow(leader) || TransportOfCompat(bot) || (leader && TransportOfCompat(leader)))
        return false;
    // After a ship the follow step owns the walk until the bot stands by its player: a slot walk ends in the water.
    if (ai->GetFollowShipLanding().first)
        return false;
    TravelTarget* travelTarget = AI_VALUE(TravelTarget*, "travel target");
    if (travelTarget && ai::TbTravelSuppressesGroupMovement(travelTarget->IsTbPinned()))
        return false;

    Formation* formation = AI_VALUE(Formation*, "formation");
    if (!formation)
        return false;

    FormationStationMemory const& memory = AI_VALUE(LastMovement&, "last movement").formationStation;
    return memory.formation == formation->GetSerial() && memory.slotFresh && memory.wantWalk;
}

bool FleeToMasterAction::isUseful()
{
    if (!ai->CanMove())
        return false;
    TravelTarget* travelTarget = AI_VALUE(TravelTarget*, "travel target");
    if (travelTarget && ai::TbTravelSuppressesGroupMovement(travelTarget->IsTbPinned()))
        return false;

    if (!ai->GetGroupMaster())
        return false;

    if (ai->GetGroupMaster() == bot)
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");

    if (target && ai->GetGroupMaster()->GetTarget() == target->GetGUID())
        return false;

    if (!(ai->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) ||
      ai->HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT)))
        return false;

    Unit* fTarget = AI_VALUE(Unit*, "master target");

    if (!CanDeadFollow(fTarget))
        return false;

    if (fTarget && fTarget->IsPlayer())
    {
        if (AI_VALUE(GuidPosition, "rpg target") && CanFreeMoveValue::CanFreeMoveTo(ai, AI_VALUE(GuidPosition, "rpg target")))
            return false;
    }

    LootObject loot = AI_VALUE(LootObject, "loot target");
    if (loot.IsLootPossible(bot))
        return false;

    return true;
}
