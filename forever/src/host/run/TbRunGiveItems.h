// The run's needed items (item-leg skip): the start check, the give and take-back of the item instances the run creates, the
// per-tick glue, and the read the policy's door/leg gates use (runtime/RunItemNeedPolicy.h and RunItemNeedFacts.h decide).
//
// The party's bags are read once per check, never per bot tick: a start (one read), then the tick only when the run gives items
// (the leg's needs of the current step) or when the give ledger has to change. A key the run created is recorded in
// `ai_run_given_item` before the bot holds it, so a crash leaves the row for the bot's next login to clean.
#pragma once

#include "host/run/TbRun.h"
#include "runtime/RunItemNeedPolicy.h"

#include <string>
#include <vector>

class Item;
class Player;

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
void ReadNeedFacts(RunRec& rec, Player* lead, DungeonRun::Facts& f);

// Every item a run gives goes one way (needed items, potions, a sneak row's potion): a soulbound stack of its own,
// its ledger row with how many are still the run's, a count of what the bot uses at the use itself, and at the end only
// the run's share back.

// Hands `orders` to the party's bots: one item per (bot, item), as above. A bot that already carries the item gets nothing.
void GiveNeeded(RunRec& rec, Player* lead, std::vector<RunItemNeed::GiveOrder> const& orders);

// Takes back the run's share of what it gave: for `bot` (or every bot when the guid is empty), and drops those entries.
void TakeGiven(RunRec& rec, ObjectGuid bot = ObjectGuid::Empty);

// The per-tick give ledger (RunItemNeed::DecideGiveTick): a bot that left the party, a real player joining, the run ending, then a
// give again from the current step when nothing is held any more.
// True when it took the run's items back this tick for a real player who joined a running run (DecideGiveTick rule 4, its pauseForPlayer):
// the caller pauses for it unless its own join pause does (TickRun).
bool TickGiven(RunRec& rec, Player* lead, bool realPlayer);

// Once at world startup, before any login and before this start hands out an item guid: the ledger rows earlier starts
// left are settled in the database (the item while it is still the row's owner and entry, then the row).
void SettleLeftoverRunItems();

// The crash ledger's login cleanup, for this start's rows only: destroys the run-given instances `player` still holds and deletes their rows (this module's
// PlayerScript::OnLogin calls it; a live run that still owns them keeps them).
void CleanupGivenOnLogin(Player* player);

// The shared path. Every write puts the bot's inventory and the row in one transaction.
// GiveRunStack stores a stack of `count` in an empty slot of its own; 0 = nothing given (no table or column, no empty
// slot, an unknown item). RecordRunStackLeft notes how many are still the run's. TakeRunStack takes the run's `left` out
// of the stack (loot that joined it stays; 0 = none left, the stack stays the bot's) and drops the row; a used-up stack
// only loses its rows. TakeBackRunStacks does that for a bot's stacks now, or keeps them while it teleports.
uint32 GiveRunStack(Player* bot, uint32 item, uint32 count);
void RecordRunStackLeft(Player* bot, uint32 itemGuidLow, uint32 left);
void TakeRunStack(Player* bot, uint32 itemGuidLow, uint32 left);
void TakeBackRunStacks(ObjectGuid bot, std::vector<RunRec::GivenItem> const& stacks);
// The item-use hook (PlayerScript::OnSpellCast, before the core takes the item): a use that takes one of the run's
// items counts against the run's share there and then.
void NoteRunItemUsed(Player* bot, Item* item, uint32 spellId);
// From the run host's update, with or without a run: writes the rows of what was used, and the take-backs that waited
// for a bot to finish teleporting.
void TickRunItemTakeBacks();
// The bot's login cleanup takes its rows over: nothing kept in memory is taken back again.
void ForgetRunItems(ObjectGuid bot);
}
}
