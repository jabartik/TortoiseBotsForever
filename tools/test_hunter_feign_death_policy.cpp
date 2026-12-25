// Standalone check for runtime/policy/class/HunterFeignDeathPolicy.h:
//   g++ -std=c++17 -Wall -Wextra tools/test_hunter_feign_death_policy.cpp -o /tmp/test_hunter_fd && /tmp/test_hunter_fd
#include "../runtime/policy/class/HunterFeignDeathPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace TortoiseBots;

namespace
{
// An entry of a threat list: the hunter himself, a living group member or pet, and so on.
FeignThreatEntry Self() { return {true, true, true, true, false}; }
FeignThreatEntry Mate() { return {false, true, true, true, false}; } // a member, or a pet of one or of the hunter
FeignThreatEntry Dead() { return {false, true, false, true, false}; }
FeignThreatEntry Offline() { return {false, true, true, false, false}; }
FeignThreatEntry Feigning() { return {false, true, true, true, true}; }
FeignThreatEntry Stranger() { return {false, false, true, true, false}; }

bool Allowed(std::vector<std::vector<FeignThreatEntry>> const& enemies)
{
    std::vector<uint32_t> holders;
    for (auto const& list : enemies)
        holders.push_back(HunterFeignHolders(list));
    return HunterFeignDeathAllowed(holders);
}
}

int main()
{
    // The last living hunter with a boss: nobody else on the list, or only the dead and those who cannot hold it.
    CHECK(!Allowed({{Self()}}));
    CHECK(!Allowed({{Self(), Dead(), Dead()}}));
    CHECK(!Allowed({{Self(), Offline(), Feigning(), Stranger()}}));
    // Hunter plus tank.
    CHECK(Allowed({{Self(), Mate()}}));
    // Hunter plus his pet only: the pet stays on the list and keeps the fight.
    CHECK(Allowed({{Mate(), Self()}}));
    // A training dummy (no victim): the list alone decides.
    CHECK(!Allowed({{Self()}}));
    // Every enemy needs a holder, not only one of them.
    CHECK(!Allowed({{Self(), Mate()}, {Self()}}));
    // 5 members (1 tank, 1 healer): all on the boss, then only the hunter left on an add.
    std::vector<FeignThreatEntry> const five{Self(), Mate(), Mate(), Mate(), Mate()};
    CHECK(HunterFeignHolders(five) == 4);
    CHECK(Allowed({five}));
    CHECK(!Allowed({five, {Self(), Dead()}}));
    // 40 members (4 tanks, 10 healers): one living tank is enough, a wiped raid is not.
    std::vector<FeignThreatEntry> forty{Self()};
    for (int i = 0; i < 39; ++i)
        forty.push_back(Dead());
    CHECK(!Allowed({forty}));
    forty[1] = Mate();
    CHECK(Allowed({forty}));

    // Nothing on the hunter (threat climbing on a mob the tank holds): as before.
    CHECK(HunterFeignDeathAllowed({}));
    // A mob on the hunter with the tank (and others) on its threat list: it turns to them.
    CHECK(HunterFeignDeathAllowed({3}));
    CHECK(HunterFeignDeathAllowed({1, 4}));
    // Uldaman 19z12, Keepers attempt 1: the fourth keeper woke onto the hunter,
    // nobody else on its threat list. Feigning would make it evade (FAIL).
    CHECK(!HunterFeignDeathAllowed({0}));
    // One such mob among several is enough to hold the feign back.
    CHECK(!HunterFeignDeathAllowed({2, 0, 5}));
    std::cout << "test_hunter_feign_death_policy: ok\n";
    return 0;
}
