#pragma once

#include <cstdint>

class Player;

namespace TortoiseBots
{
namespace aoe
{
bool PlayerLedDungeon(Player* bot);
bool KeepLandingOn(Player* bot, bool playerLedDungeon = false);
bool MaraudonTankPoisonExempt(Player* bot, std::uint32_t spellId, bool baseExempt = false);
}
}
