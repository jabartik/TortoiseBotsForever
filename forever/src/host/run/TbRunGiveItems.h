// The run's needed items (item-leg skip): the start check, the one way a run hands an item to a bot and the one way it
// takes it back, the per-tick glue, and the read the policy's door/leg gates use (runtime/RunItemNeedPolicy.h and
// RunItemNeedFacts.h decide).
//
// The party's bags are read once per check, never per bot tick: a start (one read), then the tick only when the run gives items
// (the leg's needs of the current step) or when a bot holds one. An item the run creates lives in memory only: it is never
// saved and never merged, so a crash or a logout takes it by itself (runtime/RunGivenItemRegistry.h is the record).
#pragma once

#include "host/run/TbRun.h"
#include "runtime/RunGivenItemRegistry.h"
#include "runtime/RunItemNeedPolicy.h"

#include "ItemDefines.h"

#include <string>
#include <vector>

class Item;
class Player;
class GameObject;

namespace TortoiseBots
{
namespace DungeonRun
{
struct Facts;
}
namespace run
{
// What a start's item check answered: refuse (a bot-only party with an unmakeable blocking need nobody carries and
// AiPlayerbot.DungeonRunGiveItems = 0), a warning for a run with a real player, and the items to hand to the bots it names.
struct NeedStart
{
    std::string code;       // empty = may start; requirement = the refusal below
    std::string detail;
    std::string warn;
    std::vector<RunItemNeed::GiveOrder> give;
    std::vector<uint32> items;   // the plan's needed ids from the start step: the start's bag cleanup never throws one out
    bool giveRun = false;   // the run hands items out (bot-only, or DungeonRunBotKeysForPlayers = 1)
};

// The start's check over the leader's party (`leader` in the world; its group's members are read from the world). Nothing is changed.
NeedStart CheckStartNeeds(Player* leader, ai::DungeonPlan const& plan, size_t fromStep);

// The run's item facts for the current step (the policy's door and leg gates): the party's bags read once for the leg's items, then
// Runtime RunItemNeed::FillLegNeedFacts. `f.botKeysForPlayers` is set from the live key.
void ReadNeedFacts(RunRec const& rec, Player* lead, DungeonRun::Facts& f, GameObject* blockedDoor = nullptr);
// The door a paused run waits at (Run::doorPaused), read the same way into `f`. Unread: no lead bot on the plan's map, or no such door near him.
DungeonRun::DoorRead ReadPausedDoor(RunRec& rec, Player* lead, DungeonRun::Facts& f);

// The one give: `count` of `item` to `bot`, as a soulbound stack of its own in an empty slot that exists in memory only,
// recorded for run `run`. `wantedPos` (bag << 8 | slot) pins the slot when given; otherwise the first empty slot is used.
// An explicit ranged slot equips one item directly. `withLootMark` puts the core's loot mark on the item after equipping
// or before storing it in the bags. Returns the item's guid or 0 if refused.
// `storeResult` receives the inventory check result when the core checks the item for an empty slot.
uint64 GiveRunItem(Player* bot, uint32 item, uint32 count, uint32 run, RunGivenItems::Kind kind, uint16 wantedPos = 0,
    bool withLootMark = true, InventoryResult* storeResult = nullptr);

// The stack of `item` the run lent `bot`, or nullptr: what is drunk or used before a stack of the bot's own.
Item* LentItemOf(Player* bot, uint32 item);

// Hands `orders` to the party's bots, one instance per (bot, item). A bot that already carries the item gets nothing.
void GiveNeeded(RunRec& rec, Player* lead, std::vector<RunItemNeed::GiveOrder> const& orders);

// Asks back everything the run gave: for `bot` (or every bot when the guid is empty), and sweeps: a bot in the world loses
// it at once, one between two places when it has landed.
void TakeGiven(RunRec& rec, ObjectGuid bot = ObjectGuid::Empty);

// The one answer to "is `bot` still this run's": its leader or a member it bound, in a party with the leader, under the
// command the run has it (a player-led run's player; else the leader, or for the tank the player the run started on).
bool RunsBot(RunRec const& rec, ObjectGuid bot);

// Everything the run lent `bot` goes back: the items and what a sneak row lent.
void TakeLoans(RunRec& rec, ObjectGuid bot);

// TakeLoans for each holder that is no longer the run's, whatever ended that. Every update, in any state of the run.
void TakeLostLoans(RunRec& rec);

// World thread, every update: destroys what was asked back from a bot in the world (one between two places waits) and
// drops the entries of a character with no Player object.
void SweepRunItems();

// A character's login: nothing given to its earlier Player object exists any more.
void ForgetGivenItems(ObjectGuid bot);

// The per-tick glue (RunItemNeed::DecideGiveTick): a bot that left the party, a real player joining, the run ending, then a
// give again from the current step when no bot holds anything.
// True when it asked the run's items back this tick for a real player who joined a running run (DecideGiveTick rule 4, its
// pauseForPlayer): the caller pauses for it unless its own join pause does (TickRun).
bool TickGiven(RunRec& rec, Player* lead, bool realPlayer);
}
}
