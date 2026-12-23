// What code outside the run asks the `sneak` plan row (#1265). Defined in TbRunSneak.cpp. World thread.
#pragma once

#include <cstdint>

class Player;
class PlayerbotAI;

namespace TortoiseBots
{
namespace run
{
namespace sneakrow
{
// True: a sneak row holds this bot's pets and the spell would summon something (a pet, a demon, a totem, a guardian).
bool BlocksSummon(PlayerbotAI* ai, std::uint32_t spellId);

// True: the bot's pets are held, so a hunter's first pet is not given now; it is given after the release.
bool HoldsStarterPet(Player* bot);

// True: the item's on-use spell has a summon effect (the gate's list), so it is no item for a sneak row.
bool ItemUseSummons(std::uint32_t itemEntry);
}
}
}
