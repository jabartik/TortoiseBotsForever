#pragma once

#include <cstdint>

// Arcane Shot stays on cooldown while mana is above the low-mana line (AiPlayerbot.LowMana).
namespace ai
{
    inline bool HunterArcaneShotManaAllows(bool knowsAimedShot, uint8_t manaPercent, uint8_t lowManaPct)
    { return !knowsAimedShot || manaPercent >= lowManaPct; }
}
