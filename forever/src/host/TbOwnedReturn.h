// A player's own bots log out with him, as ever. After a lost connection (TortoiseBots.Player.ReturnBotsMinutes, default 0: off) the
// server remembers, in memory only, which of them were in his party and his run; when the same character is back in time they are
// added again by `.bot add` itself, and he is told when the run can go on. Nothing is started for him. World thread.
#pragma once

#include <cstdint>

class Player;

namespace TortoiseBots
{
namespace ownedreturn
{
void NoteLogout(Player* player);   // before the bots are logged out: the party and the run still stand
void NoteLogin(Player* player);
void Update(std::uint32_t diffMs);
}
}
