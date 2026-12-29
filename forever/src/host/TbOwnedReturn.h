// A player's own bots log out with him, as ever. After a lost connection the server can remember, in memory only, which
// bots were in his party (TortoiseBots.Player.ReturnBotsMinutes, default 0: off). If the same character returns in time,
// `.bot add` brings the bots back and the player is told once they are in. Nothing about a run is remembered or started.
// World thread.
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
