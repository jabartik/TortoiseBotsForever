#pragma once

#include <cmath>
#include <cstdint>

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

inline constexpr std::uint32_t BgHumanMix(std::uint32_t a, std::uint32_t b)
{ std::uint32_t h = (a * 2654435761u) ^ (b * 2246822519u); return ((h ^ (h >> 16)) * 2654435761u) >> 8; }
inline constexpr float BgHumanOwnLineYd(std::uint32_t g, std::uint32_t t)
{ std::uint32_t const h = BgHumanMix(g, t); return float(3 + (h >> 1) % 10) * (h & 1u ? float(1) : float(-1)); }
inline constexpr std::uint32_t BgHumanIdleWait(std::uint32_t g, std::uint32_t c) { return 8000u + BgHumanMix(g,c) % 17001u; }
inline void BgHumanStep(float cx, float cy, float cz, std::uint32_t g, std::uint32_t c, float& x, float& y, float& z) {
    std::uint32_t const h = BgHumanMix(g, 0);
    float const a = (float(h & 1023u) + float(c) * float(397)) / float(1024) * kBgIdleTurnRad;
    float const r = kBgIdleRadiusYd * float(6 + int(h % 3u)) / float(8);
    x = cx + std::cos(a) * r; y = cy + std::sin(a) * r; z = cz;
}
struct BgHumanIdle { std::uint32_t cycle = 0, atMs = 0; bool seen = false; };
inline constexpr std::uint32_t kBgHumanCallCooldownMs = 45000;
inline constexpr std::uint32_t kBgHumanCallMaxDefenders = 2;
inline constexpr char const* kBgHumanCallLine = "Help! They are taking this base!";
inline constexpr bool BgHumanCallDue(bool a, std::uint32_t n, std::uint32_t last, std::uint32_t now)
{ return a && n && n <= kBgHumanCallMaxDefenders && (!last || now - last >= kBgHumanCallCooldownMs); }
} // namespace TortoiseBots::bg
