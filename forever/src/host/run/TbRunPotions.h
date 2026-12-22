// TortoiseBots.Run.StockPotions: the healing and mana potions a run gives its own bots and takes back
// (runtime/RunPotionPolicy.h decides; the stacks go through the run's give ledger, TbRunGiveItems.h).
#pragma once

namespace TortoiseBots
{
namespace run
{
struct RunRec;

// At the start of a run (`atStart`) and at an out-of-combat rest or step boundary: every host bot of the party that is
// low on potions gets a new stack. Nothing with a real player in the party.
void StockRunPotions(RunRec& rec, bool atStart);
// Every tick: a bot that left the run's party, or a real player in it, means the stacks go back; a drunk-up stack
// leaves the ledger.
void TickRunPotions(RunRec& rec);
// The run's end: every stack it gave goes back.
void TakeRunPotions(RunRec& rec);
}
}
