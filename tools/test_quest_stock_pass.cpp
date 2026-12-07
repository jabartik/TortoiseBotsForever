#include "../ai/playerbot/policy/loot/QuestStockPassPolicy.h"

#include <cstdint>
#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

int main()
{
    using ai::QuestStockPass;

    std::cout << "Starting TortoiseBots quest stock pass tests...\n";

    // An empty quest log: no waiting quest needs anything, so no stack's bag total is
    // ever read and every stack is sold whole. The need is read once per item id.
    {
        int needCalls = 0;
        int heldCalls = 0;
        QuestStockPass pass(
            [&](std::uint32_t) { ++needCalls; return 0u; },
            [&](std::uint32_t) { ++heldCalls; return 0u; });

        CHECK(pass.SellCount(false, /*itemId*/100, /*stack*/7) == 7);
        CHECK(pass.SellCount(false, 100, 5) == 5);
        CHECK(pass.SellCount(false, 200, 4) == 4);
        // a sale of an item whose total was never read updates nothing and reads nothing
        pass.RecordSale(200, 4);
        CHECK(pass.SellCount(false, 200, 2) == 2);
        CHECK(needCalls == 2);
        CHECK(heldCalls == 0);
    }
    std::cout << "  [PASS] an empty quest log scans no inventory and sells whole stacks\n";

    // Two stacks of one item, 8 held and a quest needing 5: the first stack sells the
    // 3 above the need, the confirmed sale lowers the total, and the second stack sells
    // nothing. Both totals are read once and reused.
    {
        int needCalls = 0;
        int heldCalls = 0;
        QuestStockPass pass(
            [&](std::uint32_t) { ++needCalls; return 5u; },
            [&](std::uint32_t) { ++heldCalls; return 8u; });

        CHECK(pass.SellCount(false, /*itemId*/300, /*stack*/4) == 3);
        pass.RecordSale(300, 3);
        CHECK(pass.SellCount(false, 300, 4) == 0);
        CHECK(pass.SellCount(false, 300, 4) == 0);
        CHECK(needCalls == 1);
        CHECK(heldCalls == 1);
    }
    std::cout << "  [PASS] one read per item, totals updated after a sale\n";

    // A quest-starting item is never stock, and deciding that reads nothing.
    {
        int needCalls = 0;
        int heldCalls = 0;
        QuestStockPass pass(
            [&](std::uint32_t) { ++needCalls; return 2u; },
            [&](std::uint32_t) { ++heldCalls; return 9u; });

        CHECK(pass.SellCount(/*startsQuest*/true, /*itemId*/400, /*stack*/9) == 0);
        CHECK(needCalls == 0);
        CHECK(heldCalls == 0);
    }
    std::cout << "  [PASS] a quest-starting item is kept without a read\n";

    // A sale that takes fewer copies than asked still lowers the total by what left.
    {
        QuestStockPass pass(
            [](std::uint32_t) { return 4u; },
            [](std::uint32_t) { return 6u; });

        CHECK(pass.SellCount(false, /*itemId*/500, /*stack*/6) == 2);
        pass.RecordSale(500, 1);
        CHECK(pass.SellCount(false, 500, 5) == 1);
    }
    std::cout << "  [PASS] a partial sale lowers the cached total by the copies sold\n";

    std::cout << "All quest stock pass tests passed.\n";
    return 0;
}
