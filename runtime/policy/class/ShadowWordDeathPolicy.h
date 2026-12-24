#pragma once

#include <cstdint>

// Shadow Word: Death as a finisher (ShadowWordDeathPolicy). On Forever a target
// that lives through a landed hit costs the priest a share of his own maximum
// health, so the automatic row casts it only when the smallest hit of the known
// rank kills the target, and only while the priest is above half health and the
// backlash could not kill him. A full resist hurts nobody (the spell is
// binary, so there is no partial resist either).
// Pure functions of already-read facts, unit-tested on their own
// (tools/test_shadow_word_death_policy.cpp).

namespace TortoiseBots
{

// The smallest non-critical hit: the whole amount rolls once by +-variance/2.
inline std::uint64_t ShadowWordDeathLeastHit(std::int64_t averageHit, float variance)
{
    if (averageHit <= 0)
        return 0;
    float const spread = variance < 0.0f ? -variance : variance;
    if (spread >= 2.0f)
        return 0;
    return std::uint64_t(double(averageHit) * (1.0 - double(spread) * 0.5));
}

struct ShadowWordDeathInputs
{
    std::uint64_t targetHealth = 0;
    std::uint64_t leastHit = 0;          // 0 = the damage is unknown
    bool targetShielded = false;         // an absorb on the target eats the hit
    std::uint64_t selfHealth = 0;
    std::uint64_t selfMaxHealth = 0;
    std::uint32_t backlashPct = 0;       // share of the priest's maximum health
};

inline bool ShadowWordDeathFinishes(ShadowWordDeathInputs const& in)
{
    if (!in.targetHealth || !in.leastHit || in.targetShielded || in.targetHealth > in.leastHit)
        return false;
    if (!in.selfMaxHealth || in.selfHealth * 2 <= in.selfMaxHealth)
        return false;
    return in.selfHealth > in.selfMaxHealth * in.backlashPct / 100;
}

}  // namespace TortoiseBots
