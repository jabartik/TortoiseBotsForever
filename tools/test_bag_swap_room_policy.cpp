// Standalone test for the bag swap room rule (a bag is replaced only when its contents have somewhere to go).
//
//   g++ -std=c++17 -Wall -Wextra -I. tools/test_bag_swap_room_policy.cpp -o /tmp/test_bag_swap_room_policy

#include "ai/playerbot/policy/gear/BagSwapRoomPolicy.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace ai;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

int main()
{
    // An empty bag always swaps.
    CHECK(PlanBagSwap({}, 0, 0).fits);

    // A hunter with full bags: a 6-slot quiver with 6 stacks of arrows against a 12-slot quiver. The swap itself
    // carries all six stacks into the new quiver, nothing has to move first and nothing is left behind.
    BagSwapPlan const bigger = PlanBagSwap(std::vector<bool>(6, true), 12, 0);
    CHECK(bigger.fits);
    CHECK(bigger.moveOut.empty());

    // A smaller new bag: only the stacks past its size move first, and only if they have a free slot.
    BagSwapPlan const smaller = PlanBagSwap(std::vector<bool>(8, true), 6, 2);
    CHECK(smaller.fits);
    CHECK((smaller.moveOut == std::vector<std::size_t>{ 6, 7 }));
    CHECK(!PlanBagSwap(std::vector<bool>(8, true), 6, 1).fits);

    // What the new bag does not take moves first; the rest goes with the swap.
    BagSwapPlan const mixed = PlanBagSwap({ true, false, true }, 12, 1);
    CHECK(mixed.fits);
    CHECK((mixed.moveOut == std::vector<std::size_t>{ 1 }));
    CHECK(!PlanBagSwap({ true, false, true }, 12, 0).fits);

    // A new bag that cannot carry anything (it is not empty, or not in the inventory): every stack needs a slot.
    CHECK(PlanBagSwap(std::vector<bool>(3, true), 0, 3).fits);
    CHECK(!PlanBagSwap(std::vector<bool>(3, true), 0, 2).fits);

    // Two stacks and one free slot: the core says yes to each on its own, so the promise is what refuses the second.
    std::vector<std::size_t> chosen;
    auto const yes = [](std::size_t, std::size_t) { return true; };
    CHECK(!ReserveBagSwapSlots(2, 1, yes, chosen));
    CHECK(chosen.empty());
    CHECK(ReserveBagSwapSlots(2, 2, yes, chosen));
    CHECK((chosen == std::vector<std::size_t>{ 0, 1 }));
    // A stack the core refuses everywhere (an open container) refuses the whole swap.
    auto const secondStackStuck = [](std::size_t stack, std::size_t) { return stack != 1; };
    CHECK(!ReserveBagSwapSlots(2, 4, secondStackStuck, chosen));
    // A slot that refuses one stack is left for the next.
    auto const firstSlotPicky = [](std::size_t stack, std::size_t slot) { return slot != 0 || stack == 1; };
    CHECK(ReserveBagSwapSlots(2, 2, firstSlotPicky, chosen));
    CHECK((chosen == std::vector<std::size_t>{ 1, 0 }));
    CHECK(ReserveBagSwapSlots(0, 0, yes, chosen));

    std::printf("test_bag_swap_room_policy: %d checks passed\n", checks);
    return 0;
}
