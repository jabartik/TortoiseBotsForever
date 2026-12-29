#pragma once

#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <optional>

namespace TortoiseBots::botlogin
{
constexpr bool Complete(std::optional<std::uint64_t> count, bool hasRows)
{
    return count && (*count == 0 || hasRows);
}

struct Retry
{
    unsigned seconds;
    bool notify;
};

constexpr Retry AfterFailure(unsigned& failures)
{
    constexpr unsigned delays[] = { 30, 60, 120, 300 };
    if (failures < std::size(delays))
        ++failures;
    return { delays[failures - 1], failures == 3 };
}

static_assert(Complete(0, false));
static_assert(Complete(0, true));
static_assert(Complete(3, true));
static_assert(!Complete(3, false));
static_assert(!Complete(std::nullopt, false));
static_assert(!Complete(std::nullopt, true));
static_assert([] {
    unsigned failures = 0;
    for (unsigned seconds : { 30u, 60u, 120u, 300u, 300u })
    {
        Retry const retry = AfterFailure(failures);
        if (retry.seconds != seconds || retry.notify != (seconds == 120))
            return false;
    }
    return true;
}());
}
