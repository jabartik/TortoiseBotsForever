#pragma once

// The run leader's live tuning (`TortoiseBots.Run.*`, forever/conf/tortoisebots.conf.dist): the numbers the run reads at
// the point of use, so `.reload config` reaches a run that is already walking. The config load and the runs both happen
// on the world thread (TbScripts.cpp OnConfigLoad and the WorldScript update that calls run::Update), so the struct is
// plain and there is no atomic: no tick ever shares it with another thread.
//
// Every default here is the constant of the same rule (DungeonRunPolicy.h, and kSwimDepthYd in TbRunLiquid.h), and a
// static_assert beside each constant fails the build when the two drift. The constants stay the documentation of the
// value the run ships with; only their uses read this struct.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <string>

namespace TortoiseBots
{
namespace DungeonRun
{

// Rest gate: it starts when someone is below a "start" line after a fight or before a step, and ends when everybody is
// at the "end" line (or at the rest cap).
struct RestLines
{
    std::uint32_t startHealth = 80, startHealerMana = 50, startMana = 35;
    std::uint32_t endHealth = 90, endHealerMana = 80, endMana = 60;
};

constexpr bool operator==(RestLines const& a, RestLines const& b)
{
    return a.startHealth == b.startHealth && a.startHealerMana == b.startHealerMana && a.startMana == b.startMana &&
        a.endHealth == b.endHealth && a.endHealerMana == b.endHealerMana && a.endMana == b.endMana;
}

constexpr bool operator!=(RestLines const& a, RestLines const& b)
{
    return !(a == b);
}

// A `RestLines` or `LightRestLines` config text: exactly six integers and nothing else (`TortoiseBots.Run.RestLines`).
// ok is false for any other text (too few, a word, a fraction, a seventh number): the caller keeps the fallback. Each
// value is read signed, so a negative is clamped to 1 and never wraps to 100; clamped is true when a value was out of
// 1-100 or an end line was raised to its start line.
struct ParsedRestLines
{
    bool ok = false;
    bool clamped = false;
    RestLines lines{};
};

inline ParsedRestLines ParseRestLines(std::string const& text)
{
    ParsedRestLines parsed;
    std::int64_t raw[6] = {};
    std::istringstream in(text);
    std::size_t got = 0;
    while (got < 6 && (in >> raw[got]))
        ++got;
    std::string extra;
    if (got != 6 || (in.clear(), in >> extra))
        return parsed;
    std::int64_t pct[6] = {};
    for (std::size_t i = 0; i < 6; ++i)
        pct[i] = std::clamp<std::int64_t>(raw[i], 1, 100);
    RestLines lines{static_cast<std::uint32_t>(pct[0]), static_cast<std::uint32_t>(pct[1]),
        static_cast<std::uint32_t>(pct[2]), static_cast<std::uint32_t>(pct[3]), static_cast<std::uint32_t>(pct[4]),
        static_cast<std::uint32_t>(pct[5])};
    lines.endHealth = std::max(lines.endHealth, lines.startHealth);
    lines.endHealerMana = std::max(lines.endHealerMana, lines.startHealerMana);
    lines.endMana = std::max(lines.endMana, lines.startMana);
    parsed.ok = true;
    parsed.clamped = pct[0] != raw[0] || pct[1] != raw[1] || pct[2] != raw[2] || pct[3] != raw[3] ||
        pct[4] != raw[4] || pct[5] != raw[5] || lines.endHealth != static_cast<std::uint32_t>(pct[3]) ||
        lines.endHealerMana != static_cast<std::uint32_t>(pct[4]) || lines.endMana != static_cast<std::uint32_t>(pct[5]);
    parsed.lines = lines;
    return parsed;
}

// A float tuning number read from its key: a key can name no number (nan, inf), and a clamp passes nan through: a nan
// water depth would make every depth wadeable (`level - depth > nan` is never true). A value that is not finite is no
// value at all, so the shipped default stands; the host names the key in its one log line.
inline float FiniteOr(float value, float fallback)
{
    return std::isfinite(value) ? value : fallback;
}

struct RunTuning
{
    RestLines restLines{80, 50, 35, 90, 80, 60};         // TortoiseBots.Run.RestLines
    RestLines lightRestLines{60, 35, 25, 75, 60, 45};    // TortoiseBots.Run.LightRestLines
    std::uint32_t walkFloorHealthPct = 50;               // TortoiseBots.Run.WalkFloorHealthPct
    std::uint32_t restCapMs = 120000;                    // TortoiseBots.Run.RestCapSec
    std::uint32_t selfAdjustMode = 0;                    // TortoiseBots.Run.SelfAdjust (0 off, 1 on, 2 dry)
    std::uint32_t selfAdjustMaxPerRun = 6;               // TortoiseBots.Run.SelfAdjustMaxPerRun (0-20)
    std::uint32_t selfAdjustMaxKills = 3;                // TortoiseBots.Run.SelfAdjustMaxKills (0-10)
    std::uint32_t patrolWaitMs = 60000;                  // TortoiseBots.Run.PatrolWaitSec
    std::uint32_t patrolPullCycleMs = 90000;             // TortoiseBots.Run.PatrolLapSec
    std::uint32_t patrolLapMaxWaitMs = 1800000;          // TortoiseBots.Run.PatrolWaitCapSec
    bool twoLapRowTimeout = false;                       // TortoiseBots.Run.TwoLapRowTimeout (off: an unread lap wait is not capped by the row's timeout_s)
    bool fightBackRangedFollow = true;                   // TortoiseBots.Run.FightBackRangedFollow (off: after a stand hold release nothing walks ranged members to the fight-back point)
    std::uint32_t pullStallMs = 180000;                  // TortoiseBots.Run.PullStallSec
    std::uint32_t idleStallMs = 90000;                   // TortoiseBots.Run.IdleStallSec
    std::uint32_t walkMovingCapMs = 120000;              // TortoiseBots.Run.WalkMovingCapSec
    float deepUnitYd = 5.0f;                             // TortoiseBots.Run.DeepUnitYd
    float wadeDepthYd = 2.03128f;                        // TortoiseBots.Run.WadeDepthYd
    std::uint32_t standHoldRecallMs = 6000;              // TortoiseBots.Run.StandHoldRecallSec (0: off)
    bool standHoldRangedHitKeep = false;                 // TortoiseBots.Run.StandHoldRangedHitKeep (off: a ranged attacker on a member releases the tank)
    bool ammoForeverCrafted = false;                     // TortoiseBots.Run.AmmoForeverCrafted
    bool stockPotions = true;                            // TortoiseBots.Run.StockPotions (off: the run gives its bots no potions and raises no drink line)
    std::uint32_t ammoFreeSlotReserve = 0;               // TortoiseBots.Run.AmmoFreeSlotReserve (0-16)
    std::uint32_t standPullWanderWaitMs = 20000;         // TortoiseBots.Run.StandPullWanderWaitSec (0: off)
    bool standPullAdoptArrival = true;                   // TortoiseBots.Run.StandPullAdoptArrival (off: a fight at the stand before its pullback is no pull)
    float standPullAdoptMaxYd = 0.0f;                    // TortoiseBots.Run.StandPullAdoptMaxYd (0: any distance)
    bool standPullAwayLocate = false;                    // TortoiseBots.Run.StandPullAwayLocate (off: an unlocated off-lap formation pauses at the wait's end)
    bool stepOffOnMesh = false;                          // TortoiseBots.Run.StepOffOnMesh
    bool standPullLeaveLaterRow = true;                  // TortoiseBots.Run.StandPullLeaveLaterRow (off: an own formation alive only on later rows still waits)
    bool refusedTeleportRetry = false;                   // TortoiseBots.Run.RefusedTeleportRetry (off: a refused skip teleport stays approved on retry)
    bool noPathStepBack = false;                         // TortoiseBots.Run.NoPathStepBack (off: a NOPATH move of the lead bot pauses at once)
    bool retryRefusedMove = true;                        // TortoiseBots.Run.RetryRefusedMove (off: a refused walk of the lead bot pauses at once)
    bool returnDropsFarCombat = false;                   // TortoiseBots.Run.ReturnDropsFarCombat (off: a wipe return waits for any fight)
    bool restFightIdleMates = false;                     // TortoiseBots.Run.RestFightIdleMates (off: one fighting unit engages its plan row)
    bool restWalksToPoint = false;                       // TortoiseBots.Run.RestWalksToPoint (off: only flagged rows walk)
    bool reviveStandRead = false;                        // TortoiseBots.Run.ReviveStandRead (off: the old order; on: read the stand before an approach hop)
    bool stealthPassedDeadClear = false;                 // TortoiseBots.Run.StealthPassedDeadClear (off: a walked-past stealthed row stays unpulled after it dies)
    bool bossDeadNeedsRecord = false;                    // TortoiseBots.Run.BossDeadNeedsRecord (off: a boss that reads dead is dead at once)
    bool heldLeadJoinsOwnRow = false;                    // TortoiseBots.Run.HeldLeadJoinsOwnRow (off: the held lead never enters the current pull or boss camp)
    bool patrolGateDirection = true;                     // TortoiseBots.Run.PatrolGateDirection (off: a patrol past the clearance is clear whatever way it walks)
    bool patrolGateEndPull = true;                       // TortoiseBots.Run.PatrolGateEndPull (off: a stand pull's patrol hold that ends pauses the row)
    bool leaveFarPatroller = false;                      // TortoiseBots.Run.LeaveFarPatroller
    bool repullSharedSpawns = true;                      // TortoiseBots.Run.RepullSharedSpawns (off: a zero-match pull row is skipped not-cleared)
    bool patrollerShotGate = false;                      // TortoiseBots.Run.PatrollerShotGate (off: a stand pull shoots a walking patroller in the lead's shot at once)
    bool returnMindsGates = false;                       // TortoiseBots.Run.ReturnMindsGates (off: a wipe return ignores a shut gate between its point and the step)
    bool standPullShotLosAhead = false;                  // TortoiseBots.Run.StandPullShotLosAhead (off: shoot on the tick the walker is in shot and sight)
    bool stallShortStepOff = false;                      // TortoiseBots.Run.StallShortStepOff (off: a goal needs 3 yd of motion)
    bool ignoreUnattackable = false;                     // TortoiseBots.Run.IgnoreUnattackable (off: none of a run walk's unattackable-only combat is let go)
    bool bodyPullFloorFilter = true;                     // TortoiseBots.Run.BodyPullFloorFilter (off: every scanned unit vetoes; on: another floor's unreached unit is not counted)
    bool tankFetchPath = false;                         // TortoiseBots.Run.TankFetchPath
    bool bodyPullAfterLap = true;                        // TortoiseBots.Run.StandPullBodyAfterLap (off: a body pull only arms inside the no-LOS band)
    bool packMopUp = true;                               // TortoiseBots.Run.PackMopUp (off: a far living pack unit the wait gave up on pauses the step)
    bool crewSweepInsideRadius = false;                  // TortoiseBots.Run.CrewSweepInsideRadius (off: a crew-guard row's 120 s reach tier pulls to radius + 8)
    bool gossipWaitCountsFight = false;                  // TortoiseBots.Run.GossipWaitCountsFight (off: fight ticks spend none of the wait-for-NPC timeout)
    bool questLootTooFarNext = false;                    // TortoiseBots.Run.QuestLootTooFarNext (off: a too-far refusal on a quest-only row pauses the step)
    float postClearTetherYd = 12.0f;                     // TortoiseBots.Run.PostClearTetherYd (0: off)
    bool hazardRest = true;                              // TortoiseBots.Run.HazardRest (off: a rest starts and runs inside a hostile ground effect)
    bool hazardSameSide = false;                         // TortoiseBots.Run.HazardSameSide
    bool hazardWalkOutFirm = true;                       // TortoiseBots.Run.HazardWalkOutFirm
    bool raidCloudWalk = false;
    bool deferredOpenAnyStep = true;                     // TortoiseBots.Run.DeferredOpenAnyStep (off: a deferred open returns only at a later loot row, one at a time, and a stale hold blocks the torch hand-over)
    float torchBodyMarginYd = 8.0f;                      // TortoiseBots.Run.TorchBodyMarginYd (8 = kLiveHostileMarginYd: the old veto; only loot rows a later open needs read it)
    bool respawnedPackClears = false;                    // TortoiseBots.Run.RespawnedPackClears (off: a respawned unit of the row holds it again)
    std::uint32_t pullStepCapMs = 0;                     // TortoiseBots.Run.PullStepCapSec (0: off)
    bool ledgeHold = true;                               // TortoiseBots.Run.LedgeHold (off: a plan row's ledge line holds nothing; on: the stand leash's give-up never releases a ledge row)
    std::int32_t walkFloorCheck = 0;                      // TortoiseBots.Run.WalkFloorCheck
    bool pullShotStop = false;                           // TortoiseBots.Run.PullShotStop (off: only a kPlanFlagPullShotStop row stops a walking puller for his shot)
    bool sneakWalkOn = false;                            // TortoiseBots.Run.SneakWalkOn
    bool standHoldOwnsTank = true;                       // TortoiseBots.Run.StandHoldOwnsTank (off: the run's own engage, pick-up and focus take a kept tank off its walk back)
    std::uint32_t restSettleMs = 4000;                   // TortoiseBots.Run.RestSettleMs (0: a full-flag rest row ends the moment its lines are met)
    bool ledgeLetGo = false;                             // TortoiseBots.Run.LedgeLetGo (off: a run's bots chase a fleeing enemy over a drop)
    bool moveHealerGather = false;                       // TortoiseBots.Run.MoveHealerGather (off: a plain move row does not wait for a bot healer)
    bool holdUnreachableLead = false;                    // TortoiseBots.Run.HoldUnreachableLead (off: a member walks a route that stops short of its fighting lead and leads away)
    std::uint32_t fleeFinishJoinerPct = 0;               // TortoiseBots.Run.FleeFinishJoinerPct (0: 10 %)
    bool rescueArrivalCancel = false;                    // TortoiseBots.Run.RescueArrivalCancel (off: a pending rescue still teleports when the lead bot reached its point)
    bool replanWalkToStand = false;                      // TortoiseBots.Run.ReplanWalkToStand (off: a placed pull row pulls from where the party stands)
    bool runnerGuard = false;                            // TortoiseBots.Run.RunnerGuard (off: a runner is finished and chased as before)
    bool playerRunnerGuard = false;
    bool holdClearOfIdle = true;                         // TortoiseBots.Run.HoldClearOfIdle (off: after a stand hold's release the fight walks into idle packs)
    bool holdClearRunningChase = false;                  // TortoiseBots.Run.HoldClearRunningChase
    bool sideRoomGates = true;                           // TortoiseBots.Run.SideRoomGates (off: no side-room gate rule)
    bool ownStepsShutDoorsRaid = false;
    bool raidTrace = false;
    bool fightBackPassIdle = false;                      // TortoiseBots.Run.FightBackPassIdle (off: an idle enemy by the firing stand holds the fight-back return)
    bool holdLeashTankOnly = false;                      // TortoiseBots.Run.HoldLeashTankOnly (off: a hold calls all back)
};

constexpr bool operator==(RunTuning const& a, RunTuning const& b)
{
    return a.restLines == b.restLines && a.lightRestLines == b.lightRestLines &&
        a.walkFloorHealthPct == b.walkFloorHealthPct && a.restCapMs == b.restCapMs &&
        a.selfAdjustMode == b.selfAdjustMode && a.selfAdjustMaxPerRun == b.selfAdjustMaxPerRun &&
        a.selfAdjustMaxKills == b.selfAdjustMaxKills &&
        a.patrolWaitMs == b.patrolWaitMs && a.patrolPullCycleMs == b.patrolPullCycleMs &&
        a.patrolLapMaxWaitMs == b.patrolLapMaxWaitMs && a.twoLapRowTimeout == b.twoLapRowTimeout &&
        a.fightBackRangedFollow == b.fightBackRangedFollow && a.pullStallMs == b.pullStallMs &&
        a.idleStallMs == b.idleStallMs && a.walkMovingCapMs == b.walkMovingCapMs &&
        a.deepUnitYd == b.deepUnitYd && a.wadeDepthYd == b.wadeDepthYd &&
        a.standHoldRecallMs == b.standHoldRecallMs && a.standHoldRangedHitKeep == b.standHoldRangedHitKeep &&
        a.ammoForeverCrafted == b.ammoForeverCrafted && a.stockPotions == b.stockPotions &&
        a.ammoFreeSlotReserve == b.ammoFreeSlotReserve && a.standPullWanderWaitMs == b.standPullWanderWaitMs &&
        a.standPullAdoptArrival == b.standPullAdoptArrival &&
        a.standPullAdoptMaxYd == b.standPullAdoptMaxYd && a.refusedTeleportRetry == b.refusedTeleportRetry &&
        a.noPathStepBack == b.noPathStepBack && a.retryRefusedMove == b.retryRefusedMove && a.restFightIdleMates == b.restFightIdleMates &&
        a.returnDropsFarCombat == b.returnDropsFarCombat &&
        a.restWalksToPoint == b.restWalksToPoint && a.reviveStandRead == b.reviveStandRead &&
        a.stealthPassedDeadClear == b.stealthPassedDeadClear && a.bossDeadNeedsRecord == b.bossDeadNeedsRecord &&
        a.heldLeadJoinsOwnRow == b.heldLeadJoinsOwnRow &&
        a.patrolGateDirection == b.patrolGateDirection && a.patrolGateEndPull == b.patrolGateEndPull &&
        a.leaveFarPatroller == b.leaveFarPatroller &&
        a.repullSharedSpawns == b.repullSharedSpawns &&
        a.patrollerShotGate == b.patrollerShotGate &&
        a.standPullShotLosAhead == b.standPullShotLosAhead && a.standPullAwayLocate == b.standPullAwayLocate &&
        a.stepOffOnMesh == b.stepOffOnMesh &&
        a.standPullLeaveLaterRow == b.standPullLeaveLaterRow &&
        a.stallShortStepOff == b.stallShortStepOff && a.ignoreUnattackable == b.ignoreUnattackable &&
        a.tankFetchPath == b.tankFetchPath && a.bodyPullFloorFilter == b.bodyPullFloorFilter &&
        a.bodyPullAfterLap == b.bodyPullAfterLap &&
        a.packMopUp == b.packMopUp && a.hazardRest == b.hazardRest && a.crewSweepInsideRadius == b.crewSweepInsideRadius &&
        a.hazardSameSide == b.hazardSameSide &&
        a.gossipWaitCountsFight == b.gossipWaitCountsFight && a.questLootTooFarNext == b.questLootTooFarNext &&
        a.postClearTetherYd == b.postClearTetherYd && a.ledgeHold == b.ledgeHold && a.deferredOpenAnyStep == b.deferredOpenAnyStep &&
        a.walkFloorCheck == b.walkFloorCheck &&
        a.torchBodyMarginYd == b.torchBodyMarginYd && a.respawnedPackClears == b.respawnedPackClears &&
        a.pullStepCapMs == b.pullStepCapMs && a.pullShotStop == b.pullShotStop &&
        a.sneakWalkOn == b.sneakWalkOn &&
        a.standHoldOwnsTank == b.standHoldOwnsTank && a.restSettleMs == b.restSettleMs && a.ledgeLetGo == b.ledgeLetGo &&
        a.moveHealerGather == b.moveHealerGather &&
        a.holdUnreachableLead == b.holdUnreachableLead &&
        a.fleeFinishJoinerPct == b.fleeFinishJoinerPct &&
        a.rescueArrivalCancel == b.rescueArrivalCancel &&
        a.replanWalkToStand == b.replanWalkToStand && a.runnerGuard == b.runnerGuard &&
        a.playerRunnerGuard == b.playerRunnerGuard && a.holdClearOfIdle == b.holdClearOfIdle &&
        a.holdClearRunningChase == b.holdClearRunningChase &&
        a.sideRoomGates == b.sideRoomGates && a.ownStepsShutDoorsRaid == b.ownStepsShutDoorsRaid &&
        a.raidCloudWalk == b.raidCloudWalk && a.raidTrace == b.raidTrace &&
        a.fightBackPassIdle == b.fightBackPassIdle &&
        a.holdLeashTankOnly == b.holdLeashTankOnly;
}

constexpr bool operator!=(RunTuning const& a, RunTuning const& b)
{
    return !(a == b);
}

// The one live tuning: written by the host's config load, read by every run at the point of use. World thread only.
inline RunTuning& TuningRw()
{
    static RunTuning tuning;
    return tuning;
}

inline RunTuning const& Tuning()
{
    return TuningRw();
}

inline void SetTuning(RunTuning const& tuning)
{
    TuningRw() = tuning;
}

// Nothing was changed: `.tb run status all` prints `tuning=default|custom` from this.
inline bool IsDefault(RunTuning const& tuning)
{
    return tuning == RunTuning();
}

} // namespace DungeonRun
} // namespace TortoiseBots
