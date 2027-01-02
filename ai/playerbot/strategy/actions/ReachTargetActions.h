#pragma once
#include "playerbot/GroupMembers.h"
#include "playerbot/PlayerbotAI.h"

#include "playerbot/strategy/Action.h"
#include "MovementActions.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "Map.h"
#include "Phasing/PhasingHandler.h"
#include "playerbot/PullStartPolicy.h"
#include "playerbot/PullAggroEstimatePolicy.h"   // AggroWakeRangeYd: an idle pack's waking range on the approach route
#include "playerbot/policy/combat/BuffWalkPolicy.h"
#include "playerbot/strategy/generic/PullStrategy.h"
#include "playerbot/strategy/NamedObjectContext.h"
#include "playerbot/strategy/values/MoveStyleValue.h"
#include "GenericSpellActions.h"
#include "playerbot/strategy/values/HealerCoverage.h"
#include "playerbot/PlayerbotFactory.h"
#include "playerbot/policy/pull/PullFiringPolicy.h"
#include "playerbot/policy/pull/PullReachPolicy.h"
#include "playerbot/policy/combat/RangedApproachPolicy.h"
#include "playerbot/policy/combat/OwnSideReachPolicy.h"
#include "playerbot/ReachChaseAngle.h"
#include "playerbot/policy/heal/HealSightWalkPolicy.h"
#include "playerbot/policy/combat/TrainingDummyPolicy.h"   // ExemptOrderedTrainingDummyFromGiveUp (#18 bench)
#include "playerbot/HunterSwitchPolicy.h"
#include "playerbot/strategy/hunter/HunterValues.h"
#include "host/bg/TbBgObjective.h"
#include "playerbot/policy/combat/EvadeChasePolicy.h"
#include "playerbot/FightTetherGlue.h"
#include "playerbot/FollowShutDoorGlue.h"
#include "playerbot/LedgeHoldGlue.h"
#include "playerbot/policy/combat/LedgeHoldPolicy.h"
#include "playerbot/StandLeashSummonGlue.h"
#include "playerbot/policy/combat/RunnerLiquidPolicy.h"
#include "playerbot/policy/combat/SpellReachIdlePolicy.h"
#include "playerbot/strategy/values/PossibleTargetsValue.h"
#include "playerbot/strategy/values/AttackersValue.h"
#include "playerbot/strategy/values/NearestGameObjects.h"
#include "playerbot/BossTacticsStand.h"
#include "playerbot/BossPlanTarget.h"
#include "host/run/TbRunHooks.h"   // BotInLiveRun
#include "host/run/TbRunTuning.h"   // RangedWalkForSightOn
#include "CreatureAI.h"
#include <cstdio>
#include <cstdlib>
#include <ctime>

namespace ai
{
    // TortoiseBots.Run.RunnerGuard (DpsTargetValue.cpp): the walk to this runner would end beside an idle pack.
    bool RunnerGuardStopsWalk(PlayerbotAI* ai, Player* bot, Unit* target);

    bool PatchwerkDpsOpeningHold(PlayerbotAI* ai);
    bool RunHealerReachHeld(PlayerbotAI* ai, Player* bot, Unit* target);
    // #945: the stand-pull leash (StandPullLeashPolicy.h) on this member's reach toward a hostile, in the fight a
    // stand-pull row's pullback from the stand opened (the tank is never leashed). 0: the reach moves as before; 1: it
    // issues no walk this tick (only its own chase of this target is ended); 2: a point move to (wx, wy, wz) on the
    // leash's edge, toward the target or back from past the edge (at most once per kStandPullWalkBackMs a member; held
    // in between).
    int StandPullLeashVerdict(PlayerbotAI* ai, Player* bot, Unit* target, float reachYd, float& wx, float& wy, float& wz);
    // Mark the last movement's held reason (MoveFailNotePolicy.h) at a reach gate that issues no walk, and answer false.
    inline bool NoteReachHeld(PlayerbotAI* ai, MoveFailReason reason)
    {
        if (ai && ai->GetAiObjectContext())
            ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().heldReason = reason;
        return false;
    }
    // The same hold decision as StandPullLeashVerdict for callers that only rank targets: true when the active stand-pull
    // or sweeping-hold leash holds this bot's reach toward `target` at `reachYd`; it ends no chase, logs nothing and takes
    // no walk throttle. `standLeash` is StandLeashOfMember's answer for the bot.
    struct StandPullLeash;
    bool StandPullLeashHoldsTarget(PlayerbotAI* ai, Player* bot, Unit* target, float reachYd, bool standLeash,
        StandPullLeash const& leash, bool tankFighting, uint64_t tankTarget);
    // #945 r5: the per-tick supervision of the same leash (StandPullLeashWalkBack), for a member in combat or with the pull under
    // way (StandPullSupervisesMember): true when the member
    // (never the tank) is past the leash's edge and a point move to (wx, wy, wz) inside the edge is due, at most once per
    // kStandPullWalkBackMs a member. Called from the host's engine tick (TbOrders.cpp SuperviseStandLeash).
    bool StandPullLeashSupervise(PlayerbotAI* ai, Player* bot, float& wx, float& wy, float& wz);
    // dmn-r9c: the stand-pull leash's read of the party's pull window (StandPullSafeDistanceWalkOff / StandPullHealerPassesWait):
    // false with no running run, no leash, or the leash not holding.
    bool StandPullSafeDistanceWalkOffFor(PlayerbotAI* ai, Player* bot);
    bool StandPullHealerPassesWaitFor(PlayerbotAI* ai, Player* bot);
    // #1265: the idle enemies round a member of a server-led dungeon run or a player-led party (dungeon, raid or open
    // world), for its formation slot (none anywhere else).
    struct StandPullIdlePack;
    bool FormationPlayerLedApplies(PlayerbotAI* ai, Player* bot);
    // BuffWalkPolicy.h: whether, in a dungeon run, the walk of a buff to `target` is not taken. Defined in ReachTargetActions.cpp.
    bool BuffWalkRefused(PlayerbotAI* ai, Player* bot, Unit* target);
    // Whether `unit` is passed over in a buff's pick: its walk was refused within kBuffWalkPassOverMs.
    bool BuffTargetPassedOver(PlayerbotAI* ai, Unit* unit);
    void FormationIdlePacksRead(PlayerbotAI* ai, Player* bot, Unit* leader, std::vector<StandPullIdlePack>& out);
    bool FormationPlayerStandDue(PlayerbotAI* ai, Player* bot, Unit* leader);
    struct FormationStationSpot;
    bool FormationPackSeen(Player* bot, float x, float y, float z, StandPullIdlePack const& pack);
    void FormationTakenSpotsRead(Player* bot, std::vector<FormationStationSpot>& out);
    struct FormationStationMemory;
    void FormationEndSlotMove(Player* bot, Unit* leader, FormationStationMemory const& station);
    // #1080/#1088 r4: whether the walk the party's leash or the fight tether is about to make goes into the ring of a live
    // hostile proximity mine (AvoidAoePolicy.h's table). The host's one walk-allowed point (TbOrders.cpp PartyWalkAllowed)
    // asks it for both party walks, so a leash point re-picked by its own sight fallback is checked before the move too.
    bool StandPullWalkEntersMineRing(Player* bot, float x, float y, float z);
    // The same over the points a walk actually dispatches (a bent, replayed or swim route, not a fresh path to its endpoint).
    bool StandPullWalkRouteEntersMineRing(Player* bot, std::vector<WorldPosition> const& route);
    // HealSightWalkPolicy.h: what the member's run holds him to, for a ranged damage dealer's sight walk.
    SightWalkFence SightWalkFenceOf(PlayerbotAI* ai, Player* bot, bool ledgeWalk = false);
    bool LedgeSightWalkWanted(PlayerbotAI* ai, Player* bot, Unit* target, LedgeHold& ledge);
    // HealSightWalkPolicy.h: the facts of this member's walk into sight of `target`, a friendly unit, within `range`.
    HealSightFacts HealSightFactsOf(PlayerbotAI* ai, Player* bot, Unit* target, float range);
    bool PlayerDungeonHealer(PlayerbotAI* ai, Player* bot);
    // Whether the way to a party member passes an idle pack, on a path kept for a second (PartyWayPolicy.h).
    bool PartyWayWakes(PlayerbotAI* ai, Player* bot, Unit* goal);
    // R1: one checked leg of the walk to a dead party member's stopping point (no step that wakes an idle pack).
    // `pending`: stands around the body are still being tried, a few a call. `deferred`: the tick had no search left.
    struct RaiseWalkLeg
    {
        bool blocked = false;
        bool unreachable = false;
        bool hasLeg = false;
        float x = 0.0f, y = 0.0f, z = 0.0f;
        bool shutDoor = false; // with `blocked`: a shut door is in between, not an enemy
        bool pending = false;
        bool deferred = false;
        bool partial = false;
        float wayYd = 0.0f;
        std::vector<WorldPosition> route;
        std::vector<TortoiseBots::partyraise::RaiseSpot> way; // all of it, not cut at the stop distance
    };
    // `packs`: the creatures that blocked this way before, read again wherever they stand; on a blocked way, all that block it.
    RaiseWalkLeg RaiseWalkLegFor(PlayerbotAI* ai, Player* bot, Unit* target, float stopYd, std::vector<ObjectGuid>* packs = nullptr,
        std::size_t keepSearches = 0, bool completeFollow = false);
    std::vector<WorldPosition> RaiseCompanyLegFor(PlayerbotAI* ai, Player* bot, Player* healer);

    inline bool ReachTargetInRange(PlayerbotAI* ai, Player* bot, Unit* target, std::string const& spellName,
        float range, bool meleeFallback = false, bool* belowMinRange = nullptr)
    {
        if (belowMinRange)
            *belowMinRange = false;
        if (meleeFallback)
            return bot->IsWithinMeleeRange(target);
        if (!spellName.empty())
        {
            uint32 const spellId = ai->GetAiObjectContext()->GetValue<uint32>("spell id", spellName)->Get();
            SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE) : nullptr;
            if (info)
                return SpellInCastReach(ai, bot, target, spellName, range, info, belowMinRange);
        }
        return bot->GetDistance(target) <= range;
    }

    class ReachTargetAction : public MovementAction, public Qualified
    {
    public:
        ReachTargetAction(PlayerbotAI* ai, std::string name, float range = 0.0f) : MovementAction(ai, name), Qualified(), range(range), spellName("") {}

    protected:
        // Set by a walk up to a hostile target, or the wait for him to come (Action::ArrivalTarget).
        ObjectGuid arrivalTarget;

    private:
        struct SpellReachWalkCheck
        {
            Player* bot;
            std::vector<StandPullIdlePack> packs;
            bool refused = false;
            bool retrying = false;

            bool Clear(WorldPosition const& spot)
            {
                if (packs.empty() || !ai::WalkWakesIdlePack(bot, WorldPosition(bot), spot, packs))
                    return true;
                refused = true;
                return false;
            }
        };

        virtual bool CheckSpellReachIdle(Unit*) const { return false; }

        // Give-up bookkeeping for a hostile target that is out of line of sight (see Execute).
        ObjectGuid noLosTarget;
        uint32 noLosSinceMs = 0;
        float noLosBestDist = 0.0f;
        float noLosStartX = 0.0f;
        float noLosStartY = 0.0f;
        uint32 lastGiveUpMs = 0;

        // #947: the dry exit point of a bot walking out of a damaging liquid, kept while it stays wet (RunnerLiquidPolicy.h).
        ai::DryExitCache dryExit;
        uint32 giveUpsInARow = 0;

        // Second give-up clock, anchored on the bot's own position instead of the target's
        // distance (see Execute).
        uint32 stoodSinceMs = 0;
        float stoodX = 0.0f;
        float stoodY = 0.0f;
        ObjectGuid stoodTarget;
        float stoodDist = 0.0f;
        uint32 lastExecuteMs = 0;

        // One BossReachHover row per bot per 5 s (see MoveIntoRangeUnderHover).
        uint32 lastHoverLogMs = 0;
        static uint32 const kHoverLogMs = 5000;
        uint32 healSightFailMs = 0;   // Urgent detours use the per-target retry so a refusal only delays that patient.

        static uint32 const kNoHeadwayMs = 15000;
        static uint32 const kNoMoveMs = 10000;
        static uint32 const kStandResetMs = 2000;

        // A creature that is in evade mode, or that the core has flagged as unable to reach
        // the bot (Creature::IsEvadeBecauseTargetNotReachable), will not come to us and cannot
        // be damaged where it stands - so the "it is attacking me, it will come" exception in
        // Execute does not hold for it. Measured on the frozen pool: a bot held the same Murloc
        // Streamrunner for 15+ minutes with victim=1, inLos=1, notreach=1, botmove=0, hp=100.
        static bool TargetCannotBeReached(Unit* target)
        {
            if (!target || !target->IsCreature())
                return false;

            Creature* creature = static_cast<Creature*>(target);
            return creature->IsInEvadeMode() || creature->CanNotReachTarget();
        }

        // A given-up target must not survive as the bot's order. While "current target" or
        // "attack target" still points at a live hostile, CombatEndTrigger keeps the bot in
        // BOT_STATE_COMBAT and the combat engine has no travel/grind/loot actions, so a bot
        // wedged on a creature it cannot reach never travels again (measured: 81 bots stood
        // inside a 0.5 yd box for 20-124 minutes while still ordering attacks). Clearing the
        // order lets "combat end" fire and the non-combat engine pick a reachable target.
        void DropAttackTarget()
        {
            context->GetValue<ObjectGuid>("attack target")->Set(ObjectGuid());
            context->GetValue<ObjectGuid>("explicit attack target")->Set(ObjectGuid());
            context->GetValue<Unit*>("current target")->Set(nullptr);
            bot->AttackStop();
        }

    public:

        virtual void Qualify(const std::string& qualifier) override
        {
            Qualified::Qualify(qualifier);

            // Get the distance from the qualified spell given
            if (!qualifier.empty())
            {
                spellName = Qualified::getMultiQualifierStr(qualifier, 0, "::");

                float maxSpellRange;
                if (ai->GetSpellRange(spellName, &maxSpellRange))
                {
                    // A spell centred on the caster (Psychic Scream, range 0) hits within melee reach; a 0 yd reach
                    // is never met, so two priests stood 1 yd apart re-running the walk and never cast (live 2026-12-05).
                    range = maxSpellRange > 0.0f ? maxSpellRange : ATTACK_DISTANCE;
                }
            }
        }

        bool Execute(Event& event) final
        {
            Unit* const target = GetTarget();
            if (HunterMeleeBlocksRangedReach(target))
                return false;
            if (!playerOrder && BossBeforeRangedAdd(ai, bot, target))
                return false;
            bool const paced = PacesGroundReach();
            if (paced && GroundReachHeld(ai, target))
                return false;
            if (GroundFightApproachBlocked(ai, target))
            {
                if (paced)
                    NoteGroundReachRefused(ai, target);
                return RecoverRefusedMelee(target);
            }
            bool const water = InWaterForApproach(bot) || InWaterForApproach(target);
            if (water && SurfacingForBreath(ai))
                return false;
            if (!water)
                RememberPlayerGroundWalk(ai);
            uint32 const splineBefore = bot->movespline->GetId();
            groundFightTarget = target;
            bool const moved = ExecuteReach(event);
            groundFightTarget = nullptr;
            uint32 const splineAfter = bot->movespline->GetId();
            if (!water && !moved)
            {
                if (bot->movespline->Finalized())
                    RestorePlayerGroundWalk(ai);
                if (paced)
                    NoteGroundReachRefused(ai, target);
                if (RecoverRefusedMelee(target))
                    return true;
            }
            else if (paced && moved && splineBefore != splineAfter && !bot->movespline->Finalized())
                NoteGroundReachSpline(ai, target, splineAfter);
            if (target && splineBefore != splineAfter && bot->IsValidAttackTarget(target) &&
                (bot->GetMap()->IsDungeon() || bot->GetMap()->IsRaid()))
            {
                auto& wait = AI_VALUE(LastMovement&, "last movement").playerChaseWait;
                if (wait.splineId != splineAfter)
                {
                    wait.reachTarget = target->GetGUID();
                    wait.reachSplineId = splineAfter;
                    wait.reachPlayerOrdered = playerOrder;
                }
            }
            return water ? WaterMovementResult(moved, splineBefore, target) : moved;
        }

    protected:
        bool WaitNearPlayer(Unit* target);
        bool RecoverRefusedMelee(Unit* target);

        bool HunterMeleeBlocksRangedReach(Unit* target) const
        {
            return bot->GetClass() == CLASS_HUNTER && range > ATTACK_DISTANCE && !RequiresAttackableTarget() &&
                target && !ai->HasStrategy("ranged", BotState::BOT_STATE_COMBAT) && !sServerFacade.IsFriendlyTo(bot, target);
        }

        virtual bool ExecuteReach(Event& event)
        {
            Unit* target = GetTarget();
            // Patchwerk: DPS do not walk in during the opening hold.
            if (target && target->GetEntry() == 16028 && PatchwerkDpsOpeningHold(ai))
                return false;
            if (target)
            {
                UpdateMovementState();

                const float distanceToTarget = bot->GetDistance(target);
                const bool isFriend = sServerFacade.IsFriendlyTo(bot, target);
                bool const waterSupport = isFriend && (InWaterForApproach(bot) || InWaterForApproach(target));
                const bool inLos = waterSupport || (bot->GetClass() == CLASS_MAGE && bot->IsHostileTo(target)) ?
                    SightCastSees(bot, target) :
                    bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
                if (waterSupport && inLos && IsWithinReach(target))
                    return false;
                bool const rangedReach = range > ATTACK_DISTANCE && !RequiresAttackableTarget();
                bool const ownSide = rangedReach && UsesOwnSideReach(range);
                OwnSideReachStep ownSideStep = OwnSideReachStep::NormalChase;

                if (rangedReach)
                {
                    bool belowMinRange = false;
                    bool const inRange = (ownSide || waterSupport) ? IsWithinReach(target, &belowMinRange) :
                        RangedApproachInPosition(distanceToTarget, range, true);
                    if (ownSide)
                        ownSideStep = OwnSideReachStepFor(ownSide, inLos, inRange, belowMinRange);
                    if (ownSideStep == OwnSideReachStep::Hold)
                        return false;
                    if ((ownSide ? ownSideStep == OwnSideReachStep::Stop : inLos && inRange) &&
                        !TortoiseBots::bg::BgObjectiveWalkHolds(bot))
                    {
                        if (!ownSide && !bot->IsStopped())
                            ai->StopMoving();
                        return true;
                    }
                }

                // Ignore movement if too far
                float chaseDist = range;
                // #1265: a chase of a hostile unit beyond the current row's ledge line is not taken, before any
                // movement (a step-down, a near point, a path walk or a chase) is dispatched; a friendly reach stays.
                if (!isFriend && LedgeHoldReachHeld(ai, bot, target))
                    return NoteReachHeld(ai, MOVE_FAIL_HELD_LEDGE);
                if (!isFriend && PlayerChaseHeld(ai, bot, target, -1.0f, nullptr, true))
                    return getName() == "reach melee" ? NoteReachHeld(ai, MOVE_FAIL_HELD_CLEAR_IDLE)
                                                     : WaitNearPlayer(target);
                // A player's dungeon group: no walk to an enemy through a shut door.
                if (!isFriend && ai::PlayerDungeonEnemyBehindDoor(ai, bot, target, false, range))
                    return NoteReachHeld(ai, MOVE_FAIL_HELD_SHUT_DOOR);
                // TortoiseBots.Run.HoldClearOfIdle / RestChaseClear: judge where this reach will really end: the stop band
                // it walks to with sight, near the target when a hostile target is out of sight (its walk goes on to get
                // sight). Inside the band with sight it stays put and casts.
                if (!isFriend && IdleClearReachHeld(ai, bot, target,
                        ai::IdleClearReachStopYd(range, inLos, sPlayerbotAIConfig.contactDistance), false, true))
                    return NoteReachHeld(ai, MOVE_FAIL_HELD_CLEAR_IDLE);
                // dmn-r10: the moves below are a support walk (a friendly target) or a hostile reach, whatever they call: the stand-leash
                // policy's row for them. A hostile reach's destination is StandPullLeashReach's; its route is the policy's.
                LeashSourceScope const leashScope(*this, isFriend ? StandLeashSource::SupportWalk : StandLeashSource::HostileReach);

                // Stand-still clock: counts time in which neither the bot nor its target made
                // headway, and is re-anchored on everything that makes "not moving" mean nothing -
                // a different reach target, a gap since the last reach attempt (the bot was
                // resting, looting, travelling or in another engine), the bot being held in place
                // or busy (rooted, stunned/feared/confused, sitting, casting), the bot taking a
                // step, or the target closing two yards. Without those resets a bot that stood
                // still for 10 s while eating would give up on the first tick of its next pull.
                {
                    uint32 const nowMs = WorldTimer::getMSTime();
                    bool const idleGap = lastExecuteMs == 0 || nowMs - lastExecuteMs > kStandResetMs;
                    bool const held = bot->m_movementInfo.HasMovementFlag(MOVEMENTFLAG_ROOT) || bot->HasUnitState(UNIT_STAT_NO_FREE_MOVE) ||
                        bot->GetStandState() != UNIT_STAND_STATE_STAND ||
                        bot->IsNonMeleeSpellCast(true, false, true);
                    float const dxStood = bot->GetPositionX() - stoodX;
                    float const dyStood = bot->GetPositionY() - stoodY;
                    bool const botMoved = (dxStood * dxStood + dyStood * dyStood) > 4.0f;
                    bool const targetClosed = stoodDist > 0.0f && (stoodDist - distanceToTarget) > 2.0f;
                    if (stoodSinceMs == 0 || idleGap || held || botMoved || targetClosed ||
                        stoodTarget != target->GetGUID())
                    {
                        stoodSinceMs = nowMs;
                        stoodX = bot->GetPositionX();
                        stoodY = bot->GetPositionY();
                        stoodDist = distanceToTarget;
                        stoodTarget = target->GetGUID();
                    }
                    // Allow the scheduled movement delay before declaring a gap:
                    // WaitForReach can deliberately sleep longer than two seconds.
                    // Time spent fighting/casting between attempts is not headway.
                    bool const reachIdleGap = lastExecuteMs == 0 ||
                        uint64(nowMs - lastExecuteMs) > uint64(GetDuration()) + kStandResetMs;
                    if (reachIdleGap || held)
                        noLosTarget = ObjectGuid();
                    lastExecuteMs = nowMs;
                }

                // R2 (fair-fight losses): never take the first step after a
                // mob that is evading — it is walking home invulnerable, and
                // following drags the fight back into its camp (EvadeProbe
                // homedist p90 99 yd). The stand-still clock above already
                // ran, so the 10 s no-move backstop keeps ticking; the 15 s
                // no-headway give-up below stays the wedge backstop. A mob
                // the core merely flags unreachable is still damaging, so it
                // keeps the order and falls through to the movement and the
                // give-up: dropping it left the bot standing in combat
                // without a swing while "has attackers" held it there.
                if (target->IsCreature())
                {
                    Creature* creature = static_cast<Creature*>(target);
                    if (ai::ShouldNotChaseEvader(creature->IsInEvadeMode()))
                    {
                        Position const respawn = creature->GetRespawnPosition(nullptr);
                        float homeX = respawn.GetPositionX(), homeY = respawn.GetPositionY(), homeZ = respawn.GetPositionZ(), homeO = respawn.GetOrientation();
                        Position const& startHome = creature->GetHomePosition();
                        float combatStartX = startHome.GetPositionX(), combatStartY = startHome.GetPositionY(), combatStartZ = startHome.GetPositionZ();
                        ai::EvadeChaseState state;
                        state.evading = true;
                        state.unreachable = creature->CanNotReachTarget();
                        state.homeDistanceYd = creature->GetDistance2d(homeX, homeY);
                        state.combatStartDistanceYd = creature->GetDistance2d(combatStartX, combatStartY);
                        if (ai::ShouldDropDraggedTarget(state))
                            DropAttackTarget();
                        return false;
                    }
                }

                // TortoiseBots.Run.RunnerGuard: the chase of a runner ends at an idle pack's reach (a player's order is obeyed).
                if (!isFriend && ai::RunnerGuardStopsWalk(ai, bot, target))
                {
                    if (!bot->IsStopped())
                        ai->StopMoving();
                    DropAttackTarget();
                    return false;
                }

                // #947 (mara-10): a runner (fleeing at low health, feared, confused) is not chased into a damaging liquid: the bot
                // stops at the liquid's edge and drops this attack order. Nothing is remembered (no "unreachable targets" entry):
                // the next tick judges the runner afresh, so one that stops running, leaves the liquid or turns on a party member
                // is a normal target at once. A bot that itself stands in the damaging liquid does not stop there: it walks out to
                // dry ground (the nearest dry floor point around it).
                if (!isFriend)
                {
                    float exitX = 0.0f, exitY = 0.0f, exitZ = 0.0f;
                    ai::RunnerChase const decision = ai::DecideRunnerChaseAt(bot, target, AttackersValue::IsRunningMob(target), exitX, exitY, exitZ, dryExit);
                    if (decision == ai::RunnerChase::WalkOut)
                    {
                        if (MoveTo(target->GetMapId(), exitX, exitY, exitZ, false, false, false, false, "move_reach"))
                        {
                            ai->TellDebug(GetMaster(), "Walking out of a damaging liquid", "debug move");
                            return true;
                        }
                        ai::DryExitCacheHoldNone(dryExit, WorldTimer::getMSTime());   // refused: no search for a second
                    }
                    if (decision != ai::RunnerChase::Chase)
                    {
                        if (!bot->IsStopped())
                            ai->StopMoving();
                        DropAttackTarget();
                        ai->TellDebug(GetMaster(), "Not chasing " + std::string(target->GetName()) + " into a damaging liquid", "debug move");
                        return false;
                    }
                }

                if (range > 0.0f)
                {
                    // Stand at the stop band inside the range envelope, not at
                    // its rim: a bot there casts instead of stepping again,
                    // and a small step by the target does not kick the reach
                    // back off (RangedApproachPolicy.h).
                    const float preferredDist = RangedApproachStopDistance(range);
                    chaseDist = inLos ? preferredDist : (isFriend ? std::min(distanceToTarget * 0.9f, preferredDist) : preferredDist);
                    chaseDist = std::max(chaseDist - sPlayerbotAIConfig.contactDistance, 0.0f);
                }

                if (inLos && !isFriend)
                {
                    LastMovement& lm = AI_VALUE(LastMovement&, "last movement");
                    ResetRangedLosSearch(AI_VALUE(LastMovement&, "last movement").rangedLosSearch);
                    ResetRangedLosTargetTries(lm.rangedLosSearch, GuidKeyCompat(target->GetGUID()));
                }

                if (range > ATTACK_DISTANCE && !RequiresAttackableTarget() && !isFriend)
                {
                    Unit* const targetVictim = target->GetVictim();
                    Player* const victimOwner = targetVictim ? targetVictim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
                    bool const onOurGroup = victimOwner && (victimOwner == bot || bot->IsInSameRaidWith(victimOwner));
                    if (RangedReachWaitsForTarget(target->m_movementInfo.HasMovementFlag(MOVEMENTFLAG_MASK_MOVING), onOurGroup, inLos))
                        return false;
                }

                if (MoveStyleValue::WaitForEnemy(ai) && target->m_movementInfo.HasMovementFlag(MOVEMENTFLAG_MASK_MOVING) &&
                        sServerFacade.isInFront(target, bot, sPlayerbotAIConfig.sightDistance, CAST_ANGLE_IN_FRONT) &&
                        sServerFacade.IsDistanceGreaterThan(distanceToTarget, sPlayerbotAIConfig.tooCloseDistance))
                {
                    if (!isFriend)
                        arrivalTarget = target->GetGUID();
                    return true;
                }

                // A hostile target that stays out of line of sight while the bot makes no
                // headway towards it will not be reached from here (a kobold inside a mine,
                // the bot on the hill above it - measured: 57 such episodes of 6 minutes on
                // average in one night, ended only by "combat long stuck"). Headway is
                // getting closer or walking a detour around the obstacle; waiting for an
                // approaching enemy (above) does not count either way. Without headway for
                // 15 s the target goes on the "unreachable targets" list for five minutes
                // (honoured by AttackersValue::IgnoreTarget) and "invalid target" selects
                // something else. A target that is attacking the bot is never given up on
                // while it can reach the bot at all: it is reachable, or it will come to us.
                // A creature in evade mode, or one the core has flagged as unable to reach the
                // bot, is the exception (see TargetCannotBeReached); and a target the bot has
                // not walked towards for kNoMoveMs while out of its reach is given up on as
                // well, whatever the creature does.
                // Measured after the first version (300 bots, one hour): the give-up only fired
                // without line of sight, so a target in plain sight across a fence, a cliff or a
                // stream was chased for minutes ("inLos=true, 54 yd, 100 s"); and the list was
                // per creature, so a mine full of kobolds was given up on one at a time. Now:
                // no headway for 15 s counts with or without line of sight (a rooted or stunned
                // bot is not judged), and the kind of creature is given up on as well.
                if (!isFriend && !bot->m_movementInfo.HasMovementFlag(MOVEMENTFLAG_ROOT) && !bot->HasUnitState(UNIT_STAT_NO_FREE_MOVE))
                {
                    uint32 const nowMs = WorldTimer::getMSTime();
                    float const dxStart = bot->GetPositionX() - noLosStartX;
                    float const dyStart = bot->GetPositionY() - noLosStartY;
                    bool const detour = (dxStart * dxStart + dyStart * dyStart) > 8.0f * 8.0f;
                    if (noLosTarget != target->GetGUID() || distanceToTarget < noLosBestDist - 2.0f || detour)
                    {
                        noLosTarget = target->GetGUID();
                        noLosSinceMs = nowMs;
                        noLosBestDist = distanceToTarget;
                        noLosStartX = bot->GetPositionX();
                        noLosStartY = bot->GetPositionY();
                    }

                    // The clock above restarts whenever the creature wanders two yards closer or
                    // the order moves to another creature of the same kind - on a field of wandering
                    // mobs it can go an hour without firing (measured: repeats=3..14 on one creature,
                    // orders spread over 50 minutes). The stand-still clock anchored in Execute looks
                    // only at the bot, so "not a single step for kNoMoveMs while the target is out of
                    // the bot's reach and the bot is not fighting it" is a give-up of its own. That is
                    // the shape of the frozen pool: the chase path came back empty (the core's chase
                    // generator returns without launching a spline when the path to the target is
                    // NOPATH or incomplete in sight) while ChaseTo still reported success, so nothing
                    // else ever noticed the bot was not moving.
                    bool const cannotBeReached = TargetCannotBeReached(target);
                    // A creature that is running (feared or fleeing at low health) is a live fight,
                    // not a stuck spot: the bot keeps after it instead of abandoning a nearly dead
                    // mob and blacklisting its kind.
                    bool const runner = target->HasUnitState(UNIT_STATE_FLEEING | UNIT_STATE_CONFUSED);
                    // A creature in sight that is hitting one of us - the bot, its master, a group
                    // member or one of their pets - is a live fight, not a stuck spot, the same as
                    // one hitting the bot. In a party it often turns to the mage or healer, and the
                    // clock above was last anchored when the bot first closed in, so the first
                    // "reach melee" after the turn gave up on it at once: the rogue and the tank
                    // dropped a 30000-HP wolf mid-fight, and the five-minute "unreachable entries"
                    // mark then kept the tank off the next two wolves of that kind.
                    Unit* const victim = target->GetVictim();
                    Player* const victimPlayer = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
                    bool const hitsOurSide = victim == bot || (target->IsCreature() && victimPlayer &&
                        (bot->IsInSameRaidWith(victimPlayer) || victimPlayer == GetMaster()));
                    bool const needsReach = cannotBeReached || !inLos || !IsWithinReach(target);
                    bool const noHeadway = needsReach && !runner && nowMs - noLosSinceMs >= kNoHeadwayMs &&
                        (!hitsOurSide || !inLos || cannotBeReached);
                    bool const outOfReach = range > 0.0f
                        ? distanceToTarget > range * 1.4f
                        : !bot->IsWithinMeleeRange(target);
                    bool const fighting = !cannotBeReached && (bot->IsInCombat() || target->GetVictim() == bot);
                    bool const stoodStill = !runner && outOfReach && !fighting && nowMs - stoodSinceMs >= kNoMoveMs;

                    // Group instance targets remain the party's fight even when reach
                    // stalls. Do not blacklist the boss or discard the attack order.
                    bool const groupInstanceFight = bot->GetGroup() && bot->GetMap() && bot->GetMap()->IsDungeon();
                    bool const orderedDummy = ExemptOrderedTrainingDummyFromGiveUp(
                        AttackersValue::IsTrainingDummyUnit(target),
                        context->GetValue<ObjectGuid>("explicit attack target")->Get() == target->GetGUID());
                    if (!groupInstanceFight && !orderedDummy && (noHeadway || stoodStill))
                    {
                        // The attacker exception only holds in sight: a mob that "attacks" the bot
                        // from out of sight for 15 s without closing in is stuck as well (a Wendigo in
                        // its cave kept a mage as its victim for four minutes at 44 yd).
                        std::map<ObjectGuid, uint32>& unreachable = context->GetValue<std::map<ObjectGuid, uint32>&>("unreachable targets")->Get();
                        auto const known = unreachable.find(target->GetGUID());
                        bool const alreadyGivenUp = known != unreachable.end() && nowMs < known->second;
                        unreachable[target->GetGUID()] = nowMs + 5 * MINUTE * IN_MILLISECONDS;
                        if (target->IsCreature())
                            context->GetValue<std::map<uint32, uint32>&>("unreachable entries")->Get()[target->GetEntry()] = nowMs + 5 * MINUTE * IN_MILLISECONDS;

                        // Drop the order with it: the blacklist only steers the next pick, while the
                        // order the bot already holds keeps it in combat with a creature it cannot
                        // reach. Clearing it lets CombatEndTrigger fire and the non-combat engine
                        // (travel, grind, loot) run again.
                        DropAttackTarget();

                        if (alreadyGivenUp)
                        {
                            // A second reach action (melee and spell both track the target) - one
                            // give-up is enough, no second log row and no second anomaly.
                            noLosTarget = ObjectGuid();
                            return false;
                        }
                        ai->TellDebug(GetMaster(), "Giving up on " + std::string(target->GetName()) +
                            (stoodStill && !noHeadway ? " - out of reach, not a step taken for 10 s"
                                : inLos ? " - in sight but no headway for 15 s" : " - out of line of sight, no headway for 15 s"), "debug move");

                        // Second give-up within three minutes: the whole spot is bad (a cave mouth with
                        // troggs, trolls and wolves - measured: one bot gave up on six kinds in twenty
                        // minutes and never left). Every hostile kind in sight goes on the list, so the
                        // grind destinations here drop and the bot moves on.
                        if (lastGiveUpMs && nowMs - lastGiveUpMs <= 3 * MINUTE * IN_MILLISECONDS)
                            ++giveUpsInARow;
                        else
                            giveUpsInARow = 1;
                        lastGiveUpMs = nowMs;

                        // The give-up had no event of its own: it was only visible through its
                        // effects (EvadeProbe samples, the frozen/stationary rates) unless
                        // unreachable_targets.csv happened to be enabled, so the fix could
                        // never be judged from a pool run. One line per give-up - the duplicate
                        // guard above returns before this point - carrying the reason, the
                        // creature kind, the distance and the streak length so "gave up on a
                        // wedged creature" is separable from "retreated from a bad spot".
                        // ReachGiveUp (not GrindGiveUp): this is the reach action's give-up,
                        // and the melee/spell/pull variants all funnel through here.
                        char const* giveUpReason = stoodStill && !noHeadway ? "no-move"
                            : inLos ? "no-headway-los" : "no-headway-nolos";
                        sPlayerbotAIConfig.logEvent(ai, "ReachGiveUp", target->GetName(),
                            std::string(giveUpReason) + "|entry=" + std::to_string(target->GetEntry()) +
                            "|dist=" + std::to_string((int)distanceToTarget) + "|los=" + (inLos ? "1" : "0") +
                            "|repeat=" + std::to_string(giveUpsInARow));
                        if (giveUpsInARow >= 2)
                        {
                            giveUpsInARow = 0;
                            std::map<uint32, uint32>& kinds = context->GetValue<std::map<uint32, uint32>&>("unreachable entries")->Get();
                            uint32 blocked = 0;
                            std::list<ObjectGuid> inSight = AI_VALUE(std::list<ObjectGuid>, "possible targets no los");
                            for (ObjectGuid const& guid : inSight)
                            {
                                Unit* unit = ai->GetUnit(guid);
                                if (!unit || !unit->IsCreature() || !sServerFacade.IsHostileTo(bot, unit))
                                    continue;
                                kinds[unit->GetEntry()] = nowMs + 5 * MINUTE * IN_MILLISECONDS;
                                ++blocked;
                            }
                            ai->TellDebug(GetMaster(), "Leaving this spot - second give-up within three minutes, " + std::to_string(blocked) + " kinds set aside", "debug move");
                            if (sPlayerbotAIConfig.hasLog("unreachable_targets.csv"))
                            {
                                time_t const nowSpot = time(nullptr);
                                char stampSpot[32];
                                strftime(stampSpot, sizeof(stampSpot), "%Y-%m-%d %H:%M:%S", localtime(&nowSpot));
                                std::ostringstream outSpot;
                                outSpot << stampSpot << "," << bot->GetName() << "," << bot->GetLevel() << ",SPOT," << blocked << ",leave";
                                sPlayerbotAIConfig.log("unreachable_targets.csv", outSpot.str().c_str());
                            }
                        }
                        if (sPlayerbotAIConfig.hasLog("unreachable_targets.csv"))
                        {
                            time_t const now = time(nullptr);
                            char stamp[32];
                            strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", localtime(&now));
                            std::ostringstream out;
                            out << stamp << "," << bot->GetName() << "," << bot->GetLevel() << "," << target->GetName() << "," << (int)distanceToTarget << "," << (inLos ? "los" : "nolos");
                            sPlayerbotAIConfig.log("unreachable_targets.csv", out.str().c_str());
                        }
                        noLosTarget = ObjectGuid();
                        stoodSinceMs = 0;
                        return false;
                    }
                }
                else
                {
                    noLosTarget = ObjectGuid();
                }

                if (ai->HasStrategy("debug move", BotState::BOT_STATE_NON_COMBAT))
                {
                    std::ostringstream out;
                    out << "Moving to reach " << ChatHelper::formatWorldobject(target);
                    ai->TellPlayerNoFacing(GetMaster(), out);
                }

                // Player control first: a reach for the bot's player-issued attack target carries that identity into its moves,
                // so the stand-pull leash lets the walk and chase through while the party's own reaches keep it.
                ObjectGuid const orderedTarget = !isFriend && StandPullPlayerOrdered(ai, target->GetGUID()) ? target->GetGUID() : ObjectGuid();
                LeashOrderScope const leashOrderScope(*this, orderedTarget);

                // TortoiseBots.Run.OwnStepsShutDoors: a buff's walk is one of the fixed own steps; a shut DOOR on the way
                // refuses the walk (returns false: the next action gets its turn).
                if (IsBuffWalkTarget() && target->IsInWorld() && target->GetMapId() == bot->GetMapId() &&
                    ai::OwnStepShutDoorPathVetoed(ai, bot, target->GetPositionX(), target->GetPositionY(),
                        target->GetPositionZ(), "buff walk"))
                    return false;

                if (!isFriend)
                    if (auto const moved = MeshHoleUnitWalk(target, chaseDist, MeshHoleSpellRange(), false,
                            [&] { return IsWithinReach(target); }))
                    {
                        if (*moved)
                            arrivalTarget = target->GetGUID();
                        return *moved;
                    }

                // Inside a dungeon a bot on a navmesh island (a raised dais the
                // mesh does not link to the floor) has only a partial path that
                // ends at its feet: the chase stands still and the walk below
                // shuffles a yard. It steps down off the edge instead, for every
                // reach (melee, spell, heal, pull); see StepDownOffLedge.
                // A run's healer (HealSightWalkPolicy.h): no step while a pull is on its way, and never one that wakes a sleeper.
                HealSightFacts const ledge = HealSightFactsOf(ai, bot, target, range);
                if (!HealSightNoLedgeStep(ledge) &&
                    StepDownOffLedge(target, ledge.keyOn && ledge.inRun && ledge.healer, CheckSpellReachIdle(target)))
                    return true;

                if (inLos && isFriend && (range <= ai->GetRange("follow")))
                {
                    if (auto const swim = TrySwimApproach(target, chaseDist, "move_reach"))
                        return *swim;
                    // dmn-r10: the near point is the core's; each candidate is a point move of the support walk, judged (destination and
                    // route) by the stand-leash policy in MoveTo2 and its dispatch.
                    return MoveNear(target, chaseDist);
                }
                else
                {
                    // A ranged walk at a hostile is watched until the target is in sight and reach (RangedReachWalkSupervise).
                    bool const watch = !isFriend && range > ATTACK_DISTANCE && !RequiresAttackableTarget();
                    uint32 const splineBefore = bot->movespline->GetId();
                    bool const moved = MoveIntoRange(target, chaseDist);
                    if (moved && !isFriend)
                        arrivalTarget = target->GetGUID();
                    // Asked after the move: a hunter's walk may have fallen back to melee inside it, and that walk is not ours.
                    if (bot->movespline->GetId() != splineBefore &&
                        (bot->GetClass() != CLASS_HUNTER || ai->HasStrategy("ranged", BotState::BOT_STATE_COMBAT)))
                    {
                        bool const ownSideWalk = ownSide && ownSideStep != OwnSideReachStep::NormalChase &&
                            moved && UsesOwnSideReach(range);
                        if (ownSideWalk || (watch && ai->IsRanged(bot)))
                        {
                            LastMovement& lm = AI_VALUE(LastMovement&, "last movement");
                            // WalkIntoSight already records this spline with its own stopping rule.
                            if (ownSideWalk && lm.reachWalkSight && lm.reachWalkSplineId == bot->movespline->GetId())
                                return moved;
                            lm.reachWalkSplineId = bot->movespline->GetId();
                            lm.reachWalkRange = range;
                            lm.reachWalkTarget = target->GetGUID();
                            lm.reachWalkSight = false;
                            lm.reachWalkOwnSide = ownSideWalk;
                            lm.reachWalkSpell = ownSideWalk ? spellName : std::string();
                        }
                    }
                    return moved;
                }
            }

            return false;
        }

        // How a reach action closes the distance to its target. The default is
        // the mature core chase, except for a ranged reach in sight inside a
        // dungeon, which walks the navmesh path instead (MoveIntoRangeAlongPath);
        // a hovering hostile gets the combat-reach-aware walk first
        // (MoveIntoRangeUnderHover, AiPlayerbot.RangedReachHoverTarget); an
        // explicit ranged pull overrides it with a point move to
        // a firing position (see ReachPullAction and issue #389).
        virtual bool MoveIntoRange(Unit* target, float distance)
        {
            SpellReachWalkCheck check{bot, {}};
            SpellReachRetry* retry = nullptr;
            SpellReachRetry attempt;
            bool pathCooling = false;
            if (CheckSpellReachIdle(target))
            {
                LastMovement& lm = AI_VALUE(LastMovement&, "last movement");
                retry = &lm.spellReachRetry;
                attempt = {GuidKeyCompat(target->GetGUID()),
                    {target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()}, WorldTimer::getMSTime()};
                if (!SpellReachSearchDue(*retry, attempt.target, attempt.position, attempt.refusedMs))
                    return NoteReachHeld(ai, MOVE_FAIL_HELD_CLEAR_IDLE);
                check.retrying = retry->target != 0;
                *retry = {};
                ai::CollisionIdlePacksRead(ai, bot, check.packs);
                // A path failure on this tick should still get one try at the fallback.
                pathCooling = !check.packs.empty() && !check.retrying &&
                    RangedPathApproachFailCooldownActive(lm.rangedLosSearch, attempt.target, attempt.refusedMs);
            }

            if (sPlayerbotAIConfig.rangedReachHoverTarget && MoveIntoRangeUnderHover(target, distance, check))
                return true;

            // On a run a healer out of sight of a hurt friend walks until he sees him, or holds; never the walks below.
            HealSightFacts const facts = HealSightFactsOf(ai, bot, target, range);
            bool const wanted = HealSightWalkWanted(facts);
            if (InWaterForApproach(bot) && InWaterForApproach(target) && !HealSightHeldByPull(facts))
            {
                auto const clear = [&](WorldPosition const& point)
                {
                    if (!check.Clear(point))
                        return false;
                    if (!wanted)
                        return true;
                    std::vector<G3D::Vector3> const leg = WorldPosition().toPointsArray({WorldPosition(bot), point});
                    return !HealSightWalkWakes(ai, bot, point, &leg);
                };
                float const swimStop = distance > 0.0f ? distance : bot->GetMeleeRange(target) - 0.5f;
                if (auto const swim = TrySwimApproach(target, swimStop, "move_reach", false, clear))
                    return *swim;
            }
            HealSightStep const sight =
                HealSightStepFor(HealSightHeldByPull(facts), wanted, wanted && WalkIntoSight(target, false));
            if (sight == HealSightStep::Hold)
            {
                LastMovement& lm = AI_VALUE(LastMovement&, "last movement");
                lm.healSightRefused = target->GetGUID();
                lm.healSightRefusedMs = WorldTimer::getMSTime();
            }
            if (sight != HealSightStep::Other)
                return sight == HealSightStep::Walk;

            if (MoveIntoRangeAlongPath(target, distance, check))
                return true;

            if (MoveIntoRangeToLos(target, distance, check))
                return true;

            // The core chase is a walk like the others: a hostile unit the member would have to leave the fight tether's bound for is
            // no chase either, and the chase of this target ends where one runs. A friendly reach (a healer's walk to its patient) is
            // not asked: the envelope is the hostile pick's, and reaching the patient outranks it, as in the path walk's own check.
            if (!sServerFacade.IsFriendlyTo(bot, target))
            {
                if (LedgeHoldReachHeld(ai, bot, target))
                    return NoteReachHeld(ai, MOVE_FAIL_HELD_LEDGE);
                if (FightTetherReachHeld(ai, bot, target, range))
                    return NoteReachHeld(ai, MOVE_FAIL_HELD_TETHER);
                // A far or out-of-sight unit is handed to a walk to its own spot inside ChaseTo, so that spot is the walk's end: one
                // the bound does not hold back is no chase, or the member walks out of the bound and is walked back from there. The
                // measure is the one ChaseTo takes (centre to centre), not Unit::GetDistance's edge-to-edge. The bound is asked first
                // and the sight ray only for a spot outside it, both after the tether is read: with no tether neither runs.
                if (!FightTetherAllowsPoint(ai, bot, target->GetPositionX(), target->GetPositionY(),
                        target->GetPositionZ()))
                {
                    WorldPosition const botPosition(bot);
                    WorldPosition const targetPosition(target);
                    bool const handOff = botPosition.distance(targetPosition) > sPlayerbotAIConfig.sightDistance ||
                        !bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
                    if (handOff)
                        return false;
                }
            }

            // dmn-r10: a friendly walk (a healer's reach to its patient) under the stand pull's leash is no core chase: a chase generator
            // follows its patient wherever the patient goes (Maraudon orange step 286: 33 walks after out-of-range patients). It is a point
            // move to the patient's own place or to the edge toward it, judged and routed by the policy; no leash: the chase as before.
            if (sServerFacade.IsFriendlyTo(bot, target))
            {
                float leashX = 0.0f, leashY = 0.0f, leashZ = 0.0f;
                switch (StandLeashFriendlyChase(ai, bot, target, leashX, leashY, leashZ))
                {
                    case StandLeashChase::Held: return false;
                    case StandLeashChase::Point: return MoveTo(target->GetMapId(), leashX, leashY, leashZ);
                    case StandLeashChase::Free: break;
                }
            }

            bool chase = check.packs.empty();
            if (!chase && ai->IsSafe(target))
            {
                WorldPosition const targetPosition(target);
                bool const handOff = WorldPosition(bot).distance(targetPosition) > sPlayerbotAIConfig.sightDistance ||
                    !bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
                // The far or hidden chase walks to the target itself. A visible chase can move past a checked stop.
                if (handOff)
                    chase = !check.refused && check.Clear(targetPosition);
                else if (distance > 0.0f && !pathCooling)
                {
                    ApproachPoint const from{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
                    ApproachPoint const stop = SpellReachStopPoint(from, attempt.position, distance);
                    WorldPosition const destination(bot->GetMapId(), stop.x, stop.y, stop.z);
                    if (ApproachDistanceSq(from, stop) > 0.0f && check.Clear(destination))
                    {
                        if (MoveTo(destination.getMapId(), stop.x, stop.y, stop.z,
                                false, false, false, false, "move_reach"))
                            return true;
                        LastMovement& lm = AI_VALUE(LastMovement&, "last movement");
                        NoteRangedPathApproachResult(lm.rangedLosSearch, attempt.target, attempt.refusedMs, false);
                    }
                }
            }

            if (chase && !check.refused)
                return ChaseTo(target, distance, ReachChaseAngle(bot, target, sPlayerbotAIConfig.chaseKeepsSide));
            if (check.refused)
            {
                *retry = attempt;
                if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE &&
                    sServerFacade.GetChaseTarget(bot) == target)
                    ai->StopMoving();
                if (PlayerLeashPositioningApplies(ai, bot, target))
                    TellPlayerLeashHeld(ai, bot);
                return NoteReachHeld(ai, MOVE_FAIL_HELD_CLEAR_IDLE);
            }
            return false;
        }

        // Inside a dungeon the core's chase generator refuses a destination
        // that is not melee-reachable from the target and stands still while
        // the target is in sight (TargetedMovementGenerator), so a healer or
        // caster out of range but in sight of its target never closed the gap:
        // in Uldaman (2026-10-12) a mage stood 20 s at 35 yd on "reach spell",
        // and a priest stayed at the entrance 38 yd from the fight on "reach
        // party member to heal" (the same core rule as the pull in #389). Port of mod-playerbots ReachCombatTo: take the navmesh
        // path to the target (complete or partial), walk it back from the
        // target end to the first point within `distance` that still sees the
        // target (a partial path never parks the bot out of sight), and
        // point-move there. False leaves the move to the chase:
        // outside dungeons, within melee distance, no usable path
        // or point, a hazard at the point, or a move that does not start.
        bool MoveIntoRangeAlongPath(Unit* target, float distance, SpellReachWalkCheck& check)
        {
            Map* map = bot->GetMap();
            if (!map || !target || bot->GetTransport())
                return false;

            // Cheap gates first: the open world never pays the sight ray below,
            // and a bot already walking its approach never pays a second path
            // search. MoveTo relaunches the spline every call, so without this
            // the reach re-pathed and restarted the walk on every tick.
            bool const rangedReach = range > ATTACK_DISTANCE && !RequiresAttackableTarget();
            if (!rangedReach)
                return false;
            bool const partyHunter = bot->GetClass() == CLASS_HUNTER && GetMaster() && bot->GetGroup();
            bool const inDungeonGroup = map->IsDungeon() && bot->GetGroup();
            bool const mageWithSight = bot->GetClass() == CLASS_MAGE && bot->IsHostileTo(target) &&
                bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
            if (!UseRangedApproach(map->IsDungeon() || partyHunter || mageWithSight, distance, ATTACK_DISTANCE))
                return false;

            if (!bot->IsStopped() && !bot->movespline->Finalized())
                return (!InWaterForApproach(bot) && !InWaterForApproach(target)) || WaterMovementLive(target);

            if (!ai->CanMove() || !ai->IsSafe(target))
                return false;

            uint64 const targetRaw = GuidKeyCompat(target->GetGUID());
            uint32 const nowMs = WorldTimer::getMSTime();
            LastMovement& lm = AI_VALUE(LastMovement&, "last movement");
            if (!check.retrying && RangedPathApproachFailCooldownActive(lm.rangedLosSearch, targetRaw, nowMs))
                return false;

            // Out of sight the chase would walk to the target's own spot and
            // no tick stops it on the way (casts are refused while moving),
            // so the path point below is picked without sight as well.
            bool const startInSight = mageWithSight ? SightCastSees(bot, target) :
                bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
            if (!check.retrying && RangedPathApproachOnCooldown(lm.rangedLosSearch, targetRaw, nowMs, startInSight))
                return false;

            auto failApproach = [&]() -> bool
            {
                NoteRangedPathApproachResult(lm.rangedLosSearch, targetRaw, nowMs, false);
                return false;
            };

            WorldPosition const botPosition(bot);
            WorldPosition const targetPosition(target);

            // getPathStepFrom keeps PATHFIND_NORMAL and PATHFIND_INCOMPLETE, and
            // the core's straight swim line only when all of it lies in water
            // (SwimPathPolicy.h); it drops shortcut / no-path results, so the
            // point is on the navmesh the bot can walk or in the water it swims.
            std::vector<WorldPosition> const path = targetPosition.getPathStepFrom(botPosition, bot);
            if (path.size() < 2)
                return failApproach();

            std::vector<ApproachPoint> points;
            points.reserve(path.size() + 1);
            ApproachPoint front;
            front.x = botPosition.getX();
            front.y = botPosition.getY();
            front.z = botPosition.getZ();
            points.push_back(front);
            for (WorldPosition const& step : path)
            {
                ApproachPoint point;
                point.x = step.getX();
                point.y = step.getY();
                point.z = step.getZ();
                points.push_back(point);
            }

            ApproachPoint goal;
            goal.x = targetPosition.getX();
            goal.y = targetPosition.getY();
            goal.z = targetPosition.getZ();

            // The same heights as the core's IsWithinLOSInMap: each side at its
            // own collision height (Unit::GetLosCheckPosition).
            float const botHeight = bot->GetCollisionHeight();
            float const targetHeight = target->GetCollisionHeight();
            auto const seesTarget = [this, map, &goal, botHeight, targetHeight, target](ApproachPoint const& point)
            {
                if (bot->GetClass() == CLASS_MAGE && bot->IsHostileTo(target) &&
                    !target->IsWithinLOS(point.x, point.y, point.z, LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::M2))
                    return false;
                return map->isInLineOfSight(PhasingHandler::GetEmptyPhaseShift(), point.x, point.y, point.z + botHeight,
                    goal.x, goal.y, goal.z + targetHeight, LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing);
            };

            float const stop = distance + (mageWithSight ? bot->GetCombatReach() + target->GetCombatReach() : 0.0f);
            RangedApproachChoice choice = SelectRangedApproachPoint(points, goal, stop, seesTarget, startInSight);
            if (!choice.valid)
                return failApproach();

            // In a dungeon group the destination must not lie in the aggro
            // range of an idle pack when a closer-to-self point in range and
            // sight exists: walk back along the path to the nearest such
            // point to the bot. None found: keep the choice, the bot must
            // still be able to fight.
            std::vector<ApproachIdlePack> idlePacks;
            if (inDungeonGroup)
            {
                // Around a corner the next pack has no line of sight to the
                // bot yet, so the list without the sight filter is the one
                // that knows it (the flee's own veto reads the same list).
                for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "possible targets no los"))
                {
                    Unit* unit = ai->GetUnit(guid);
                    if (!unit || unit == target || !sServerFacade.IsAlive(unit) || unit->IsFriendlyTo(bot) || unit->GetVictim())
                        continue;
                    Creature* creature = unit->ToCreature();
                    if (!creature)
                        continue;
                    // Its waking range on the approach, the core's own measure (edge to edge), not the attack distance alone.
                    float const radius = ai::AggroWakeRangeYd(creature->GetAttackDistance(bot), creature->m_CombatDistance,
                        creature->GetCombatReach(), bot->GetCombatReach());
                    if (radius <= 0.0f)
                        continue;
                    ApproachIdlePack pack;
                    pack.x = unit->GetPositionX();
                    pack.y = unit->GetPositionY();
                    pack.radius = radius;
                    idlePacks.push_back(pack);
                    if (idlePacks.size() >= 16)
                        break;
                }

                if (!idlePacks.empty())
                {
                    ApproachPoint const botPoint = points.front();
                    auto const packSafe = [&idlePacks, &botPoint, &goal, stop, &seesTarget](ApproachPoint const& point)
                    {
                        return RangedApproachPointSafe(point, goal, botPoint, stop, seesTarget,
                            idlePacks.data(), idlePacks.size());
                    };
                    if (!packSafe(choice.point))
                    {
                        RangedApproachChoice const nearer = StepBackToPackSafePoint(points, choice.point,
                            goal, stop, seesTarget, idlePacks.data(), idlePacks.size());
                        if (nearer.valid)
                            choice.point = nearer.point;
                    }
                }
            }

            // #1049/#1088 r3: a choice outside the fight tether's bound. A path that winds holds in-range, in-sight stretches before
            // the corner, and the last one can lie outside the bound: walk back to the nearest such point inside it (clear of the idle
            // packs read above when there were any). Only when none qualifies is the firing point really outside the bound and the
            // target is held below.
            if (!sServerFacade.IsFriendlyTo(bot, target) &&
                !FightTetherAllowsPoint(ai, bot, choice.point.x, choice.point.y, choice.point.z))
            {
                auto const insideBound = [this](ApproachPoint const& point)
                {
                    return FightTetherAllowsPoint(ai, bot, point.x, point.y, point.z);
                };
                RangedApproachChoice const inside = StepBackToAcceptedPoint(points, choice.point, goal, stop, seesTarget,
                    idlePacks.data(), idlePacks.size(), insideBound);
                if (inside.valid)
                    choice.point = inside.point;
            }

            // A hunter's Auto Shot dead zone (< minRange) cannot be fired from:
            // if the out-of-sight path point landed inside the dead zone, step
            // back along the path to an earlier in-LOS point outside it, or let
            // MoveIntoRangeToLos search for a lateral firing spot / close to melee.
            float minCenterDist = 0.0f;
            if (bot->GetClass() == CLASS_HUNTER && !sServerFacade.IsFriendlyTo(bot, target))
            {
                float shotMax = 0.0f, shotMin = 0.0f;
                if (ai->GetSpellRange("auto shot", &shotMax, &shotMin) && shotMin > 0.0f)
                {
                    minCenterDist = shotMin + bot->GetCombatReach() + target->GetCombatReach();
                    if (!RangedApproachPointOutsideMinRange(choice.point, goal, minCenterDist))
                    {
                        auto const outsideDeadZone = [this, &goal, minCenterDist](ApproachPoint const& point)
                        {
                            return RangedApproachPointOutsideMinRange(point, goal, minCenterDist) &&
                                FightTetherAllowsPoint(ai, bot, point.x, point.y, point.z);
                        };
                        RangedApproachChoice const steppedBack = StepBackToAcceptedPoint(points, choice.point, goal, stop,
                            seesTarget, idlePacks.data(), idlePacks.size(), outsideDeadZone);
                        if (steppedBack.valid)
                            choice.point = steppedBack.point;
                        else if (!startInSight)
                            return failApproach();
                    }
                }
            }

            if (!check.packs.empty())
            {
                auto const clear = [&](ApproachPoint const& point)
                {
                    WorldPosition const spot(bot->GetMapId(), point.x, point.y, point.z);
                    return RangedApproachPointOutsideMinRange(point, goal, minCenterDist) &&
                        FightTetherAllowsPoint(ai, bot, point.x, point.y, point.z) &&
                        !IsHazardNearPosition(spot) && check.Clear(spot);
                };
                choice = SelectClearSpellReachPoint(points, choice, goal, stop, seesTarget, clear);
                if (!choice.valid)
                    return failApproach();
            }

            WorldPosition const destination(bot->GetMapId(), choice.point.x, choice.point.y, choice.point.z);
            if (IsHazardNearPosition(destination))
                return failApproach();

            // Outside dungeons and already in sight, a party hunter holds while its
            // walk would pass an idle pack. Inside a dungeon group, StepBackToPackSafePoint
            // above owns pack safety without freezing the hunter out of LOS.
            if (partyHunter && !inDungeonGroup && startInSight)
            {
                float const choiceSq = ApproachDistanceSq(choice.point, goal);
                std::vector<Unit*> idle;
                for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "possible targets"))
                {
                    Unit* unit = ai->GetUnit(guid);
                    if (unit && unit != target && sServerFacade.IsAlive(unit) && !unit->IsFriendlyTo(bot) && !unit->GetVictim())
                        idle.push_back(unit);
                }

                for (std::size_t i = 1; i < points.size(); ++i)
                {
                    ApproachPoint const& point = points[i];
                    if (ApproachDistanceSq(point, goal) < choiceSq)
                        continue;
                    for (Unit* unit : idle)
                    {
                        if (!IsShootingSpotSafeFromUnpulled(sServerFacade.GetDistance2d(unit, point.x, point.y), sPlayerbotAIConfig.aggroDistance))
                            return true;
                    }
                }
            }

            // #1049: a firing point outside the fight tether's bound is no walk (a corner can put every point with sight out there):
            // the unit is held out of this member's reach and pick for a while, and no chase takes its place. Heal reaches are not asked.
            if (!sServerFacade.IsFriendlyTo(bot, target) &&
                !FightTetherAllowsPoint(ai, bot, destination.getX(), destination.getY(), destination.getZ()))
            {
                FightTetherNoteRefusedReach(ai, bot, target);
                return true;
            }

            // dmn-r10: the walk's own route - not the point picked here, whose way there can bend around a corner through an idle
            // pack - is checked in its dispatch by the stand-leash policy (MoveTo2), for a friendly walk and a hostile reach alike.
            bool const moved = MoveTo(destination.getMapId(), destination.getX(), destination.getY(), destination.getZ(),
                false, false, false, false, "move_reach");
            NoteRangedPathApproachResult(lm.rangedLosSearch, targetRaw, nowMs, moved);
            return moved;
        }

        // Walk the navmesh to a spot with sight. A ledge walk can begin inside a hunter's minimum range.
        bool WalkIntoSight(Unit* target, bool hostile, LedgeHold const* ledge = nullptr,
            bool playerDetour = false, bool urgent = false)
        {
            Map* map = bot->GetMap();
            if (!map || bot->GetTransport())
                return false;

            if (!bot->IsStopped() && !bot->movespline->Finalized())
                return true;

            uint32 const nowMs = WorldTimer::getMSTime();
            if (!ai->CanMove() || !ai->IsSafe(target) ||
                (!urgent && healSightFailMs && nowMs - healSightFailMs < kRangedLosSearchCooldownMs))
                return false;
            healSightFailMs = urgent ? 0 : nowMs;

            WorldPosition const botPosition(bot);
            WorldPosition const targetPosition(target);
            SightWalkFence const fence = hostile ? SightWalkFenceOf(ai, bot, ledge != nullptr) : SightWalkFence();
            if (fence.closed)
                return false;
            float shotMax = 0.0f, shotMin = 0.0f;
            bool const hunter = hostile && bot->GetClass() == CLASS_HUNTER &&
                ai->GetSpellRange("auto shot", &shotMax, &shotMin);
            bool const ranged = !ledge || ai->IsRanged(bot);
            float const reaches = ranged ? bot->GetCombatReach() + target->GetCombatReach() :
                std::max(1.5f, bot->GetCombatReach()) + std::max(1.5f, target->GetCombatReach());
            float const deadZoneYd = hunter && shotMin > 0.0f ? shotMin + reaches : 0.0f;
            WorldPosition goal = targetPosition;
            if (ledge && bot->GetExactDist(target) < deadZoneYd)
            {
                LedgeHoldXY const away = LedgeHoldSightGoal(*ledge, {botPosition.getX(), botPosition.getY()},
                    {targetPosition.getX(), targetPosition.getY()}, kRangedSightMaxWalkYd);
                goal = WorldPosition(bot->GetMapId(), away.x, away.y, botPosition.getZ());
            }
            std::vector<WorldPosition> const path = goal.getPathStepFrom(botPosition, bot);
            if (path.size() < 2)
                return false;

            std::vector<ApproachPoint> points;
            points.reserve(path.size() + 1);
            ApproachPoint front;
            front.x = botPosition.getX();
            front.y = botPosition.getY();
            front.z = botPosition.getZ();
            points.push_back(front);
            for (WorldPosition const& step : path)
            {
                ApproachPoint point;
                point.x = step.getX();
                point.y = step.getY();
                point.z = step.getZ();
                points.push_back(point);
            }

            // A hostile sight walk leaves extra room for sleeping groups.
            std::vector<ApproachIdlePack> idlePacks;
            if (hostile)
                for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "possible targets no los"))
                {
                    Unit* unit = ai->GetUnit(guid);
                    Creature* creature = unit ? unit->ToCreature() : nullptr;
                    if (!creature || unit == target || !sServerFacade.IsAlive(unit) || unit->IsFriendlyTo(bot) ||
                        unit->IsInCombat() || unit->GetVictim() || ai::StandLeashSummonInFight(bot, creature))
                        continue;
                    float const wakeRadius = ai::AggroWakeRangeYd(creature->GetAttackDistance(bot),
                        creature->m_CombatDistance, creature->GetCombatReach(), bot->GetCombatReach());
                    if (wakeRadius > 0.0f)
                        idlePacks.push_back({ unit->GetPositionX(), unit->GetPositionY(),
                            wakeRadius + kRangedSightPackMarginYd });
                }

            std::vector<AoeHazardCircle> rings;
            CollectDamagingDynObjHazards(ai, bot, rings, true);
            float const eye = bot->GetCollisionHeight();
            float const friendEye = target->GetCollisionHeight();
            float const maxDist = range + reaches;
            auto const onOwnFloor = [&](ApproachPoint const& point)
            {
                float const floorZ = map->GetHeight(bot->GetPhaseShift(), point.x, point.y, point.z + 1.0f, true);
                return LedgeHoldSightFloor(front.z, point.z, floorZ);
            };
            auto const sees = [&](ApproachPoint const& point)
            {
                float const dx = point.x - target->GetPositionX(), dy = point.y - target->GetPositionY();
                if (ledge)
                {
                    float const dz = point.z - target->GetPositionZ();
                    float const dist = std::max(0.0f, std::sqrt(dx * dx + dy * dy + dz * dz) - reaches);
                    if (LedgeHoldBeyond(*ledge, point.x, point.y) || !RangedSightInRange(dist, shotMin, range))
                        return false;
                }
                float const dz = playerDetour ? point.z - target->GetPositionZ() : 0.0f;
                if (dx * dx + dy * dy + dz * dz > maxDist * maxDist ||
                    !map->isInLineOfSight(bot->GetPhaseShift(), point.x, point.y, point.z + eye, target->GetPositionX(),
                        target->GetPositionY(), target->GetPositionZ() + friendEye, LINEOFSIGHT_ALL_CHECKS,
                        VMAP::ModelIgnoreFlags::Nothing))
                    return false;
                if (!hostile)
                    return true;
                if (!ledge && dx * dx + dy * dy <= deadZoneYd * deadZoneYd)
                    return false;
                if (fence.point && !map->isInLineOfSight(bot->GetPhaseShift(), point.x, point.y, point.z + eye, fence.pointX,
                        fence.pointY, fence.pointZ + 2.0f, LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing))
                    return false;
                // The cast's own ray, from the target's side (SightCastSees at this spot).
                Position const from = target->GetHitSpherePointFor(Position(point.x, point.y, point.z + eye));
                return map->isInLineOfSight(bot->GetPhaseShift(), from.GetPositionX(), from.GetPositionY(),
                    from.GetPositionZ(), point.x, point.y, point.z + (ledge ? eye : friendEye), LINEOFSIGHT_ALL_CHECKS,
                    VMAP::ModelIgnoreFlags::M2);
            };
            auto const stepOk = [&](ApproachPoint const& from, ApproachPoint const& to)
            {
                if (HealSightDrop(from, to) ||
                    (ledge && (LedgeHoldSignedYd(*ledge, to.x, to.y) < 0.0f || !onOwnFloor(to))))
                    return false;
                // A closed door is a game object in the way; the navmesh runs through it.
                if (!map->isInLineOfSight(bot->GetPhaseShift(), from.x, from.y, from.z + eye, to.x, to.y, to.z + eye,
                        LINEOFSIGHT_CHECK_GOBJECT, VMAP::ModelIgnoreFlags::Nothing))
                    return false;
                for (AoeHazardCircle const& ring : rings)
                    if (InsideAoeEffect(ring, to.x, to.y, to.z))
                        return false;
                if (hostile)
                {
                    for (ApproachIdlePack const& pack : idlePacks)
                        if (!ApproachPointClearOfPack(to.x, to.y, front.x, front.y, pack))
                            return false;
                    if (!FightTetherAllowsPoint(ai, bot, to.x, to.y, to.z))
                        return false;
                }
                WorldPosition const spot(bot->GetMapId(), to.x, to.y, to.z);
                return !IsHazardNearPosition(spot);
            };

            auto const clearOfSleepers = [&](ApproachPoint const& point)
            {
                if (playerDetour)
                    return true; // The checked prefix below is the only route to this spot.
                if (ledge)
                {
                    float const minWalk = sPlayerbotAIConfig.targetPosRecalcDistance;
                    return ApproachDistanceSq(front, point) >= minWalk * minWalk;
                }
                WorldPosition const spot(bot->GetMapId(), point.x, point.y, point.z);
                return !HealSightWalkWakes(ai, bot, spot, nullptr);
            };

            std::size_t nearestSegment = 0;
            float const walkLimit = playerDetour ? TortoiseBots::partyraise::kPlayerPartyDetourYd :
                (hostile ? kRangedSightMaxWalkYd : kHealSightMaxWalkYd);
            RangedApproachChoice const choice = SelectHealSightPoint(points, sees, stepOk, clearOfSleepers,
                walkLimit, ledge || playerDetour ? &nearestSegment : nullptr);
            if (!choice.valid)
                return false;

            LeashSourceScope const sightScope(*this, hostile ? StandLeashSource::HostileReach : StandLeashSource::HealSight);
            uint32 const splineBefore = bot->movespline->GetId();
            WorldPosition const spot(bot->GetMapId(), choice.point.x, choice.point.y, choice.point.z);
            launchGuard = [&](std::vector<G3D::Vector3> const& vertices)
            {
                WorldPosition landing = spot;
                if (ledge)
                {
                    if (vertices.size() < 2 || LedgeHoldRouteRefused(ai, bot, vertices))
                        return false;
                    std::vector<WorldPosition> walkedRoute{botPosition};
                    walkedRoute.reserve(vertices.size());
                    ApproachPoint from = front;
                    for (std::size_t i = 1; i < vertices.size(); ++i)
                    {
                        ApproachPoint const to{vertices[i].x, vertices[i].y, vertices[i].z};
                        if (!stepOk(from, to))
                            return false;
                        from = to;
                        walkedRoute.emplace_back(bot->GetMapId(), to.x, to.y, to.z);
                    }
                    landing = walkedRoute.back();
                    if (!sees(from) || RouteCrossesShutDoor(bot, walkedRoute, landing))
                        return false;
                }
                return !HealSightWalkWakes(ai, bot, landing, &vertices);
            };
            std::vector<WorldPosition> route;
            if (ledge || playerDetour)
            {
                route.push_back(botPosition);
                route.insert(route.end(), path.begin(), path.begin() + (nearestSegment - 1));
                route.push_back(spot);
            }
            bool const moved = ledge || playerDetour ?
                MoveTo2(spot, false, false, false, false, nullptr, "move_reach", &route, false, false, nullptr, true) :
                MoveTo(bot->GetMapId(), choice.point.x, choice.point.y, choice.point.z, false, false, false, false,
                    "move_reach");
            launchGuard = nullptr;
            if (!moved)
                return false;
            healSightFailMs = 0;
            if (bot->movespline->GetId() != splineBefore)
            {
                LastMovement& lm = AI_VALUE(LastMovement&, "last movement");
                lm.reachWalkSplineId = bot->movespline->GetId();
                lm.reachWalkRange = range;
                lm.reachWalkTarget = target->GetGUID();
                lm.reachWalkSight = true;
                lm.reachWalkHostile = hostile;
                lm.reachWalkLedge = ledge != nullptr;
                lm.reachWalkHealPick = !hostile && AI_VALUE(Unit*, "party member to heal") == target ?
                    LastMovement::HealPick::Triage : urgent ? LastMovement::HealPick::Urgent : LastMovement::HealPick::None;
                lm.reachWalkEndX = choice.point.x;
                lm.reachWalkEndY = choice.point.y;
                lm.reachWalkEndZ = choice.point.z;
            }
            return true;
        }

        // AiPlayerbot.RangedReachHoverTarget: a hostile that hovers (Onyxia in P2, 19-23 yd above
        // the floor) is out of the trigger's spell range edge to edge while the path walk's centre
        // distance to it never closes - no floor point is inside `distance` of a body 20 yd up, so
        // the walk under the target gives up and the core chase stands still (HoverReachApplies,
        // HoverReachDistance in RangedApproachPolicy.h). Walk the navmesh path to the floor under
        // the target and stop where the centre distance reaches the trigger's own measure, combat
        // reaches included. The BossReachHover row names the step that decided, so a walk can tell
        // "no floor to aim at" from "no point on the path" from "a hazard".
        bool MoveIntoRangeUnderHover(Unit* target, float distance, SpellReachWalkCheck& check)
        {
            Map* map = bot->GetMap();
            if (!map || !target || bot->GetTransport())
                return false;

            // The trigger judges with IsHostileTo and this walk runs before the plain
            // path's gates, so a neutral body - which !IsFriendlyTo also takes - must
            // not pick a hover destination. An attack reach also needs a target the
            // core lets the bot attack (see HoverReachTargetEligible).
            bool const attackReach = RequiresAttackableTarget();
            bool const hostile = sServerFacade.IsHostileTo(bot, target);
            bool const attackable = !attackReach || bot->IsValidAttackTarget(target);
            if (!HoverReachTargetEligible(hostile, attackReach, attackable))
                return false;

            float const targetX = target->GetPositionX();
            float const targetY = target->GetPositionY();
            float const targetZ = target->GetPositionZ();
            PhaseShift const& hoverPhase = PhasingHandler::GetEmptyPhaseShift();
            float groundZ = map->GetHeight(hoverPhase, targetX, targetY, targetZ + 2.0f, true);
            if (groundZ <= INVALID_HEIGHT)
                groundZ = map->GetHeight(hoverPhase, targetX, targetY, targetZ + 2.0f, true, 10000.0f);
            bool const groundValid = groundZ > INVALID_HEIGHT + 1.0f;

            if (!HoverReachApplies(true, map->IsDungeon(), hostile, distance, ATTACK_DISTANCE, groundValid, targetZ, groundZ))
            {
                // A hostile in the air in a dungeon with no floor under it cannot be walked
                // under at all; every other refusal is "not hovering" and says nothing.
                if (map->IsDungeon() && !groundValid)
                    HoverReachRow(HoverReachResult::NoGround, target, distance, groundZ, 0);
                return false;
            }

            // Only a ranged damage dealer takes the walk under her: the reach path is
            // shared with melee, CC and pull reaches, so a tank or a melee damage dealer
            // that got here would be pulled toward the boss (off its post); a healer keeps
            // today's path walk. Everyone else falls through to it unchanged.
            if (!HoverReachTakerIsRangedDps(PlayerbotAI::IsTank(bot), PlayerbotAI::IsHeal(bot), ai->IsRanged(bot)))
                return false;

            if (!bot->IsStopped() && !bot->movespline->Finalized())
                return true;

            if (!ai->CanMove())
                return false;

            // The floor under the body, not the body: a path to (x, y, z) in the air has no
            // navmesh end, and the point selection needs the walk the bot can really make.
            WorldPosition const ground(bot->GetMapId(), targetX, targetY, groundZ);
            std::vector<WorldPosition> const path = ground.getPathStepFrom(WorldPosition(bot), bot);
            if (path.size() < 2)
            {
                HoverReachRow(HoverReachResult::NoPath, target, distance, groundZ, path.size());
                return false;
            }

            std::vector<ApproachPoint> points;
            points.reserve(path.size() + 1);
            ApproachPoint front;
            front.x = bot->GetPositionX();
            front.y = bot->GetPositionY();
            front.z = bot->GetPositionZ();
            points.push_back(front);
            for (WorldPosition const& step : path)
            {
                ApproachPoint point;
                point.x = step.getX();
                point.y = step.getY();
                point.z = step.getZ();
                points.push_back(point);
            }

            ApproachPoint goal;
            goal.x = targetX;
            goal.y = targetY;
            goal.z = targetZ;

            float const botHeight = bot->GetCollisionHeight();
            float const targetHeight = target->GetCollisionHeight();
            auto const seesTarget = [map, &goal, botHeight, targetHeight](ApproachPoint const& point)
            {
                return map->isInLineOfSight(PhasingHandler::GetEmptyPhaseShift(), point.x, point.y, point.z + botHeight,
                    goal.x, goal.y, goal.z + targetHeight, LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing);
            };

            float const targetReach = target->GetCombatReach();
            float const botReach = bot->GetCombatReach();

            RangedApproachChoice choice = SelectHoverApproachPoint(points, goal, distance, targetReach, botReach, true, seesTarget);
            bool noLos = false;
            if (!choice.valid)
            {
                // Nothing on the walk sees the body (a ledge, the room's edge): move anyway.
                // Standing still is no damage, and the next tick's trigger re-judges.
                choice = SelectHoverApproachPoint(points, goal, distance, targetReach, botReach, false, seesTarget);
                noLos = choice.valid;
            }
            if (!choice.valid)
            {
                HoverReachRow(HoverReachResult::NoPoint, target, distance, groundZ, path.size());
                return false;
            }

            WorldPosition const destination(bot->GetMapId(), choice.point.x, choice.point.y, choice.point.z);
            if (IsHazardNearPosition(destination))
            {
                HoverReachRow(HoverReachResult::Hazard, target, distance, groundZ, path.size());
                return false;
            }
            if (!check.Clear(destination))
                return false;

            bool const moved = MoveTo(destination.getMapId(), destination.getX(), destination.getY(), destination.getZ());
            HoverReachRow(moved ? (noLos ? HoverReachResult::MovedNoLos : HoverReachResult::Moved)
                                : HoverReachResult::MoveFailed,
                target, distance, groundZ, path.size());
            return moved;
        }

        // One row per bot per kHoverLogMs; only with the key on and a bot_events.csv log.
        void HoverReachRow(HoverReachResult result, Unit* target, float distance, float groundZ, std::size_t pathPoints)
        {
            if (!sPlayerbotAIConfig.rangedReachHoverTarget || !sPlayerbotAIConfig.hasLog("bot_events.csv"))
                return;

            uint32 const nowMs = WorldTimer::getMSTime();
            if (lastHoverLogMs != 0 && nowMs - lastHoverLogMs < kHoverLogMs)
                return;
            lastHoverLogMs = nowMs;

            char info1[64];
            snprintf(info1, sizeof(info1), "target=%u,result=%s", target->GetEntry(), HoverReachWord(result));
            char info2[96];
            snprintf(info2, sizeof(info2), "yd2d=%.1f,height=%.1f,dist=%.1f,path=%u",
                sServerFacade.GetDistance2d(bot, target->GetPositionX(), target->GetPositionY()),
                target->GetPositionZ() - groundZ,
                HoverReachDistance(distance, target->GetCombatReach(), bot->GetCombatReach()),
                static_cast<uint32>(pathPoints));
            sPlayerbotAIConfig.logEvent(ai, "BossReachHover", info1, info2);
        }

        bool CanShootAndPathToLosCandidate(Map* map, WorldPosition const& botPos,
            WorldPosition const& targetPos, WorldPosition const& cand,
            float botHeight, float targetHeight) const
        {
            if (!map->isInLineOfSight(PhasingHandler::GetEmptyPhaseShift(),
                    cand.getX(), cand.getY(), cand.getZ() + botHeight,
                    targetPos.getX(), targetPos.getY(), targetPos.getZ() + targetHeight,
                    LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing))
                return false;
            std::vector<WorldPosition> const candPath = cand.getPathStepFrom(botPos, bot, true);
            return candPath.size() >= 2 && cand.isPathTo(candPath, 2.0f, 3.0f);
        }

        // Fallback when the path-based approach cannot find or start a valid
        // clear-LOS firing move (pillars, doorways, dead-zone corners, blocked
        // paths): probes nearby navmesh points (rate-limited) for the nearest
        // walkable spot with LOS in range; hunters close to melee after a few
        // failed tries (or on the first try when already close).
        bool MoveIntoRangeToLos(Unit* target, float distance, SpellReachWalkCheck& check)
        {
            if (range <= ATTACK_DISTANCE || RequiresAttackableTarget())
                return false;

            Map* map = bot->GetMap();
            if (!map || !target || bot->GetTransport() || !ai->CanMove() || !ai->IsSafe(target))
                return false;

            bool const mage = bot->GetClass() == CLASS_MAGE && bot->IsHostileTo(target);
            if (mage ? SightCastSees(bot, target) : bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS))
                return false;

            bool const moving = !bot->IsStopped() && !bot->movespline->Finalized();
            bool const hostile = !sServerFacade.IsFriendlyTo(bot, target);
            bool const isRangedHunter = hostile && bot->GetClass() == CLASS_HUNTER &&
                ai->HasStrategy("ranged", BotState::BOT_STATE_COMBAT);

            float minRange = 0.0f;
            if (isRangedHunter)
            {
                float shotMax = 0.0f, shotMin = 0.0f;
                if (ai->GetSpellRange("auto shot", &shotMax, &shotMin) && shotMin > 0.0f)
                    minRange = shotMin;
            }
            float const maxRange = range > 0.0f ? range : distance;
            bool const targetClose = isRangedHunter && minRange > 0.0f && bot->GetDistance(target) <= minRange;

            uint64 const targetRaw = GuidKeyCompat(target->GetGUID());
            uint32 const nowMs = WorldTimer::getMSTime();
            LastMovement& lm = AI_VALUE(LastMovement&, "last movement");

            auto triggerHunterMeleeFallback = [&]() -> bool
            {
                HunterKitState* const kitState = isRangedHunter ? GetHunterKitState(ai) : nullptr;
                if (kitState && !HunterKitDwellElapsed(*kitState, nowMs))
                    return true;
                if (ai->DoSpecificAction("switch to melee", Event("ranged los fallback"), true))
                {
                    if (kitState)
                        BeginHunterLosMeleeFallback(*kitState, targetRaw, nowMs);
                    ai->DoSpecificAction("reach melee", Event("ranged los fallback"), true);
                }
                return true;
            };

            RangedLosStep const step = DecideRangedLosStep(lm.rangedLosSearch, targetRaw, nowMs,
                false, moving, isRangedHunter && !check.refused, targetClose);
            if (step == RangedLosStep::HoldMoving)
                return !check.refused;
            if (step == RangedLosStep::FallbackMelee)
                return triggerHunterMeleeFallback();
            if (step == RangedLosStep::HoldCooldown && !check.retrying)
            {
                if (InWaterForApproach(bot) || InWaterForApproach(target))
                    return false;
                return !check.refused && (isRangedHunter || (map->IsDungeon() && bot->GetGroup()));
            }
            if (step != RangedLosStep::Search && step != RangedLosStep::HoldCooldown)
                return false;

            WorldPosition const botPos(bot);
            WorldPosition const targetPos(target);
            float const baseAngle = bot->GetAbsoluteAngle(target);
            float const botHeight = bot->GetCollisionHeight();
            float const targetHeight = target->GetCollisionHeight();
            float const reachSlack = bot->GetCombatReach() + target->GetCombatReach();
            float const minStepDist = std::max(1.0f, sPlayerbotAIConfig.targetPosRecalcDistance);
            bool const navMesh = botPos.isMmapLoaded(bot->GetInstanceId());

            std::vector<ApproachIdlePack> idlePacks;
            if (map->IsDungeon() && bot->GetGroup() && hostile)
            {
                for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "possible targets no los"))
                {
                    Unit* unit = ai->GetUnit(guid);
                    if (!unit || unit == target || !sServerFacade.IsAlive(unit) || unit->IsFriendlyTo(bot) || unit->GetVictim())
                        continue;
                    Creature* creature = unit->ToCreature();
                    if (!creature)
                        continue;
                    float const wakeRadius = ai::AggroWakeRangeYd(creature->GetAttackDistance(bot),
                        creature->m_CombatDistance, creature->GetCombatReach(), bot->GetCombatReach());
                    if (wakeRadius > 0.0f)
                        idlePacks.push_back({ unit->GetPositionX(), unit->GetPositionY(), wakeRadius });
                    if (idlePacks.size() >= 16)
                        break;
                }
            }

            bool foundSafe = false;
            WorldPosition safeCand(botPos);
            std::array<WorldPosition, kRangedLosMaxPathChecks> deferredUnsafe{};
            std::size_t deferredUnsafeCount = 0;
            std::size_t candidateChecks = 0;
            std::size_t pathChecks = 0;

            // Spread the probe budget over every search radius: a shared budget spent on the first ring alone
            // never probed the wider rings at all.
            std::size_t const perRadiusCandidates =
                std::max<std::size_t>(1, kRangedLosMaxCandidates / kRangedLosRadiiYd.size());
            std::size_t const perRadiusPathChecks =
                std::max<std::size_t>(1, kRangedLosMaxPathChecks / kRangedLosRadiiYd.size());
            for (float const radius : kRangedLosRadiiYd)
            {
                if (foundSafe)
                    break;
                std::size_t radiusCandidates = 0, radiusPathChecks = 0;
                auto const offsets = BuildRangedLosRingOffsets(baseAngle, radius);
                for (auto const& off : offsets)
                {
                    if (candidateChecks >= kRangedLosMaxCandidates || pathChecks >= kRangedLosMaxPathChecks ||
                        radiusCandidates >= perRadiusCandidates || radiusPathChecks >= perRadiusPathChecks)
                        break;
                    ++candidateChecks;
                    ++radiusCandidates;

                    float cx = botPos.getX() + off.first;
                    float cy = botPos.getY() + off.second;
                    // Cheap 2D range filter before navmesh/height projection:
                    // ClosestCorrectPoint can shift XY by up to 2.5 yd.
                    if (maxRange > 0.0f)
                    {
                        float const dxT = cx - targetPos.getX();
                        float const dyT = cy - targetPos.getY();
                        float const minEdge = std::max(0.0f, std::sqrt(dxT * dxT + dyT * dyT) - reachSlack - 2.5f);
                        if (minEdge > maxRange)
                            continue;
                    }

                    float cz = botPos.getZ();
                    WorldPosition cand(bot->GetMapId(), cx, cy, cz);
                    if (navMesh)
                    {
                        if (!cand.ClosestCorrectPoint(2.5f, 4.0f, bot->GetInstanceId()))
                            continue;
                    }
                    else
                    {
                        bot->UpdateAllowedPositionZ(cx, cy, cz);
                        cand = WorldPosition(bot->GetMapId(), cx, cy, cz);
                    }

                    if (std::fabs(cand.getZ() - botPos.getZ()) > 6.0f)
                        continue;
                    float const stepDist = botPos.distance(cand);
                    if (stepDist < minStepDist)
                        continue;
                    float const edgeDist = std::max(0.0f, cand.distance(targetPos) - reachSlack);
                    if (!RangedLosCandidateInRange(edgeDist, minRange, maxRange))
                        continue;
                    if (IsHazardNearPosition(cand))
                        continue;
                    if (hostile && !FightTetherAllowsPoint(ai, bot, cand.getX(), cand.getY(), cand.getZ()))
                        continue;
                    if (mage && !target->IsWithinLOS(cand.getX(), cand.getY(), cand.getZ(), LINEOFSIGHT_ALL_CHECKS,
                            VMAP::ModelIgnoreFlags::M2))
                        continue;

                    // Cheap 2D pack check before VMap LOS raycasts and navmesh pathfinding.
                    bool packSafe = true;
                    for (ApproachIdlePack const& pack : idlePacks)
                    {
                        if (!ApproachPointClearOfPack(cand.getX(), cand.getY(), botPos.getX(), botPos.getY(), pack))
                        {
                            packSafe = false;
                            break;
                        }
                    }
                    if (!packSafe)
                    {
                        if (deferredUnsafeCount < deferredUnsafe.size())
                            deferredUnsafe[deferredUnsafeCount++] = cand;
                        continue;
                    }

                    ++pathChecks;
                    ++radiusPathChecks;
                    if (!CanShootAndPathToLosCandidate(map, botPos, targetPos, cand, botHeight, targetHeight))
                        continue;
                    if (!check.Clear(cand))
                        continue;

                    foundSafe = true;
                    safeCand = cand;
                    break;
                }
            }

            bool hasChoice = foundSafe;
            WorldPosition chosen = safeCand;
            if (!hasChoice)
            {
                for (std::size_t i = 0; i < deferredUnsafeCount && pathChecks < kRangedLosMaxPathChecks; ++i)
                {
                    WorldPosition const& cand = deferredUnsafe[i];
                    ++pathChecks;
                    if (!CanShootAndPathToLosCandidate(map, botPos, targetPos, cand, botHeight, targetHeight))
                        continue;
                    if (!check.Clear(cand))
                        continue;
                    hasChoice = true;
                    chosen = cand;
                    break;
                }
            }

            bool moved = false;
            if (hasChoice)
            {
                moved = MoveTo(bot->GetMapId(), chosen.getX(), chosen.getY(), chosen.getZ(),
                    false, false, false, false, "move_reach");
            }

            if (moved || !check.refused)
                NoteRangedLosSearchResult(lm.rangedLosSearch, targetRaw, nowMs, moved);
            if (moved)
                return true;

            if (isRangedHunter && !check.refused && DecideRangedLosStep(lm.rangedLosSearch, targetRaw, nowMs,
                    false, false, true, targetClose) == RangedLosStep::FallbackMelee)
                return triggerHunterMeleeFallback();

            return isRangedHunter && !check.refused;
        }

        // True for reach actions whose target is always meant to be attacked
        // (melee, pull) - false for "reach spell", which is also used to close
        // distance on friendly targets (e.g. Blessing of Protection/Freedom).
        virtual bool RequiresAttackableTarget() const { return false; }

        bool IsWithinReach(Unit* target, bool* belowMinRange = nullptr)
        {
            if (!target)
                return false;
            // One question, one test: the cast this reach precedes asks SpellInCastReach (CastSpellAction::isPossible),
            // so the reach asks it too. The old exact-centre test against Spell::CalcMinMaxRange said "out of reach" to a
            // point-blank spell the cast could already start (the two disagreed by one body radius), and the reach, pushed
            // above its own cast, won every tick while the cast behind it never ran (2026-12-03: 39 minutes, three attackers).
            return ReachTargetInRange(ai, bot, target, spellName, range, range <= 0.0f && RequiresAttackableTarget(), belowMinRange);
        }

    public:
        virtual bool isUseful() override
		{
            // Do not move if stay strategy is set
            if (!ai->HasStrategy("stay", ai->GetState()))
            {
            Unit* const target = GetTarget();
            if (HunterMeleeBlocksRangedReach(target))
                return false;
            if (OpeningHoldFor(ai, bot, target, playerOrder) || (PacesGroundReach() && GroundReachHeld(ai, target)))
                return false;
            // A step-out owns a bot that stands inside a hostile ground ring:
            // reaching for a target would cancel the escape mid-step or walk
            // back into the fire. The walk resumes once the bot is clear.
            std::vector<AoeHazardCircle> rings;
            CollectDamagingDynObjHazards(ai, bot, rings, true);
            for (AoeHazardCircle const& ring : rings)
            {
                if (InsideAoeHazard(ring, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()))
                    return false;
                // The target itself stands covered: walking in anyway is
                // walking back in. The walk resumes when the ring is gone.
                if (target && InsideAoeEffect(ring, target->GetPositionX(), target->GetPositionY(),
                        target->GetPositionZ()))
                    return false;
            }

                if (target)
                {
                    // A target that can never legally be attacked (friendly, wrong
                    // phase, etc.) isn't worth closing distance to - this is what let
                    // bots walk up to and cluster around friendly NPCs once a stale
                    // "current target"/"pull target" pointed at one (same check used
                    // in PossibleAttackTargetsValue::IsPossibleTarget).
                    if (RequiresAttackableTarget() && !bot->IsValidAttackTarget(target))
                    {
                        return false;
                    }

                    // Do not move while casting (#903: a "reach spell"
                    // re-issued mid-cast cancels the bar on its first step,
                    // so casters never finish; the spell's own range check
                    // runs the reach again on the next tick once the cast
                    // is done).
                    if (ai::MoveBlockedByCast(bot->IsNonMeleeSpellCast(false, true, true), false))
                        return false;

                    {
                        // Check if the spell for which the reach action is used for can be casted
                        if (!spellName.empty() && !ai->CanCastSpell(spellName, target, true, nullptr, true, true, true))
                        {
                            return false;
                        }

                        bool const rangedReach = range > ATTACK_DISTANCE && !RequiresAttackableTarget();
                        bool const waterSupport = sServerFacade.IsFriendlyTo(bot, target) &&
                            (InWaterForApproach(bot) || InWaterForApproach(target));
                        bool const inLos = waterSupport ? SightCastSees(bot, target) :
                            bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
                        bool walks = true;
                        if (waterSupport || (inLos && bot->GetClass() == CLASS_MAGE && bot->IsHostileTo(target)))
                            walks = !inLos || !IsWithinReach(target) || (!waterSupport && !SightCastSees(bot, target));
                        else if (rangedReach && UsesOwnSideReach(range))
                        {
                            bool belowMinRange = false;
                            bool const inRange = IsWithinReach(target, &belowMinRange);
                            OwnSideReachStep const step = OwnSideReachStepFor(true, inLos, inRange, belowMinRange);
                            walks = step == OwnSideReachStep::Walk || step == OwnSideReachStep::NormalChase;
                        }
                        else if (inLos)
                            walks = rangedReach ? !RangedApproachInPosition(bot->GetDistance(target), range, true)
                                                : !IsWithinReach(target);

                        // Every buff's walk passes here (BuffWalkPolicy.h): the reach of the party, tank and greater buffs,
                        // the totem's and the soulstone's. A player's own order of this walk is carried out.
                        if (walks && !playerOrder && !qualifier.empty() &&
                            IsBuffReachTarget(Qualified::getMultiQualifierStr(qualifier, 1, "::")) &&
                            (ai->PartyRaiseOwnsWalk() || BuffWalkRefused(ai, bot, target)))
                            return false;
                        return walks && (playerOrder || !BossBeforeRangedAdd(ai, bot, target));
                    }
                }
            }

            return false;
        }

        virtual std::string GetTargetName() override { return "current target"; }
        std::string GetSpellName() const { return spellName; }
        // A buff's walk (BuffWalkPolicy.h): the party, tank and greater buffs, a totem and the soulstone.
        bool IsBuffWalkTarget() const
        {
            return !qualifier.empty() &&
                IsBuffReachTarget(Qualified::getMultiQualifierStr(qualifier, 1, "::"));
        }

        // The distance from the target at which the walk stops: Execute's own
        // chase distance (75% of the range less the contact distance; 0 for
        // melee, where the combat reaches are the stop). The trap hold judges
        // the move at that point, not at the target's centre.
        float GetStopRange() const
        {
            return range > 0.0f ? std::max(range * 0.75f - sPlayerbotAIConfig.contactDistance, 0.0f) : 0.0f;
        }

        virtual Unit* GetTarget() override
        {
            // Get the target from the qualifiers
            if (!qualifier.empty())
            {
                std::string targetQualifier;
                const std::string targetName = Qualified::getMultiQualifierStr(qualifier, 1, "::");
                if (targetName != "current target")
                {
                    targetQualifier = Qualified::getMultiQualifierStr(qualifier, 2, "::");
                }

                return targetQualifier.empty() ? AI_VALUE(Unit*, targetName) : AI_VALUE2(Unit*, targetName, targetQualifier);
            }
            else
            {
                return AI_VALUE(Unit*, GetTargetName());
            }
        }

    protected:
        float MeshHoleSpellRange() const override { return range; }
        float range;
        std::string spellName;
    };

    class CastReachTargetSpellAction : public CastSpellAction
    {
    public:
        CastReachTargetSpellAction(PlayerbotAI* ai, std::string spell, float distance) : CastSpellAction(ai, spell), distance(distance) {}

		virtual bool isUseful() override
		{
            if (OpeningHoldFor(ai, bot, GetTarget(), playerOrder) || PlayerChaseHeld(ai, bot, GetTarget(), 0.0f))
                return false;
            if (LedgeHoldBeyondFor(ai, bot, GetTarget(), "reach-spell"))
                return false;
            // TortoiseBots.Run.RestChaseClear: at rest or gather, no gap closer lands inside a seen sleeping pack's range.
            if (IdleClearReachHeld(ai, bot, GetTarget(), sPlayerbotAIConfig.meleeDistance, true))
                return false;

            // Do not move if stay strategy is set
            if (ai->HasStrategy("stay", ai->GetState()))
                return false;

			if (!sServerFacade.IsDistanceGreaterThan(AI_VALUE2(float, "distance", "current target"), (distance + sPlayerbotAIConfig.contactDistance)))
                return false;

            // TortoiseBots.Run.OwnStepsShutDoors: a charge (charge, intercept, feral charge) is an own step; a shut DOOR
            // between the bot and its landing refuses it.
            Unit* target = GetTarget();
            if (target && target->IsInWorld() && target->GetMapId() == bot->GetMapId() &&
                ai::OwnStepShutDoorPathVetoed(ai, bot, target->GetPositionX(), target->GetPositionY(),
                    target->GetPositionZ(), GetSpellName().c_str()))
                return false;
            // In a group a real player leads, no leap whose line crosses a shut door.
            if (ai::PlayerDungeonLeapShut(ai, bot, target))
                return false;
            return !(sPlayerbotAIConfig.avoidCreatureAuras && GapCloserIntoKeepout());
		}

    protected:
        // AiPlayerbot.AvoidCreatureAuras: Charge, Intercept and Feral Charge
        // jump the bot past every keep-out hold (they never go through the
        // chase). The engine asks isUseful() every tick the trigger fires, so
        // the veto first checks the cast could fire this tick (cooldown,
        // rage, Charge out of combat, min/max range) and only then looks at
        // the landing.
        bool GapCloserIntoKeepout()
        {
            return PossibleTriggersValue::GapCloserIntoKeepout(ai, GetSpellName(), AI_VALUE(Unit*, "current target"));
        }

        float distance;
    };

    class ReachMeleeAction : public ReachTargetAction
	{
    public:
        ReachMeleeAction(PlayerbotAI* ai) : ReachTargetAction(ai, "reach melee") {}
        bool RequiresAttackableTarget() const override { return true; }
        ObjectGuid ArrivalTarget() const override { return arrivalTarget; }
        void Qualify(const std::string& qualifier) override
        {
            ReachTargetAction::Qualify(qualifier);
            // The spell qualifier still supplies the target and cast check, but its listed range is not a chase offset.
            range = 0.0f;
        }

        // The boss movement owner first (MeleeReachHeld): this reach is also run directly, past the multipliers, by
        // AttackAction::Attack (kill-first, assist) and the target choosers.
        bool ExecuteReach(Event& event) override
        {
            arrivalTarget.Clear();   // the leash's own edge walk below is no walk-up
            Unit* const target = GetTarget();
            if (RunHealerReachHeld(ai, bot, target))
                return false;
            LeashReachScope const leashReachScope(*this, sPlayerbotAIConfig.meleeDistance);
            if (BossOwnerHoldsMeleeReach(ai, bot, GetTarget()))
                return NoteReachHeld(ai, MOVE_FAIL_HELD_BOSS_OWNER);
            LedgeHold ledge;
            bool const ledgeApproach = LedgeHoldReachHeld(ai, bot, GetTarget());
            if (ledgeApproach && !LedgeHoldMeleeLine(ai, bot, target, ledge))
                return NoteReachHeld(ai, MOVE_FAIL_HELD_LEDGE);
            // TortoiseBots.Run.OwnStepsShutDoors: reach melee is an own step (its walk or chase); a shut DOOR on the way
            // refuses it and returns false.
            if (Unit* const doorTarget = GetTarget())
                if (doorTarget->IsInWorld() && doorTarget->GetMapId() == bot->GetMapId() &&
                    ai::OwnStepShutDoorPathVetoed(ai, bot, doorTarget->GetPositionX(), doorTarget->GetPositionY(),
                        doorTarget->GetPositionZ(), "reach melee"))
                    return false;
            float wx = 0.0f, wy = 0.0f, wz = 0.0f;
            switch (StandPullLeashVerdict(ai, bot, GetTarget(), sPlayerbotAIConfig.meleeDistance, wx, wy, wz))
            {
                case 1: return false;
                case 2:
                {
                    if (ledgeApproach)
                        return WalkToLedgeMelee(target, ledge, wx, wy, wz);
                    LeashSourceScope const leashScope(*this, StandLeashSource::HostileReach); // the leash's own edge point: the reach's rule
                    return MoveTo(bot->GetMapId(), wx, wy, wz);
                }
                default: break;
            }
            // #1049: a runner past the fight tether's bound is not chased (a melee member is tethered only then).
            if (FightTetherReachHeld(ai, bot, GetTarget(), sPlayerbotAIConfig.meleeDistance))
                return NoteReachHeld(ai, MOVE_FAIL_HELD_TETHER);
            if (ledgeApproach)
            {
                LedgeHoldXY const end = LedgeHoldNearPoint(ledge,
                    {target->GetPositionX(), target->GetPositionY()}, kLedgeHoldMeleeMarginYd);
                return WalkToLedgeMelee(target, ledge, end.x, end.y, target->GetPositionZ());
            }
            return ReachTargetAction::ExecuteReach(event);
        }

        // Nothing to walk for while the target is in melee reach. A melee
        // strike (CastMeleeSpellAction, range ATTACK_DISTANCE) is castable
        // exactly when the bot can reach the target with melee auto-attack, and
        // "enemy out of melee" fires on the same test. The base check compares
        // the strike's DBC range (combat range -> the bot's own combat reach,
        // ~1.5 yd) with an edge distance, so from ~2 yd to the end of melee
        // reach the "reach melee::<strike>" prerequisite ran instead of the
        // strike, every tick while the target kept moving or turning: white
        // hits landing, energy/rage pooled, last action "reach melee". Donor
        // mod-playerbots: reach melee is useful only outside combat range.
        bool isUseful() override
        {
            Unit* target = GetTarget();
            if (RunHealerReachHeld(ai, bot, target))
                return false;
            if (BossOwnerHoldsMeleeReach(ai, bot, target))
                return false;
            if (LedgeHoldReachBlocked(ai, bot, target))
            {
                LedgeHold ledge;
                if (!LedgeHoldMeleeLine(ai, bot, target, ledge))
                    return false;
            }
            if (target && bot->IsWithinMeleeRange(target) && bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS))
                return false;

            return ReachTargetAction::isUseful();
        }

    private:
        bool WalkToLedgeMelee(Unit* target, LedgeHold const& ledge, float x, float y, float z)
        {
            if (!isUseful() || IdleClearReachHeld(ai, bot, target, 0.0f))
                return false;
            if (Creature* const creature = target->ToCreature(); creature && creature->IsInEvadeMode())
                return false;
            if (!bot->IsStopped() && !bot->movespline->Finalized())
            {
                G3D::Vector3 const end = bot->movespline->FinalDestination();
                if (LedgeHoldMeleeEndAllowed(ledge, end.x, end.y) &&
                    target->GetExactDist(end.x, end.y, end.z) < bot->GetMeleeRange(target))
                    return true;
            }
            if (!LedgeHoldMeleeEndAllowed(ledge, x, y) || LedgeHoldWalkRefused(ai, bot, x, y, z))
                return false;

            WorldPosition const spot(bot->GetMapId(), x, y, z);
            LeashSourceScope const walkScope(*this, StandLeashSource::HostileReach);
            launchGuard = [&](std::vector<G3D::Vector3> const& vertices)
            {
                if (vertices.size() < 2)
                    return false;
                auto const& landing = vertices.back();
                return LedgeHoldMeleeEndAllowed(ledge, landing.x, landing.y) &&
                    FightTetherAllowsPointForTarget(ai, bot, target, landing.x, landing.y, landing.z) &&
                    target->GetExactDist(landing.x, landing.y, landing.z) < bot->GetMeleeRange(target);
            };
            bool const moved = MoveTo(spot, false, false, false, false, "move_reach");
            launchGuard = nullptr;
            if (moved)
                arrivalTarget = target->GetGUID();
            return moved;
        }
    };

    class ReachSpellAction : public ReachTargetAction
	{
    public:
        ReachSpellAction(PlayerbotAI* ai) : ReachTargetAction(ai, "reach spell", ai->GetRange("spell")) {}

        // The boss movement owner is asked before anything moves (BossMovementOwnerPolicy.h CasterReachHeld): the
        // base Execute can stop the current spline, step off a ledge or walk to a friend before MoveIntoRange.
        bool isUseful() override
        {
            Unit* const target = GetTarget();
            if (RunHealerReachHeld(ai, bot, target))
                return false;
            if (BossOwnerHoldsCasterReach(ai, bot, target))
                return false;
            if (LedgeHoldReachBlocked(ai, bot, target))
                return false;
            return ReachTargetAction::isUseful();
        }

        bool ExecuteReach(Event& event) override
        {
            Unit* const target = GetTarget();
            if (RunHealerReachHeld(ai, bot, target))
                return false;
            LeashReachScope const leashReachScope(*this, range);
            if (BossOwnerHoldsCasterReach(ai, bot, GetTarget()))
                return NoteReachHeld(ai, MOVE_FAIL_HELD_BOSS_OWNER);
            // #1265: a chase of a unit beyond the current row's ledge line is not taken (before any leash walk).
            if (LedgeHoldReachHeld(ai, bot, GetTarget()))
                return NoteReachHeld(ai, MOVE_FAIL_HELD_LEDGE);
            // TortoiseBots.Run.OwnStepsShutDoors: reach spell is an own step (its walk or chase); a shut DOOR on the way
            // refuses it and returns false. A buff's walk asks at its own place (ReachTargetAction::Execute).
            if (!IsBuffWalkTarget())
                if (Unit* const doorTarget = GetTarget())
                    if (doorTarget->IsInWorld() && doorTarget->GetMapId() == bot->GetMapId() &&
                        ai::OwnStepShutDoorPathVetoed(ai, bot, doorTarget->GetPositionX(), doorTarget->GetPositionY(),
                            doorTarget->GetPositionZ(), "reach spell"))
                        return false;
            float wx = 0.0f, wy = 0.0f, wz = 0.0f;
            switch (StandPullLeashVerdict(ai, bot, GetTarget(), range, wx, wy, wz))
            {
                case 1: return false;
                case 2:
                {
                    LeashSourceScope const leashScope(*this, StandLeashSource::HostileReach); // the leash's own edge point: the reach's rule
                    return MoveTo(bot->GetMapId(), wx, wy, wz);
                }
                default: break;
            }
            // #1049: no walk to a unit the member would have to leave the fight tether's bound for.
            if (FightTetherReachHeld(ai, bot, GetTarget(), range))
                return NoteReachHeld(ai, MOVE_FAIL_HELD_TETHER);
            return ReachTargetAction::ExecuteReach(event);
        }

        // A stand set that seats this bot (ai_boss_stand) wins over the walk into range: the bot is on its way to
        // its seat (the stand action, a higher row) or standing on it, and a walk back to the target would undo the
        // seat. The reach does nothing until the row stops applying, unless the kill-pick reach owns the bot (its
        // kill_first pick is out of reach from the seat; BossMovementOwnerPolicy.h).
        bool MoveIntoRange(Unit* target, float distance) override
        {
            if (BossSeatVetoesReach(ai, bot))
                return false;
            return ReachTargetAction::MoveIntoRange(target, distance);
        }

    private:
        bool CheckSpellReachIdle(Unit* target) const override
        {
            bool const playerLedDungeon = target && ai->InPlayerLedDungeon();
            if (!playerLedDungeon)
                return false;
            bool const ordered = context->GetValue<ObjectGuid>("explicit attack target")->Get() == target->GetGUID() &&
                ai::TargetOrderedByPlayer(ai, bot);
            return SpellReachIdleApplies(playerLedDungeon, ai->IsRanged(bot), ai->IsHeal(bot),
                sServerFacade.IsHostileTo(bot, target), ordered, target->GetVictim() == bot);
        }
    };

    // The bot's shooting range: a hunter's Auto Shot, else the spell range.
    inline float RangedSightRange(PlayerbotAI* ai, Player* bot)
    {
        float shotMax = 0.0f, shotMin = 0.0f;
        if (bot->GetClass() == CLASS_HUNTER && ai->GetSpellRange("auto shot", &shotMax, &shotMin) && shotMax > 0.0f)
            return shotMax;
        return ai->GetRange("spell");
    }

    // Ranged damage dealers and healers on ledge rows share the healer's sight walk with ranged damage dealers out of sight.
    class RangedSightWalkAction : public ReachTargetAction
    {
    public:
        RangedSightWalkAction(PlayerbotAI* ai) : ReachTargetAction(ai, "ranged sight walk", ai->GetRange("spell")) {}

        bool isUseful() override
        {
            if (ai->HasStrategy("stay", ai->GetState()) ||
                ai::MoveBlockedByCast(bot->IsNonMeleeSpellCast(false, true, true), false))
                return false;
            Unit* const target = GetTarget();
            if (!target || HunterMeleeBlocksRangedReach(target) ||
                OpeningHoldFor(ai, bot, target, playerOrder) || GroundReachHeld(ai, target))
                return false;
            std::vector<AoeHazardCircle> rings;
            CollectDamagingDynObjHazards(ai, bot, rings, true);
            for (AoeHazardCircle const& ring : rings)
                if (InsideAoeHazard(ring, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()))
                    return false; // the step out of the cloud goes first
            return true;
        }

        bool ExecuteReach(Event& event) override
        {
            Unit* target = GetTarget();
            std::uint64_t const bound = std::strtoull(event.getParam().c_str(), nullptr, 10);
            if (!target || bound == 0 || GuidKeyCompat(target->GetGUID()) != bound ||
                BossSeatVetoesReach(ai, bot) || BossOwnerHoldsCasterReach(ai, bot, target))
                return false;
            LastMovement& lm = AI_VALUE(LastMovement&, "last movement");
            if (event.getSource() == "ledge sight")
            {
                LedgeHold ledge;
                uint32 const nowMs = WorldTimer::getMSTime();
                if (!LedgeSightWalkWanted(ai, bot, target, ledge) ||
                    !RangedSightDue(lm.ledgeSightClock, bound, true, nowMs, kLedgeSightWaitMs))
                    return false;
                range = RangedSightRange(ai, bot);
                bool const moved = WalkIntoSight(target, true, &ledge);
                lm.ledgeSightClock = {bound, nowMs};
                return moved;
            }
            if (!TortoiseBots::run::tuning::RangedWalkForSightOn() || LedgeHoldReachHeld(ai, bot, target))
                return false;
            if (!RangedSightDue(lm.sightClock, bound, true, WorldTimer::getMSTime()))
                return false;
            range = RangedSightRange(ai, bot);
            return WalkIntoSight(target, true);
        }
    };

    // Reach for a crowd-control cast: the spell's range minus
    // CcCastRangeMargin (CcMarkHoldPolicy.h), the distance at which
    // CastCrowdControlSpellAction starts its cast.
    class ReachCcAction : public ReachTargetAction
    {
    public:
        ReachCcAction(PlayerbotAI* ai) : ReachTargetAction(ai, "reach cc", ai->GetRange("spell")), castRange(range) {}

        void Qualify(const std::string& qualifier) override
        {
            // Start from the base range on every qualify, so the margin is
            // applied once.
            range = ai->GetRange("spell");
            ReachTargetAction::Qualify(qualifier);
            castRange = range;
            range = CcCastReach(range);
        }

    protected:
        float MeshHoleSpellRange() const override { return castRange; }

    private:
        float castRange;
    };

    // The floor under a pull target that hangs more than kAirbornePullFloorYd above it (a
    // hovering boss, a flier), for a body pull's walk to its ground position: true with
    // `groundZ` set. One height query, and only for a pull's own reach.
    inline bool AirbornePullGround(Unit* target, float& groundZ)
    {
        if (!target || !target->GetMap())
            return false;
        float const x = target->GetPositionX();
        float const y = target->GetPositionY();
        float const z = target->GetPositionZ();
        PhaseShift const& floorPhase = PhasingHandler::GetEmptyPhaseShift();
        float floor = target->GetMap()->GetHeight(floorPhase, x, y, z + 2.0f, true);
        if (floor <= INVALID_HEIGHT)
            floor = target->GetMap()->GetHeight(floorPhase, x, y, z + 2.0f, true, 10000.0f);
        if (floor <= INVALID_HEIGHT || !PullTargetAirborne(true, z, floor))
            return false;
        groundZ = floor;
        return true;
    }

    class ReachPullAction : public ReachTargetAction
    {
    public:
        ReachPullAction(PlayerbotAI* ai) : ReachTargetAction(ai, "reach pull")
        {
            PullStrategy* strategy = PullStrategy::Get(ai);
            if (strategy)
            {
                range = strategy->GetRange();
            }
        }

        void Qualify(const std::string& qualifier) override
        {
            ReachTargetAction::Qualify(qualifier);

            // Reduce the range slightly for a more accurate pull (moving targets can get out of reach)
            const float threshold = 5.0f;
            range = range > threshold ? range - threshold : range;
        }

        std::string GetTargetName() override { return "pull target"; }
        bool RequiresAttackableTarget() const override { return true; }

        bool isUseful() override
        {
            // A dead-zone pull made from where he stands needs no walk (DeadZonePullPolicy.h).
            PullStrategy* strategy = PullStrategy::Get(ai);
            Unit* target = GetTarget();
            if (strategy && target && !strategy->IsCommandStationary() && !OpeningHoldFor(ai, bot, target, playerOrder))
            {
                DeadZonePull const deadZone = strategy->GetDeadZonePull(target);
                if (deadZone == DeadZonePull::Here)
                    return false;
                if (deadZone == DeadZonePull::Cancel)
                    return true; // Execute drops the pull
                if (deadZone == DeadZonePull::StepIn && TortoiseBots::run::CloseRunPull(bot, target))
                    return true;
            }
            return ReachTargetAction::isUseful();
        }

        bool ExecuteReach(Event& event) override
        {
            // The queued pull path runs this action as the "pull action"
            // prerequisite without touching PullAction, so sample the
            // approach headway here too: a progressing walk keeps the pull's
            // target past the flat pull window (issue #910).
            // A `stand` pull never moves for its shot: out of range, or inside the dead zone (a melee reach), it ends
            // here, before NotePullApproach and every MoveTo or chase below.
            if (Unit* target = GetTarget())
            {
                if (PullStrategy* strategy = PullStrategy::Get(ai))
                {
                    if (strategy->IsCommandStationary())
                    {
                        if (strategy->StationaryShotBlocked(target))
                        {
                            strategy->CancelStationaryPull();
                            return false;
                        }
                        // In the shot from here: the prerequisite is met. This action's own range is the pull's less a margin
                        // (Qualify), and a target in that gap would send the base action walking: a `stand` pull never takes it.
                        return true;
                    }
                    DeadZoneCancellation cancellation;
                    DeadZonePull const deadZone = strategy->GetDeadZonePull(target, &cancellation);
                    if (deadZone == DeadZonePull::Cancel)
                    {
                        strategy->CancelDeadZonePull(std::move(cancellation));
                        return false;
                    }
                    strategy->NotePullApproach(target->GetDistance(bot), sServerFacade.isMoving(bot));
                }
            }
            // The order's start check reads this: an airborne target's launch waits for the next
            // tick only after the reach really ran (commands/Action.cpp, PullWalkStarted).
            if (PullStrategy* strategy = PullStrategy::Get(ai))
                strategy->NoteReachPullAttempted();
            return ReachTargetAction::ExecuteReach(event);
        }

        // How far the firing position's ground may sit above or below the
        // puller before the point is another floor (a ledge, a chasm, a
        // multi-tier room) rather than the ground the puller stands on.
        static constexpr float kMaxFiringPositionDrop = 4.0f;

        // A ranged pull walks to a firing position with a point move instead of
        // the core chase. Inside a dungeon the core's chase generator refuses a
        // destination that is not melee-reachable from the target
        // (TargetedMovementGenerator) and silently drops the move, so a chase
        // can never carry the puller to shooting range there - the tank stood
        // still while the command had already acknowledged (issue #389). A body
        // pull keeps the chase: its destination is melee reach, which the
        // dungeon check accepts, and it still follows a moving mob.
        bool MoveIntoRange(Unit* target, float distance) override
        {
            PullStrategy* strategy = PullStrategy::Get(ai);
            if (!strategy || strategy->GetPullActionName() == "reach pull")
            {
                // A run's tank inside his shot's dead zone never backs out to the bow's distance (DeadZonePullPolicy.h):
                // he stays where he stands, or walks in to melee.
                DeadZonePull const deadZone = strategy ? strategy->GetDeadZonePull(target) : DeadZonePull::None;
                if (deadZone == DeadZonePull::Here)
                    return true;
                if (deadZone == DeadZonePull::Cancel)
                    return false;
                if (deadZone == DeadZonePull::StepIn)
                {
                    // A point move, so a target that wanders off is not followed past what was judged.
                    float x = 0.0f, y = 0.0f;
                    DeadZoneStepPoint(bot->GetPositionX(), bot->GetPositionY(), target->GetPositionX(),
                        target->GetPositionY(), x, y);
                    return MoveTo(target->GetMapId(), x, y, target->GetPositionZ(), false, false, false, false, "move_reach");
                }
                // A run's tank never chases at the bow's distance: no ammo or a broken bow keeps that range on this reach.
                bool const runTank = PlayerbotAI::IsTank(bot, true) && TortoiseBots::run::BotInLiveRun(bot);

                float const swimStop = runTank || distance <= 0.0f ? bot->GetMeleeRange(target) - 0.5f : distance;
                if (auto const swim = TrySwimApproach(target, swimStop, "move_reach"))
                    return *swim;

                // A body pull at a target hanging above the floor (a hovering boss, a
                // flier): its melee contact point lies below the target, which no chase
                // from the target reaches, so the core drops the chase and the tank stands
                // still. Walk to the target's ground position instead (the floor under it,
                // one height query) and let the pull's own aggro start there.
                float groundZ = 0.0f;
                if (AirbornePullGround(target, groundZ) &&
                    MoveTo(target->GetMapId(), target->GetPositionX(), target->GetPositionY(), groundZ,
                        false, false, false, false, "move_reach"))
                    return true;

                if (target)
                {
                    // Another floor: the core chase only follows the navmesh on
                    // the bot's own floor and straight-lines across levels when
                    // the path is incomplete. Walk a complete path to the
                    // target's floor, or refuse rather than cross the floor.
                    bool const sameFloor = ai::BodyPullSameFloor(bot->GetPositionZ(), target->GetPositionZ());
                    bool completePath = false;
                    WorldPosition targetGround(target->GetMapId(), target->GetPositionX(), target->GetPositionY(), target->GetPositionZ());
                    if (!sameFloor && target->GetMapId() == bot->GetMapId())
                    {
                        float const targetZ = targetGround.getZ();
                        float floorZ = targetZ;
                        if (targetGround.ResolveFloorHeight(targetZ, floorZ))
                            targetGround.setZ(floorZ);
                        completePath = !targetGround.getPathStepFrom(WorldPosition(bot), bot, true).empty();
                    }
                    switch (ai::ChooseBodyPullApproach(sameFloor, completePath))
                    {
                        case ai::BodyPullApproach::WalkPath:
                            if (MoveTo(targetGround.GetMapId(), targetGround.getX(), targetGround.getY(), targetGround.getZ(),
                                    false, false, false, false, "move_reach"))
                                return true;
                            ai->TellDebug(GetMaster(), "Cannot reach " + std::string(target->GetName()) + " - the walk to its floor did not start", "debug move");
                            return false;
                        case ai::BodyPullApproach::Refuse:
                            ai->TellDebug(GetMaster(), "Cannot reach " + std::string(target->GetName()) + " - no path to its floor", "debug move");
                            return false;
                        case ai::BodyPullApproach::Chase:
                            break;
                    }
                }
                return ChaseTo(target, runTank ? 0.0f : distance,
                    ReachChaseAngle(bot, target, sPlayerbotAIConfig.chaseKeepsSide));
            }

            bool const inLos = bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);

            // Already inside the pull's own shooting range with line of sight:
            // the shot is ready, do not reposition. The reach action's range is
            // the pull range minus a buffer, so without this a bot sitting in
            // the buffer would be sent to a "firing position" further out and
            // walk away from the mob.
            if (strategy->GetRange() > 0.0f && inLos &&
                bot->GetDistance(target) <= strategy->GetRange())
                return true;

            if (auto const swim = TrySwimApproach(target, distance, "move_reach"))
                return *swim;

            // Out of sight: advance towards the mob, the way the mature reach
            // path does, and take the firing position on the next tick once the
            // mob is visible. A point on the straight line would sit in the very
            // wall the corner is made of (a corner pull), and a point further
            // out than the puller already stands would walk backwards.
            if (!inLos)
                return MoveTo(target->GetMapId(), target->GetPositionX(),
                    target->GetPositionY(), target->GetPositionZ(), false, false, false, false, "move_reach");

            // In sight: walk to a firing position at the pull range, but only
            // after it holds up as a place the bot can stand, path to, and shoot
            // from: a corner or a ledge must not send the tank into a wall or
            // down to another floor. When it does not hold up, advance towards
            // the mob instead and re-pick on the next tick.
            WorldPosition puller(bot);
            WorldPosition targetPosition(target);
            PullFiringPosition firing = ComputePullFiringPosition(
                puller.getX(), puller.getY(), targetPosition.getX(), targetPosition.getY(), distance);
            if (firing.valid)
            {
                WorldPosition firingPosition(target->GetMapId(), firing.x, firing.y, puller.getZ());
                float firingZ = puller.getZ();
                bool const sameFloor = firingPosition.ResolveFloorHeight(puller.getZ(), firingZ, kMaxFiringPositionDrop);
                firingPosition.setZ(firingZ);

                // IsValidPosition: a navmesh path to the point, valid map
                // coordinates, line of sight from the point to the mob, and no
                // hazard around it.
                if (sameFloor && IsValidPosition(firingPosition, targetPosition))
                {
                    if (MoveTo(firingPosition.GetMapId(), firingPosition.getX(),
                            firingPosition.getY(), firingPosition.getZ(),
                            false, false, false, false, "move_reach"))
                        return true;
                }
            }

            return MoveTo(target->GetMapId(), target->GetPositionX(),
                target->GetPositionY(), target->GetPositionZ(), false, false, false, false, "move_reach");
        }
    };

    class ReachPartyMemberToHealAction : public ReachTargetAction
    {
    public:
        ReachPartyMemberToHealAction(PlayerbotAI* ai) : ReachTargetAction(ai, "reach party member to heal", ai->GetRange("heal")) {}
        virtual std::string GetTargetName() override { return "party member to heal"; }
        Unit* GetTarget() override { return qualifier.empty() ? HealSightTarget(ai, bot) : ReachTargetAction::GetTarget(); }

        // The boss movement owner first, before the base Execute's ledge step or spline stop (HealReachHeld).
        bool ExecuteReach(Event& event) override
        {
            if (BossOwnerHoldsHealReach(ai, bot, GetTarget()))
                return false;
            return ReachTargetAction::ExecuteReach(event);
        }

        // A stand set that seats this healer (ai_boss_stand) wins over the walk to its patient, as it does over the
        // caster reach: otherwise the heal walk and the stand walk pull the bot back and forth across the lane.
        // A healer held on a post's tank is exempt: its seat never moves it (the duty healer outranks the stand in
        // BossMovementOwnerPolicy.h), so the guard would otherwise refuse its walk to its holder forever.
        bool MoveIntoRange(Unit* target, float distance) override
        {
            if (FindBossStand(ai, bot).valid && !BossHealerHeldOnPost(ai, bot))
                return false;
            if (PlayerDetour(target))
                return !HealSightHeldByPull(HealSightFactsOf(ai, bot, target, range)) &&
                    WalkIntoSight(target, false, nullptr, true,
                        qualifier.empty() && target != AI_VALUE(Unit*, "party member to heal"));
            return ReachTargetAction::MoveIntoRange(target, distance);
        }

        bool StepDownOffLedge(Unit* target, bool clearOfSleepers = false, bool clearSpellReach = false) override
        {
            return !PlayerDetour(target) && ReachTargetAction::StepDownOffLedge(target, clearOfSleepers, clearSpellReach);
        }

        // Every heal on "party member to heal" queues this action as its walk-up
        // prerequisite, so the trigger alone does not stop the walk. In combat
        // the walk is dropped for an ally another healer already covers
        // (issue #904, HealReachPolicy.h); with no covering healer it stays.
        virtual bool isUseful() override
        {
            Unit* const target = GetTarget();
            if (BossOwnerHoldsHealReach(ai, bot, target) ||
                (!bot->GetPower(POWER_MANA) && PlayerDungeonHealer(ai, bot)) || !ReachTargetAction::isUseful())
                return false;
            return !ai->IsStateActive(BotState::BOT_STATE_COMBAT) || !target ||
                !AnotherHealerCoversAlly(ai, target, HealReachLimit(ai));
        }

    private:
        bool PlayerDetour(Unit* target)
        {
            return sPlayerbotAIConfig.healerSightWalk && target && target->IsAlive() &&
                !InWaterForApproach(bot) && !InWaterForApproach(target) &&
                (ai->InPlayerLedDungeon() || (bot->GetMap()->IsNonRaidDungeon() && ai::GroundFollowLeader(ai, bot)) ||
                    HealSightTarget(ai, bot, true) == target);
        }
    };

    class ReachPartyMemberToResurrectAction : public ReachTargetAction
    {
    public:
        ReachPartyMemberToResurrectAction(PlayerbotAI* ai)
            : ReachTargetAction(ai, "reach party member to resurrect", ai->GetRange("spell")) {}
        virtual std::string GetTargetName() override { return "party member to resurrect"; }

        bool ExecuteReach(Event& event) override
        {
            Unit* const target = GetTarget();
            if (ai->PartyRaiseWalkRetryHeld(target) || ai->PartyRaiseDropMoving(target))
                return false;
            WorldObject* const body = ai->PartyRaiseBody(target);
            if (body && !target->IsAlive() && ai::OwnStepShutDoorPathVetoed(ai, bot,
                body->GetPositionX(), body->GetPositionY(), body->GetPositionZ(), "raise walk"))
            {
                ai->PartyRaiseNoteWalkRefused(target);
                return false;
            }
            if (ai->UsesPartyRaiseRoute(target))
                return MoveIntoRange(target, range);
            uint32 const tries = AI_VALUE(LastMovement&, "last movement").moveTries;
            bool const moved = ReachTargetAction::ExecuteReach(event);
            if (!moved && tries != AI_VALUE(LastMovement&, "last movement").moveTries)
                ai->PartyRaiseNoteWalkRefused(target);
            return moved;
        }

        // Check the available route before walking any leg. A refusal holds until the scene changes or the next read is due.
        virtual bool isUseful() override
        {
            Unit* const target = GetTarget();
            WorldObject* const body = ai->PartyRaiseBody(target);
            if (!body || ai->PartyRaiseWalkRetryHeld(target) || ai->PartyRaiseDropMoving(target))
                return false;
            bool const released = body != target;
            if (released && (bot->IsInCombat() || ai->HasStrategy("stay", ai->GetState()) ||
                bot->IsNonMeleeSpellCast(false, true, true)))
                return false;
            if (target && RaiseTargetInScope(target) && !bot->IsInCombat())
            {
                bool const committed = ai->PartyRaiseWalkGoal() == target->GetGUID();
                raiseLeg_.hasLeg = false;
                if (raiseLeg_.partial && raiseLegTarget_ == target->GetGUID() &&
                    raiseLegBody_.distance(WorldPosition(body)) > TortoiseBots::partyraise::kWayGoalMovedYd)
                    ai->StopPartyRaiseMove();
                if (ai->PartyRaiseBlocked(target))
                {
                    if (committed)
                        ai->ClearPartyRaiseWalkGoal();
                    raiseStall_.Reset();
                    ai->PartyRaiseClearUnreachable(target);
                    return false;
                }
                if (ai->PartyRaiseWalkPaused(target) || !MovementAction::isPossible())
                {
                    raiseStall_.Reset();
                    return false;
                }
                float const rangeYd = std::max(
                    RangedApproachStopDistance(range) - sPlayerbotAIConfig.contactDistance, 0.0f);
                // A body near by but out of sight (behind a wall) needs a walk too, up to the body: its way is checked the same.
                bool const seen = bot->IsWithinLOSInMap(body, LINEOFSIGHT_ALL_CHECKS);
                float const stopYd = seen ? rangeYd : std::min(rangeYd, sPlayerbotAIConfig.contactDistance);
                RaiseWalkLeg leg;
                if (!seen || bot->GetDistance(body) > (released ? range : stopYd))
                {
                    if (!ai->StartPartyRaiseCompany(target, false))
                    {
                        if (committed)
                            ai->ClearPartyRaiseWalkGoal();
                        return false;
                    }
                    // A leg for this body a moment ago: a refusal now stops a walk already begun.
                    bool const walking = raiseLegTarget_ == target->GetGUID() &&
                        static_cast<uint32>(WorldTimer::getMSTime() - raiseLegMs_) < 5000;
                    // A replaced spline can leave the bot near the old route without being able to finish it.
                    if (committed && raiseLegSpline_ && bot->movespline->GetId() != raiseLegSpline_)
                    {
                        ai->PartyWays().ForgetRaisePart(target->GetGUID().GetCounter());
                        raiseLegSpline_ = 0;
                    }
                    std::vector<ObjectGuid> packs;
                    leg = RaiseWalkLegFor(ai, bot, target, stopYd, &packs);
                    if (leg.pending)
                    {
                        if (raiseLeg_.partial && raiseLegTarget_ == target->GetGUID())
                            ai->StopPartyRaiseMove();
                        return false;
                    }
                    if (leg.blocked)
                    {
                        raiseStall_.Reset();
                        ai->PartyRaiseClearUnreachable(target);
                        ai->PartyRaiseNoteBlocked(target, rangeYd, packs, walking);
                        if (leg.shutDoor)
                            ai->PartyRaiseSayNoWayOnce(target, false, true);
                        else
                            ai->PartyRaiseSayEnemiesOnce(target, packs);
                        if (sServerFacade.isMoving(bot))
                            ai->StopMoving();
                        return false;
                    }
                    if (leg.unreachable)
                    {
                        raiseStall_.Reset();
                        // Held like a blocked way, or she sets out for him again as soon as a read finds a first step.
                        ai->PartyRaiseNoteBlocked(target, rangeYd, packs, walking);
                        ai->PartyRaiseNoteUnreachable(target);
                        ai->PartyRaiseSayNoWayOnce(target); // once a death, apart from the line about enemies
                        if (sServerFacade.isMoving(bot))
                            ai->StopMoving();
                        return false;
                    }
                    // The claim only now: a refused healer never keeps a second one back.
                    if (leg.hasLeg && !ai->StartPartyRaiseCompany(target))
                        return false;
                }
                else if (committed)
                    ai->ClearPartyRaiseWalkGoal();
                ai->PartyRaiseClearUnreachable(target);
                if (ai->PartyRaiseManaShort(target))
                {
                    if (leg.partial)
                        ai->PartyWays().HoldRaisePart();
                    raiseStall_.Reset();
                    ai->PartyRaiseSayManaOnce(target);
                    return false;
                }
                ai->PartyRaiseManaHoldReset();
                if (leg.hasLeg)
                {
                    ai->NotePartyRaiseWay(leg.way);
                    if (ai->PartyRaiseCompanyWait(target))
                    {
                        if (leg.partial)
                            ai->PartyWays().HoldRaisePart();
                        raiseStall_.Reset();
                        return false;
                    }
                    uint32 const now = WorldTimer::getMSTime();
                    if (leg.partial)
                        raiseStall_.Reset();
                    else if (raiseStall_.Watch(ai->PartyRaiseDeathKey(target), leg.wayYd, now))
                        ai->PartyRaiseSayNoWayOnce(target, true);
                    raiseLeg_ = std::move(leg);
                    raiseLegTarget_ = target->GetGUID();
                    raiseLegBody_ = WorldPosition(body);
                    raiseLegMs_ = now;
                }
                else
                    raiseStall_.Reset();
                if (released)
                    return raiseLeg_.hasLeg;
            }
            else
                raiseStall_.Reset();
            return ReachTargetAction::isUseful();
        }

        bool StepDownOffLedge(Unit* target, bool clearOfSleepers = false, bool clearSpellReach = false) override
        {
            if (RaiseTargetInScope(target))
                return false;
            return ReachTargetAction::StepDownOffLedge(target, clearOfSleepers, clearSpellReach);
        }

        virtual bool MoveIntoRange(Unit* target, float distance) override
        {
            WorldObject* const body = ai->PartyRaiseBody(target);
            bool const checked = target && raiseLeg_.hasLeg && raiseLegTarget_ == target->GetGUID() &&
                static_cast<uint32>(WorldTimer::getMSTime() - raiseLegMs_) < 5000;
            if (ai->UsesPartyRaiseRoute(target))
            {
                if (!body || !checked || (raiseLeg_.partial &&
                    raiseLegBody_.distance(WorldPosition(body)) > TortoiseBots::partyraise::kWayGoalMovedYd) ||
                    ai->PartyRaiseWalkPaused(target) || !ai->StartPartyRaiseCompany(target) ||
                    ai->PartyRaiseCompanyWait(target))
                    return false;
                auto const goal = target->GetGUID();
                if (ai->PartyRaiseWalkGoal() == goal && !ai->PartyRaiseLegDue())
                    return false;
                uint32 const before = bot->movespline->GetId();
                std::vector<ObjectGuid> blockers;
                bool const moved = WalkPartyRaiseLeg(raiseLeg_.route, &blockers);
                if (moved && before != bot->movespline->GetId())
                {
                    raiseLegSpline_ = bot->movespline->GetId();
                    ai->NotePartyRaiseWalkGoal(goal);
                    SetDuration(sPlayerbotAIConfig.reactDelay);
                }
                else if (!moved)
                {
                    if (!blockers.empty())
                    {
                        float const rangeYd = std::max(
                            RangedApproachStopDistance(range) - sPlayerbotAIConfig.contactDistance, 0.0f);
                        ai->PartyRaiseNoteBlocked(target, rangeYd, blockers, false);
                        ai->PartyRaiseSayEnemiesOnce(target, blockers);
                    }
                    ai->PartyRaiseNoteWalkRefused(target);
                }
                return moved;
            }
            if (checked)
            {
                uint32 const splineBefore = bot->movespline->GetId();
                bool const moved = MoveTo(bot->GetMapId(), raiseLeg_.x, raiseLeg_.y, raiseLeg_.z,
                    false, false, false, false, "move_raise");
                if (moved && ai->PartyReclaimHeld() && bot->movespline->GetId() != splineBefore)
                    ai->NotePartyRaiseMove(bot->movespline->GetId());
                return moved;
            }
            return ReachTargetAction::MoveIntoRange(target, distance);
        }

    private:
        bool IsPartyRaiseWalk() const override { return true; }

        bool RaiseTargetInScope(Unit* target) const
        {
            if (!target || !target->IsPlayer() || target->IsAlive())
                return false;
            return ai->InPlayerLedDungeon() || ai->InPlayerLedOutdoors();
        }
        RaiseWalkLeg raiseLeg_;
        TortoiseBots::partyraise::RaiseStallWatch raiseStall_;
        ObjectGuid raiseLegTarget_;
        WorldPosition raiseLegBody_;
        uint32 raiseLegMs_ = 0;
        uint32 raiseLegSpline_ = 0;
    };

    class ReachPartyMemberForTotemAction : public ReachTargetAction
    {
    public:
        ReachPartyMemberForTotemAction(PlayerbotAI* ai)
            : ReachTargetAction(ai, "reach party member for totem", 20.0f) {}

        void Qualify(const std::string& qualifier) override
        {
            ReachTargetAction::Qualify(qualifier);
            range = 20.0f;
        }

        bool isUseful() override
        {
            if (bot->IsInCombat() && (ai->IsTank(bot) || ai->HasStrategy("tank shaman", BotState::BOT_STATE_COMBAT)))
                return false;

            // No walk without a drop: the aura scan reads "windfury totem"
            // while the raid buff is "Windfury Totem Effect", so after a
            // re-cast loop starts every member reads as missing the aura
            // and this prereq walks the healer to the tanks every tick
            // (live raid 2026-10-14: resto 4-7 yd from the boss). The
            // totem-object scan ("has totem") sees the live totem even
            // when the aura name does not match, so gate the walk on it:
            // no live totem of this spell -> walk; totem already down ->
            // stay at range and let the cast go USELESS quietly.
            std::string totemSpell = spellName;
            if (totemSpell.empty() && !qualifier.empty())
                totemSpell = Qualified::getMultiQualifierStr(qualifier, 0, "::");
            if (!totemSpell.empty() && AI_VALUE2(bool, "has totem", totemSpell.c_str()))
                return false;
            return ReachTargetAction::isUseful();
        }

        Unit* GetTarget() override
        {
            std::string totemSpell = spellName;
            if (totemSpell.empty() && !qualifier.empty())
                totemSpell = Qualified::getMultiQualifierStr(qualifier, 0, "::");

            Group* group = bot->GetGroup();
            if (!group || totemSpell.empty())
                return AI_VALUE(Unit*, "master target");

            for (Player* member : LiveGroupMembers(group))
            {
                if (!member || !sServerFacade.IsAlive(member))
                    continue;

                if (member == bot)
                    continue;

                if (!member->IsInWorld() || member->GetMapId() != bot->GetMapId())
                    continue;

                if (BuffTargetPassedOver(ai, member))
                    continue;

                if (!bot->IsWithinDistInMap(member, 100.0f, false))
                    continue;

                // Same effect-name rule as the totem action: match the
                // totem aura by id, not by cast-spell name.
                if (!HasTotemAura(totemSpell, member))
                    return member;
            }

            return nullptr;
        }

        bool HasTotemAura(std::string const& totemSpell, Player* member)
        {
            if (!member)
                return false;
            std::uint32_t spellId = AI_VALUE2(std::uint32_t, "spell id", totemSpell);
            if (!spellId)
                return false;
            SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
            if (!info)
                return false;
            auto const& effects = info->GetEffects();
            size_t const effectCount = std::min<size_t>(MAX_EFFECT_INDEX, effects.size());
            for (size_t effect = 0; effect < effectCount; ++effect)
            {
                std::uint32_t auraId = effects[effect].TriggerSpell;
                if (!auraId)
                    continue;
                if (ai->HasAura(auraId, member))
                    return true;
            }
            return ai->HasAura(spellId, member);
        }
    };
}
