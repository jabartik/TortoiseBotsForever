#pragma once

// What a player handed a bot by trade or mail, noted by the host where the bot accepts the trade or takes the attachment
// (forever/src/host/TbPlayerGiven.h): the item instance (GUID low part) and, per bot, the item entry. The entry note is what
// survives a merge into another stack (bank and back) or a split, which lose the gift's GUID: once a player gave a bot an item,
// no stack of that entry is thrown out of that bot's bags. The rest clean-up (TortoiseBots.Run.JunkAtRests) is the reader.
// Memory only: a server restart forgets both. World thread only. Plain std, includable without core.

#include <cstdint>
#include <unordered_set>

namespace TortoiseBots
{
namespace PlayerGivenItems
{

inline std::unordered_set<std::uint32_t>& Guids()
{
    static std::unordered_set<std::uint32_t> guids;
    return guids;
}

// bot GUID low part in the high half, item entry in the low half
inline std::unordered_set<std::uint64_t>& BotEntries()
{
    static std::unordered_set<std::uint64_t> entries;
    return entries;
}

inline std::uint64_t BotEntryKey(std::uint32_t botGuidLow, std::uint32_t itemEntry)
{
    return (std::uint64_t(botGuidLow) << 32) | itemEntry;
}

inline void Add(std::uint32_t botGuidLow, std::uint32_t itemEntry, std::uint32_t itemGuidLow)
{
    if (itemGuidLow)
        Guids().insert(itemGuidLow);
    if (botGuidLow && itemEntry)
        BotEntries().insert(BotEntryKey(botGuidLow, itemEntry));
}

inline bool Has(std::uint32_t botGuidLow, std::uint32_t itemEntry, std::uint32_t itemGuidLow)
{
    return (itemGuidLow && Guids().count(itemGuidLow) != 0) || BotEntries().count(BotEntryKey(botGuidLow, itemEntry)) != 0;
}

} // namespace PlayerGivenItems
} // namespace TortoiseBots
