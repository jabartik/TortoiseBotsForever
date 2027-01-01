// Standalone pure unit tests for ai/playerbot/policy/world/HumanLikePolicy.h.
//   g++ -std=c++17 -O1 -Wall -Wextra -I. tools/test_human_like_policy.cpp -o /tmp/test_human_like_policy && /tmp/test_human_like_policy
#include "ai/playerbot/policy/world/HumanLikePolicy.h"

#include <cstdint>
#include <cstdio>

namespace H = ai::humanlike;

static int g_checks = 0;
static int g_failures = 0;

static void Check(bool ok, char const* what, int line)
{
    ++g_checks;
    if (!ok)
    {
        ++g_failures;
        std::printf("FAIL line %d: %s\n", line, what);
    }
}

#define CHECK(cond) Check((cond), #cond, __LINE__)

int main()
{
    std::uint64_t const guid = 42;
    H::Pace const pace = H::kFollow;

    for (std::uint64_t g = 1; g <= 64; ++g)
    {
        std::uint32_t const delay = H::DelayMs(g, pace, 7);
        CHECK(delay >= pace.minMs && delay <= pace.maxMs);
    }

    CHECK(H::DelayMs(guid, pace, 123) == H::DelayMs(guid, pace, 123));
    CHECK(H::DelayMs(guid, pace, 0) != H::DelayMs(guid, pace, 0xffffffffu));
    CHECK(H::DelayMs(guid, H::Pace{99, 700, 700}, 0) == 700);
    CHECK(H::DelayMs(guid, H::Pace{99, 150, 150}, 0) == 150);

    // One bot stays quick and another stays slow: the fixed part dominates the chance part.
    bool quickVsSlow = false;
    for (std::uint64_t quick = 1; quick <= 256 && !quickVsSlow; ++quick)
        for (std::uint64_t slow = 1; slow <= 256; ++slow)
            if (H::DelayMs(quick, pace, 0xffffffffu) < H::DelayMs(slow, pace, 0))
            {
                quickVsSlow = true;
                break;
            }
    CHECK(quickVsSlow);

    // A bot's own character gives it a stable slot skew inside the small open-world spread.
    CHECK(H::SlotAngleSkew(guid) == H::SlotAngleSkew(guid));
    CHECK(H::SlotAngleSkew(guid) != H::SlotAngleSkew(guid + 1));
    for (std::uint64_t g = 1; g <= 64; ++g)
        CHECK(H::SlotAngleSkew(g) >= -H::kSlotSkewRad && H::SlotAngleSkew(g) <= H::kSlotSkewRad);

    // HoldUntil arms once and then releases at the due time.
    std::uint32_t until = 0;
    std::uint32_t const now = 1000;
    CHECK(H::HoldUntil(now, until, guid, H::kMeal, 99));
    CHECK(until > now && until <= now + H::kMeal.maxMs);
    std::uint32_t const armed = until;
    CHECK(H::HoldUntil(now + 50, until, guid, H::kMeal, 99));
    CHECK(until == armed);
    CHECK(!H::HoldUntil(armed, until, guid, H::kMeal, 99));

    std::printf("RESULT: %s test_human_like_policy: %d checks\n", g_failures == 0 ? "PASS" : "FAIL", g_checks);
    return g_failures == 0 ? 0 : 1;
}
