// Slice 6, host package C6: see TbRunTuning.h. Built with TORTOISEBOTS_SLICE1 only.
#include "host/run/TbRunTuning.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "host/TbLiveKeys.h"
#include "host/run/TbRunSelfAdjustPure.h"

#include "runtime/DungeonRunTuning.h"

#include "Config.h"
#include "Log.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <type_traits>

namespace TortoiseBots
{
namespace run
{
namespace tuning
{

using DungeonRun::FiniteOr;
using DungeonRun::ParsedRestLines;
using DungeonRun::RestLines;
using DungeonRun::RunTuning;
using DungeonRun::SetTuning;

static_assert(RunTuning{}.selfAdjustMode == selfadjust::kModeOff, "TortoiseBots.Run.SelfAdjust default is off");
static_assert(RunTuning{}.selfAdjustMaxPerRun == selfadjust::kDefaultMaxPerRun,
    "TortoiseBots.Run.SelfAdjustMaxPerRun default is kDefaultMaxPerRun");
static_assert(RunTuning{}.selfAdjustMaxKills == selfadjust::kDefaultMaxKills,
    "TortoiseBots.Run.SelfAdjustMaxKills default is kDefaultMaxKills");

namespace
{

// A value outside its range is clamped to the nearer end and named in the load's one log line.
template <typename T>
T InRange(char const* key, T value, T lo, T hi, std::string& clamped)
{
    T const bounded = std::clamp(value, lo, hi);
    if (bounded == value)
        return bounded;
    if (!clamped.empty())
        clamped += ", ";
    clamped += std::string(key) + "=" + std::to_string(value) + " (" + std::to_string(lo) + "-" + std::to_string(hi) + ")";
    return bounded;
}

// One integer value in its range.
template <typename T>
T Bounded(char const* key, T value, T lo, T hi, std::string& clamped)
{
    static_assert(std::is_integral_v<T>, "a float key goes through BoundedFloat: a clamp passes nan through");
    return InRange(key, value, lo, hi, clamped);
}

// One float value in its range. A key that names no number (nan, inf) is no value to clamp (DungeonRun::FiniteOr: a
// clamp passes nan through, and `level - depth > nan` is never true): the shipped default stands and the key is named
// in the log line, so a nan water depth can never make every depth wadeable.
float BoundedFloat(char const* key, float value, float lo, float hi, float fallback, std::string& clamped)
{
    if (!std::isfinite(value))
    {
        if (!clamped.empty())
            clamped += ", ";
        clamped += std::string(key) + "=" + std::to_string(value) + " (not a number, the default " +
            std::to_string(fallback) + " stands)";
        value = FiniteOr(value, fallback);
    }
    return InRange(key, value, lo, hi, clamped);
}

std::string RestLinesText(RestLines const& lines)
{
    return std::to_string(lines.startHealth) + " " + std::to_string(lines.startHealerMana) + " " +
        std::to_string(lines.startMana) + " " + std::to_string(lines.endHealth) + " " +
        std::to_string(lines.endHealerMana) + " " + std::to_string(lines.endMana);
}

// The six lines ("start health, start healer mana, start mana, end health, end healer mana, end mana"), parsed and
// clamped by the run's own ParseRestLines: a text that is not exactly six numbers keeps the fallback and is named in
// the log line.
void ReadRestLines(char const* key, RestLines const& fallback, RestLines& out, std::string& clamped)
{
    std::string const text = sConfigMgr->GetStringDefault(key, RestLinesText(fallback), true);
    ParsedRestLines const parsed = DungeonRun::ParseRestLines(text);
    if (!parsed.ok)
    {
        if (!clamped.empty())
            clamped += ", ";
        clamped += std::string(key) + "=\"" + text + "\" (not six numbers, none kept)";
        out = fallback;
        return;
    }
    if (parsed.clamped)
    {
        if (!clamped.empty())
            clamped += ", ";
        clamped += std::string(key) + "=\"" + text + "\" (each 1-100, an end at least its start)";
    }
    out = parsed.lines;
}

// A key in seconds, kept in milliseconds like the run's own clocks.
std::uint32_t SecondsOf(char const* key, std::uint32_t fallbackMs, std::int32_t lo, std::int32_t hi, std::string& clamped)
{
    std::int32_t const sec = Bounded<std::int32_t>(key, sConfigMgr->GetIntDefault(key, std::int32_t(fallbackMs / 1000u), true),
        lo, hi, clamped);
    return std::uint32_t(sec) * 1000u;
}

bool corruptAbort = true;       // TortoiseBots.Run.CorruptAbort; world thread only (the config load and the runs share it)
bool ledgeHold = true;          // TortoiseBots.Run.LedgeHold; world thread only (read at config load, checked before any run scan)
bool junkAtRests = false;       // TortoiseBots.Run.JunkAtRests; world thread only (read at config load, checked on each rest tick)
bool targetEvents = false;      // TortoiseBots.Run.TargetEvents; world thread writes at config load
bool holdClearOfIdle = true;    // TortoiseBots.Run.HoldClearOfIdle; world thread writes at config load, checked before any run read
bool restChaseClear = false;    // TortoiseBots.Run.RestChaseClear; world thread writes at config load, checked before any run read
bool sideRoomGates = true;      // TortoiseBots.Run.SideRoomGates; world thread writes at config load, checked before any side-room read
bool rangedWalkForSight = false;      // TortoiseBots.Run.RangedWalkForSight; written at config load
bool tankHoldsKillFirstBoss = false;  // TortoiseBots.Run.TankHoldsKillFirstBoss; written at config load
bool tankTakesReachEnemy = false;     // TortoiseBots.Run.TankTakesReachEnemy; written at config load
int followShutDoorWaitSec = 30;    // TortoiseBots.Run.FollowShutDoorWaitSec; written at config load (0 = off)
bool chaseSlotFloor = false;       // TortoiseBots.Run.ChaseSlotFloor; written at config load

} // namespace

bool CorruptAbortOn()
{
    return corruptAbort;
}

bool LedgeHoldOn()
{
    return ledgeHold;
}

bool JunkAtRestsOn()
{
    return junkAtRests;
}

bool HoldClearOfIdleOn()
{
    return holdClearOfIdle;
}

bool HoldClearRunningChaseOn()
{
    return DungeonRun::Tuning().holdClearRunningChase;
}

bool RestChaseClearOn()
{
    return restChaseClear;
}

bool SideRoomGatesOn()
{
    return sideRoomGates;
}

bool TargetEventsOn()
{
    return targetEvents;
}
bool RangedWalkForSightOn()
{
    return rangedWalkForSight;
}

bool TankHoldsKillFirstBossOn()
{
    return tankHoldsKillFirstBoss;
}

bool TankTakesReachEnemyOn()
{
    return tankTakesReachEnemy;
}

int FollowShutDoorWaitSec()
{
    return followShutDoorWaitSec;
}

bool OwnStepsShutDoorsOn()
{
    return tbhost::livekeys::Get().ownStepsShutDoors;
}

bool OwnStepsShutDoorsRaidOn()
{
    return DungeonRun::Tuning().ownStepsShutDoorsRaid;
}

bool IdlePackFloorOn()
{
    return tbhost::livekeys::Get().idlePackFloor;
}

bool BlinkMindsLandingOn()
{
    return tbhost::livekeys::Get().blinkMindsLanding;
}

bool ChaseSlotFloorOn()
{
    return chaseSlotFloor;
}

void LoadConfig()
{
    corruptAbort = sConfigMgr->GetBoolDefault("TortoiseBots.Run.CorruptAbort", true, true);
    ledgeHold = sConfigMgr->GetBoolDefault("TortoiseBots.Run.LedgeHold", true, true);
    junkAtRests = sConfigMgr->GetBoolDefault("TortoiseBots.Run.JunkAtRests", false, true);
    holdClearOfIdle = sConfigMgr->GetBoolDefault("TortoiseBots.Run.HoldClearOfIdle", true, true);
    restChaseClear = sConfigMgr->GetBoolDefault("TortoiseBots.Run.RestChaseClear", false, true);
    sideRoomGates = sConfigMgr->GetBoolDefault("TortoiseBots.Run.SideRoomGates", true, true);
    targetEvents = sConfigMgr->GetBoolDefault("TortoiseBots.Run.TargetEvents", false, true);
    rangedWalkForSight = sConfigMgr->GetBoolDefault("TortoiseBots.Run.RangedWalkForSight", false, true);
    tankHoldsKillFirstBoss = sConfigMgr->GetBoolDefault("TortoiseBots.Run.TankHoldsKillFirstBoss", false, true);
    tankTakesReachEnemy = sConfigMgr->GetBoolDefault("TortoiseBots.Run.TankTakesReachEnemy", false, true);
    chaseSlotFloor = sConfigMgr->GetBoolDefault("TortoiseBots.Run.ChaseSlotFloor", false, true);
    RunTuning const defaults{};
    RunTuning tuning = defaults;
    tuning.ownStepsShutDoorsRaid = tbhost::livekeys::Get().ownStepsShutDoorsRaid;
    tuning.raidTrace = sConfigMgr->GetBoolDefault("TortoiseBots.Run.RaidTrace", false, true);
    std::string clamped;
    followShutDoorWaitSec = Bounded<std::int32_t>("TortoiseBots.Run.FollowShutDoorWaitSec",
        sConfigMgr->GetIntDefault("TortoiseBots.Run.FollowShutDoorWaitSec", 30, true), 0, 600, clamped);

    tuning.restCapMs = SecondsOf("TortoiseBots.Run.RestCapSec", defaults.restCapMs, 10, 600, clamped);
    tuning.selfAdjustMode = std::uint32_t(Bounded<std::int32_t>("TortoiseBots.Run.SelfAdjust",
        sConfigMgr->GetIntDefault("TortoiseBots.Run.SelfAdjust", std::int32_t(defaults.selfAdjustMode), true), 0, 2, clamped));
    tuning.selfAdjustMaxPerRun = std::uint32_t(Bounded<std::int32_t>("TortoiseBots.Run.SelfAdjustMaxPerRun",
        sConfigMgr->GetIntDefault("TortoiseBots.Run.SelfAdjustMaxPerRun", std::int32_t(defaults.selfAdjustMaxPerRun), true), 0, 20,
        clamped));
    tuning.selfAdjustMaxKills = std::uint32_t(Bounded<std::int32_t>("TortoiseBots.Run.SelfAdjustMaxKills",
        sConfigMgr->GetIntDefault("TortoiseBots.Run.SelfAdjustMaxKills", std::int32_t(defaults.selfAdjustMaxKills), true), 0, 10,
        clamped));
    tuning.patrolWaitMs = SecondsOf("TortoiseBots.Run.PatrolWaitSec", defaults.patrolWaitMs, 5, 600, clamped);
    tuning.patrolPullCycleMs = SecondsOf("TortoiseBots.Run.PatrolLapSec", defaults.patrolPullCycleMs, 10, 600, clamped);
    tuning.patrolLapMaxWaitMs = SecondsOf("TortoiseBots.Run.PatrolWaitCapSec", defaults.patrolLapMaxWaitMs, 60, 3600, clamped);
    tuning.twoLapRowTimeout = sConfigMgr->GetBoolDefault("TortoiseBots.Run.TwoLapRowTimeout", defaults.twoLapRowTimeout, true);
    tuning.fightBackRangedFollow = sConfigMgr->GetBoolDefault("TortoiseBots.Run.FightBackRangedFollow", defaults.fightBackRangedFollow, true);
    tuning.pullStallMs = SecondsOf("TortoiseBots.Run.PullStallSec", defaults.pullStallMs, 30, 1800, clamped);
    tuning.idleStallMs = SecondsOf("TortoiseBots.Run.IdleStallSec", defaults.idleStallMs, 30, 1800, clamped);
    tuning.walkMovingCapMs = SecondsOf("TortoiseBots.Run.WalkMovingCapSec", defaults.walkMovingCapMs, 30, 1800, clamped);
    tuning.standHoldRecallMs = SecondsOf("TortoiseBots.Run.StandHoldRecallSec", defaults.standHoldRecallMs, 0, 20, clamped);
    tuning.standHoldRangedHitKeep = sConfigMgr->GetBoolDefault("TortoiseBots.Run.StandHoldRangedHitKeep", defaults.standHoldRangedHitKeep, true);
    tuning.standPullWanderWaitMs = SecondsOf("TortoiseBots.Run.StandPullWanderWaitSec", defaults.standPullWanderWaitMs, 0, 60, clamped);
    tuning.walkFloorHealthPct = std::uint32_t(Bounded<std::int32_t>("TortoiseBots.Run.WalkFloorHealthPct",
        sConfigMgr->GetIntDefault("TortoiseBots.Run.WalkFloorHealthPct", std::int32_t(defaults.walkFloorHealthPct), true), 1, 100, clamped));
    tuning.deepUnitYd = BoundedFloat("TortoiseBots.Run.DeepUnitYd",
        sConfigMgr->GetFloatDefault("TortoiseBots.Run.DeepUnitYd", defaults.deepUnitYd, true), 1.0f, 20.0f, defaults.deepUnitYd,
        clamped);
    tuning.wadeDepthYd = BoundedFloat("TortoiseBots.Run.WadeDepthYd",
        sConfigMgr->GetFloatDefault("TortoiseBots.Run.WadeDepthYd", defaults.wadeDepthYd, true), 0.5f, 5.0f, defaults.wadeDepthYd,
        clamped);
    tuning.ledgeHold = ledgeHold; // #1265 ledge hold v3: the policy's LedgeRow reads it (the key is read once, above)
    tuning.walkFloorCheck = Bounded<std::int32_t>("TortoiseBots.Run.WalkFloorCheck",
        sConfigMgr->GetIntDefault("TortoiseBots.Run.WalkFloorCheck", defaults.walkFloorCheck, true), 0, 2, clamped);
    tuning.holdClearOfIdle = holdClearOfIdle;
    tuning.holdClearRunningChase =
        sConfigMgr->GetBoolDefault("TortoiseBots.Run.HoldClearRunningChase", defaults.holdClearRunningChase, true);
    tuning.sideRoomGates = sideRoomGates;
    tuning.pullShotStop = sConfigMgr->GetBoolDefault("TortoiseBots.Run.PullShotStop", defaults.pullShotStop, true);
    tuning.sneakWalkOn = sConfigMgr->GetBoolDefault("TortoiseBots.Run.SneakWalkOn", defaults.sneakWalkOn, true);
    tuning.standHoldOwnsTank = sConfigMgr->GetBoolDefault("TortoiseBots.Run.StandHoldOwnsTank", defaults.standHoldOwnsTank, true);
    tuning.restSettleMs = std::uint32_t(Bounded<std::int32_t>("TortoiseBots.Run.RestSettleMs",
        sConfigMgr->GetIntDefault("TortoiseBots.Run.RestSettleMs", std::int32_t(defaults.restSettleMs), true), 0, 30000, clamped));
    tuning.moveHealerGather = sConfigMgr->GetBoolDefault("TortoiseBots.Run.MoveHealerGather", defaults.moveHealerGather, true);
    tuning.holdUnreachableLead = sConfigMgr->GetBoolDefault("TortoiseBots.Run.HoldUnreachableLead", defaults.holdUnreachableLead, true);
    tuning.holdLeashTankOnly =
        sConfigMgr->GetBoolDefault("TortoiseBots.Run.HoldLeashTankOnly", defaults.holdLeashTankOnly, true);
    tuning.runnerGuard = sConfigMgr->GetBoolDefault("TortoiseBots.Run.RunnerGuard", defaults.runnerGuard, true);
    tuning.playerRunnerGuard = sConfigMgr->GetBoolDefault("TortoiseBots.Player.RunnerGuard", defaults.playerRunnerGuard, true);
    tuning.fightBackPassIdle = sConfigMgr->GetBoolDefault("TortoiseBots.Run.FightBackPassIdle", defaults.fightBackPassIdle, true);
    tuning.postClearTetherYd = BoundedFloat("TortoiseBots.Run.PostClearTetherYd",
        sConfigMgr->GetFloatDefault("TortoiseBots.Run.PostClearTetherYd", defaults.postClearTetherYd, true), 0.0f, 30.0f,
        defaults.postClearTetherYd, clamped);
    tuning.ammoForeverCrafted = sConfigMgr->GetBoolDefault("TortoiseBots.Run.AmmoForeverCrafted", defaults.ammoForeverCrafted, true);
    tuning.stockPotions = sConfigMgr->GetBoolDefault("TortoiseBots.Run.StockPotions", defaults.stockPotions, true);
    tuning.standPullAdoptArrival = sConfigMgr->GetBoolDefault("TortoiseBots.Run.StandPullAdoptArrival", defaults.standPullAdoptArrival, true);
    tuning.standPullAdoptMaxYd = BoundedFloat("TortoiseBots.Run.StandPullAdoptMaxYd",
        sConfigMgr->GetFloatDefault("TortoiseBots.Run.StandPullAdoptMaxYd", defaults.standPullAdoptMaxYd, true),
        0.0f, 60.0f, defaults.standPullAdoptMaxYd, clamped);
    tuning.refusedTeleportRetry = sConfigMgr->GetBoolDefault("TortoiseBots.Run.RefusedTeleportRetry", defaults.refusedTeleportRetry, true);
    tuning.noPathStepBack = sConfigMgr->GetBoolDefault("TortoiseBots.Run.NoPathStepBack", defaults.noPathStepBack, true);
    tuning.retryRefusedMove = sConfigMgr->GetBoolDefault("TortoiseBots.Run.RetryRefusedMove", defaults.retryRefusedMove, true);
    tuning.returnDropsFarCombat =
        sConfigMgr->GetBoolDefault("TortoiseBots.Run.ReturnDropsFarCombat", defaults.returnDropsFarCombat, true);
    tuning.rescueArrivalCancel = sConfigMgr->GetBoolDefault("TortoiseBots.Run.RescueArrivalCancel", defaults.rescueArrivalCancel, true);
    tuning.replanWalkToStand = sConfigMgr->GetBoolDefault("TortoiseBots.Run.ReplanWalkToStand", defaults.replanWalkToStand, true);
    tuning.restWalksToPoint = sConfigMgr->GetBoolDefault("TortoiseBots.Run.RestWalksToPoint", defaults.restWalksToPoint, true);
    tuning.fleeFinishJoinerPct = std::uint32_t(Bounded<std::int32_t>("TortoiseBots.Run.FleeFinishJoinerPct",
        sConfigMgr->GetIntDefault("TortoiseBots.Run.FleeFinishJoinerPct", std::int32_t(defaults.fleeFinishJoinerPct), true), 0, 30, clamped));
    tuning.restFightIdleMates = sConfigMgr->GetBoolDefault("TortoiseBots.Run.RestFightIdleMates", defaults.restFightIdleMates, true);
    tuning.reviveStandRead = sConfigMgr->GetBoolDefault("TortoiseBots.Run.ReviveStandRead", defaults.reviveStandRead, true);
    tuning.stealthPassedDeadClear = sConfigMgr->GetBoolDefault("TortoiseBots.Run.StealthPassedDeadClear", defaults.stealthPassedDeadClear, true);
    tuning.bossDeadNeedsRecord = sConfigMgr->GetBoolDefault("TortoiseBots.Run.BossDeadNeedsRecord", defaults.bossDeadNeedsRecord, true);
    tuning.heldLeadJoinsOwnRow = sConfigMgr->GetBoolDefault("TortoiseBots.Run.HeldLeadJoinsOwnRow", defaults.heldLeadJoinsOwnRow, true);
    tuning.patrolGateDirection = sConfigMgr->GetBoolDefault("TortoiseBots.Run.PatrolGateDirection", defaults.patrolGateDirection, true);
    tuning.patrolGateEndPull = sConfigMgr->GetBoolDefault("TortoiseBots.Run.PatrolGateEndPull", defaults.patrolGateEndPull, true);
    tuning.leaveFarPatroller = sConfigMgr->GetBoolDefault("TortoiseBots.Run.LeaveFarPatroller", defaults.leaveFarPatroller, true);
    tuning.repullSharedSpawns = sConfigMgr->GetBoolDefault("TortoiseBots.Run.RepullSharedSpawns", defaults.repullSharedSpawns, true);
    tuning.deferredOpenAnyStep = sConfigMgr->GetBoolDefault("TortoiseBots.Run.DeferredOpenAnyStep", defaults.deferredOpenAnyStep, true);
    tuning.torchBodyMarginYd = BoundedFloat("TortoiseBots.Run.TorchBodyMarginYd",
        sConfigMgr->GetFloatDefault("TortoiseBots.Run.TorchBodyMarginYd", defaults.torchBodyMarginYd, true), 0.0f, 8.0f,
        defaults.torchBodyMarginYd, clamped);
    tuning.respawnedPackClears = sConfigMgr->GetBoolDefault("TortoiseBots.Run.RespawnedPackClears", defaults.respawnedPackClears, true);
    tuning.pullStepCapMs = SecondsOf("TortoiseBots.Run.PullStepCapSec", defaults.pullStepCapMs, 0, 3600, clamped);
    tuning.patrollerShotGate = sConfigMgr->GetBoolDefault("TortoiseBots.Run.PatrollerShotGate", defaults.patrollerShotGate, true);
    tuning.returnMindsGates = sConfigMgr->GetBoolDefault("TortoiseBots.Run.ReturnMindsGates", defaults.returnMindsGates, true);
    tuning.standPullShotLosAhead = sConfigMgr->GetBoolDefault("TortoiseBots.Run.StandPullShotLosAhead", defaults.standPullShotLosAhead, true);
    tuning.stallShortStepOff = sConfigMgr->GetBoolDefault("TortoiseBots.Run.StallShortStepOff", defaults.stallShortStepOff, true);
    tuning.ignoreUnattackable = sConfigMgr->GetBoolDefault("TortoiseBots.Run.IgnoreUnattackable", defaults.ignoreUnattackable, true);
    tuning.standPullAwayLocate = sConfigMgr->GetBoolDefault("TortoiseBots.Run.StandPullAwayLocate", defaults.standPullAwayLocate, true);
    tuning.stepOffOnMesh = sConfigMgr->GetBoolDefault("TortoiseBots.Run.StepOffOnMesh", defaults.stepOffOnMesh, true);
    tuning.standPullLeaveLaterRow = sConfigMgr->GetBoolDefault("TortoiseBots.Run.StandPullLeaveLaterRow", defaults.standPullLeaveLaterRow, true);
    tuning.bodyPullFloorFilter = sConfigMgr->GetBoolDefault("TortoiseBots.Run.BodyPullFloorFilter", defaults.bodyPullFloorFilter, true);
    tuning.tankFetchPath = sConfigMgr->GetBoolDefault("TortoiseBots.Run.TankFetchPath", defaults.tankFetchPath, true);
    tuning.bodyPullAfterLap = sConfigMgr->GetBoolDefault("TortoiseBots.Run.StandPullBodyAfterLap", defaults.bodyPullAfterLap, true);
    tuning.packMopUp = sConfigMgr->GetBoolDefault("TortoiseBots.Run.PackMopUp", defaults.packMopUp, true);
    tuning.hazardRest = sConfigMgr->GetBoolDefault("TortoiseBots.Run.HazardRest", defaults.hazardRest, true);
    tuning.hazardSameSide = sConfigMgr->GetBoolDefault("TortoiseBots.Run.HazardSameSide", defaults.hazardSameSide, true);
    tuning.raidCloudWalk = sConfigMgr->GetBoolDefault("TortoiseBots.Run.RaidCloudWalk", false, true);
    tuning.hazardWalkOutFirm = sConfigMgr->GetBoolDefault("TortoiseBots.Run.HazardWalkOutFirm", defaults.hazardWalkOutFirm, true);
    tuning.ledgeLetGo = sConfigMgr->GetBoolDefault("TortoiseBots.Run.LedgeLetGo", defaults.ledgeLetGo, true);
    tuning.crewSweepInsideRadius = sConfigMgr->GetBoolDefault("TortoiseBots.Run.CrewSweepInsideRadius", defaults.crewSweepInsideRadius, true);
    tuning.gossipWaitCountsFight = sConfigMgr->GetBoolDefault("TortoiseBots.Run.GossipWaitCountsFight", defaults.gossipWaitCountsFight, true);
    tuning.questLootTooFarNext = sConfigMgr->GetBoolDefault("TortoiseBots.Run.QuestLootTooFarNext", defaults.questLootTooFarNext, true);
    tuning.ammoFreeSlotReserve = std::uint32_t(Bounded<std::int32_t>("TortoiseBots.Run.AmmoFreeSlotReserve",
        sConfigMgr->GetIntDefault("TortoiseBots.Run.AmmoFreeSlotReserve", std::int32_t(defaults.ammoFreeSlotReserve), true), 0, 16,
        clamped));
    ReadRestLines("TortoiseBots.Run.RestLines", defaults.restLines, tuning.restLines, clamped);
    ReadRestLines("TortoiseBots.Run.LightRestLines", defaults.lightRestLines, tuning.lightRestLines, clamped);

    if (!clamped.empty())
        TC_LOG_WARN("tortoisebots", "TortoiseBots: run tuning clamped ({}); a value outside its range is clamped, never refused", clamped);
    SetTuning(tuning);
}

} // namespace tuning
} // namespace run
} // namespace TortoiseBots

#endif
