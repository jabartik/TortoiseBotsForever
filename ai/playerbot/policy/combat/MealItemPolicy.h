#pragma once

// What the engine's "food" item list may hold. "food" is also an item class word
// ("food and drink"), so the inventory search matches the water of that class
// too: a hurt mana user with both in its bags then drank at full mana instead of
// eating (live 2026-12-24: mage at 295 of 845 health). No core includes; tested
// in tools/test_meal_item_policy.cpp.

#include <cstdint>

namespace ai
{
    constexpr uint32_t kDrinkSpellCategory = 59;

    // spellCategory: of the item's first on-use effect. Anything but a drink
    // stays food (some fish carry no category at all).
    inline bool CountsAsFood(uint32_t spellCategory)
    {
        return spellCategory != kDrinkSpellCategory;
    }
}
