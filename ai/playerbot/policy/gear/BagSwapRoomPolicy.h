#pragma once

// Pure rule for replacing an equipped bag (quiver, ammo pouch, soul bag or plain bag) that still holds items.
//
// The core's Player::SwapItem moves the whole content of a full equipped bag into an EMPTY new bag taken from the
// inventory, when every item may go into that bag and they all fit; otherwise it refuses the swap. So the new bag's
// slots are room too. Only what the new bag cannot take (the wrong kind of item, the new bag itself when it was
// carried inside the old one, or the stacks past its size) has to move elsewhere first, each stack into its own free
// slot of the general-purpose bags that stay (the backpack and the plain bags). With less room than that the swap is
// NOT done: every item stays where it was, and the owner hears it once. An item is never destroyed to make a swap fit.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ai
{
    struct BagSwapPlan
    {
        bool fits = false;
        // Indices (into the stacks given) to move elsewhere before the swap; the others go with the swap itself.
        std::vector<std::size_t> moveOut;
    };

    // fitsNewBag: one entry per stack of the old bag, true when the new bag takes that item.
    // newBagSlots: slots of the new bag the core's swap can fill (0 when it cannot carry content: the new bag is not
    // empty or does not sit in the inventory).
    // Merging into an existing partial stack is not counted on, so the rule can only refuse a swap that would have
    // fit, never start one that cannot.
    inline BagSwapPlan PlanBagSwap(std::vector<bool> const& fitsNewBag, uint32_t newBagSlots,
        uint32_t freeGeneralSlots)
    {
        BagSwapPlan plan;
        uint32_t carried = 0;
        for (std::size_t i = 0; i < fitsNewBag.size(); ++i)
        {
            if (fitsNewBag[i] && carried < newBagSlots)
                ++carried;
            else
                plan.moveOut.push_back(i);
        }
        plan.fits = plan.moveOut.size() <= freeGeneralSlots;
        return plan;
    }

    // Gives every stack to move a free slot of its own before any of them is taken out. canTake(stack, slot) asks the
    // core whether that stack may go into that slot; the core's answer does not remember earlier stacks, so the slots
    // already promised are kept here. False = some stack has none: nothing may move.
    template <class CanTake>
    bool ReserveBagSwapSlots(std::size_t stacks, std::size_t slots, CanTake canTake, std::vector<std::size_t>& chosen)
    {
        chosen.clear();
        std::vector<bool> promised(slots, false);
        for (std::size_t stack = 0; stack < stacks; ++stack)
        {
            std::size_t slot = 0;
            while (slot < slots && (promised[slot] || !canTake(stack, slot)))
                ++slot;
            if (slot == slots)
            {
                chosen.clear();
                return false;
            }
            promised[slot] = true;
            chosen.push_back(slot);
        }
        return true;
    }
}
