// Standalone test for the bag swap room rule (a bag is replaced only when its contents fit elsewhere).
//
//   g++ -std=c++17 -Wall -Wextra -I. tools/test_bag_swap_room_policy.cpp -o /tmp/test_bag_swap_room_policy

#include "ai/playerbot/policy/gear/BagSwapRoomPolicy.h"

#include <cstdio>
#include <cstdlib>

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
    CHECK(BagSwapContentsFit(0, 0));

    // Room for every stack: the swap goes ahead.
    CHECK(BagSwapContentsFit(3, 3));
    CHECK(BagSwapContentsFit(3, 10));

    // One stack short: the swap is refused (nothing is destroyed to make it fit).
    CHECK(!BagSwapContentsFit(4, 3));
    CHECK(!BagSwapContentsFit(1, 0));

    // A full quiver of ammunition with a nearly full set of bags: refused.
    CHECK(!BagSwapContentsFit(6, 2));

    std::printf("test_bag_swap_room_policy: %d checks passed\n", checks);
    return 0;
}
