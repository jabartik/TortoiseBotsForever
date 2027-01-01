#pragma once
#include <cstdint>
namespace ai::humanlike {
struct Pace { std::uint32_t salt, minMs, maxMs; };
constexpr Pace kFollow{1, 150, 700}, kMount{2, 200, 1100}, kSit{3, 200, 1200}, kStand{4, 150, 800};
constexpr Pace kMeal{5, 250, 1250}, kDwell{6, 1200, 4000};
constexpr std::uint32_t kSlotSalt = 7; constexpr float kSlotSkewRad = 0.06f;
inline std::uint32_t Hash(std::uint64_t guid, std::uint32_t salt) {
    std::uint64_t x = guid + 0x9e3779b97f4a7c15ULL + (std::uint64_t(salt) << 32);
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL; x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return std::uint32_t((x ^ (x >> 31)) & 0xffffffffULL);
}
inline std::uint32_t DelayMs(std::uint64_t guid, Pace const& p, std::uint32_t roll) {
    if (p.maxMs <= p.minMs) return p.minMs;
    std::uint32_t const span = p.maxMs - p.minMs, fixedSpan = span * 3 / 4;
    return p.minMs + std::uint32_t(((std::uint64_t(Hash(guid, p.salt)) * fixedSpan) >> 32) +
        ((std::uint64_t(roll) * (span - fixedSpan)) >> 32));
}
inline bool HoldUntil(std::uint32_t now, std::uint32_t& until, std::uint64_t guid, Pace const& p, std::uint32_t roll) {
    if (until == 0) until = now + DelayMs(guid, p, roll);
    return static_cast<std::int32_t>(until - now) > 0;
}
inline float SlotAngleSkew(std::uint64_t guid)
{ return (float(std::int32_t(Hash(guid, kSlotSalt) % 2001)) - 1000.0f) / 1000.0f * kSlotSkewRad; }
}
