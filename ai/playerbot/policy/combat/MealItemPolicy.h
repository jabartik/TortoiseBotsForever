#pragma once

// What the engine's "food" item list may hold, and which of it is tried first
// (only the first item is). "food" is also an item class word ("food and
// drink"), so the inventory search matches that whole class too: water, food
// above the bot's level and other consumables. A hurt mana user then drank at
// full mana instead of eating (live 2026-12-24: mage at 295 of 845 health). No
// core includes; tested in tools/test_meal_item_policy.cpp.

#include <cstdint>

namespace ai
{
    constexpr uint32_t kFoodSpellCategory = 11;
    constexpr uint32_t kDrinkSpellCategory = 59;

    struct MealItem
    {
        uint32_t spellCategory = 0;     // of the first on-use effect; 0 = none (some fish)
        bool restoresHealth = false;    // its spell regenerates health
        bool usable = true;             // the bot can use it now (level and the like)
    };

    inline bool CountsAsFood(MealItem const& item)
    {
        return item.usable && (item.spellCategory != kDrinkSpellCategory || item.restoresHealth);
    }

    // These go before the other consumables of the list.
    inline bool EatsFirst(MealItem const& item)
    {
        return item.spellCategory == kFoodSpellCategory || item.restoresHealth;
    }
}
