#pragma once

// Pure rule for replacing an equipped bag (quiver, ammo pouch, soul bag or plain bag) that still holds items.
//
// The contents of the old bag must move to the other bags first. A swap is only started when every stack of
// the old bag has a free slot to go to, counted over the slots of the general-purpose bags that stay (the backpack
// and the plain bags, not the replaced bag and not another quiver, pouch or soul bag, which refuse most items).
// With less room the swap is NOT done: every item stays where it was, and the owner hears it once. An item is
// never destroyed to make a swap fit.

#include <cstdint>

namespace ai
{
    // True when the stacks of the old bag all find a free slot elsewhere. Merging into an existing partial stack
    // is not counted on, so the rule can only refuse a swap that would have fit, never start one that cannot.
    inline bool BagSwapContentsFit(uint32_t contentStacks, uint32_t freeGeneralSlots)
    {
        return contentStacks <= freeGeneralSlots;
    }
}
