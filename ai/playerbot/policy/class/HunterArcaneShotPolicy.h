#pragma once

#include <cstdint>

// Arcane Shot's mana floors for a hunter who also has Aimed Shot. The two run on
// separate cooldowns (Arcane Shot's own, Aimed Shot's with Multi-Shot), but
// Arcane Shot gives the least damage per mana of the hunter's shots, so a
// standing hunter fires it only with mana to spare (above 80 %). A moving hunter
// has no cast-time shot: this instant one keeps its 40 % floor then, which is
// also where the bot starts to drink mana potions (AiPlayerbot.MediumMana). The
// floors are checked on the trigger and on the action, because Aimed Shot's
// fallback to Arcane Shot used to bypass them. A hunter without Aimed Shot has
// no other instant shot and no floor.

namespace ai
{
    constexpr uint8_t kArcaneShotManaFloor = 40;    // moving
    constexpr uint8_t kArcaneShotSpareMana = 80;    // standing: only above

    inline bool HunterArcaneShotManaAllows(bool knowsAimedShot, uint8_t manaPercent, bool moving)
    {
        if (!knowsAimedShot)
            return true;
        if (moving)
            return manaPercent >= kArcaneShotManaFloor;
        return manaPercent > kArcaneShotSpareMana;
    }
}
