#include "../ai/playerbot/policy/combat/ImmuneTargetPolicy.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    using namespace ai;

    ImmuneTargetFacts f;
    f.immuneToAll = true; f.otherTarget = true;
    CHECK(LeaveImmuneTarget(f));                                    // the Spirit while its helpers live
    f.otherTarget = false;    CHECK(!LeaveImmuneTarget(f));         // nothing else to fight: as before
    f.otherTarget = true;
    f.playerOrder = true;     CHECK(!LeaveImmuneTarget(f));         // a player's order wins
    f.playerOrder = false;
    f.immuneToAll = false;    CHECK(!LeaveImmuneTarget(f));         // one school only, or the immunity ended

    std::vector<int> const none, rooted{1}, immune{2}, sheep{3};
    CHECK(FallbackTargets(rooted, immune, sheep) == rooted);        // a stunned add can be hurt, the immune unit not
    CHECK(FallbackTargets(none, immune, sheep) == immune);          // never break a sheep while the immune unit stands
    CHECK(FallbackTargets(none, immune, none) == immune);           // the only enemy stays the target
    CHECK(FallbackTargets(none, none, sheep) == sheep);
    CHECK(FallbackTargets(none, none, none).empty());

    std::printf("PASS %d checks\n", checks);
    return 0;
}
