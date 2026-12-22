#pragma once

// Item instances a player handed to a bot by trade or mail, by GUID (low part),
// noted by the host where the bot accepts the trade or takes the attachment
// (forever/src/host/TbPlayerGiven.h). The rest clean-up
// (TortoiseBots.Run.JunkAtRests) never throws them out. Memory only: a server
// restart forgets them. World thread only. Plain std, includable without core.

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

inline void Add(std::uint32_t itemGuidLow)
{
    if (itemGuidLow)
        Guids().insert(itemGuidLow);
}

inline bool Has(std::uint32_t itemGuidLow)
{
    return itemGuidLow && Guids().count(itemGuidLow) != 0;
}

} // namespace PlayerGivenItems
} // namespace TortoiseBots
