#include "../ai/playerbot/policy/class/ShamanRageOfTheFarseerPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::ShamanRageOfTheFarseerFight;

int main()
{
    // A boss or an enemy player, whatever the numbers say.
    CHECK(ShamanRageOfTheFarseerFight(true, false, 200));
    CHECK(ShamanRageOfTheFarseerFight(false, true, 100));

    // A fight where the enemies weigh at least twice the group.
    CHECK(ShamanRageOfTheFarseerFight(false, false, 50));
    CHECK(ShamanRageOfTheFarseerFight(false, false, 20));

    // Ordinary trash.
    CHECK(!ShamanRageOfTheFarseerFight(false, false, 51));
    CHECK(!ShamanRageOfTheFarseerFight(false, false, 160));

    std::cout << "All Rage of the Farseer policy checks PASSED!\n";
    return 0;
}
