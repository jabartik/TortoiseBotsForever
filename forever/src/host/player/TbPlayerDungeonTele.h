// `.bot dungeon list` and `.bot dungeon <name>`: the caller is teleported to the dungeon's meeting stone (or outside its entrance)
// and, once landed, the bots of the caller's own party that `.bot summon` would bring are summoned to the caller. The rule and the
// catalogue without the core are host/player/TbDungeonTelePure.h.
//
// Threading: world thread (the `.bot` hook and the world tick).
#pragma once

#include <string_view>

class Player;

namespace TortoiseBots
{
namespace player
{
namespace dungeontele
{
// TortoiseBots.Player.DungeonTeleport and TortoiseBots.Player.DungeonTeleportCooldown (player::LoadConfig calls it).
void LoadConfig();
bool Enabled();
// The words after `dungeon`. Always claims the command.
bool Handle(Player* player, bool gm, std::string_view tail);
// The landing tick that summons the bots of a started trip.
void Tick();
// A trip cannot outlive the caller's session.
void Forget(Player* player);
}
}
}
