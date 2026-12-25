// Standalone check for runtime/policy/class/RogueStealthPolicy.h:
//   g++ -std=c++17 -Wall -Wextra -I. tools/test_rogue_stealth_policy.cpp -o /tmp/t && /tmp/t
#include "../runtime/policy/class/RogueStealthPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace TortoiseBots;

int main()
{
    // The benchmark's scene: the rogue's own fight is over, the next mob attacks the healer. No Stealth.
    CHECK(!AutoStealthAllowed(false, true));
    CHECK(!AutoStealthAllowed(true, false));
    CHECK(AutoStealthAllowed(false, false)); // a quiet approach still stealths

    // Stealthed when the party fight starts: openers first, then out of Stealth.
    CHECK(!LeaveStealthForPartyFight(true, true, 0));
    CHECK(!LeaveStealthForPartyFight(true, true, 1499));
    CHECK(LeaveStealthForPartyFight(true, true, 1500));
    CHECK(LeaveStealthForPartyFight(true, true, 60000));
    CHECK(!LeaveStealthForPartyFight(true, false, 60000)); // nobody attacked
    CHECK(!LeaveStealthForPartyFight(false, true, 60000)); // a player's order is obeyed
    // Within three seconds: one check a second sees the fight and then the window.
    CHECK(kRogueStealthPartyFightMs <= 2000);

    std::cout << "rogue stealth policy tests passed\n";
    return 0;
}
