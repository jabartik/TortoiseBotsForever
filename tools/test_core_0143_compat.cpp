// Unit test for the two-pin enchant-time helper (forever/src/host/TbCore0143Compat.h).
//
// ForeverCore 0.1.43 has Player::GetEnchantmentTimeLeft; 0.1.41.2 does not. The helper must use the live member on a
// type with it, and fall back to the item's saved duration on a type without it. Fake types stand in for both pins, so
// this compiles without any core headers.
//
// Built and run by tools/verify_all.sh.
#include "forever/src/host/TbCore0143Compat.h"

#include <cstdio>

namespace
{
struct FakeItem
{
    std::uint32_t duration = 700;
    std::uint32_t GetEnchantmentDuration(int) const { return duration; }
};

struct WithLiveEnchant
{
    mutable int calls = 0;
    std::uint32_t live = 2500;
    std::uint32_t GetEnchantmentTimeLeft(FakeItem const*, int) const
    {
        ++calls;
        return live;
    }
};

struct WithoutLiveEnchant
{
};
} // namespace

int main()
{
    static_assert(tbhost::core0143::detail::HasGetEnchantmentTimeLeft<WithLiveEnchant, FakeItem, int>::value,
        "a type with the live member must be detected");
    static_assert(!tbhost::core0143::detail::HasGetEnchantmentTimeLeft<WithoutLiveEnchant, FakeItem, int>::value,
        "a type without the live member must not be detected");

    FakeItem item;
    WithLiveEnchant with;
    if (tbhost::core0143::EnchantmentTimeLeftMs(&with, &item, 1) != 2500 || with.calls != 1)
    {
        std::fprintf(stderr, "expected the live enchant time, calls=%d\n", with.calls);
        return 1;
    }

    WithoutLiveEnchant without;
    if (tbhost::core0143::EnchantmentTimeLeftMs(&without, &item, 1) != 700)
    {
        std::fprintf(stderr, "a type without the live member must read the saved duration\n");
        return 1;
    }

    if (tbhost::core0143::EnchantmentTimeLeftMs(&with, static_cast<FakeItem const*>(nullptr), 1) != 0)
    {
        std::fprintf(stderr, "a missing item must read zero\n");
        return 1;
    }

    std::puts("PASS: enchant-time compat helper");
    return 0;
}
