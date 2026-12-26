#pragma once

#include <chrono>

namespace TortoiseBots::creation
{
using Clock = std::chrono::steady_clock;

constexpr char const* Refusal(bool stopping)
{
    return stopping ? "the server is stopping" : nullptr;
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
