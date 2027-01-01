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
    CHECK(HunterArcaneShotManaAllows(false, 0, 15, false, false));
    CHECK(HunterArcaneShotManaAllows(false, 5, 15, false, true));

    CHECK(HunterArcaneShotManaAllows(true, 81, 15, false, false));
    CHECK(!HunterArcaneShotManaAllows(true, 80, 15, false, false));
    CHECK(HunterArcaneShotManaAllows(true, 40, 15, false, true));
    CHECK(!HunterArcaneShotManaAllows(true, 39, 15, false, true));

    // Survival uses the configured floor in either movement state.
    CHECK(HunterArcaneShotManaAllows(true, 15, 15, true, false));
    CHECK(!HunterArcaneShotManaAllows(true, 14, 15, true, false));
    CHECK(HunterArcaneShotManaAllows(true, 25, 25, true, true));
    CHECK(!HunterArcaneShotManaAllows(true, 24, 25, true, true));
    CHECK(!HunterArcaneShotManaAllows(false, 14, 15, true, false));

    std::cout << "All hunter arcane shot policy checks PASSED!\n";
    return 0;
}
