// Behavioural check of forever/src/host/TbSaleMoney.h against
// forever/tools/sale_money_fakes: a gold-cheat bot whose balance is above
// UINT32_MAX keeps every copper when a partial sale succeeds.
// Build & run from repo root:
//   g++ -std=c++17 -O1 -Wall -Wextra -I forever/tools/sale_money_fakes -I forever/src -I .
//       forever/tools/test_sale_money.cpp -o /tmp/test_sale_money && /tmp/test_sale_money

#include "Player.h"
#include "host/TbSaleMoney.h"

#include <cstdint>
#include <cstdio>

namespace
{
int g_failures = 0;
#define CHECK(cond)                                                                 \
    do                                                                              \
    {                                                                               \
        if (!(cond))                                                                \
        {                                                                           \
            ++g_failures;                                                           \
            std::printf("FAIL: %s (line %d)\n", #cond, __LINE__);                   \
        }                                                                           \
    } while (0)

// A cheat-funded purse above the 32-bit boundary, plus some copper.
std::uint64_t const kAboveUint32Max = (std::uint64_t(1) << 32) + 5000;
} // namespace

int main()
{
    // A partial sale of a quest stack: 3 of its 5 copies leave and pay 75 copper.
    // The balance must come back exactly, high bits included.
    {
        Player bot;
        bot.money = kAboveUint32Max;
        std::uint32_t stack = 5;
        std::uint64_t const before = bot.money;

        bool const sold = tbhost::town::SellKeepingBalance(&bot, /*keepBalance*/true, [&]
        {
            stack -= 3;
            bot.money += 75;
            return true;
        });

        CHECK(sold);
        CHECK(stack == 2);
        CHECK(bot.money == before);
    }

    // Without the cheat the proceeds stay.
    {
        Player bot;
        bot.money = kAboveUint32Max;
        bool const sold = tbhost::town::SellKeepingBalance(&bot, /*keepBalance*/false, [&]
        {
            bot.money += 75;
            return true;
        });

        CHECK(sold);
        CHECK(bot.money == kAboveUint32Max + 75);
    }

    // A refused sale changes neither the stack nor the balance, cheat or not.
    {
        Player bot;
        bot.money = kAboveUint32Max;
        std::uint32_t stack = 5;
        bool const sold = tbhost::town::SellKeepingBalance(&bot, /*keepBalance*/true, [&]
        {
            return false;
        });

        CHECK(!sold);
        CHECK(stack == 5);
        CHECK(bot.money == kAboveUint32Max);
    }

    if (g_failures)
    {
        std::printf("%d sale money checks failed\n", g_failures);
        return 1;
    }

    std::printf("All sale money tests passed.\n");
    return 0;
}
