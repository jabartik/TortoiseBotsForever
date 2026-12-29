// Slice 5, host package H5: the few functions of the run header (TbRun.h) that other files call. Light on purpose: this header includes neither the run
// leader's policy (runtime/DungeonRunPolicy.h, 23,000 lines) nor a legacy header, so TbScripts.cpp, TbPartyState.cpp and TbH3.cpp can include it.
// All of it is defined in TbRun.cpp and exists with TORTOISEBOTS_SLICE1 only (the callers are slice-only code).
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "runtime/RunDoorWatchPolicy.h"

#include "ObjectGuid.h"

class Player;
class PlayerbotAI;
class Group;
class Unit;
class GameObject;

namespace ai { struct DungeonPlan; struct ApproachPoint; struct RunFollowTrail; struct RunSwimFollowWatch; }

namespace TortoiseBots
{
namespace h3 { class Rec; class Reply; }
namespace run
{
// OnWorldInitialized: loads the dungeon plan tables and the step unit rows (`ai::LoadDungeonPlans`, `ai::LoadDungeonStepUnits`), once the module is
// enabled and the engine built. The plan loader is ai/playerbot/DungeonPlanMgr.cpp (slice 5, package P5).
void LoadPlans();

// Every run's plan pointer (`.tb plan reload` passes them as `inUse`, so a replaced table a run still reads is kept alive).
std::vector<ai::DungeonPlan const*> PlansInUse();
// The leader names of the runs that hold a plan (the same runs PlansInUse counts), by leader name: the `reload all` hook names them when it waits.
std::vector<std::string> PlanRunLeaders();

// S9 (C9): the group's loot method in the policy's words (group | ffa | rr | master | nbg; none for a method the policy does not know, the core's personal loot).
std::string LootMethodWord(Group const* group);

// `.tb state`: the end line of a party in a run gains `run=<lead name> runstate=<state>` (addendum A8 allows new keys). Absent when the party has no run.
void AnnotateStateEnd(h3::Rec& end, Player* member);

// S6 (package C6): the run tick. Called once per world tick from OnBeforeMapsUpdate, after BotMgr::Update (the world thread, every map idle); it runs each
// live run once per second.
void Update(uint32_t diffMs);

// S6 host hooks for the merge (TbHostOwnership.cpp answers four legacy questions with "no run exists" stand-ins; with a run they should answer from here).
// `bot` is any member of a run's party; the answers are those of the run of the party's leader, and "no run" (false / 0 / null) when there is none or it is
// not running.
bool BotInRunningRun(Player* bot);                              // BotCommands::IsInRunningDungeonRun
float BotRunDoorOpeningYd(Player* lead, uint32_t door);          // how near the run opens this door
// The game object an active `open` order of this bot targets (empty: none): the shut-door veto skips that gate for the opener.
ObjectGuid BotRunOpenGateTarget(Player* bot);
bool BotRunDoorApproachClear(Player* lead, GameObject* door, std::vector<ai::ApproachPoint> const& path);
bool BotInLiveRun(Player* bot);                                 // a run that has not ended, paused included (the ranged swap judgement)
bool AvoidHeldTarget(Player* bot, Unit const* target);
bool WalkingPastHeldFight(Player* bot);
bool ActiveRunPull(PlayerbotAI* ai);
bool CloseRunPull(Player* bot, Unit const* target);
bool ResetWaterDropBlocked(Player* bot);
// The owner a bot had before a live run bound it to its tank: a run's binding is not a change of owner (the party ammo
// rule's owner check). Without a live binding it is BotMgr::MasterOf(bot).
ObjectGuid OwnerBeforeRun(ObjectGuid bot);
// The run's active walk covers this member (a party move/follow or a walk/summon naming it): BotCommands::IsInRunWalk.
bool BotInRunWalk(Player* bot);
bool BotRunTankInInstance(Player* bot);                         // BotCommands::IsRunTankInInstance (the run's IsTankMember, on the plan's map, in the run's instance)
bool BotRunKillFirst(Player* bot, uint32_t entry);              // BotCommands::IsRunKillFirst (the plan's kill_first list)
bool BotRunNoDrink(Player* bot, uint32_t manaPct);              // DungeonRun::GatherNoDrink for the bot's run
bool BotRunPullOut(Player* bot);
bool BotRunPullShotStop(Player* bot);                           // the running run's current row is a `pull` with kPlanFlagPullShotStop
std::vector<uint32_t> const* BotRunArmedTriggers(Player* bot);  // BotCommands::RunArmedAreaTriggers (null: none armed)
void BotRunNoteTriggerFired(Player* bot, uint32_t id);          // BotCommands::NoteRunAreaTriggerFired (the run disarms it for good)
uint32_t BotRunPlanMap(Player* bot);                            // BotCommands::BoundRunPlanMap (0: no bound run)
// The NPC an escort event (kPlanFlagEscortNpc) of the bot's running run protects, alive and in the world: the unit the
// party's tank takes its attackers off (BotCommands::RunEscortNpc; the tank's own taunt value reads it). Empty: no run,
// no escort event, or a dead or gone NPC. World thread only.
ObjectGuid BotRunEscortNpc(Player* bot);
// The living kill-first boss of the bot's running run's row, in the fight (BotCommands::RunKillFirstBoss). Empty: none.
ObjectGuid BotRunKillFirstBoss(Player* bot);
ObjectGuid BotLedRunLead(Player* bot);                          // BotCommands::BotLedRunLead (empty: no bot-led run)
ObjectGuid BotLedRunLeadOfParty(Player* bot);                   // BotCommands::BotLedRunLeadOfParty
// BotCommands::RunNearShutDoors: the door watch's cached shut DOOR list near the run (null: none).
std::vector<DoorWatch::NearDoor> const* BotRunNearShutDoors(Player* bot);
// BotCommands::RunNearGates: the watch's list of loaded doors in the run's instance, open or shut (null: none).
std::vector<DoorWatch::NearDoor> const* BotRunNearGates(Player* bot, bool allowPaused = false);
// BotCommands::RunLeadTrail: the run's recorded way of its lead bot (null: none).
std::vector<ai::ApproachPoint> const* BotRunLeadTrail(Player* bot);
ai::RunFollowTrail const* BotRunStalledFollowTrail(Player* bot);
std::optional<uint32> BotRunFollowUnstickId(Player* bot, Unit* lead, bool& waiting, char const*& block);
ai::RunFollowTrail const* BotRunStalledSwimTrail(Player* bot, Unit* lead, ai::RunSwimFollowWatch*& watch);
bool BotRunSwimFollowDue(Player* bot, Unit* lead);
// BotCommands::NoteDoorVeto: queues a rate-limited `door-veto` event for the member's run.
void BotRunNoteDoorVeto(Player* member, std::uint32_t door, std::string const& action, float yd);
// TortoiseBots.Run.ChaseSlotFloor fired: queues one `chase-floor` event for the member's run (once per member, target and fight).
void BotRunNoteChaseFloor(Player* member, Unit const* target, float slotZ);
// BotCommands::NoteRunBotMoved: the run event of a teleport the bot AI did (nothing for a bot of no live run).
void BotRunNoteMoved(Player* bot, char const* kind, float fromX, float fromY, float fromZ, float toX, float toY, float toZ,
    char const* why);

// TBF-B1 review finding 7: a bot that leaves the world (BotMgr::OnPlayerLogout) takes its ENDED run record with it: the record otherwise
// stays in the table until the same leader starts a new run, so a pool character's churn grew the table and the provider's cursors for
// good. The record's unread events are flushed first (TbRun.h's flush listener); a LIVE run is left alone (the tick stops it through its
// own rule). World thread only.
void OnBotLogout(ObjectGuid leader);

// #815: a bot that logs out of a bot-led run's party (BotMgr::OnPlayerLogout, before the core takes it out of the group) is remembered with its
// leader and group; its next login (PlayerScript::OnLogin, a bot) puts it back into that party once, when the group is the same and its leader is a
// bot out of combat, out of an instance and out of a run, with no real character in the party and a free seat. A leader that was fighting, inside an
// instance or in a run keeps the entry, and the next run start re-adds the bot; an entry older than 30 minutes is spent.
// World thread only.
void NoteRelogLeave(Player* bot);
void RestoreRelogOnLogin(Player* bot);

// #809: a member of a live run that logs out (BotMgr::OnPlayerLogout, before the core takes it out of the group) writes the run's
// `left` event once per absence, on the run's current step, and counts its death when it logs out dead (the tick reads it dead no
// more: the logout takes it out of the group first, and a paused run reads no facts). A zone-in or a teleport is no logout and
// writes nothing. World thread only.
void NoteMemberLeft(Player* bot);

// `.tb grammar selftest`: one `plan`, `leg`, `unit`, `run` and `event` record with fixed example values, built by the real record writers.
void SelfTestRecords(h3::Reply& reply);
}
}
