#pragma once

// Bag and upgrade status for the bot panel.
//
// ForeverCore bots say in chat that their bags are full or offer the player an upgrade. TortoiseBots keeps bots quiet
// in chat, so the same facts go to the panel instead: the bot's free bag slots and the one
// tradeable item in its bags that is the best upgrade for its master. The panel shows them and offers the existing
// `item <bot> give <bag> <slot>` trade. Pure and core-free: forever/tools/test_bot_gift_pure.cpp exercises it.

#include <cstdint>
#include <string>

namespace TortoiseBots
{
namespace gift
{

// A bag item is offered only when it beats what the master wears in that slot by at least this much (stat weight of
// the master's spec). An empty slot of the master counts as weight 0, so any fitting piece is an upgrade there.
inline constexpr std::uint32_t kMinGainPercent = 5;

inline bool IsUpgrade(std::uint32_t candidateWeight, std::uint32_t equippedWeight)
{
    if (candidateWeight == 0)
        return false;
    return std::uint64_t(candidateWeight) * 100 >= std::uint64_t(equippedWeight) * (100 + kMinGainPercent) &&
        candidateWeight > equippedWeight;
}

struct Offer
{
    std::uint32_t itemId = 0;
    std::uint32_t bag = 0;
    std::uint32_t slot = 0;
    std::uint32_t gain = 0;
};

// Keeps the larger gain; the first offer wins a tie so the pick is stable between two panel refreshes.
inline bool Consider(Offer& best, std::uint32_t itemId, std::uint32_t bag, std::uint32_t slot,
    std::uint32_t candidateWeight, std::uint32_t equippedWeight)
{
    if (!itemId || !IsUpgrade(candidateWeight, equippedWeight))
        return false;
    std::uint32_t const gain = candidateWeight - equippedWeight;
    if (best.itemId && gain <= best.gain)
        return false;
    best = { itemId, bag, slot, gain };
    return true;
}

// The BOTSTATE fields: `,bags=<free>` always, `,gift=<itemId>:<bag>:<slot>` only with an offer. Bag and slot are the
// core numbering the INV lines and `item <bot> give` use (255 = the backpack).
inline std::string FormatFields(std::uint32_t freeSlots, Offer const& offer)
{
    std::string out = ",bags=" + std::to_string(freeSlots);
    if (offer.itemId)
        out += ",gift=" + std::to_string(offer.itemId) + ":" + std::to_string(offer.bag) + ":" +
            std::to_string(offer.slot);
    return out;
}

} // namespace gift
} // namespace TortoiseBots
