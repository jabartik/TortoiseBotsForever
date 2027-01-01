#pragma once

#include <cmath>
#include <cstdint>
#include <optional>

#include "BgIds.h"
#include "BgLimits.h"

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

inline constexpr std::uint32_t BgHumanMix(std::uint32_t guid, std::uint32_t sequence)
{
    std::uint32_t const hash = (guid * 2654435761u) ^ (sequence * 2246822519u);
    return ((hash ^ (hash >> 16)) * 2654435761u) >> 8;
}

inline constexpr float BgHumanOwnLineYd(std::uint32_t guid, std::uint32_t trip)
{
    std::uint32_t const hash = BgHumanMix(guid, trip);
    float const distance = float(3 + (hash >> 1) % 10);
    return hash & 1u ? distance : -distance;
}

inline constexpr std::uint32_t BgHumanIdleWait(std::uint32_t guid, std::uint32_t cycle)
{
    return 8000u + BgHumanMix(guid, cycle) % 17001u;
}

inline void BgHumanStep(float centreX, float centreY, float centreZ, std::uint32_t guid, std::uint32_t cycle,
    float& x, float& y, float& z)
{
    std::uint32_t const hash = BgHumanMix(guid, 0);
    float const angle = float((hash + cycle * 397u) & 1023u) / float(1024) * kBgIdleTurnRad;
    float const radius = kBgIdleRadiusYd * float(6 + hash % 3u) / float(8);
    x = centreX + std::cos(angle) * radius;
    y = centreY + std::sin(angle) * radius;
    z = centreZ;
}

inline constexpr std::uint32_t kBgHumanCallCooldownMs = 45000;
inline constexpr std::uint32_t kBgHumanCallMaxDefenders = 2;
inline constexpr char const* kBgHumanCallLine = "Help! They are taking this base!";

struct BgHumanCall
{
    std::optional<std::uint32_t> lastMs;
    std::uint32_t team = 0;

    constexpr bool Recent(std::uint32_t now) const
    {
        return lastMs && now - *lastMs < kBgHumanCallCooldownMs;
    }
};

inline constexpr bool BgHumanCallDue(std::uint32_t livingDefenders, BgHumanCall const& call, std::uint32_t now)
{
    return livingDefenders > 0 && livingDefenders <= kBgHumanCallMaxDefenders && !call.Recent(now);
}
} // namespace TortoiseBots::bg
