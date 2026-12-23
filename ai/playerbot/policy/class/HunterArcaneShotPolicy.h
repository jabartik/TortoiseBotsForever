#pragma once

#include <cstdint>

// Arcane Shot's mana floor for a hunter who also has Aimed Shot. The two run on
// separate cooldowns (Arcane Shot's own, Aimed Shot's with Multi-Shot), so both
// belong in the rotation, but Arcane Shot costs 11 % of base mana every 6 s.
// In an instance the fights follow each other too fast to drink between them:
// there it stops at 40 %, where the bot also starts to drink mana potions
// (AiPlayerbot.MediumMana), elsewhere at 20 %. A hunter without Aimed Shot has
// no other instant shot and no floor.

namespace ai
{
    constexpr uint8_t kArcaneShotManaFloor = 20;
    constexpr uint8_t kArcaneShotInstanceManaFloor = 40;

    inline bool HunterArcaneShotManaAllows(bool knowsAimedShot, uint8_t manaPercent, bool inInstance)
    {
        if (!knowsAimedShot)
            return true;
        return manaPercent >= (inInstance ? kArcaneShotInstanceManaFloor : kArcaneShotManaFloor);
    }
}
