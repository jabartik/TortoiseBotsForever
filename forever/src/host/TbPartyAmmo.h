#pragma once

// Hired and pool bots under a real player outside a dungeon run: the run's best level- and
// weapon-fitting ammunition, out of combat under 200 rounds, handed out as guarded run items
// (memory only, bound, never sold/traded/mailed, taken back when the hire or the real-player
// party ends). A player's own character gets no free ammunition and says one party line once per
// 10 minutes. A live dungeon run keeps its own refill.

#include "ObjectGuid.h"

class Player;

namespace TortoiseBots
{
namespace partyammo
{
// Called for every host bot on its world-thread think.
void Tick(Player* bot);

// Called when a hire ends: marks and sweeps the free ammunition this rule gave it.
void ReleaseHire(ObjectGuid botGuid);

// True: this rule serves the bot (hired or pool under a real player, not an owned character), so the item cheat gives
// nothing while it does.
bool Serves(Player* bot);
}
}
