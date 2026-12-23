// Summon Hawk held back (AiPlayerbot.HunterSummonHawk, default 0). The server core's hawk script asks a combat enemy that may
// already have left the world whether the hawk can attack it, which stops the server (Object.h, m_currMap). Until the core
// checks that, no bot casts any spell that leads to a hawk. Pure.
#pragma once

#include <cstdint>

namespace ai
{
// The hunter's own ranks and talent (classic_spell_hun_summon_hawk), then the spells they trigger: the dive and the two summons.
inline bool IsHunterHawkSpell(std::uint32_t spellId)
{
    switch (spellId)
    {
        case 1293241:
        case 1293525:
        case 1293526:
        case 1293527:
        case 1312639:
        case 1293248:
        case 1312637:
            return true;
        default:
            return false;
    }
}

inline bool HunterHawkHeld(std::uint32_t spellId, bool enabled)
{
    return !enabled && IsHunterHawkSpell(spellId);
}

constexpr char const* kHunterHawkHeldText = "I do not use Summon Hawk for now: a fault in the server core could stop the server.";

// The same with the server's own key, for a caller outside the engine that cannot include the config (PlayerbotAISpells.cpp).
bool HunterHawkHeldByConfig(std::uint32_t spellId);
}
