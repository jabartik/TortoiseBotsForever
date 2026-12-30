#pragma once

#include "PetSpellRankPolicy.h"

#include <cstdint>
#include <vector>

// Which Grimoire a warlock bot buys next for its demon.
//
// The core teaches a demon only its default spell (Firebolt 1, Torment 1, Lash of Pain 1, Devour Magic 1) as it levels;
// every other rank and ability comes from a Grimoire sold by the demon trainers, whose use spell teaches the pet
// (SPELL_EFFECT_LEARN_SPELL aimed at the caster's pet; Spell::CheckCast refuses a pet below the taught spell's level or
// of another family). A pet spell is therefore earned: the bot pays the vendor from its own purse, then uses the item.
//
// Only the top rank of a line at the pet's level is wanted (a higher rank replaces the lower one without needing it),
// from the same ladders the demon rank policy owns. Seduction, Spell Lock and Devour Magic come first (the party-CC,
// interrupt and dispel rows), then the damage, taunt and survival rows, then the rest; inside a group the cheaper
// book goes first.
//
// Pure decision logic, unit-tested on its own (tools/test_pet_grimoire_policy.cpp).

namespace TortoiseBots
{

struct PetGrimoire
{
    uint32_t spellId;   // the pet spell the item teaches
    uint32_t itemId;    // the Grimoire
    uint32_t minLevel;  // the item's required (owner) level
    uint32_t priority;  // 0 first
};

inline std::vector<PetGrimoire> const& PetGrimoires()
{
    static std::vector<PetGrimoire> const table = {
        {2947, 16326, 14, 1}, {4511, 16331, 12, 2}, {6307, 16321, 4, 1}, {6358, 16379, 26, 0},
        {6360, 16375, 22, 2}, {7799, 16302, 8, 1}, {7800, 16316, 18, 1}, {7801, 16317, 28, 1},
        {7802, 16318, 38, 1}, {7804, 16322, 14, 1}, {7805, 16323, 26, 1}, {7809, 16346, 20, 1},
        {7810, 16347, 30, 1}, {7811, 16348, 40, 1}, {7812, 16351, 16, 1}, {7813, 16376, 34, 2},
        {7815, 16368, 28, 1}, {7816, 16371, 36, 1}, {7870, 16380, 32, 2}, {8316, 16327, 24, 1},
        {8317, 16328, 34, 1}, {11762, 16319, 48, 1}, {11763, 16320, 58, 1}, {11766, 16324, 38, 1},
        {11767, 16325, 50, 1}, {11770, 16329, 44, 1}, {11771, 16330, 54, 1}, {11774, 16349, 50, 1},
        {11775, 16350, 60, 1}, {11778, 16372, 44, 1}, {11779, 16373, 52, 1}, {11780, 16374, 60, 1},
        {11784, 16377, 46, 2}, {11785, 16378, 58, 2}, {17735, 16363, 24, 1}, {17750, 16364, 36, 1},
        {17751, 16365, 48, 1}, {17752, 16366, 60, 1}, {17767, 16357, 18, 1}, {17850, 16358, 26, 1},
        {17851, 16359, 34, 1}, {17852, 16360, 42, 1}, {17853, 16361, 50, 1}, {17854, 16362, 58, 1},
        {19244, 16388, 36, 0}, {19438, 16352, 24, 1}, {19440, 16353, 32, 1}, {19441, 16354, 40, 1},
        {19442, 16355, 48, 1}, {19443, 16356, 56, 1}, {19478, 16384, 32, 2}, {19480, 16390, 42, 2},
        {19647, 16389, 52, 0}, {19655, 16385, 40, 2}, {19656, 16386, 48, 2}, {19660, 16387, 56, 2},
        {19731, 16381, 38, 0}, {19734, 16382, 46, 0}, {19736, 16383, 54, 0},
    };
    return table;
}

inline PetGrimoire const* FindPetGrimoireBySpell(uint32_t spellId)
{
    for (PetGrimoire const& row : PetGrimoires())
        if (row.spellId == spellId)
            return &row;
    return nullptr;
}

inline PetGrimoire const* FindPetGrimoireByItem(uint32_t itemId)
{
    for (PetGrimoire const& row : PetGrimoires())
        if (row.itemId == itemId)
            return &row;
    return nullptr;
}

inline std::vector<uint32_t> PetGrimoireItemIds()
{
    std::vector<uint32_t> ids;
    ids.reserve(PetGrimoires().size());
    for (PetGrimoire const& row : PetGrimoires())
        ids.push_back(row.itemId);
    return ids;
}

// A quarter of the price stays in the purse: the bot never spends its last copper on a book.
inline bool PetGrimoireAffordable(uint64_t purse, uint64_t price)
{
    return price != 0 && purse >= price + price / 4;
}

// A pool warlock's demon gets the books of the level the bot was made at while the bot has played less than this.
inline constexpr uint32_t DEMON_STARTER_BOOKS_PLAYED_SEC = 3600;

struct PetGrimoirePick
{
    uint32_t spellId = 0;
    uint32_t itemId = 0;
    uint64_t price = 0;
    explicit operator bool() const { return itemId != 0; }
};

// The next book for a demon: a wanted spell the pet does not know, whose Grimoire the owner's level allows and
// `priceOf(itemId)` can name (0 = nobody sells it, or the bot cannot buy it) within the purse. A pet spell with no
// Grimoire (the core's own defaults) is never picked.
template<typename HasSpell, typename PriceOf>
inline PetGrimoirePick PickPetGrimoire(uint32_t petEntry, uint32_t petLevel, uint32_t ownerLevel, uint64_t purse,
    HasSpell&& petHasSpell, PriceOf&& priceOf)
{
    PetGrimoirePick best;
    uint32_t bestPriority = 0;
    ForEachWarlockWantedSpell(petEntry, petLevel, [&](PetWantedSpell wanted)
    {
        PetGrimoire const* row = FindPetGrimoireBySpell(wanted.spellId);
        if (!row || ownerLevel < row->minLevel || petHasSpell(wanted.spellId))
            return;
        uint64_t const price = priceOf(row->itemId);
        if (!PetGrimoireAffordable(purse, price))
            return;
        if (!best || row->priority < bestPriority || (row->priority == bestPriority && price < best.price))
        {
            best.spellId = row->spellId;
            best.itemId = row->itemId;
            best.price = price;
            bestPriority = row->priority;
        }
    });
    return best;
}

} // namespace TortoiseBots
