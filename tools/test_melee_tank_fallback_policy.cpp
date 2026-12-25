// A melee damage dealer whose own target cannot be reached or seen takes the enemy the tank fights after 5 s, only
// when that enemy is allowed by every present filter. Pure; ai/playerbot/policy/combat/MeleeTankFallbackPolicy.h.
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
    f.tankTargetAllowed = true;
    f.stuckMs = ai::kMeleeTankFallbackMs;
    CHECK(ai::MeleeTakesTankTarget(f));
    auto without = [&](auto change) { ai::MeleeTankFallbackFacts g = f; change(g); return ai::MeleeTakesTankTarget(g); };
    CHECK(!without([](ai::MeleeTankFallbackFacts& g) { g.meleeDamageDealer = false; }));
    CHECK(!without([](ai::MeleeTankFallbackFacts& g) { g.hasOwnTarget = false; }));
    CHECK(!without([](ai::MeleeTankFallbackFacts& g) { g.ownTargetStuck = false; }));
    CHECK(!without([](ai::MeleeTankFallbackFacts& g) { g.tankTargetUsable = false; }));
    // Every filter must allow it: a refused tank enemy (CC/sheep, hold_kill, wakes-pack, runner, linked hold) is never taken.
    CHECK(!without([](ai::MeleeTankFallbackFacts& g) { g.tankTargetAllowed = false; }));
    CHECK(!without([](ai::MeleeTankFallbackFacts& g) { g.tankTargetIsOwn = true; }));
    CHECK(!without([](ai::MeleeTankFallbackFacts& g) { g.stuckMs = ai::kMeleeTankFallbackMs - 1; }));
    // An idle-pack hold keeps ownTargetStuck true from the first tick (no bounded release that resets the clock): at 5 s it fires.
    f.stuckMs = ai::kMeleeTankFallbackMs + 5000;
    CHECK(ai::MeleeTakesTankTarget(f));
    return 0;
}
