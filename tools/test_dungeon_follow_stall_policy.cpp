#include "../ai/playerbot/DungeonFollowStallPolicy.h"
#include "../ai/playerbot/FormationStationPolicy.h"
#include "../ai/playerbot/RouteReplayPolicy.h"
#include "../ai/playerbot/policy/move/WalkRefusalRetry.h"

#include <cstdint>
#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::DungeonFollowStallWatch;
using ai::UseDungeonFollowWatch;

// Dungeon follow range (raid follow distance) as the module uses it.
static float const kRange = 5.0f;

// Feeds the watch every 100 ms from `from` to `to` (inclusive) at one spot.
static bool StandStill(DungeonFollowStallWatch& watch, uint32_t from, uint32_t to, float x, float y,
    float leaderDistance, bool held = false)
{
    bool rescuing = false;
    for (uint32_t t = from; t <= to; t += 100)
        rescuing = watch.Observe(t, x, y, leaderDistance, kRange, held);
    return rescuing;
}

int main()
{
    std::cout << "Starting TortoiseBots dungeon follow stall policy tests...\n";

    {
        ai::RunFollowUnstickWatch watch;
        watch.Observe(1000, 0, 0, 0);
        for (int i = 0; i < 4; ++i)
            watch.NoteSuccess(1000);
        CHECK(!watch.TakeAttempt(9000));
        watch.NoteSuccess(9000);
        watch.Observe(9000, 0, 0, 0.99f);
        CHECK(watch.TakeAttempt(9000));
        CHECK(!watch.TakeAttempt(9000));
        for (uint32_t t : {10000u, 20000u, 30000u})
        {
            watch.Observe(t, 0, 0, 0);
            for (int i = 0; i < 5; ++i)
                watch.NoteSuccess(t);
            CHECK(!watch.TakeAttempt(t + 7999));
            CHECK(watch.TakeAttempt(t + 8000) == (t != 30000u));
        }
    }

    {
        ai::RunFollowUnstickWatch watch;
        watch.Observe(1000, 0, 0, 0);
        for (int i = 0; i < 5; ++i)
            watch.NoteSuccess(1000);
        watch.Observe(9000, 1, 0, 0);
        CHECK(!watch.TakeAttempt(9000));
        for (int i = 0; i < 5; ++i)
            watch.NoteSuccess(9000);
        watch.ResetWindow();
        CHECK(!watch.TakeAttempt(17000));
    }

    for (float gap : {55.0f, 41.0f})
    {
        ai::RunFollowUnstickWatch watch;
        watch.Observe(1000, 0, 0, 0);
        for (uint32_t t : {1000u, 2500u, 4000u, 5500u, 7000u})
        {
            CHECK(!ai::RunFollowUnstickPause(gap, t >= 4000, false, false));
            watch.NoteSuccess(t);
        }
        auto const recover = [&](bool leadMoving, bool seatedMeal)
        {
            return !ai::RunFollowUnstickPause(gap, true, leadMoving, seatedMeal) && watch.TakeAttempt(9000);
        };
        CHECK(!recover(true, false));
        CHECK(!recover(false, true));
        CHECK(watch.TakeStallReport(9000, true));
        CHECK(!watch.TakeStallReport(10000, true));
        CHECK(recover(false, false));
        CHECK(ai::RunFollowUnstickPause(15.0f, true, false, false));
    }

    {
        ai::RunFollowUnstickWatch watch;
        CHECK(watch.Bind(1, 2, 3));
        for (uint32_t t : {1000u, 11000u, 21000u, 31000u})
        {
            watch.Observe(t, static_cast<float>(t), 0, 0);
            CHECK(watch.TakeStallReport(t + 8000, false) == (t != 31000u));
        }
        CHECK(!watch.Bind(1, 2, 3));
        CHECK(watch.Bind(2, 2, 3));
        watch.Observe(41000, 0, 0, 0);
        CHECK(watch.TakeStallReport(49000, false));
    }

    // Gate: dungeon and out of combat only.
    {
        CHECK(UseDungeonFollowWatch(true, false));
        CHECK(!UseDungeonFollowWatch(false, false));
        CHECK(!UseDungeonFollowWatch(true, true));
        std::cout << "  [PASS] gate: dungeon, out of combat\n";
    }

    // Uldaman island edge: 35 yd behind, not a yard of motion. Rescue after
    // two seconds, not before.
    {
        DungeonFollowStallWatch watch;
        CHECK(!StandStill(watch, 10000, 11900, -257.1f, 95.5f, 35.0f));
        CHECK(StandStill(watch, 12000, 12000, -257.1f, 95.5f, 35.0f));
        CHECK(watch.rescuing);
        std::cout << "  [PASS] stall: 2 s still while 35 yd behind\n";
    }

    {
        // Razorfen Kraul entrance. The slot is 3.7 yd below the player.
        float const direct = std::hypot(std::hypot(1959.0f - 1956.5f, 1588.0f - 1589.3f), 78.4f - 82.1f);
        CHECK(!ai::FormationStationSameFloor(82.1f, 78.4f));
        CHECK(!ai::FormationStationReturnShort(false, direct, 6.0f, 0.0f, 11.4f));
        CHECK(!ai::FormationStationReturnShort(false, direct, 6.0f, 0.0f, 0.4f));
        CHECK(!ai::FormationStationReturnShort(true, direct, 6.0f, 0.0f, 11.4f));
        CHECK(!ai::FormationStationReturnShort(true, direct, 6.0f, 2.0f, 0.0f));
        CHECK(!ai::FormationStationReturnShort(true, direct, 15.0f, 0.0f, 0.0f));
        // A connected ramp with the same endpoints and a short walk is a safe station.
        CHECK(ai::FormationStationReturnShort(true, direct, 6.0f, 0.2f, 0.3f));

        struct Point { float x, y, z; };
        Point const start{1956.5f, 1589.3f, 82.1f}, player{1956.5f, 1589.3f, 82.4f};
        Point const slot{1959.0f, 1588.0f, 78.4f}, lower{1959.0f, 1588.0f, 73.9f};
        CHECK(!ai::GroundDropAllowed(start, slot, player, 2.8f, 0.0f, true, true));
        CHECK(!ai::GroundDropAllowed(start, lower, player, 2.8f, 0.0f, true, true));

        DungeonFollowStallWatch watch;
        CHECK(!watch.ObserveGround(82500, 12.2f, 71.9f - 82.4f, false));
        CHECK(watch.ObserveGround(85500, 12.2f, 71.9f - 82.4f, false));
        CHECK(!watch.ObserveGround(220366, 12.9f, 77.1f - 82.4f, false));
    }

    {
        using Retry = ai::WalkRefusalRetry;
        Retry const retry{10000, {2128.0f, 1555.0f, 81.6f}, {2144.0f, 1546.0f, 76.1f}};
        CHECK(!retry.Due(11999, retry.mover, retry.target));
        CHECK(retry.Due(12000, retry.mover, retry.target));
        CHECK(!retry.Due(10001, {2129.9f, 1555.0f, 81.6f}, retry.target));
        CHECK(retry.Due(10001, {2130.0f, 1555.0f, 81.6f}, retry.target));
        CHECK(retry.Due(10001, retry.mover, {2144.0f, 1546.0f, 78.1f}));
    }

    {
        float const dx = 772.8f - 783.3f, dy = -170.7f - (-192.0f), dz = -56.7f - (-75.4f);
        float const distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        CHECK(ai::GroundFollowSeparated(distance, 0.0f));
        CHECK(ai::GroundFollowSeparated(dz, dz));
        CHECK(ai::GroundFollowSeparated(dz, -dz));
        CHECK(!ai::GroundFollowSeparated(20.0f, 6.0f));

        ai::FormationStationMemory station;
        station.formation = 1;
        station.slotFresh = station.walking = true;
        DungeonFollowStallWatch formationWatch;
        auto const formationKeeps = [&](uint32_t now, float yards, float height) {
            return !formationWatch.ObserveGround(now, yards, height, false) && ai::FormationStationOwns(station, 1);
        };
        for (float const yards : {5.0f, 12.0f})
        {
            CHECK(!formationWatch.ObserveGround(0, yards, 0.0f, false));
            CHECK(!formationWatch.ObserveGround(3000, yards, 0.0f, false));
            CHECK(ai::FollowInPlace(yards, 0.0f, true, kRange));
        }
        // The ramp starts 8 yd below the leader. Every 2 yd closer gives the formation walk another three seconds.
        CHECK(formationKeeps(0, 18.0f, -8.0f));
        CHECK(formationKeeps(2500, 16.0f, -8.0f));
        CHECK(formationKeeps(5000, 14.0f, -7.0f));
        CHECK(formationKeeps(7500, 12.0f, -6.0f));
        CHECK(!formationWatch.ground);

        DungeonFollowStallWatch watch;
        for (uint32_t t = 0; t <= 21000; t += 100)
        {
            bool const stalled = watch.ObserveGround(t, distance, dz, false);
            CHECK(stalled == (t >= 3000));
        }
        watch.Reset();
        CHECK(!watch.ObserveGround(23000, distance, dz, false));
        CHECK(!watch.ObserveGround(26000, distance, dz, true));
        CHECK(!watch.ObserveGround(28999, distance, dz, false));
        CHECK(watch.ObserveGround(29000, distance, dz, false));

        // A leader who runs ahead at the same speed: the distance stays, but the bot reaches where they were.
        watch.Reset();
        for (uint32_t t = 0; t <= 21000; t += 500)
            CHECK(!watch.ObserveGround(t, 25.0f, 0.0f, false, 3.5f));
        // Steps to and fro do not bring it nearer: stalled as before.
        watch.Reset();
        CHECK(!watch.ObserveGround(0, 25.0f, 0.0f, false, 0.0f));
        CHECK(!watch.ObserveGround(1500, 25.0f, 0.0f, false, 1.5f));
        CHECK(watch.ObserveGround(3000, 25.0f, 0.0f, false, -1.0f));
    }

    // A bot that keeps walking behind its leader is not stalled.
    {
        DungeonFollowStallWatch watch;
        bool rescuing = false;
        float x = 0.0f;
        for (uint32_t t = 0; t <= 10000; t += 100)
        {
            x += 0.7f; // ~7 yd/s
            rescuing = watch.Observe(t, x, 0.0f, 30.0f, kRange, false);
            CHECK(!rescuing);
        }
        std::cout << "  [PASS] walking behind is not a stall\n";
    }

    // Within follow range plus the slack (8 yd) standing is normal; it also
    // ends a running rescue.
    {
        DungeonFollowStallWatch watch;
        CHECK(!StandStill(watch, 0, 5000, 0.0f, 0.0f, 8.0f));
        CHECK(StandStill(watch, 6000, 9000, 0.0f, 0.0f, 20.0f));
        CHECK(!watch.Observe(9100, 0.0f, 0.0f, 7.9f, kRange, false));
        CHECK(!watch.rescuing);
        std::cout << "  [PASS] within range: no stall, and a rescue ends\n";
    }

    // Eating, drinking, casting or rooted: standing still on purpose.
    {
        DungeonFollowStallWatch watch;
        CHECK(!StandStill(watch, 0, 10000, 0.0f, 0.0f, 30.0f, true));
        std::cout << "  [PASS] held in place is not a stall\n";
    }

    // Observations far apart (the bot did other things in between) restart
    // the stand-still clock instead of adding the gap.
    {
        DungeonFollowStallWatch watch;
        CHECK(!watch.Observe(0, 0.0f, 0.0f, 30.0f, kRange, false));
        CHECK(!watch.Observe(1500, 0.0f, 0.0f, 30.0f, kRange, false));
        CHECK(!watch.Observe(3000, 0.0f, 0.0f, 30.0f, kRange, false));
        CHECK(!StandStill(watch, 3100, 4900, 0.0f, 0.0f, 30.0f));
        CHECK(StandStill(watch, 5000, 5000, 0.0f, 0.0f, 30.0f));
        std::cout << "  [PASS] a feed gap restarts the clock\n";
    }

    // A rescue stays on while its walk moves the bot, until it catches up.
    {
        DungeonFollowStallWatch watch;
        CHECK(StandStill(watch, 0, 2000, 0.0f, 0.0f, 40.0f));
        CHECK(watch.Observe(2100, 3.0f, 0.0f, 37.0f, kRange, false));
        CHECK(watch.Observe(6000, 30.0f, 0.0f, 10.0f, kRange, false));
        CHECK(!watch.Observe(6500, 33.0f, 0.0f, 6.0f, kRange, false));
        std::cout << "  [PASS] rescue latches until the bot is back in range\n";
    }

    // Path walks: one at once, then at most one per 2 s; a walk that cannot
    // start doubles the wait up to 8 s; a started walk resets it.
    {
        DungeonFollowStallWatch watch;
        CHECK(!watch.WalkDue(0)); // not rescuing
        CHECK(StandStill(watch, 0, 2000, 0.0f, 0.0f, 40.0f));
        CHECK(watch.WalkDue(2000));
        watch.Walked(2000, true);
        CHECK(!watch.WalkDue(3999));
        CHECK(watch.WalkDue(4000));
        watch.Walked(4000, false);
        CHECK(watch.WalkInterval() == 4000);
        CHECK(!watch.WalkDue(7999));
        CHECK(watch.WalkDue(8000));
        watch.Walked(8000, false);
        CHECK(watch.WalkInterval() == 8000);
        watch.Walked(16000, false);
        watch.Walked(24000, false);
        CHECK(watch.WalkInterval() == 8000);
        watch.Walked(32000, true);
        CHECK(watch.WalkInterval() == 2000);
        std::cout << "  [PASS] walk throttle and back-off\n";
    }

    // Latched, then held (sat down to eat, started a cast, rooted): the
    // rescue stays latched but does not act until the bot is free again.
    {
        DungeonFollowStallWatch watch;
        CHECK(StandStill(watch, 0, 2000, 0.0f, 0.0f, 40.0f));
        CHECK(!watch.Observe(2100, 0.0f, 0.0f, 40.0f, kRange, true));
        CHECK(!StandStill(watch, 2200, 12000, 0.0f, 0.0f, 40.0f, true));
        CHECK(watch.rescuing);
        CHECK(watch.Observe(12100, 0.0f, 0.0f, 40.0f, kRange, false));
        std::cout << "  [PASS] latched, then held: yields while held\n";
    }

    // Five walks in a row that cannot start end the rescue for 60 s (a bot
    // below its leader's platform); after that the watch latches afresh.
    {
        DungeonFollowStallWatch watch;
        CHECK(StandStill(watch, 0, 2000, 0.0f, 0.0f, 40.0f));
        uint32_t t = 2000;
        for (uint32_t i = 0; i < 4; ++i)
        {
            CHECK(watch.WalkDue(t + watch.WalkInterval()));
            t += watch.WalkInterval();
            watch.Walked(t, false);
            CHECK(watch.rescuing);
        }
        t += watch.WalkInterval();
        CHECK(watch.WalkDue(t));
        watch.Walked(t, false);
        CHECK(!watch.rescuing);
        CHECK(!watch.WalkDue(t));
        uint32_t const gaveUp = t;
        CHECK(!StandStill(watch, gaveUp + 100, gaveUp + 59900, 0.0f, 0.0f, 40.0f));
        CHECK(!watch.WalkDue(gaveUp + 59900));
        CHECK(!watch.Observe(gaveUp + 60000, 0.0f, 0.0f, 40.0f, kRange, false));
        CHECK(!StandStill(watch, gaveUp + 60100, gaveUp + 61900, 0.0f, 0.0f, 40.0f));
        CHECK(StandStill(watch, gaveUp + 62000, gaveUp + 62000, 0.0f, 0.0f, 40.0f));
        std::cout << "  [PASS] five failed walks: give up for 60 s, then watch afresh\n";
    }

    // A started walk in between resets the failure count.
    {
        DungeonFollowStallWatch watch;
        CHECK(StandStill(watch, 0, 2000, 0.0f, 0.0f, 40.0f));
        for (uint32_t i = 0; i < 4; ++i)
            watch.Walked(3000 + i * 10000, false);
        watch.Walked(50000, true);
        for (uint32_t i = 0; i < 4; ++i)
            watch.Walked(60000 + i * 10000, false);
        CHECK(watch.rescuing);
        std::cout << "  [PASS] a started walk resets the failure count\n";
    }

    // Catching up during the give-up clears it at once.
    {
        DungeonFollowStallWatch watch;
        CHECK(StandStill(watch, 0, 2000, 0.0f, 0.0f, 40.0f));
        for (uint32_t i = 0; i < 5; ++i)
            watch.Walked(3000 + i * 10000, false);
        CHECK(watch.givenUp);
        CHECK(!watch.Observe(50000, 0.0f, 0.0f, 6.0f, kRange, false));
        CHECK(!watch.givenUp);
        std::cout << "  [PASS] caught up: give-up cleared\n";
    }

    // Timer wrap: the millisecond clock wraps without a false stall or a
    // stuck throttle.
    {
        DungeonFollowStallWatch watch;
        uint32_t const start = 0xFFFFFFFFu - 1000u;
        CHECK(!watch.Observe(start, 0.0f, 0.0f, 30.0f, kRange, false));
        bool rescuing = false;
        for (uint32_t i = 1; i <= 20; ++i)
            rescuing = watch.Observe(start + i * 100u, 0.0f, 0.0f, 30.0f, kRange, false);
        CHECK(rescuing);
        uint32_t const now = start + 2000u;
        watch.Walked(now, true);
        CHECK(!watch.WalkDue(now + 1999u));
        CHECK(watch.WalkDue(now + 2000u));
        std::cout << "  [PASS] timer wrap\n";
    }

    // Far follow (Uldaman 19z11, the priest on a pocket at 43,371): beyond
    // sight range a follow that did not start moving arms the rescue at once,
    // with no stand-still clock; the walks it plans stay paced and bounded.
    {
        using ai::UseFarFollowRescue;
        CHECK(UseFarFollowRescue(true, false, 140.0f, 60.0f, false, false));
        CHECK(!UseFarFollowRescue(true, false, 140.0f, 60.0f, true, false));  // it moved
        CHECK(!UseFarFollowRescue(true, false, 50.0f, 60.0f, false, false));  // in sight: the stall clock owns it
        CHECK(!UseFarFollowRescue(false, false, 140.0f, 60.0f, false, false)); // not a dungeon
        CHECK(!UseFarFollowRescue(true, true, 140.0f, 60.0f, false, false));  // in combat
        CHECK(!UseFarFollowRescue(true, false, 140.0f, 60.0f, false, true));  // eating, casting, rooted

        DungeonFollowStallWatch watch;
        CHECK(watch.ArmFar(1000));
        CHECK(watch.rescuing);
        CHECK(watch.Observe(1000, 43.0f, 371.0f, 140.0f, kRange, false));
        CHECK(watch.WalkDue(1000));
        watch.Walked(1000, false);
        CHECK(!watch.WalkDue(2000));
        // Five walks that cannot start: given up for a minute, ArmFar refuses.
        for (uint32_t i = 1; i < 5; ++i)
            watch.Walked(1000 + i * 8000, false);
        CHECK(watch.givenUp);
        CHECK(!watch.ArmFar(40000));
        CHECK(!watch.rescuing);
        CHECK(watch.ArmFar(33000 + 60000));
        CHECK(watch.rescuing && !watch.givenUp);
        std::cout << "  [PASS] far follow: arms at once, paced, gives up after five failed walks\n";
    }

    std::cout << "All dungeon follow stall policy tests passed.\n";
    return 0;
}
