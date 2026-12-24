// Player-led drink hold (healer-mana-1224): outside combat, a healer below
// 60% mana who is drinking finishes the drink (to 90% or the aura's end) while
// the player stays within 60 yd on the same map, nobody in the party fights
// and nobody is below 60% health; other mana users get the same rule below
// 40%. A fight, a wounded member, the player walking past 60 yd or a new map
// ends it at once; it never starts a drink. Bot-led runs and raids are
// unchanged.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_follow_drink_hold_policy.cpp -o /tmp/test_follow_drink_hold
//   /tmp/test_follow_drink_hold

#include "../ai/playerbot/FollowDrinkHoldPolicy.h"
#include "../ai/playerbot/policy/heal/DispelTargetPolicy.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

using namespace ai;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

static FollowDrinkHoldInput Ready()
{
    FollowDrinkHoldInput in;
    in.playerLed = true;
    in.raid = false;
    in.usesMana = true;
    in.drinkingNow = true;
    in.healer = true;
    in.manaPct = 40;
    in.anyoneInCombat = false;
    in.anyoneBelowHealth = false;
    in.masterOnSameMap = true;
    in.masterDistanceYd = 5.0f;
    return in;
}

// The measured pattern: the player walks 5 yd every few seconds and the
// healer wanders up and down 5-20 yd while one drink runs from 50 to 89%.
// The hold stays latched: one drink, not many.
static void TestMeasuredPatternOneDrink()
{
    FollowDrinkHoldInput in = Ready();
    bool holding = false;
    int const distances[] = {5, 10, 6, 15, 8, 20, 12, 5};
    for (int i = 0; i < 16; ++i)
    {
        in.manaPct = static_cast<std::uint8_t>(50 + i * 2.5);
        in.masterDistanceYd = static_cast<float>(distances[i % 8]);
        bool const next = FollowDrinkHoldNext(holding, in);
        CHECK(next);
        holding = next;
    }
    // At 90% the hold lets go (the drink is finished / the bot runs after).
    in.manaPct = 90;
    CHECK(!FollowDrinkHoldNext(holding, in));
}

static void TestPlayerBeyond60Ends()
{
    FollowDrinkHoldInput in = Ready();
    bool holding = FollowDrinkHoldNext(false, in);
    CHECK(holding);
    in.masterDistanceYd = 60.0f;
    CHECK(FollowDrinkHoldNext(holding, in));
    in.masterDistanceYd = 60.1f;
    CHECK(!FollowDrinkHoldNext(holding, in));
    in = Ready();
    in.masterOnSameMap = false;
    CHECK(!FollowDrinkHoldNext(false, in));
    in = Ready();
    in.masterDistanceYd = 0.0f;
    CHECK(FollowDrinkHoldNext(false, in));
}

static void TestFightOrWoundedEnds()
{
    FollowDrinkHoldInput in = Ready();
    CHECK(FollowDrinkHoldNext(false, in));
    in.anyoneInCombat = true;
    CHECK(!FollowDrinkHoldNext(true, in));
    in = Ready();
    CHECK(FollowDrinkHoldNext(false, in));
    in.anyoneBelowHealth = true;
    CHECK(!FollowDrinkHoldNext(true, in));
}

// No new drink starts on a running one, and the hold itself never starts a
// drink: without an active drink aura it is always off, whatever the mana.
static void TestNoNewDrinkOnRunning()
{
    FollowDrinkHoldInput in = Ready();
    in.drinkingNow = false;
    in.manaPct = 1;
    CHECK(!FollowDrinkHoldNext(false, in));
    CHECK(!FollowDrinkHoldNext(true, in));
    in = Ready();
    in.manaPct = 89;
    CHECK(!FollowDrinkHoldNext(false, in)); // no fresh hold above the start line
    CHECK(FollowDrinkHoldNext(true, in));   // a latched drink finishes to 90 %
    in.manaPct = 90;
    CHECK(!FollowDrinkHoldNext(true, in));
    in = Ready();
    in.usesMana = false;
    CHECK(!FollowDrinkHoldNext(false, in));
}

static void TestRoleThresholds()
{
    // Healer starts strictly below 60% and latches through 60..89%.
    FollowDrinkHoldInput in = Ready();
    in.manaPct = 59;
    CHECK(FollowDrinkHoldNext(false, in));
    in.manaPct = 60;
    CHECK(!FollowDrinkHoldNext(false, in));
    in.manaPct = 60;
    CHECK(FollowDrinkHoldNext(true, in));
    in.manaPct = 89;
    CHECK(FollowDrinkHoldNext(true, in));

    // Another mana user starts strictly below 40%, same finish line.
    in = Ready();
    in.healer = false;
    in.manaPct = 39;
    CHECK(FollowDrinkHoldNext(false, in));
    in.manaPct = 40;
    CHECK(!FollowDrinkHoldNext(false, in));
    in.manaPct = 45;
    CHECK(FollowDrinkHoldNext(true, in));
    in.manaPct = 89;
    CHECK(FollowDrinkHoldNext(true, in));
    in.manaPct = 90;
    CHECK(!FollowDrinkHoldNext(true, in));
}

static void TestBotLedAndRaidUnchanged()
{
    FollowDrinkHoldInput in = Ready();
    in.playerLed = false; // bot-led run keeps its own rest rules
    CHECK(!FollowDrinkHoldNext(false, in));
    CHECK(!FollowDrinkHoldNext(true, in));
    in = Ready();
    in.raid = true; // raids unchanged
    CHECK(!FollowDrinkHoldNext(false, in));
    CHECK(!FollowDrinkHoldNext(true, in));
}

// Footer party-shape cases: 5 members with 1 tank and 1 healer, then 40 with
// 4 tanks and 10 healers. The rule does not depend on group size; the same
// healer holds while every member is healthy and releases when any member is
// below 60% health.
static void TestPartyShapes()
{
    FollowDrinkHoldInput five = Ready();
    five.healer = true;
    five.manaPct = 55;
    CHECK(FollowDrinkHoldNext(false, five));
    five.anyoneBelowHealth = true;
    CHECK(!FollowDrinkHoldNext(true, five));

    FollowDrinkHoldInput raid = Ready();
    raid.raid = true;
    raid.healer = true;
    raid.manaPct = 20;
    CHECK(!FollowDrinkHoldNext(false, raid));
    raid.raid = false;
    CHECK(FollowDrinkHoldNext(false, raid));
    raid.anyoneBelowHealth = true;
    CHECK(!FollowDrinkHoldNext(true, raid));
}

static void TestCleanseEcho()
{
    // A debuff that came back within 10 s is skipped by a healer below 50%
    // mana; the dangerous list and a healer at/above 50% keep dispelling.
    CHECK(DispelRemovedWithinWindow(10000, 1));       // 9999 ms
    CHECK(DispelRemovedWithinWindow(10001, 1));       // 10000 ms, inclusive
    CHECK(DispelRemovedWithinWindow(10000, 1, 9999));
    CHECK(!DispelRemovedWithinWindow(10002, 1));      // 10001 ms
    CHECK(!DispelRemovedWithinWindow(5000, 0));
    CHECK(!DispelRemovedWithinWindow(10001, 1, 9999));

    CHECK(DispelEchoSkips(true, 49, false, true));
    CHECK(!DispelEchoSkips(true, 50, false, true));
    CHECK(!DispelEchoSkips(true, 10, true, true));   // dangerous list
    CHECK(!DispelEchoSkips(false, 10, false, true)); // not a healer
    CHECK(!DispelEchoSkips(true, 10, false, false)); // not an echo

    // Simulated re-apply: cast allowed, removed at 1 s, back at 3 s -> skipped
    // at 30% mana; a dangerous debuff or a healer at 60% still dispels; after
    // the 10 s window the same debuff is cured again.
    std::uint32_t const removedAt = 1000;
    auto wouldDispel = [&](std::uint32_t now, bool healer, std::uint8_t mana, bool dangerous) {
        return !DispelEchoSkips(healer, mana, dangerous,
            DispelRemovedWithinWindow(now, removedAt));
    };
    CHECK(!wouldDispel(3000, true, 30, false));
    CHECK(wouldDispel(3000, true, 30, true));
    CHECK(wouldDispel(3000, true, 60, false));
    CHECK(wouldDispel(3000, false, 30, false));
    CHECK(wouldDispel(12000, true, 30, false));
}

int main()
{
    TestMeasuredPatternOneDrink();
    TestPlayerBeyond60Ends();
    TestFightOrWoundedEnds();
    TestNoNewDrinkOnRunning();
    TestRoleThresholds();
    TestBotLedAndRaidUnchanged();
    TestPartyShapes();
    TestCleanseEcho();
    std::printf("ok %d checks\n", checks);
    return 0;
}
