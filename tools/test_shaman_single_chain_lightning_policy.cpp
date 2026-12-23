#include "../ai/playerbot/policy/class/ShamanChainLightningPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::ShamanSingleChainLightningAllows;

int main()
{
    // One enemy, more than half mana.
    CHECK(ShamanSingleChainLightningAllows(1, 100));
    CHECK(ShamanSingleChainLightningAllows(1, 51));
    CHECK(ShamanSingleChainLightningAllows(0, 80));

    // Half mana or less.
    CHECK(!ShamanSingleChainLightningAllows(1, 50));
    CHECK(!ShamanSingleChainLightningAllows(1, 10));

    // A second enemy: the area row's business.
    CHECK(!ShamanSingleChainLightningAllows(2, 100));

    std::cout << "All shaman single-target chain lightning policy checks PASSED!\n";
    return 0;
}
