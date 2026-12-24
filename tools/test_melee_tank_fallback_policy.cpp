// A melee damage dealer whose own target cannot be reached or seen takes the enemy the tank fights after 5 s.
// Pure; ai/playerbot/policy/combat/MeleeTankFallbackPolicy.h.
#include "../ai/playerbot/policy/combat/MeleeTankFallbackPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; std::exit(1); } } while (0)

int main()
{
    ai::MeleeTankFallbackFacts f;
    f.meleeDamageDealer = true;
    f.hasOwnTarget = true;
    f.ownTargetStuck = true;
    f.tankTargetUsable = true;
    f.stuckMs = ai::kMeleeTankFallbackMs;
    CHECK(ai::MeleeTakesTankTarget(f));
    auto without = [&](auto change) { ai::MeleeTankFallbackFacts g = f; change(g); return ai::MeleeTakesTankTarget(g); };
    CHECK(!without([](ai::MeleeTankFallbackFacts& g) { g.meleeDamageDealer = false; }));
    CHECK(!without([](ai::MeleeTankFallbackFacts& g) { g.hasOwnTarget = false; }));
    CHECK(!without([](ai::MeleeTankFallbackFacts& g) { g.ownTargetStuck = false; }));
    CHECK(!without([](ai::MeleeTankFallbackFacts& g) { g.tankTargetUsable = false; }));
    CHECK(!without([](ai::MeleeTankFallbackFacts& g) { g.tankTargetIsOwn = true; }));
    CHECK(!without([](ai::MeleeTankFallbackFacts& g) { g.stuckMs = ai::kMeleeTankFallbackMs - 1; }));
    f.stuckMs = ai::kMeleeTankFallbackMs + 5000;
    CHECK(ai::MeleeTakesTankTarget(f));
    return 0;
}
