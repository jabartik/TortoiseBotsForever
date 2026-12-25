#pragma once

#include <cstdint>

// Arcane Shot's mana floor for a hunter who also has Aimed Shot. The two run on
// separate cooldowns (Arcane Shot's own, Aimed Shot's with Multi-Shot), so both
// belong in the rotation, but Arcane Shot costs about 157 mana (5 % of a
// level-60 pool) every 6 s while Aimed Shot costs about 263 (8 %) every 9 s.
// Stopping Arcane Shot at 40 % (about 1330 mana, five Aimed Shots) leaves the
// rest of the pool for Aimed Shot; it is also where the bot starts to drink
// mana potions (AiPlayerbot.MediumMana). The floor is checked on the trigger and
// on the action, because Aimed Shot's fallback to Arcane Shot used to bypass
// it. A hunter without Aimed Shot has no other instant shot and no floor.

namespace ai
{
    constexpr uint8_t kArcaneShotManaFloor = 40;

    inline bool HunterArcaneShotManaAllows(bool knowsAimedShot, uint8_t manaPercent)
    {
        if (!knowsAimedShot)
            return true;
        return manaPercent >= kArcaneShotManaFloor;
    }
}
