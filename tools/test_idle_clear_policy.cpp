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

    // Scholomance, 184 s. The healer's recorded position stands in for the player, who has no trace row.
    Point const player{230.6f, 47.0f, 115.7f};
    Point const tank{231.6f, 39.7f, 115.7f}, runner{229.6f, 17.8f, 115.8f};
    auto const fromPlayer = [&](Point p) {
        return ai::StandPullLeashDistance(player.x, player.y, player.z, p.x, p.y, p.z);
    };
    auto const end = ai::IdleClearWalkEnd(tank, runner, 5.0f);
    CHECK(ai::PlayerChaseChecksPacks(fromPlayer(tank), fromPlayer(end)));
    CHECK(ai::PlayerChaseHoldsRunner(false, true, fromPlayer(runner), fromPlayer(end)));
    CHECK(!ai::PlayerChaseHoldsRunner(false, false, fromPlayer(runner), fromPlayer(end)));
    // The tank reaches the far end at 193 s. A walk back toward the player is allowed.
    Point const farTank{229.5f, 14.3f, 115.7f};
    CHECK(!ai::PlayerChaseChecksPacks(fromPlayer(farTank), fromPlayer(end)));
    CHECK(ai::PlayerChaseHoldsRunner(true, false, 15.1f, 10.0f));
    CHECK(!ai::PlayerChaseHoldsRunner(true, false, 15.0f, 10.0f));
    CHECK(!ai::PlayerChaseChecksPacks(8.0f, 20.0f));
    CHECK(!ai::PlayerChaseChecksPacks(25.0f, 25.0f));
    CHECK(!ai::PlayerChaseHoldsRunner(false, true, 25.0f, 20.0f));

    using Victim = ai::IdleClearChaseVictim;
    ai::IdleClearChaseMemory chase;
    std::uint64_t const fight = 7, enemy = 101, other = 202;
    auto const stops = [&](Victim victim, bool inMelee, bool ordered, Point end, auto packSees) {
        return ai::IdleClearChaseCanStop(victim, inMelee, ordered) &&
            ai::IdleClearEndHeld(end, packs, false, false, packSees);
    };
    Point const inside{14.0f, 0.0f, 0.0f}, outside{12.0f, 0.0f, 0.0f};
    CHECK(!stops(Victim::Tank, false, false, outside, seen));
    CHECK(!stops(Victim::Tank, false, false, inside, walled));
    CHECK(!stops(Victim::Tank, true, false, inside, seen));
    CHECK(!stops(Victim::Tank, false, true, inside, seen));
    CHECK(!stops(Victim::Party, false, false, inside, seen));
    CHECK(!stops(Victim::Other, false, false, inside, seen));
    CHECK(stops(Victim::None, false, false, inside, seen));
    CHECK(stops(Victim::Tank, false, false, inside, seen));

    CHECK(ai::IdleClearChaseLookDue(chase, 1000));
    CHECK(!ai::IdleClearChaseLookDue(chase, 1499));
    CHECK(ai::IdleClearChaseLookDue(chase, 1500));
    ai::IdleClearChaseStopped(chase, fight, enemy, 1500);
    auto const retry = [&](std::uint64_t target, Victim victim, std::uint32_t now) {
        return ai::IdleClearChaseRetryPending(chase, fight, target, now) ?
            ai::IdleClearChaseRetryFor(victim, false, false) : ai::IdleClearChaseRetry::Normal;
    };
    for (std::uint32_t now = 1500; now < 3500; now += 100)
    {
        // Walking along the edge does not start another chase, even when the end moves out of range.
        CHECK(retry(enemy, Victim::Tank, now) == ai::IdleClearChaseRetry::Hold);
        CHECK(retry(enemy, Victim::Party, now) == ai::IdleClearChaseRetry::Allow);
    }
    CHECK(ai::IdleClearChaseRetryFor(Victim::Other, false, false) == ai::IdleClearChaseRetry::Hold);
    CHECK(ai::IdleClearChaseRetryFor(Victim::Tank, true, false) == ai::IdleClearChaseRetry::Normal);
    CHECK(ai::IdleClearChaseRetryFor(Victim::Tank, false, true) == ai::IdleClearChaseRetry::Normal);
    CHECK(!ai::IdleClearChaseRetryPending(chase, fight + 1, enemy, 1501));
    CHECK(retry(other, Victim::Tank, 1501) == ai::IdleClearChaseRetry::Normal);
    ai::IdleClearChaseStopped(chase, fight, other, 2000);
    CHECK(ai::IdleClearChaseRetryPending(chase, fight, enemy, 3499));
    CHECK(retry(enemy, Victim::Tank, 3500) == ai::IdleClearChaseRetry::Normal);
    CHECK(ai::IdleClearChaseRetryPending(chase, fight, other, 3500));

    // No damage, somebody in reach now and then, or a gap in the holds: the rule stays on.
    ai::IdleClearStall calm, reached, gap;
    for (std::uint32_t i = 0; i < 40; ++i)
    {
        std::uint32_t const now = 1000 + i * 500;
        CHECK(!ai::IdleClearStallTick(calm, false, 5000, now));
        CHECK(!ai::IdleClearStallTick(reached, i % 8 == 0, 5000 - i, now));
        CHECK(!ai::IdleClearStallTick(gap, false, 5000 - i, 1000 + i * (ai::kIdleClearGapMs + 1)));
    }

    // The climb rule: more than 6 yd above or below and a walking route longer than twice the straight line plus 10 yd,
    // for the first 8 s the target is in combat with the party.
    auto const climb = [](bool key, bool ordered, bool hurtsHealer, bool fightsParty, float heightYd, float routeYd,
        float straightYd, std::uint32_t inCombatMs) {
        return ai::IdleClearClimbHeld(key, ordered, hurtsHealer, fightsParty, heightYd, routeYd, straightYd, inCombatMs);
    };
    CHECK(climb(true, false, false, true, 12.0f, 60.0f, 20.0f, 1000));      // floor above, a stair route
    CHECK(climb(true, false, false, true, -12.0f, 60.0f, 20.0f, 1000));     // floor below
    CHECK(!climb(true, false, false, true, 12.0f, 40.0f, 20.0f, 1000));     // a ramp with a short route
    CHECK(!climb(true, false, false, true, 12.0f, 50.0f, 20.0f, 1000));     // not longer than 2 * straight + 10
    CHECK(!climb(true, false, false, true, 6.0f, 90.0f, 10.0f, 1000));      // within 6 yd of height
    CHECK(climb(true, false, false, true, 6.1f, 90.0f, 10.0f, 1000));
    CHECK(climb(true, false, false, true, 12.0f, 60.0f, 20.0f, ai::kIdleClearClimbMs - 1));
    CHECK(!climb(true, false, false, true, 12.0f, 60.0f, 20.0f, ai::kIdleClearClimbMs)); // 8 s over
    CHECK(!climb(true, false, true, true, 12.0f, 60.0f, 20.0f, 1000));      // the target attacks a healer
    CHECK(!climb(true, true, false, true, 12.0f, 60.0f, 20.0f, 1000));      // a player's or the run's order
    CHECK(!climb(false, false, false, true, 12.0f, 60.0f, 20.0f, 1000));    // key 0
    CHECK(!climb(true, false, false, false, 12.0f, 60.0f, 20.0f, 1000));    // the target is not in combat with the party

    // The clock is per target and party on the lead bot's memory: every member reads the same start.
    std::vector<ai::IdleClearClimbClock> clocks;
    CHECK(ai::IdleClearClimbElapsedMs(clocks, 7, 101, true, 1000) == 0);
    CHECK(ai::IdleClearClimbElapsedMs(clocks, 7, 101, true, 4000) == 3000);
    CHECK(ai::IdleClearClimbElapsedMs(clocks, 7, 101, true, 5000) == 4000); // another member, same start
    CHECK(ai::IdleClearClimbElapsedMs(clocks, 7, 202, true, 5000) == 0);    // another target has its own clock
    CHECK(ai::IdleClearClimbElapsedMs(clocks, 7, 202, true, 7000) == 2000);
    CHECK(ai::IdleClearClimbElapsedMs(clocks, 9, 101, true, 6000) == 0);    // another party starts anew
    CHECK(ai::IdleClearClimbElapsedMs(clocks, 7, 101, false, 6500) == 0);   // out of combat with the party: reset
    CHECK(ai::IdleClearClimbElapsedMs(clocks, 7, 101, true, 8000) == 0);
    return 0;
}
