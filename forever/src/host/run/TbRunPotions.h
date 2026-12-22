// TortoiseBots.Run.StockPotions: the healing and mana potions a run gives its own bots and takes back
// (runtime/RunPotionPolicy.h decides; the stacks go through the run's give ledger, TbRunGiveItems.h).
#pragma once

#include "ObjectGuid.h"

namespace TortoiseBots
{
namespace run
{
struct RunRec;

// At the start of a run (`atStart`) and at an out-of-combat rest or step boundary: every host bot of the party that is
// low on potions gets a new stack. Nothing with a real player in the party.
void StockRunPotions(RunRec& rec, bool atStart);
// Every tick: counts what was drunk; a bot that left the run's party, or a real player in it, means the stacks go back.
void TickRunPotions(RunRec& rec);
// The run's end: every stack it gave goes back.
void TakeRunPotions(RunRec& rec);
// From the run host's update, with or without a run: take-backs that waited for a bot to finish teleporting, and the
// drinking of a stopped run whose party release still waits.
void TickRunPotionTakeBacks();
// The bot's login cleanup takes its rows over: nothing kept in memory is taken back again.
void ForgetRunPotions(ObjectGuid bot);
}
}
