#pragma once

#include <atomic>
#include <cstdint>
#include <limits>
#include <optional>

namespace TortoiseBots::charrows
{
void WarnUnsupportedSavedKey();

inline std::optional<std::uint32_t> SavedKey(std::uint64_t guid)
{
    if (guid <= std::numeric_limits<std::uint32_t>::max())
        return static_cast<std::uint32_t>(guid);
    static std::atomic<bool> warned{false};
    if (!warned.exchange(true))
        WarnUnsupportedSavedKey();
    return std::nullopt;
}
}
