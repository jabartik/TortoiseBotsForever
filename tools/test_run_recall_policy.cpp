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
    // No distance of its own: the run ends the recall when the member is back (Dire Maul North: a mage 4.4 yd off walks).
    CHECK(ai::RunRecallWalksFirst(f));

    auto without = [&](auto change) { ai::RunRecallFacts g = f; change(g); return ai::RunRecallWalksFirst(g); };
    CHECK(!without([](ai::RunRecallFacts& g) { g.keyOn = false; }));
    CHECK(!without([](ai::RunRecallFacts& g) { g.recalled = false; }));
    CHECK(!without([](ai::RunRecallFacts& g) { g.hasAttacker = false; }));
    CHECK(!without([](ai::RunRecallFacts& g) { g.casting = true; }));
    CHECK(!without([](ai::RunRecallFacts& g) { g.healNeeded = true; }));
    return 0;
}
