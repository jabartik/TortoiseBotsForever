// TortoiseBots.Run.HoldClearOfIdle: after a stand pull's hold lets the tank go, the stand's fight stays clear of idle packs.
#include "../runtime/IdleClearPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; std::exit(1); } } while (0)

namespace
{
using Point = ai::StandPullWalkPoint;

struct Member
{
    bool tank = false;
    bool healer = false;
    Point at;
};

std::vector<Member> Party(int size, int tanks, int healers)
{
    std::vector<Member> party(size);
    for (int i = 0; i < size; ++i)
    {
        party[i].tank = i < tanks;
        party[i].healer = i >= tanks && i < tanks + healers;
        party[i].at = Point{0.0f, float(i % 5) - 2.0f, 0.0f};
    }
    return party;
}
}

int main()
{
    // A pack 30 yd east of the fight with a 15 yd waking range (17 with the slack).
    std::vector<ai::StandPullIdlePack> const packs{ ai::StandPullIdlePack{30.0f, 0.0f, 15.0f, 0.0f} };

    for (auto const& shape : { std::vector<int>{5, 1, 1}, std::vector<int>{40, 4, 10} })
    {
        std::vector<Member> const party = Party(shape[0], shape[1], shape[2]);
        for (Member const& m : party)
        {
            // Every member, every tank for himself: a walk into the range is held, one that stays outside or leaves is not.
            std::vector<Point> const in{m.at, Point{20.0f, 0.0f, 0.0f}};
            std::vector<Point> const clear{m.at, Point{8.0f, 0.0f, 0.0f}};
            std::vector<Point> const across{m.at, Point{60.0f, 0.0f, 0.0f}}; // both ends outside, the line through it
            CHECK(ai::IdleClearRouteHeld(in, packs, false, false));
            CHECK(ai::IdleClearRouteHeld(across, packs, false, false));
            CHECK(!ai::IdleClearRouteHeld(clear, packs, false, false));
            CHECK(!ai::IdleClearRouteHeld(in, packs, true, false));  // the target hurts a healer: the healer first
            CHECK(!ai::IdleClearRouteHeld(in, packs, false, true));  // the player ordered it
            CHECK(!ai::IdleClearRouteHeld(in, {}, false, false));
            // Already inside: out and further in are both his own business, the call-back takes him out.
            CHECK(!ai::IdleClearRouteHeld({Point{20.0f, 0.0f, 0.0f}, m.at}, packs, false, false));
            CHECK(!ai::IdleClearRouteHeld({Point{20.0f, 0.0f, 0.0f}, Point{25.0f, 0.0f, 0.0f}}, packs, false, false));
        }

        // The call-back: of the members standing inside, everybody is walked out but a caster mid-cast and a healer with a
        // critical patient; a second walk waits 5 s.
        int called = 0, expected = 0;
        for (std::size_t i = 0; i < party.size(); ++i)
        {
            ai::IdleClearCall call;
            call.inside = !ai::IdleClearSpotSafe(Point{20.0f, 0.0f, 0.0f}, packs);
            call.healer = party[i].healer;
            call.criticalPatient = true;
            call.casting = i + 1 == party.size();
            called += ai::IdleClearCallsBack(call) ? 1 : 0;
            expected += (!call.healer && !call.casting) ? 1 : 0;
        }
        CHECK(called == expected);
        CHECK(called == shape[0] - shape[2] - 1);
    }

    ai::IdleClearCall call;
    call.inside = true;
    call.healer = true;
    CHECK(ai::IdleClearCallsBack(call)); // a healer with nobody critical walks out too
    auto without = [&](auto change) { ai::IdleClearCall c = call; change(c); return ai::IdleClearCallsBack(c); };
    CHECK(!without([](ai::IdleClearCall& c) { c.inside = false; }));
    CHECK(!without([](ai::IdleClearCall& c) { c.hurtsHealer = true; }));
    CHECK(!without([](ai::IdleClearCall& c) { c.playerOrdered = true; }));
    CHECK(!without([](ai::IdleClearCall& c) { c.called = true; c.sinceCallMs = ai::kIdleClearCallMs - 1; }));
    CHECK(without([](ai::IdleClearCall& c) { c.called = true; c.sinceCallMs = ai::kIdleClearCallMs; }));

    // The slack: 16 yd from a 15 yd range is no safe spot, 18 yd is.
    CHECK(!ai::IdleClearSpotSafe(Point{14.0f, 0.0f, 0.0f}, packs));
    CHECK(ai::IdleClearSpotSafe(Point{12.0f, 0.0f, 0.0f}, packs));
    // Height counts, as in the core's own reach.
    CHECK(ai::IdleClearSpotSafe(Point{30.0f, 0.0f, 20.0f}, packs));

    // A ranged member's walk ends a spell range short of its target: from 0 to a target at 40 yd with 30 yd range it stops
    // at 10 yd, outside; a melee walk at the same target goes into the range.
    Point const from{0.0f, 0.0f, 0.0f}, target{40.0f, 0.0f, 0.0f};
    CHECK(!ai::IdleClearRouteHeld({from, ai::IdleClearWalkEnd(from, target, 30.0f)}, packs, false, false));
    CHECK(ai::IdleClearRouteHeld({from, ai::IdleClearWalkEnd(from, target, 5.0f)}, packs, false, false));
    CHECK(ai::IdleClearWalkEnd(from, target, 50.0f).x == 0.0f);
    return 0;
}
