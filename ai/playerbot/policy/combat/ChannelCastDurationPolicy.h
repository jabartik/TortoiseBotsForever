#pragma once

#include <cstdint>

// How long a channeled spell keeps the bot busy. The spell instance carries the channel duration after duration
// modifiers (for example Missile Barrage's shorter Arcane Missiles); the spell info holds the unmodified base.

namespace ai
{
    inline std::int32_t SpellChannelDurationMs(std::int32_t actualChannelMs, std::int32_t baseDurationMs)
    {
        return actualChannelMs > 0 ? actualChannelMs : baseDurationMs;
    }
}
