// Pure tests of the per-turn rules: the bag signature, the action text window and the racial rows.
#include "ai/playerbot/policy/PerTurnPolicy.h"
#include "forever/src/host/TbBagSignaturePure.h"

#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <string_view>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using tbhost::loot::BagPollNeeded;
using tbhost::loot::BagSignature;

static BagSignature Bags(std::initializer_list<std::uint64_t> items)
{
    BagSignature s;
    for (std::uint64_t item : items)
        s.Add(item);
    return s;
}

static void TestBagSignature()
{
    BagSignature const last = Bags({11, 12, 13});
    CHECK(!BagPollNeeded(true, true, false, last, Bags({11, 12, 13})));   // nothing changed: no set
    CHECK(BagPollNeeded(true, true, false, last, Bags({11, 12, 13, 14}))); // added
    CHECK(BagPollNeeded(true, true, false, last, Bags({11, 13})));         // removed
    CHECK(BagPollNeeded(true, true, false, last, Bags({12, 11, 13})));     // moved past another
    CHECK(BagPollNeeded(true, true, false, last, Bags({11, 12, 99})));     // swapped for another
    CHECK(BagPollNeeded(false, true, false, last, last));                  // the first poll takes the baseline
    CHECK(BagPollNeeded(true, false, false, last, last));                  // a new item still waits for its event
    CHECK(BagPollNeeded(true, true, true, last, last));                    // a host-moved item is pruned by the read
}

static void TestActionText()
{
    CHECK(!ai::ActionTextAskedRecently(false, 0, 100));
    CHECK(ai::ActionTextAskedRecently(true, 1000, 1000));
    CHECK(ai::ActionTextAskedRecently(true, 1000, 60999));
    CHECK(!ai::ActionTextAskedRecently(true, 1000, 61000));
    CHECK(ai::ActionTextAskedRecently(true, 0xFFFFFF00u, 100u)); // the clock wrapped
}

static void TestRacialRows()
{
    std::vector<std::string_view> const rows = {"melee medium aoe", "war stomp", "cannibalize", "perception", "rooted",
        "will of the forsaken", "generic boost", "stoneform", "mana tap", "arcane torrent"};
    auto const count = [&rows](std::uint8_t race)
    {
        int n = 0;
        for (std::string_view row : rows)
            n += ai::RacialRowApplies(race, row) ? 1 : 0;
        return n;
    };
    // Rows per turn: 10 before for every race.
    CHECK(count(1) == 1 && count(2) == 1 && count(3) == 1 && count(4) == 0 && count(5) == 2);
    CHECK(count(6) == 2 && count(7) == 1 && count(8) == 1 && count(10) == 2 && count(11) == 0);
    CHECK(count(0) == 10 && count(9) == 10 && count(22) == 10); // unknown: all
    CHECK(ai::RacialRowApplies(5, "will of the forsaken") && !ai::RacialRowApplies(1, "cannibalize"));
}

int main()
{
    TestBagSignature();
    TestActionText();
    TestRacialRows();
    std::cout << "test_per_turn_policy: ok\n";
    return 0;
}
