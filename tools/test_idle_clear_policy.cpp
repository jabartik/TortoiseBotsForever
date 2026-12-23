// TortoiseBots.Run.HoldClearOfIdle: after a stand pull's hold lets the tank go, a chase does not end inside an idle pack's range.
#include "../runtime/IdleClearPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; std::exit(1); } } while (0)

int main()
{
    using Point = ai::StandPullWalkPoint;
    // A pack 30 yd east of the fight with a 15 yd waking range (17 with the slack).
    std::vector<ai::StandPullIdlePack> const packs{ ai::StandPullIdlePack{30.0f, 0.0f, 15.0f, 0.0f} };
    auto const seen = [](ai::StandPullIdlePack const&) { return true; };
    auto const walled = [](ai::StandPullIdlePack const&) { return false; };
    auto const held = [&](Point from, Point target, bool hurtsHealer, bool ordered)
    { return ai::IdleClearEndHeld(ai::IdleClearWalkEnd(from, target, 5.0f), packs, hurtsHealer, ordered, seen); };

    for (auto const& shape : { std::vector<int>{5, 1, 1}, std::vector<int>{40, 4, 10} })
    {
        int const size = shape[0], tanks = shape[1], healers = shape[2];
        int holds = 0;
        for (int i = 0; i < size; ++i)
        {
            bool const tank = i < tanks, healer = i >= tanks && i < tanks + healers;
            bool const ranged = healer || (!tank && i % 2 == 0);
            holds += ai::IdleClearHolds(tank, ranged, healer) ? 1 : 0;
            Point const at{0.0f, float(i % 5) - 2.0f, 0.0f};
            CHECK(held(at, Point{25.0f, 0.0f, 0.0f}, false, false));
            CHECK(!held(at, Point{14.0f, 0.0f, 0.0f}, false, false));
            CHECK(!held(at, Point{60.0f, 0.0f, 0.0f}, false, false));   // the line crosses the range, the chase ends beyond it
            CHECK(!held(at, Point{25.0f, 0.0f, 0.0f}, true, false));    // the target hurts a healer: the healer first
            CHECK(!held(at, Point{25.0f, 0.0f, 0.0f}, false, true));    // the player ordered it
            // Standing inside already: a chase deeper in is held, one out of the range is not.
            CHECK(held(Point{15.0f, 0.0f, 0.0f}, Point{30.0f, 0.0f, 0.0f}, false, false));
            CHECK(!held(Point{15.0f, 0.0f, 0.0f}, at, false, false));
        }
        CHECK(!ai::IdleClearHolds(false, true, false) && !ai::IdleClearHolds(false, false, true));
        CHECK(holds < size - healers);                                  // the ranged damage dealers are not held
        CHECK(holds >= tanks);

        // The last enemy shoots from inside the range and nobody can reach it: after 6 s of falling health the rule is off.
        ai::IdleClearStall stall;
        std::uint64_t health = std::uint64_t(size) * 3000;
        std::uint32_t now = 1000;
        for (; now < 1000 + ai::kIdleClearStallMs; now += 500)
        {
            CHECK(!ai::IdleClearStallTick(stall, false, health, now));
            health -= 100;
        }
        CHECK(ai::IdleClearStallTick(stall, false, health, now));
        CHECK(ai::IdleClearStallTick(stall, true, health + 500, now + 60000)); // off for the rest of the fight
    }

    // Behind a wall: a pack that does not see the place holds nothing.
    CHECK(!ai::IdleClearEndHeld(Point{20.0f, 0.0f, 0.0f}, packs, false, false, walled));
    // The slack and the height.
    CHECK(ai::IdleClearEndHeld(Point{14.0f, 0.0f, 0.0f}, packs, false, false, seen));
    CHECK(!ai::IdleClearEndHeld(Point{12.0f, 0.0f, 0.0f}, packs, false, false, seen));
    CHECK(!ai::IdleClearEndHeld(Point{30.0f, 0.0f, 20.0f}, packs, false, false, seen));

    // No damage, somebody in reach now and then, or a gap in the holds: the rule stays on.
    ai::IdleClearStall calm, reached, gap;
    for (std::uint32_t i = 0; i < 40; ++i)
    {
        std::uint32_t const now = 1000 + i * 500;
        CHECK(!ai::IdleClearStallTick(calm, false, 5000, now));
        CHECK(!ai::IdleClearStallTick(reached, i % 8 == 0, 5000 - i, now));
        CHECK(!ai::IdleClearStallTick(gap, false, 5000 - i, 1000 + i * (ai::kIdleClearGapMs + 1)));
    }
    return 0;
}
