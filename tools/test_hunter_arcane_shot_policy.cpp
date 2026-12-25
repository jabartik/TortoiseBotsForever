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
    // Without Aimed Shot Arcane Shot is the hunter's only instant shot: no floor, moving or not.
    CHECK(HunterArcaneShotManaAllows(false, 0, false));
    CHECK(HunterArcaneShotManaAllows(false, 5, true));

    // With Aimed Shot, standing: only with mana to spare.
    CHECK(HunterArcaneShotManaAllows(true, 100, false));
    CHECK(HunterArcaneShotManaAllows(true, 81, false));
    CHECK(!HunterArcaneShotManaAllows(true, 80, false));
    CHECK(!HunterArcaneShotManaAllows(true, 60, false));

    // Must not change: the moving hunter's instant shot keeps the 40 % floor.
    CHECK(HunterArcaneShotManaAllows(true, 60, true));
    CHECK(HunterArcaneShotManaAllows(true, 40, true));
    CHECK(!HunterArcaneShotManaAllows(true, 39, true));
    CHECK(!HunterArcaneShotManaAllows(true, 20, true));

    std::cout << "All hunter arcane shot policy checks PASSED!\n";
    return 0;
}
