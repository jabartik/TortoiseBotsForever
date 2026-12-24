// The `sneak` plan row's host side (issue #1265, runtime/SneakRowPolicy.h decides): the whole party is quiet (the `passive` strategy, lent
// to each bot and given back), has its pets put away, uses one item each in the same tick and walks its own way past a room. The policy
// sends one aggregate order per act (`sneak pets away`, `sneak drink <item>`, `sneak walk x y z`, `sneak quiet off`, `sneak end`); this
// file keeps what the run lent each bot and gives all of it back on EVERY way out: the policy's own end, a pause, a stop, a skip, a
// member that leaves the roster (TbRun.cpp CancelRunWork / the roster change call Restore / RestoreBot).
#pragma once

#include "host/run/TbRun.h"
#include "host/run/TbRunSneakQuery.h"

#include <string>
#include <vector>

class Player;

namespace TortoiseBots
{
namespace DungeonRun
{
struct Facts;
}
namespace run
{
namespace sneakrow
{
struct Answer
{
    bool ok = false;
    std::string code;       // the refusal code when !ok (the order grammar's: unavailable, failed, no-item ...)
    std::string text;       // the refusal's words, naming the bot
    uint32 bots = 0;        // how many bots the act reached
};

// Every living bot of `bots` goes quiet and may summon nothing; then its pet is unsummoned temporarily (recorded so Restore puts it
// back), its guardians, totems and summoned demons are unsummoned, and a summon it is casting is interrupted. Sent again for whatever
// is there again.
Answer PetsAway(ObjectGuid leader, std::vector<Player*> const& bots);

// Every living bot goes quiet (the `passive` strategy, lent: a bot that was passive already keeps its own) and uses `item` in the same call,
// each checked first: a bot without the item, on a cooldown, dead or in flight refuses the whole order before anybody drinks. `bots` are the
// ones not yet at the end of the walk (the executor, TbRunOrders.cpp DoSneak).
Answer Drink(ObjectGuid leader, std::vector<Player*> const& bots, uint32 item);

// Quiet off for every lent bot (the pets stay away): the policy's way back to the ready wait after a failed drink.
Answer QuietOff(ObjectGuid leader);

// Quiet off and the pets back: the row's end (arrived, seen, left).
Answer End(ObjectGuid leader);

// Everything the run lent is due back. What cannot be given back now (a bot teleporting, out of the world, a pet the core will not
// resummon yet) stays in the ledger until Retry has managed it. Safe to call with nothing lent.
void Restore(ObjectGuid leader);
void RestoreBot(ObjectGuid leader, ObjectGuid bot);

// A bot is logging out: whatever any run lent it goes back now, while it is still in the world.
void RestoreLeaving(ObjectGuid bot);

// Where one walker is sent for the end point (x, y, z) of the sneak row at plan index `row`, and the length of his way there
// (< 0: no route). The one answer for both the measuring (ReadFacts) and the walk order (TbRunOrders.cpp DoSneak), kept while the
// walker stands where it was read; `again` reads it anew.
struct WalkerPoint
{
    float x = 0.0f, y = 0.0f, z = 0.0f, yd = -1.0f;
};
WalkerPoint WalkerPointOf(Player* bot, float x, float y, float z, size_t row, bool again);

// The plan rows were swapped (`.tb run replan`): every way read so far is read again.
void ForgetWays();

// The run module's pass: tries again whatever is due back, for every run, ended ones too.
void Retry();

// The facts of a sneak row at the current step: creatures of the row's entries within kClearYd of the line's start, and each member's item,
// cooldown and invisibility aura. Nothing is read on any other row.
void ReadFacts(RunRec& rec, Player* lead, DungeonRun::Facts& f);

// Whether the run still holds something lent (for the status line and the tests).
bool Holds(ObjectGuid leader);
}
}
}
