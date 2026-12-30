#pragma once

class Player;

namespace TortoiseBots
{
namespace aoe
{
bool PlayerLedDungeon(Player* bot);
bool KeepLandingOn(Player* bot, bool playerLedDungeon = false);
}
}
