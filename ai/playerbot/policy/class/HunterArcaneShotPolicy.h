#pragma once

#include <cstdint>

// Arcane Shot gives the least damage per mana, so hunters with Aimed Shot usually save it for surplus mana.
namespace ai
{
    inline bool HunterArcaneShotManaAllows(bool knowsAimedShot, uint8_t manaPercent, uint8_t lowManaPct,
        bool survival, bool moving)
    {
        if (survival)
            return manaPercent >= lowManaPct;
        return !knowsAimedShot || (moving ? manaPercent >= 40 : manaPercent > 80);
    }
}
