// The run a bot belongs to, as the bot's own AI reads it. The small bridges,
// kept out of TbRun.h so an engine file does not pull the whole run record and
// the Turtle run policy into its build.
//
// The run table is only changed by the world thread: a command, or the run
// tick in OnBeforeMapsUpdate/OnAfterMapsUpdate while every map is idle. A
// bot's AI update runs inside Map::Update between those two calls, so a read
// here cannot overlap a run-tick write. The event a kick appends is queued by
// the map side and written by the next run tick, so no map thread ever writes
// a run record.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "ObjectGuid.h"
#include "runtime/RunnerWatchPolicy.h"
#include "ai/playerbot/FollowTrailPolicy.h"
#include "ai/playerbot/policy/combat/RunnerFinishPolicy.h"
#include "ai/playerbot/policy/combat/FightTetherPolicy.h"
#include "ai/playerbot/policy/combat/LedgeHoldPolicy.h"
#include "ai/playerbot/policy/combat/StandPullLeashPolicy.h"

class Player;
class Unit;

namespace ai
{
struct DungeonPlan;
enum class IdleClearChaseVictim;
}

namespace TortoiseBots
{
namespace run
{
// The plan of the running or paused run this player leads or is bound to, or
// null when the player is not in a run. The plan pointer stays valid for the
// run's lifetime (a plan reload keeps a replaced table alive while a run holds
// one of its plans).
ai::DungeonPlan const* PlanOfMember(Player* member);

// Where the active run's current step started its fights (Run::fightAnchor*): the runner chase's leash centre, as
// the bot's own AI reads it (DpsTargetValue's FinishRunnerTarget and RunChaseLetGo). Kept for the whole step,
// so a chase that re-enters combat never re-anchors. False: the player is in no running run, or its step has not
// started a fight yet.
bool FightAnchorOfMember(Player* member, float& x, float& y, float& z);

// TortoiseBots.Run.RunnerGuard: the key is on and `member` is in a running dungeon run (bot-led or player-led).
bool RunnerGuardOfMember(Player* member);
void NoteRunnerGuard(Player* member, ObjectGuid target, RunnerWatch::RunnerNote kind,
    std::uint32_t spell = 0, std::string reason = {});

// TortoiseBots.Run.PlayerTankGuide: what the bots' hold on an enemy reads (TbRunGuidePure.h MayHarm). GuidePlayerOf: the player
// of `bot`'s guide run while he is alive in range of a party bot or inside the same raid instance.
Player* GuidePlayerOf(Player* bot, bool* raid = nullptr);
bool GuideHitSince(Player* player, Unit* enemy, std::uint32_t& sinceMs);
std::uint32_t GuideOnWeakMs(Player* member, Unit* enemy);
bool GuideNearestMelee(Player* bot, Unit* enemy);
// Whether the data says this creature runs for help at low health (a smart_scripts flee-for-assist row).
bool UnitCanFlee(Unit* unit);

// Whether a unit runs from the fight (the same read as UnitFact::fleeing: the core's flee state, or the low-hp flee for help).
bool UnitIsFleeing(Unit* unit);

// The wait's walker pull is still safe to open on `walker` (TbRunFacts.cpp WaitWalkerStillVetted): alive, hostile, out of combat, in sight,
// inside the shot and past the dead zone, neighbor scan read and empty. The pull action asks it right before a `stand` opener goes out.
bool WaitWalkerStillVetted(Player* lead, Unit* walker);

// #945: the stand-pull leash of the live run this player leads or is bound to (DungeonRun::StandLeashFor): the
// stand (the lead bot's spot for a pull sent from off the stand), how long the fight has run, the tank's give-up release, its give-up
// clock and the members' suspension while the lead bot roams (`leash` carries them whole), whether the run's tank (its lead bot, on the member's map) is alive and in combat
// now, and the key of the tank's victim (0: none). False: no live run, or no leash (the bot moves as before). A paused run keeps the
// leash of the stand fight it was paused in: the run's walks stop, the party's fight does not.
// Read by the member's own reach (ReachTargetActions.cpp StandPullLeashVerdict). Like FightAnchorOfMember it reads the
// run table with no lock: the table is written only by the world thread while every map is idle (see the top of this file).
bool TankFetchHoldsMember(Player* member);
bool StandLeashOfMember(Player* member, ai::StandPullLeash& leash, bool& tankFighting, uint64_t& tankTarget);
std::vector<std::uint32_t> const& DeadZonePullRowSpawns(Player* tank);

bool BossDoorGatherHoldsMember(Player* member);
bool HopChainHoldsFollow(Player* bot);

// The live run + step + step pass this member is bound to (the clock key for per-bot/target clocks: it changes on a step
// change and a wipe return; false and key 0 outside a run). Same lock-free read as StandLeashOfMember.
bool RunClockOfMember(Player* member, std::uint64_t& key);

// dmn-r9c: whether `member` is the lead bot of the live run whose stand-pull leash StandLeashOfMember hands out (that run's
// tank, whatever its role): the pull window's safe-distance walk is its to make. False: no such run, or no leash. Same lock-free
// read as StandLeashOfMember.
bool StandLeashLeadOfMember(Player* member);

// #1265: whether the running run's stand hold has this member's recall walk to its fight point out now (the run ends it when
// the member is back). Same lock-free read as StandLeashOfMember.
bool RunRecallOf(Player* member);
// The running run keeps this lead bot on its stand hold's walk back (TortoiseBots.Run.StandHoldWalkFirst).
bool StandHoldWalkOfLead(Player* bot);
// TortoiseBots.Run.HoldClearOfIdle / RestChaseClear: whether this member's run holds its chases clear of idle packs now:
// the released stand fight (DungeonRun::StandIdleClearNow) or, in Phase::Rest / Gather outside a hold or event, the rest rule
// (`restRule`). `fight` names that fight, `lead` is its lead bot. False at once with both keys off. Same lock-free read as
// StandLeashOfMember.
bool IdleClearOfMember(Player* member, uint64_t& fight, Player*& lead, bool& restRule);
ai::IdleClearChaseVictim IdleClearChaseVictimOf(Player* bot, Unit* target);

// TortoiseBots.Run.StandPullAwayLocate: whether `member` is the lead bot of a running run whose off-lap locate pull is in
// flight (Run::standPullAwayPullGuid): the lead's own walk is route-guarded then, even when the stand leash is off. Same
// lock-free read as StandLeashOfMember.
bool StandPullAwayPullLead(Player* member);
// TortoiseBots.Run.StandPullAwayLocate: whether `unit` is one of the off-lap pull's own creatures (its spawn or the
// formation it walks in is the row's own; the pull target included) while that pull is in flight. Read by the lead's
// idle-pack route guard so the pull does not hold itself. Same lock-free read as StandPullAwayPullLead.
bool StandPullAwayOwnUnit(Player* member, Unit* unit);
// gnome-full-1517: the stand chase veto of the running run this player LEADS (the tank): the row's stand and the next pull/boss rows of its leg
// (DungeonRun::StandChaseVetoFor), the outer bound on the tank's reach for the whole step (StandChaseVetoedUnit), for one target. False: no
// running run, the player is not its lead bot (the veto is the tank's own), the row's pullback did not go out from the stand this step,
// the target is one of the row's own creatures (StandChaseVetoOwnUnit: its spawn, the formation it walks in when one of
// the row's own units walks it, or the row's fight record marking it a survivor), or AiPlayerbot.DungeonRunStandPullLeash is
// 0 (no new key). Read by the
// tank's own reach (ReachTargetActions.cpp StandChaseVetoHeld). Same lock-free read as above.
// The flags of the row the member's running or paused run is on (0: no run). Same lock-free read as above.
std::uint32_t RowFlagsOfMember(Player* member);
// The member's running run is moving the party out of the shooters' sight or holding it there (LosPull Go / Hold).
bool SightPullOfMember(Player* member);
bool StandChaseVetoOfMember(Player* member, Unit* target, ai::StandChaseVeto& out);

// fu-holdleash: the sweeping hold's fight leash for the tank of the bot-led running run it leads (DungeonRun::HoldTankLeashFor): the
// hold spot, the fight edge (radius + kHoldLeashOverYd) and the crew bound (kPlanFlagCrewGuard holds). False: no running bot-led run
// this player leads, or the run is not in a HoldSweeps hold's event fight. Read by the tank's own reach (ReachTargetActions.cpp
// HoldTankHeld). Same lock-free read as StandLeashOfMember.
bool HoldLeashOfTank(Player* tank, ai::HoldTankLeash& out);

// #1049: the fight tether of the bot-only dungeon run this player is a (non-tank) member of (AiPlayerbot.DungeonRunFightTetherYd, FightTetherPolicy.h):
// the anchor (the tank, or the stand during a stand pull) and the tank's spot, read live. False: no running bot-only run, the player is its tank, the
// key is 0, the lead bot is not on the player's map, or no fight (neither the player nor the lead bot is in combat). Same lock-free read as above.
bool FightTetherOfMember(Player* member, ai::FightTether& tether);
// #1265: the active ledge hold of the running bot-only dungeon run this player leads or is bound to: its current
// row's (or the armed stand-pull leash row's) `ledge` line (ai_dungeon_step.ledge, LedgeHoldPolicy.h) while that
// row's fight runs. False: key TortoiseBots.Run.LedgeHold off (read at configuration load), no such row, not a
// running run, a player-led run or a party with a real player, or neither the lead bot nor the member is in combat
// now. Same lock-free read as above.
bool LedgeHoldOfMember(Player* member, ai::LedgeHold& hold);
// The same row read without the combat test (#1265 ledge hold v3, B.1: the route test holds in and out of combat): the key on, the
// member in a running bot-only run, the run's current row (or the armed leash's row) with a parsed ledge line. Same thread rules.
bool LedgeHoldRowOfMember(Player* member, ai::LedgeHold& hold);
// The line the hazard rest's walk-out keeps to: LedgeHoldRowOfMember's, and between rows (Begin, Rest, Gather) the line of the row just
// fought when the current one has none (ai::LedgeHoldRowBefore).
bool LedgeHoldHazardRowOfMember(Player* member, ai::LedgeHold& hold);
// #1265: where the member's running run fights now: the current stand-pull row's fight point (else its stand), on any other row
// where the tank stood when this fight began. False: no run, a player-led one, neither, or more than 40 yd off.
bool TankFightAnchorOfMember(Player* member, float& x, float& y, float& z);
// The same for the member's pets and guardians: after the row, the last marked row still holds while its fight goes on.
bool LedgeHoldPetRowOfMember(Player* member, ai::LedgeHold& hold);
// How the player's way moves a bot (AiPlayerbot.FollowOwnerSteps, AiPlayerbot.CatchUpToOwner): None (no run), BotLed (a member of a live bot-led
// run or its lead: the run's own orders and summons move it), PlayerLedLead (the lead bot of a live player-led run: it walks the run's pulls)
// or PlayerLedMember (a follower of the player of a player-led run). A run that has ended counts as none. Called from a bot's AI update on a map thread: it only reads the run table, which the world thread writes outside the map-update phase (as PlanOfMember does).
ai::OwnerRunRole RunRoleOf(Player* member);
uint32 WalkFloorRunOfMember(Player* member);

// The live packs around a runner a run member's own AI is chasing (the same read as the run's flee scan,
// TbRunFacts.cpp ReadRunnerPacks), each with its position and the aggro reach it holds the runner within
// (ai::RunnerPackReach). The run's own pulled pack (Run::joinerPack) is already left out. False when the member is in
// no running run or the read could not answer (the lead gone, an unloaded grid, a cut list): the bot then treats the
// runner as it did before, with no pack proven by it. Cached briefly per runner, so the bots of one party share one
// scan instead of one each per tick. `runOnly` false (the pack-safe kill pick, PackSafeKillPolicy.h) reads the same packs
// for a member in no running run too (a player-led dungeon group): there is no run pack to leave out then.
bool RunnerPacksOfMember(Player* member, Unit* runner, std::vector<ai::RunnerPackReach>& out, bool runOnly = true);

// One interrupt of a listed cast by a party bot, queued for the next run tick
// and appended to its run's event ring as kind "interrupt" (`.tb run events`).
// Safe to call from a map thread: it only appends to the queue, and the world
// tick writes the record. Does nothing when the caster is not in a run.
void NoteInterrupt(Player* caster, std::uint32_t spellId, std::uint32_t targetEntry, int rank);

// The stand-pull hold that the tank's give-up cannot free (ai::StandPullHoldStallsPull): the tank's reach found its unit
// standing by an idle pack, so it will not walk there and nothing will come to the stand. Queued for the next run tick like an
// interrupt note (safe from a map thread) for the unit the hold was read on and the idle unit that held the walk: the tank's
// running run pauses with a note naming the unit's distance from the stand, read on that tick, after the leash's clocks were
// refreshed with its own damage and engaged units, and only while the named idle unit still stands by the unit (a patrol that
// walked off is no blocker). A report whose unit came or was hurt since pauses nothing. Does nothing when the tank is in no run,
// its run is not running, or its leash is not on.
void NoteStandPullHold(Player* tank, Unit* target, ObjectGuid const& blocker);

// #1265 ledge hold v3: one refusal of the hold (a reach, a chase, a gap closer or a pet attack at a unit beyond the row's ledge
// line), queued for the run's next tick and written to the member's run ring as a `ledge-hold` event: member, `source` (what was
// refused), the target's entry and the point the refused move would have ended at. At most one per member per
// ai::kLedgeHoldEventThrottleMs (the unsigned clock difference, ai::LedgeHoldEventDue). Safe to call from a map thread; does
// nothing when the member is in no run.
void NoteLedgeHold(Player* member, char const* source, std::uint32_t targetEntry, float x, float y, float z);
// SideRoomGates: one change line for the live proof (`cut off`, `free again`, `stopped at a shut gate`), queued for the
// run's next tick and written to the member's run ring as a `side-room` event. Safe from a map thread; nothing in no run.
void NoteSideRoom(Player* member, char const* why);

// TortoiseBots.Run.FollowShutDoorWaitSec: one `gate-wait` event for a finished wait (member, gate, seconds waited and
// why: open / through / fight / time is up / dead / run ended), queued from the bot's map thread and written to its run's ring next tick.
void NoteDoorWait(Player* member, std::uint32_t door, std::uint32_t waitedMs, char const* why);
// The same queue and event for a completed spline, with its movement details already formatted.
void NoteGateWait(Player* member, std::string text);

// AiPlayerbot.AvoidAoePackGuard (#1265): one step out of a ground effect (`why`: who, the effect, from, to, the branch and the
// nearest idle hostile), queued for the run's next tick and written to the member's run ring as a `cloud-step` event. The
// caller spaces them. Safe to call from a map thread; does nothing when the member is in no run.
void NoteCloudStep(Player* member, char const* why);

// One change of a bot's own target pick (damage dealer, tank or healer), queued for the run's next tick and written to
// its event ring as `target-change`: the bot, old and new unit, the rule that picked the new one, the skull, the
// assisted tank and the explicit order. At most one per bot per second (ai::targetchange::kTargetChangeThrottleMs).
// Safe to call from a map thread; does nothing when the member is in no live run.
bool NoteTargetChange(Player* member, char const* kind, std::uint32_t targetEntry, std::string const& why);
// TortoiseBots.Run.TargetEvents: whether target changes and orders are written at all.
bool TargetEventsWanted();
}
}
