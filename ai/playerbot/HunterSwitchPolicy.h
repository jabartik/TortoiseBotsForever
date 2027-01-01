#pragma once

// Hunter dead-zone kit-switch hysteresis (pool 1v1 fix, Oct 2026).
// Pure decision rules, no core includes: the triggers in
// strategy/hunter/HunterTriggers.h translate game state into these plain
// inputs, so the rules stay testable in tools/test_hunter_switch_policy.cpp
// without the server.
//
// Donor comparison (mod-playerbots, read-only reference):
// SwitchToMeleeTrigger::IsActive is victim-on-bot AND distance<=8, and
// SwitchToRangedTrigger::IsActive is victim-off-bot AND distance>8
// (HunterTriggers.cpp:112-126 - both are ANDs, not ORs). Neither has a level
// gate. The melee rule below is that exact donor AND plus the local no-ammo
// branch; the ranged rule drops the distance half (see ShouldSwitchToRanged)
// and keeps the rooted branch, so a mob pacing the 8 yd line cannot flip the kit
// every tick (fresh pool: inter-switch p50 13 s, 41% within 10 s, each flip
// rebuilding the combat engine's trigger graph). The fresh-pool run is what
// exposed the old extra branches as flap sources:
//  - tooSlowToFollow answered 83% of melee->ranged pairs at dist < 5 yd: at
//    pool levels a walking mob is always "slower than half run speed", so the
//    OR fired right after every melee trade, before the bot moved a step.
//  - fastOrFinisher's pet-gone half let SwitchToMelee fire at 5-8 yd on slow
//    mobs (76% of ranged->melee pairs landed at 5-8 yd), re-trading for a mob
//    the step-back already handles. Both extras are gone; the signatures keep
//    the old parameters (marked void) so the triggers keep compiling.
//
// Fix round (Oct 2026): with the ranged kit back as soon as the mob is off
// the bot, a pet-held mob inside the dead zone sent the hunter into the
// generic flee every tick. For pool bots that flee is a MoveChase at flee
// range, which the core's chase generator turns into "stay put" while the
// mob stands still within 1.4x that range - so the flee re-fired without
// moving and the hunter neither shot nor meleed (flee 57-63 % of combat
// samples). The dead zone now gets a step-out per mob (below) and a minimum
// dwell on the kit so aggro trading inside 8 yd cannot rebuild strategies
// every tick. Ranged first (#1018): a failed step is retried farther, never
// answered with a melee trade for a mob that is not on the hunter.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <tuple>
#include <vector>

#include "policy/combat/MoveOutCollisionPolicy.h"

namespace ai
{
    // Glued inside the shot's dead zone: the donor's own melee edge, and the
    // same band the GenericHunterStrategy step-back ("enemy too close for
    // auto shot" -> disengage/flee) uses, so the switch and the step-back
    // agree on where the dead zone ends.
    inline constexpr float kHunterMeleeGlueYd = 8.0f;
    // Return margin past the dead zone for future hysteresis use; the rules
    // below switch on the donor's 8 yd.
    inline constexpr float kHunterRangedReturnYd = 10.0f;

    // The idle action each kit fights with; the ranged kit keeps Auto Shot,
    // whose repeat fires by itself. The close kit needs an attack row: Raptor
    // Strike and Mongoose Bite are on-next-swing abilities, and the core swings
    // (DoMeleeAttackIfReady) only while UNIT_STATE_MELEE_ATTACKING is set, which
    // only Attack() does. A melee hunter whose target was held by the pet or a
    // tank therefore never armed the swing and dealt no damage at all, while
    // every strike it cast simply queued. Gated on the kit, because
    // MeleeAction's "reach melee" prerequisite would charge a shooter.
    inline constexpr char const* HunterDefaultCombatAction(bool hasRangedKit)
    {
        return hasRangedKit ? "auto shot" : "melee";
    }

    // Trades into melee once the mob is really on the bot (victim set) and
    // glued inside the dead zone: the donor's AND (victim AND dist<=8) plus
    // mobile (not rooted - a rooted mob at 8 yd is shot, not charged).
    // The old fast-or-finisher OR is gone: it let melee fire at 5-8 yd on
    // slow mobs (76% of ranged->melee pairs landed at 5-8 yd), re-trading
    // for a mob the step-back already handles. A slow mob glued on the bot
    // is what Wing Clip and the step-back are for. Out of ammo always
    // trades: there is nothing to shoot with.
    // Ranged first (issue #1018): a failed dead-zone step-out
    // (stuckInDeadZone) no longer trades into melee. Stuck only happens for a
    // mob that is NOT on the hunter (DecideHunterDeadZoneStep), and trading
    // there walked group hunters onto the tank's mob (Zul'Farrak, 3 hunters:
    // melee kit 13-20 % of fight time, mob on the tank in 47-73 % of those
    // frames). A failed step now retries farther instead (see below). Every
    // trade except out-of-ammo waits for the kit dwell (dwellElapsed).
    inline bool ShouldSwitchToMelee(bool hasRangedKit, bool victimOnBot, bool immobilized,
        bool fastOrFinisher, float distanceYd, bool hasAmmo,
        bool stuckInDeadZone = false, bool dwellElapsed = true,
        bool losMeleeFallback = false)
    {
        if (!hasAmmo)
            return true;
        (void)fastOrFinisher;
        (void)stuckInDeadZone;
        if (!hasRangedKit)
            return false;
        if (losMeleeFallback)
            return dwellElapsed;
        return dwellElapsed && victimOnBot && !immobilized &&
            distanceYd <= kHunterMeleeGlueYd;
    }

    // Hands the ranged kit back as soon as the mob is off the bot (pet, tank
    // or anyone else holds it) or rooted (shot from where the bot stands), at
    // any distance. The old "and past 8 yd" half trapped the hunter: the close
    // kit's own "reach melee" keeps it inside 8 yd, so once the pet took the
    // mob back the hunter meleed it for the rest of the fight. The ranged
    // kit's dead-zone step-back then moves it out to shoot (mod-playerbots
    // 79bd428 has no melee kit at all; its hunter only steps out). Victim on
    // vs off the bot is the hysteresis: melee needs it on, ranged needs it
    // off, so distance pacing cannot flip the kit. The old slow-or-far OR
    // stays gone (it flipped 83% of melee->ranged pairs at dist < 5 yd
    // while the mob was still on the bot). Below level 10 this is what
    // restores ranged after a melee trade.
    //
    // Fix round: victim on/off alone is no hysteresis inside 8 yd (REVIEW
    // finding 4): the two rules are complements there, so pet Growl and the
    // hunter's own shots trading aggro flipped the kit every few seconds,
    // each flip rebuilding the combat engine. The kit now has to have been
    // held kHunterKitMinDwellMs first (dwellElapsed). stepOutBlocked used to
    // hold the melee kit after the stuck trade; that trade is gone (#1018),
    // so a mob off the hunter now always hands the ranged kit back after the
    // dwell and the ranged kit's step-out moves the hunter out.
    inline bool ShouldSwitchToRanged(bool hasCloseKit, bool targetOffBot, bool immobilized,
        bool tooSlowToFollow, float distanceYd, bool hasAmmo,
        bool stepOutBlocked = false, bool dwellElapsed = true,
        bool losMeleeActive = false)
    {
        if (!(hasCloseKit && hasAmmo))
            return false;
        if (!dwellElapsed)
            return false;
        if (losMeleeActive)
            return false;
        if (immobilized)
            return true;
        (void)tooSlowToFollow;
        (void)distanceYd;
        (void)stepOutBlocked;
        return targetOffBot;
    }

    // Minimum time a kit is held before the next victim- or root-driven
    // switch (REVIEW finding 4 asked for 3-5 s).
    inline constexpr uint32_t kHunterKitMinDwellMs = 4000;
    // One dead-zone step-out: the move gets this long to carry the hunter
    // out before it counts as failed.
    inline constexpr uint32_t kHunterStepOutWindowMs = 3000;
    // A step-out episode is per mob and lasts this long. Inside it a step
    // that did not get the hunter out is retried, farther each time, up to
    // kHunterStepOutMaxAttempts; after that the hunter holds the ranged kit
    // (it never trades into melee for a mob that is not on it) until the
    // episode runs out and a fresh one starts.
    inline constexpr uint32_t kHunterStepOutRetryMs = 10000;
    inline constexpr uint8_t kHunterStepOutMaxAttempts = 3;
    // After an attempt that did not move, the next one waits this long (HunterStepOutRealRange).
    inline constexpr uint32_t kHunterStepOutRetryGapMs = 1000;
    inline constexpr uint32_t kHunterStepOutRingGapMs = 3000;
    inline constexpr float kHunterStepOutRingMaxYd = 25.0f;
    inline constexpr std::size_t kHunterStepOutRingPointCount = 24;
    // The step aims this far from the target (edge to edge): well clear of
    // the 8 yd dead zone, so a small move of the mob or the tank does not put
    // the hunter straight back inside (#1018; it used to aim edge + 3 yd).
    // Each retry aims kHunterStepOutRetryExtraYd farther.
    inline constexpr float kHunterStepOutTargetYd = 15.0f;
    inline constexpr float kHunterStepOutRetryExtraYd = 5.0f;
    // Floor for the aim: never less than this past the dead zone edge.
    inline constexpr float kHunterStepOutMarginYd = 3.0f;
    // Step length bounds: never a shuffle, never a run across the map.
    inline constexpr float kHunterStepOutMinYd = 4.0f;
    inline constexpr float kHunterStepOutMaxYd = 20.0f;
    inline constexpr float kHunterCloseInMaxYd = 8.0f;
    inline constexpr uint32_t kHunterCloseInRetryMs = 3000;

    inline constexpr uint32_t kHunterLosMeleeFallbackMs = 10000;

    // Per-bot bookkeeping for the rules above (the "hunter kit state" value).
    // Times are WorldTimer ms, compared with wrap-safe uint32 subtraction;
    // 0 means "never".
    struct HunterKitState
    {
        uint32_t lastKitSwitchMs = 0;
        uint64_t stepOutTarget = 0;
        uint32_t stepOutStartMs = 0;
        // Current attempt inside the episode (1-based) and when it began.
        uint8_t stepOutAttempt = 0;
        uint32_t stepOutAttemptMs = 0;
        // Last step attempt did not move (WorldTimer ms; 0: none): the next attempt waits
        // kHunterStepOutRetryGapMs when HunterStepOutRealRange is on.
        bool stepOutFailed = false;
        uint32_t stepOutFailedMs = 0;
        std::optional<uint32_t> stepOutRingMs;
        std::optional<uint32_t> closeInRefusedMs;
        uint64_t closeInTarget = 0;
        uint32_t closeInSplineId = 0;
        // Out-of-LOS melee fallback episode (per target).
        uint64_t losMeleeTarget = 0;
        uint32_t losMeleeStartMs = 0;
        // When he last stood up from his own Feign Death (LeaderFightJoinPolicy.h: the approach waits a moment).
        std::optional<uint32_t> feignStandMs;
        // The CC target of a freezing trap walk the walk rule granted (HunterTrapCcChoice); 0: none under way.
        uint64_t trapWalkTarget = 0;
    };

    inline void BeginHunterLosMeleeFallback(HunterKitState& state, uint64_t target, uint32_t nowMs)
    {
        state.losMeleeTarget = target;
        state.losMeleeStartMs = nowMs ? nowMs : 1;
    }

    inline void ClearHunterLosMeleeFallback(HunterKitState& state)
    {
        state.losMeleeTarget = 0;
        state.losMeleeStartMs = 0;
    }

    inline bool HunterLosMeleeFallbackActive(HunterKitState const& state, uint64_t target,
        uint32_t nowMs, bool inLos, float distanceYd, float minRangeYd)
    {
        (void)nowMs;
        if (state.losMeleeTarget == 0 || state.losMeleeTarget != target)
            return false;
        if (state.losMeleeStartMs == 0)
            return false;
        // End the melee fallback only once LOS is restored AND the target sits
        // clearly outside the dead zone / return margin so the hunter cannot
        // flip-flop between ranged and melee on a timer.
        float const clearDistYd = (minRangeYd > 0.0f && minRangeYd + 1.0f > kHunterRangedReturnYd)
            ? (minRangeYd + 1.0f)
            : kHunterRangedReturnYd;
        if (inLos && distanceYd > clearDistYd)
            return false;
        return true;
    }

    inline bool HunterKitDwellElapsed(HunterKitState const& state, uint32_t nowMs)
    {
        return state.lastKitSwitchMs == 0 || nowMs - state.lastKitSwitchMs >= kHunterKitMinDwellMs;
    }

    inline void NoteHunterKitSwitch(HunterKitState& state, uint32_t nowMs)
    {
        state.lastKitSwitchMs = nowMs ? nowMs : 1;
    }

    inline bool HunterStepOutEpisodeOpen(HunterKitState const& state, uint64_t target, uint32_t nowMs)
    {
        return state.stepOutStartMs != 0 && state.stepOutTarget == target &&
            nowMs - state.stepOutStartMs < kHunterStepOutRetryMs;
    }

    // Starts a step: a fresh episode for a new mob or after the episode ran
    // out, otherwise the next (farther) attempt inside the open episode.
    inline void BeginHunterStepOut(HunterKitState& state, uint64_t target, uint32_t nowMs)
    {
        uint32_t const stamp = nowMs ? nowMs : 1;
        if (HunterStepOutEpisodeOpen(state, target, nowMs))
        {
            if (state.stepOutAttempt < 255)
                ++state.stepOutAttempt;
        }
        else
        {
            state.stepOutTarget = target;
            state.stepOutStartMs = stamp;
            state.stepOutAttempt = 1;
            state.closeInRefusedMs.reset();
        }
        state.stepOutAttemptMs = stamp;
    }

    // Ranged kit, mob inside the shot's dead zone:
    //  None    - not in the dead zone, or the mob is on the hunter (the
    //            melee switch / kite flee own that case).
    //  StepOut - no episode for this mob yet, or the last step did not get
    //            the hunter out and attempts are left: step out (farther).
    //  Hold    - a step is under way (moving, inside the window): let it
    //            finish, do not re-dispatch.
    //  Stuck   - every attempt of this episode failed: hold the ranged kit
    //            until the episode runs out. Never a melee trade (#1018).
    enum class HunterDeadZoneStep { None, StepOut, Hold, Stuck };

    inline HunterDeadZoneStep DecideHunterDeadZoneStep(HunterKitState const& state, uint64_t target,
        uint32_t nowMs, bool inDeadZone, bool victimOnBot, bool moving, bool retryBlocked = false)
    {
        if (!inDeadZone || victimOnBot)
            return HunterDeadZoneStep::None;
        if (!HunterStepOutEpisodeOpen(state, target, nowMs))
            return HunterDeadZoneStep::StepOut;
        if (moving && nowMs - state.stepOutAttemptMs < kHunterStepOutWindowMs)
            return HunterDeadZoneStep::Hold;
        if (state.stepOutAttempt < kHunterStepOutMaxAttempts)
            return retryBlocked ? HunterDeadZoneStep::Hold : HunterDeadZoneStep::StepOut;
        return HunterDeadZoneStep::Stuck;
    }

    // A step attempt that did not move waits kHunterStepOutRetryGapMs before the next (key
    // HunterStepOutRealRange: attempts were burning three deep in 0.1 s from one spot).
    inline void NoteHunterStepOutResult(HunterKitState& state, bool moved, uint32_t nowMs)
    {
        state.stepOutFailed = !moved;
        state.stepOutFailedMs = !moved ? (nowMs ? nowMs : 1) : 0;
    }

    inline bool HunterStepOutRetryWait(HunterKitState const& state, uint32_t nowMs)
    {
        return state.stepOutFailed && state.stepOutFailedMs != 0 &&
            nowMs - state.stepOutFailedMs < kHunterStepOutRetryGapMs;
    }

    inline bool TryHunterStepOutRing(HunterKitState& state, bool realRange, uint32_t nowMs)
    {
        if (!realRange || (state.stepOutRingMs && nowMs - *state.stepOutRingMs < kHunterStepOutRingGapMs))
            return false;
        state.stepOutRingMs = nowMs;
        return true;
    }

    inline std::array<StandPullWalkPoint, kHunterStepOutRingPointCount> HunterStepOutRingPoints(
        StandPullWalkPoint const& target, float minCenterRange)
    {
        constexpr float angleStep = 3.14159265358979323846f / 6;
        std::array<StandPullWalkPoint, kHunterStepOutRingPointCount> points;
        std::size_t index = 0;
        for (float const margin : {1.5f, 5.0f})
        {
            float const radius = minCenterRange + margin;
            for (int angle = 0; angle < 12; ++angle)
                points[index++] = {target.x + radius * std::cos(angle * angleStep),
                    target.y + radius * std::sin(angle * angleStep), target.z};
        }
        return points;
    }

    inline bool HunterStepOutRingWalkWithinLimit(float length)
    {
        return length > 0.0f && length <= kHunterStepOutRingMaxYd;
    }

    inline std::vector<std::size_t> HunterStepOutRingOrder(std::array<float, kHunterStepOutRingPointCount> const& lengths)
    {
        std::vector<std::size_t> order;
        for (std::size_t i = 0; i < lengths.size(); ++i)
            if (HunterStepOutRingWalkWithinLimit(lengths[i]))
                order.push_back(i);
        std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return lengths[a] < lengths[b]; });
        return order;
    }

    inline bool HunterStepOutRingCrossesMelee(std::vector<StandPullWalkPoint> const& route,
        StandPullWalkPoint const& enemy, float reach)
    {
        for (std::size_t i = 1; i < route.size(); ++i)
            if (StandPullSegmentDistanceYd(route[i - 1], route[i], enemy) < reach)
                return true;
        return false;
    }

    inline bool HunterCloseInRetryWait(HunterKitState const& state, uint32_t nowMs)
    {
        return state.closeInRefusedMs && nowMs - *state.closeInRefusedMs < kHunterCloseInRetryMs;
    }

    // Straight-back step from edgeDistYd that lands kHunterStepOutTargetYd
    // from the target (plus kHunterStepOutRetryExtraYd per retry; attempt is
    // 1-based), clamped to [kHunterStepOutMinYd, kHunterStepOutMaxYd]. The
    // landing never aims inside the dead zone plus kHunterStepOutMarginYd,
    // whatever the shot's minimum range is.
    inline float HunterStepOutLength(float edgeDistYd, float minRangeYd, uint8_t attempt = 1)
    {
        float aim = kHunterStepOutTargetYd + kHunterStepOutRetryExtraYd * float(attempt > 1 ? attempt - 1 : 0);
        if (aim < minRangeYd + kHunterStepOutMarginYd)
            aim = minRangeYd + kHunterStepOutMarginYd;
        float const need = aim - edgeDistYd;
        if (need < kHunterStepOutMinYd)
            return kHunterStepOutMinYd;
        if (need > kHunterStepOutMaxYd)
            return kHunterStepOutMaxYd;
        return need;
    }

    // Explosive / frost / immolation trap on the current target: the hunter
    // lays it at its own feet (in combat too, no Feign Death) and does not walk
    // to the target first (#1018: 22-29 "reach melee" walks per Zul'Farrak run,
    // 0 traps cast). A mob the tank holds 12 yd away gets no trap and no walk.
    inline constexpr float kHunterTrapReachYd = 5.0f;
    inline constexpr bool HunterTrapTargetInReach(float edgeDistYd)
    {
        return edgeDistYd <= kHunterTrapReachYd;
    }

    // The freezing trap on a CC target the bot picked itself, in a dungeon led by a player: the longest walk to it,
    // edge to edge. A walk of 29 yd woke two more groups.
    inline constexpr float kHunterTrapWalkMaxYd = 8.0f;

    // A laid trap fires on an enemy whose centre is within this radius plus its
    // own combat reach, and it stands 60 s.
    inline constexpr float kHunterTrapRadiusYd = 2.5f;
    inline constexpr bool HunterTrapGoesOff(float centerDistYd, float enemyReachYd)
    {
        return centerDistYd - enemyReachYd < kHunterTrapRadiusYd;
    }

    // Whether a trap laid at the hunter's feet catches the enemy: it goes off at
    // once, or the enemy comes at the hunter from close by and walks over it.
    inline constexpr bool HunterTrapCatches(float centerDistYd, float enemyReachYd, float edgeDistYd, bool comingAtHunter)
    {
        return HunterTrapGoesOff(centerDistYd, enemyReachYd) || (comingAtHunter && HunterTrapTargetInReach(edgeDistYd));
    }

    inline constexpr float kHunterImmolationMinLifetimeSec = 15.0f, kHunterImmolationMaxWalkSec = 2.0f;
    inline constexpr bool HunterImmolationTrapAllowed(float lifetimeSec, float walkSec, bool ccInReach)
    { return !ccInReach && lifetimeSec >= kHunterImmolationMinLifetimeSec && walkSec <= kHunterImmolationMaxWalkSec; }
    // How the freezing trap on a CC target goes on.
    enum class HunterTrapChoice : uint8_t
    {
        LayHere,    // it catches from where the hunter stands: no walk
        Walk,       // the walk to the target, then the trap
        Hold        // the trap row is not useful: the lower rows (shots) run
    };

    // `ownPick`: the bot chose the target itself, no player's CC mark and no player's order. Every other case walks as
    // before (marked or ordered targets, bot-led runs, the open world, raids, battlegrounds).
    inline constexpr HunterTrapChoice HunterTrapCcChoice(bool playerLedDungeon, bool ownPick, bool catchesNow,
        float edgeDistYd, bool wakesGroup)
    {
        if (!playerLedDungeon || !ownPick)
            return HunterTrapChoice::Walk;
        if (catchesNow)
            return HunterTrapChoice::LayHere;
        return edgeDistYd <= kHunterTrapWalkMaxYd && !wakesGroup ? HunterTrapChoice::Walk : HunterTrapChoice::Hold;
    }

    // Raptor Strike / Mongoose Bite / Wing Clip against a mob that is already
    // on the hunter: the party threat back-off (ThreatMultiplier) has nothing
    // to protect there, and applying it vetoed all three while the mob held
    // the hunter (live test Oct 2026: ~98 s in the melee kit, 16 hits taken,
    // white swings only). A mob someone else holds keeps the back-off.
    inline constexpr bool HunterMeleeRowIgnoresThreatBackoff(bool targetOnHunter)
    {
        return targetOnHunter;
    }

    // Evaluates whether a candidate shooting spot is clear of an unpulled creature's aggro radius.
    inline bool IsShootingSpotSafeFromUnpulled(float distToCreature, float aggroDistance)
    {
        return distToCreature >= aggroDistance;
    }

    // The gate for the two hunter cures: only in a dungeon, never a raid. In a run led by bots (RunRoleOf == BotLed)
    // the run's own key decides; in a group a real player leads outside a run (InPlayerLedDungeon) the key
    // TortoiseBots.Player.HunterDeadZone does. Solo hunters, the open world and raids stay as they are.
    inline bool HunterStepOutKeyAllowed(bool keyOn, bool dungeon, bool raid, bool botLed,
        bool playerKeyOn = false, bool playerLed = false)
    {
        return dungeon && !raid && ((keyOn && botLed) || (playerKeyOn && playerLed));
    }

    // A candidate point against a sleeping pack: key off keeps the flat 2D aggro-distance rule; key on
    // uses the route rule (3D waking range, pack floor height and line of sight) over the whole walk.
    inline bool HunterStepOutPackAllowed(bool realRange, float flatDistYd, float aggroDistanceYd,
        std::vector<StandPullWalkPoint> const& route, StandPullIdlePack const& pack)
    {
        if (!realRange)
            return IsShootingSpotSafeFromUnpulled(flatDistYd, aggroDistanceYd);
        return !MoveOutCollisionRouteRefused(route, &pack, 1);
    }

    // The dead-zone decision: shoot (out of the zone, or the mob is on the hunter: other rows own it),
    // step out, wait, or after three attempts under HunterStuckMelee, melee or close in on a party-held mob.
    enum class HunterStepOutChoice { Shoot, StepOut, Melee, Wait, CloseIn };

    struct HunterStepOutChoiceFacts
    {
        bool inDeadZone = false;
        bool victimOnBot = false;
        bool episodeOpen = false;
        bool moving = false;
        uint32_t attemptAgeMs = 0;
        uint8_t attempts = 0;
        bool retryBlocked = false;
        bool stuckMeleeAllowed = false;
        bool inMeleeReach = false;
        bool targetInFight = false;
        bool targetControlled = false;
    };

    inline HunterStepOutChoice DecideHunterStepOut(HunterStepOutChoiceFacts const& f)
    {
        if (!f.inDeadZone || f.victimOnBot)
            return HunterStepOutChoice::Shoot;
        if (!f.episodeOpen)
            return HunterStepOutChoice::StepOut;
        if (f.moving && f.attemptAgeMs < kHunterStepOutWindowMs)
            return HunterStepOutChoice::Wait;
        if (f.attempts < kHunterStepOutMaxAttempts)
            return f.retryBlocked ? HunterStepOutChoice::Wait : HunterStepOutChoice::StepOut;
        if (f.stuckMeleeAllowed && f.targetInFight && !f.targetControlled)
            return f.inMeleeReach ? HunterStepOutChoice::Melee : HunterStepOutChoice::CloseIn;
        return HunterStepOutChoice::Wait;
    }

    struct HunterStepOutRefusals
    {
        uint32_t idlePack = 0;
        uint32_t sight = 0;
        uint32_t path = 0;
        uint32_t tether = 0;
        uint32_t floor = 0;
        uint32_t tooNear = 0;
        uint32_t tooFar = 0;
        uint32_t melee = 0;
        uint32_t door = 0;
        uint32_t move = 0;
    };

    // Evaluates whether a candidate shooting spot is outside an active enemy's dead zone
    // and does not step closer to an approaching enemy targeting the bot.
    inline bool IsShootingSpotSafeFromEnemy(float distToEnemy, float minRange,
        float currentDistToEnemy, bool victimOnBot)
    {
        if (distToEnemy < minRange + 1.0f)
            return false;
        if (victimOnBot && distToEnemy < currentDistToEnemy)
            return false;
        return true;
    }

    // Scores a candidate shooting spot: prefers larger clearance from enemies,
    // with tie-break favoring smaller deflection angle.
    inline float ScoreShootingSpot(float minEnemyDist, float angleOffset)
    {
        return minEnemyDist - (angleOffset < 0.0f ? -angleOffset : angleOffset) * 0.5f;
    }

    struct ShootingSpotCandidate
    {
        float heading;
        bool seesTarget;
        float score;
        bool refused = false;
        bool partySide = false;
    };

    inline std::size_t ChooseShootingSpot(std::vector<ShootingSpotCandidate> const& candidates)
    {
        constexpr float pi = 3.14159265358979323846f;
        std::size_t best = candidates.size();
        std::tuple<bool, bool, bool, float> bestRank{};
        for (std::size_t i = 0; i < candidates.size(); ++i)
        {
            ShootingSpotCandidate const& candidate = candidates[i];
            if (candidate.refused)
                continue;

            bool const separated = std::none_of(candidates.begin(), candidates.end(), [&](ShootingSpotCandidate const& other)
            {
                return other.refused && std::abs(std::remainder(candidate.heading - other.heading, 2 * pi)) < pi / 3;
            });
            auto const rank = std::make_tuple(separated, candidate.seesTarget, candidate.partySide, candidate.score);
            if (best == candidates.size() || rank > bestRank)
            {
                best = i;
                bestRank = rank;
            }
        }
        return best;
    }
}
