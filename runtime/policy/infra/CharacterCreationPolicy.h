#pragma once

#include <chrono>

namespace TortoiseBots::creation
{
using Clock = std::chrono::steady_clock;
inline constexpr char kStopping[] = "the server is stopping";

constexpr char const* Refusal(bool stopping)
{
    return stopping ? kStopping : nullptr;
}

constexpr Clock::time_point SaveDeadline(Clock::time_point now)
{
    return now + std::chrono::seconds(5);
}

constexpr bool MayWaitForSave(Clock::time_point now, Clock::time_point deadline)
{
    return now < deadline;
}
} // namespace TortoiseBots::creation
