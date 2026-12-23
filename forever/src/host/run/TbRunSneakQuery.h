// The one question the bot AI's spell gate asks the `sneak` plan row (#1265). Defined in TbRunSneak.cpp. World thread.
#pragma once

#include <cstdint>

class PlayerbotAI;

namespace TortoiseBots
{
namespace run
{
namespace sneakrow
{
// True: a sneak row holds this bot's pets and the spell would summon something (a pet, a demon, a totem, a guardian).
bool BlocksSummon(PlayerbotAI* ai, std::uint32_t spellId);
}
}
}
