#pragma once

// The run leader's live tuning (`TortoiseBots.Run.*`): the host reads the keys and hands the values to
// DungeonRun::SetTuning (runtime/DungeonRunTuning.h). The world loads them on every config load, so `.reload config`
// reaches a run that is already walking; the Turtle host never calls it and runs on the defaults.

namespace TortoiseBots
{
namespace run
{
namespace tuning
{
// Re-reads every key, clamps each to its documented range (out of range: clamped, named in one log line) and sets the
// run's tuning. World thread only (the config load runs there, as do the runs).
void LoadConfig();
// TortoiseBots.Run.CorruptAbort (default on, read by LoadConfig): a run record whose death containers fail their check aborts the
// world server (a core of the first corrupt sight); off, the record is stopped and never ticked again.
bool CorruptAbortOn();
// TortoiseBots.Run.LedgeHold (on by default, read by LoadConfig): plan rows' ledge lines bound the party during that row's fight.
bool LedgeHoldOn();
bool HoldClearOfIdleOn();
bool HoldClearRunningChaseOn();
// TortoiseBots.Run.RestChaseClear (default off, read by LoadConfig): holds every role's chase at rest out of sleeping packs.
bool RestChaseClearOn();
// TortoiseBots.Run.SideRoomGates (default on, read by LoadConfig): bots never walk through a shut Gandling side-room gate.
bool SideRoomGatesOn();
bool TargetEventsOn();
// TortoiseBots.Run.RangedWalkForSight and TortoiseBots.Run.TankHoldsKillFirstBoss (both default off, read by LoadConfig).
bool RangedWalkForSightOn();
bool TankHoldsKillFirstBossOn();
// TortoiseBots.Run.TankTakesReachEnemy (default off, read by LoadConfig): a tank whose walk to its target is refused takes an
// enemy in melee range.
bool TankTakesReachEnemyOn();
// TortoiseBots.Run.JunkAtRests (default off, read by LoadConfig): a resting run's bots with fewer than 8 free bag slots throw out grey junk.
bool JunkAtRestsOn();
// TortoiseBots.Run.FollowShutDoorWaitSec (default 30, read by LoadConfig): a bot-led five-man dungeon run's member waits in front of a shut DOOR up to this many seconds before that door is free for him.
int FollowShutDoorWaitSec();
// TortoiseBots.Run.OwnStepsShutDoors (default on, read by LoadConfig), for the run's own walks back; the follow wait's gate keeps them to bot-led runs outside raids.
bool OwnStepsShutDoorsOn();
bool OwnStepsShutDoorsRaidOn();
// TortoiseBots.Run.IdlePackFloor and BlinkMindsLanding (both default on), read by LoadConfig; the callers check the
// bot's role themselves.
bool IdlePackFloorOn();
bool BlinkMindsLandingOn();
// TortoiseBots.Run.ChaseSlotFloor (default off, read by LoadConfig; RangedApproachPolicy.h).
bool ChaseSlotFloorOn();
} // namespace tuning
} // namespace run
} // namespace TortoiseBots
