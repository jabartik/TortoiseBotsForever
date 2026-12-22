#pragma once

// Hired companions' bag safety and level ladder: pure policy, no core headers
// (tools/test_hire_bag_policy.cpp exercises it directly).
//
// Table A (the owner's decision): 16 slots from level 1, 18 from 40, 20 from
// 60. The item ids are ordinary tailoring bags whose slot counts were read
// from Forever's loaded ItemSparse store (armory_item names, same rows):
//   4500  Traveler's Backpack  16 slots, quality 2, item level 55, req 0
//   14155 Mooncloth Bag        18 slots, quality 2, item level 60, req 0
//   14156 Bottomless Bag       20 slots, quality 3, item level 62, req 0
// A row's item id is used only while it is a plain-catalog candidate of the
// row's size and usable level; otherwise the picker falls back to the plainest
// exact-size bag. No exact-size candidate means no change.

#include <charconv>
#include <cstdint>
#include <string_view>
#include <system_error>
#include <vector>

#include "../../PoolBagPolicy.h"

namespace TortoiseBots
{
namespace hirebags
{

inline constexpr char const* kDefaultHireBagTable = "1:16:4500,40:18:14155,60:20:14156";

struct HireBagEntry
{
    std::uint32_t minLevel = 1;
    std::uint32_t slots = 16;
    std::uint32_t itemId = 0;
};

inline bool ParseUnsigned(std::string_view text, std::uint32_t& out)
{
    if (text.empty())
        return false;
    std::uint32_t value = 0;
    char const* first = text.data();
    char const* last = text.data() + text.size();
    auto const result = std::from_chars(first, last, value);
    if (result.ec != std::errc() || result.ptr != last)
        return false;
    out = value;
    return true;
}

// `minLevel:slots[:itemId],...`: the first level is 1, levels are strictly
// ascending, sizes are 1..kMaxBagSlots and never fall.
inline bool ParseHireBagTable(std::string_view text, std::vector<HireBagEntry>& out)
{
    out.clear();
    if (text.empty())
        return false;

    std::size_t pos = 0;
    bool first = true;
    std::uint32_t previousLevel = 0;
    std::uint32_t previousSlots = 0;
    while (pos <= text.size())
    {
        std::size_t comma = text.find(',', pos);
        if (comma == std::string_view::npos)
            comma = text.size();
        std::string_view const row = text.substr(pos, comma - pos);
        if (row.empty())
            return false;

        std::string_view fields[3];
        std::size_t count = 0;
        std::size_t start = 0;
        while (true)
        {
            std::size_t colon = row.find(':', start);
            if (colon == std::string_view::npos)
            {
                if (count >= 3)
                    return false;
                fields[count++] = row.substr(start);
                break;
            }
            if (count >= 3)
                return false;
            fields[count++] = row.substr(start, colon - start);
            start = colon + 1;
        }
        if (count != 2 && count != 3)
            return false;

        HireBagEntry entry;
        if (!ParseUnsigned(fields[0], entry.minLevel) || !ParseUnsigned(fields[1], entry.slots))
            return false;
        if (count == 3 && !ParseUnsigned(fields[2], entry.itemId))
            return false;
        if (first)
        {
            if (entry.minLevel != 1)
                return false;
            first = false;
        }
        else if (entry.minLevel <= previousLevel)
            return false;
        if (entry.slots < 1 || entry.slots > poolbags::kMaxBagSlots)
            return false;
        if (!out.empty() && entry.slots < previousSlots)
            return false;

        previousLevel = entry.minLevel;
        previousSlots = entry.slots;
        out.push_back(entry);
        if (comma == text.size())
            break;
        pos = comma + 1;
        if (pos == text.size())
            return false;   // trailing comma
    }
    return !out.empty();
}

inline HireBagEntry const* HireBagRow(std::uint32_t level, std::vector<HireBagEntry> const& table)
{
    HireBagEntry const* row = nullptr;
    for (HireBagEntry const& entry : table)
    {
        if (entry.minLevel > level)
            break;
        row = &entry;
    }
    return row;
}

inline bool PlainBagFallbackBetter(poolbags::Candidate const& candidate, poolbags::Candidate const& best)
{
    if (candidate.quality != best.quality)
        return candidate.quality < best.quality;
    if (candidate.itemLevel != best.itemLevel)
        return candidate.itemLevel < best.itemLevel;
    return candidate.itemId < best.itemId;
}

// The row's item id when it is a plain candidate of the row's size and usable
// at the level; otherwise the plainest exact-size candidate.
inline poolbags::Candidate const* PickHireBag(std::uint32_t level,
    std::vector<HireBagEntry> const& table, std::vector<poolbags::Candidate> const& candidates)
{
    HireBagEntry const* row = HireBagRow(level, table);
    if (!row)
        return nullptr;

    if (row->itemId)
    {
        for (poolbags::Candidate const& candidate : candidates)
            if (candidate.itemId == row->itemId && candidate.slots == row->slots &&
                candidate.requiredLevel <= level)
                return &candidate;
    }

    poolbags::Candidate const* best = nullptr;
    for (poolbags::Candidate const& candidate : candidates)
    {
        if (!candidate.itemId || candidate.slots != row->slots || candidate.requiredLevel > level)
            continue;
        if (!best || PlainBagFallbackBetter(candidate, *best))
            best = &candidate;
    }
    return best;
}

// Only a bag the hire itself was given (marked soulbound with this bot as
// creator) may be replaced, never in combat, and never by a smaller bag.
inline bool MayReplaceHireBag(bool isGiven, bool inCombat, std::uint32_t current, std::uint32_t target)
{
    return isGiven && !inCombat && target > current;
}

// An empty slot takes a new bag only while no given bag lies unworn.
inline bool MayCreateHireBag(bool slotEmpty, bool looseGivenBag)
{
    return slotEmpty && !looseGivenBag;
}

} // namespace hirebags
} // namespace TortoiseBots
