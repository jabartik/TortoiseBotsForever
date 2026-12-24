// A player's own bots log out with him, as ever. After a lost connection (TortoiseBots.Player.ReturnBotsMinutes, default 10; 0: off) the
// server remembers, in memory only, which of them were in his party; when the same character is back in time they are added again by
// `.bot add` itself, and he is told once they are in. Nothing about a run is remembered or started. World thread.
#pragma once

#include "ObjectGuid.h"

#include <cstdint>

class Player;

namespace TortoiseBots
{
namespace ownedreturn
{
void NoteLogout(Player* player);   // before the bots are logged out: the party still stands
void NoteLogin(Player* player);
void Update(std::uint32_t diffMs);
void Forget(ObjectGuid bot);      // logged out or dismissed on purpose: no lost connection brings it back
}
}
