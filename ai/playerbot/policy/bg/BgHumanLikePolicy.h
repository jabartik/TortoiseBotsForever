#pragma once

#include <cstdint>

#include "BgIds.h"

namespace TortoiseBots::bg
{

inline constexpr bool BgHumanLikeMap(std::uint32_t mapId)
{
    return mapId == kAbMapId || mapId == kAvMapId;
}

inline constexpr std::uint32_t BgHumanTrait(std::uint32_t guid)
{
    return (guid * 2654435761u) >> 24;
}

inline constexpr std::uint32_t BgHumanDelayMs(std::uint32_t guid, std::uint32_t roll)
{
    return BgHumanTrait(guid) * 16 + roll % 500;
}

inline constexpr float BgHumanDistanceWeight(std::uint32_t guid)
{
    return float(BgHumanTrait(guid) % 4);
}

struct BgHumanPause
{
    std::uint32_t startedMs = 0;
    std::uint32_t durationMs = 0;

    constexpr bool Pending(std::uint32_t now) const { return now - startedMs < durationMs; }
};

} // namespace TortoiseBots::bg
