// #1265: whether a recalled member walks back before its next cast (RunRecallPolicy.h).
#include "../ai/playerbot/policy/combat/RunRecallPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; std::exit(1); } } while (0)

int main()
{
    ai::RunRecallFacts f;
    f.keyOn = true;
    f.recalled = true;
    f.hasAttacker = true;
    f.backYd = 8.0f;
    f.fromPointYd = 14.6f; // the t4b mage
    CHECK(ai::RunRecallWalksFirst(f));

    auto without = [&](auto change) { ai::RunRecallFacts g = f; change(g); return ai::RunRecallWalksFirst(g); };
    CHECK(!without([](ai::RunRecallFacts& g) { g.keyOn = false; }));
    CHECK(!without([](ai::RunRecallFacts& g) { g.recalled = false; }));
    CHECK(!without([](ai::RunRecallFacts& g) { g.hasAttacker = false; }));
    CHECK(!without([](ai::RunRecallFacts& g) { g.casting = true; }));
    CHECK(!without([](ai::RunRecallFacts& g) { g.healNeeded = true; }));
    // At the edge the run reads it as back: no walking out and in again there.
    CHECK(!without([](ai::RunRecallFacts& g) { g.fromPointYd = 8.0f; }));
    CHECK(without([](ai::RunRecallFacts& g) { g.fromPointYd = 8.1f; }));
    return 0;
}
