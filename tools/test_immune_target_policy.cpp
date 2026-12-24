#include "../ai/playerbot/policy/combat/ImmuneTargetPolicy.h"

#include <cstdio>
#include <cstdlib>
#include <map>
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

    f.immuneToAll = true;     f.otherTarget = true;
    f.tankOnHim = true;       CHECK(!LeaveImmuneTarget(f));        // the tank keeps the one attacking him
    f.runOrder = true;        CHECK(LeaveImmuneTarget(f));         // the run ordered him onto it: not pinned
    f.runOrder = false;
    f.tankOnHim = false;      CHECK(LeaveImmuneTarget(f));

    // The real list code: unit 1 free, 2 immune, 3 feared, 4 sheep, 5 stunned, 9 not valid.
    std::map<int, StripKind> const kinds{{1, StripKind::Free}, {2, StripKind::ImmuneToAll}, {3, StripKind::Feared},
        {4, StripKind::Breakable}, {5, StripKind::Rooted}, {9, StripKind::Refused}};
    auto const strip = [&kinds](std::vector<int> list, bool getOne = false)
    {
        StripTargets(list, getOne, [&kinds](int unit) { return kinds.at(unit); });
        return list;
    };
    using L = std::vector<int>;
    CHECK(strip({2, 1, 9}) == L{1});                                // the immune unit is left while another can be hurt
    CHECK(strip({2}) == L{2});                                      // the only enemy stays the target
    CHECK(strip({2, 5}) == L{5});                                   // a stunned add can be hurt
    CHECK(strip({3, 2}) == L{2});                                   // a feared add is no reason to chase it
    CHECK(strip({3, 4}) == L{3});                                   // no immune unit: the feared one, as before
    CHECK((strip({3, 5}) == L{5, 3}));
    CHECK(strip({4, 2}) == L{2});                                   // never break a sheep while the immune unit stands
    CHECK(strip({4}) == L{4});
    CHECK(strip({9}).empty());
    CHECK(strip({2, 1}, true) == L{1});                             // getOne: a free unit
    CHECK(strip({2}, true) == L{2});

    std::printf("PASS %d checks\n", checks);
    return 0;
}
