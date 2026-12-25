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
    // Without Aimed Shot Arcane Shot is the hunter's only shot: no floor.
    CHECK(HunterArcaneShotManaAllows(false, 0));
    CHECK(HunterArcaneShotManaAllows(false, 5));

    // With Aimed Shot: 40 % everywhere, leaving the rest for Aimed Shot.
    CHECK(HunterArcaneShotManaAllows(true, 100));
    CHECK(HunterArcaneShotManaAllows(true, 40));
    CHECK(!HunterArcaneShotManaAllows(true, 39));
    CHECK(!HunterArcaneShotManaAllows(true, 20));

    std::cout << "All hunter arcane shot policy checks PASSED!\n";
    return 0;
}
