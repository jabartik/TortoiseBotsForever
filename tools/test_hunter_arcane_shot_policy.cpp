#include "../ai/playerbot/policy/class/HunterArcaneShotPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::HunterArcaneShotManaAllows;

int main()
{
    // Without Aimed Shot Arcane Shot is the hunter's only instant shot: no floor.
    CHECK(HunterArcaneShotManaAllows(false, 0, 15));
    CHECK(HunterArcaneShotManaAllows(false, 5, 15));

    // With Aimed Shot it fires on cooldown while mana is at or above the low-mana line.
    CHECK(HunterArcaneShotManaAllows(true, 100, 15));
    CHECK(HunterArcaneShotManaAllows(true, 15, 15));
    CHECK(!HunterArcaneShotManaAllows(true, 14, 15));
    CHECK(!HunterArcaneShotManaAllows(true, 0, 15));
    // A configured low-mana line moves the floor with it.
    CHECK(HunterArcaneShotManaAllows(true, 30, 25));
    CHECK(!HunterArcaneShotManaAllows(true, 24, 25));

    std::cout << "All hunter arcane shot policy checks PASSED!\n";
    return 0;
}
