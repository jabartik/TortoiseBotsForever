// Standalone check for ai/playerbot/HunterHawkPolicy.h:
//   g++ -std=c++17 -Wall -Wextra tools/test_hunter_summon_hawk_policy.cpp -o /tmp/test_hunter_summon_hawk && /tmp/test_hunter_summon_hawk
#include "../ai/playerbot/HunterHawkPolicy.h"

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
    // Off (the shipped default): the ranks, the talent and every spell they trigger are held.
    for (std::uint32_t spell : { 1293241u, 1293525u, 1293526u, 1293527u, 1312639u, 1293248u, 1312637u })
    {
        CHECK(ai::HunterHawkHeld(spell, false));
        CHECK(!ai::HunterHawkHeld(spell, true));
    }
    // Every other hunter spell is left alone.
    for (std::uint32_t spell : { 0u, 3044u, 19577u, 34026u, 13165u })
    {
        CHECK(!ai::HunterHawkHeld(spell, false));
        CHECK(!ai::HunterHawkHeld(spell, true));
    }
    std::cout << "hunter summon hawk: PASS\n";
    return 0;
}
