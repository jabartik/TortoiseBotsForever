// TortoiseBots.Run.StockPotions: the healing and mana potions a run gives its own bots and takes back
// (runtime/RunPotionPolicy.h decides; the stacks go the run's one give and take-back way, TbRunGiveItems.h: in memory
// only, never saved).
#pragma once

namespace TortoiseBots
{
namespace run
{
struct RunRec;

// At the start of a run (`atStart`) and at an out-of-combat rest or step boundary: every host bot of the party that is
// low on potions gets a new stack. Nothing with a real player in the party.
void StockRunPotions(RunRec& rec, bool atStart);
// Every tick: a bot that left the run's party, or a real player in it, means its stacks go back. The run's end asks
// everything back with the needed items (TakeGiven).
void TickRunPotions(RunRec& rec);
}
}
