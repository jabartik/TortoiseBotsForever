// Player-led drink hold: outside combat, a healer below 60% mana who is
// drinking finishes the drink (to 90% or the aura's end) while the player
// stays within 60 yd on the same map, nobody in the party fights and nobody
// is below 60% health; other mana users get the same rule below 40%. A fight,
// a wounded member, the player walking past 60 yd or a new map ends it at
// once; bot-led runs and raids are unchanged; rest-to-full targets 100%; a
// resumed drink within 5 s keeps the hold and a meal runs to its end beside a
// standing player. An explicit order of the real player who leads (follow,
// come, summon, attack, tank attack) breaks the hold at once and holds off
// every drink and food for 20 s unless the bot has arrived within 10 yd, the
// player has stood still for 5 s and nobody fights; rest, drink, eat and stay
// clear that order at once.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_follow_drink_hold_policy.cpp -o /tmp/test_follow_drink_hold
//   /tmp/test_follow_drink_hold

#include "../ai/playerbot/FollowDrinkHoldPolicy.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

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
    // At 90% the hold ends (the drink is finished / the bot runs after).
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
    CHECK(!FollowDrinkHoldBreaks(in));
    in.masterDistanceYd = 60.1f;
    CHECK(!FollowDrinkHoldNext(holding, in));
    CHECK(FollowDrinkHoldBreaks(in));
    in = Ready();
    in.masterOnSameMap = false;
    CHECK(!FollowDrinkHoldNext(false, in));
    CHECK(FollowDrinkHoldBreaks(in));
    in = Ready();
    in.masterDistanceYd = 0.0f;
    CHECK(FollowDrinkHoldNext(false, in));
}

static void TestFightOrWoundedEnds()
{
    FollowDrinkHoldInput in = Ready();
    CHECK(FollowDrinkHoldNext(false, in));
    CHECK(!FollowDrinkHoldBreaks(in));
    in.anyoneInCombat = true;
    CHECK(!FollowDrinkHoldNext(true, in));
    CHECK(FollowDrinkHoldBreaks(in));
    in = Ready();
    CHECK(FollowDrinkHoldNext(false, in));
    in.anyoneBelowHealth = true;
    CHECK(!FollowDrinkHoldNext(true, in));
    CHECK(FollowDrinkHoldBreaks(in));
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
    // Bot-led with a commander who is the durable real-player master is dev:
    // RunRoleOf == BotLed makes playerLed false even with a real master.
    CHECK(!FollowDrinkHoldPlayerLed(true, true));
    CHECK(FollowDrinkHoldPlayerLed(true, false));
    CHECK(!FollowDrinkHoldPlayerLed(false, false));

    FollowDrinkHoldInput in = Ready();
    in.playerLed = FollowDrinkHoldPlayerLed(true, true);
    CHECK(!in.playerLed);
    CHECK(!FollowDrinkHoldNext(false, in));
    CHECK(!FollowDrinkHoldNext(true, in));
    CHECK(!FollowDrinkHoldBreaks(in));
    CHECK(!FollowDrinkHoldStaysSeated(in.playerLed, in.raid, true, true, false));

    in = Ready();
    in.raid = true; // raids unchanged
    CHECK(!FollowDrinkHoldNext(false, in));
    CHECK(!FollowDrinkHoldNext(true, in));
    CHECK(!FollowDrinkHoldStaysSeated(true, true, true, true, false));
}

// A rest-to-full order is never cut: the stop stays 100% and the hold runs to
// full even through the 90% line.
static void TestRestToFullUntouched()
{
    CHECK(FollowDrinkHoldFinishManaPct(false) == kDrinkHoldFinishManaPct);
    CHECK(FollowDrinkHoldFinishManaPct(true) == kDrinkHoldFullManaPct);
    CHECK(FollowDrinkHoldStopManaPct(true, true, 85) == 100);
    CHECK(FollowDrinkHoldStopManaPct(false, true, 85) == 100);
    CHECK(FollowDrinkHoldStopManaPct(true, false, 85) == 90);
    CHECK(FollowDrinkHoldStopManaPct(false, false, 85) == 85);

    FollowDrinkHoldInput in = Ready();
    in.restToFull = true;
    in.manaPct = 90;
    CHECK(FollowDrinkHoldNext(false, in)); // rest starts/continues through 90
    CHECK(FollowDrinkHoldNext(true, in));
    in.manaPct = 99;
    CHECK(FollowDrinkHoldNext(true, in));
    CHECK(!FollowDrinkHoldBreaks(in));
    CHECK(FollowDrinkHoldStaysSeated(true, false, true, true, false));
    in.manaPct = 100;
    CHECK(!FollowDrinkHoldNext(true, in));
}

// The meal sleep ran out at 70% while the drink aura still runs: he is asked
// for the hold first and the meal goes on.
static void TestMealSleepEndedAt70GoesOn()
{
    FollowDrinkHoldInput in = Ready();
    in.manaPct = 70;
    bool const holding = FollowDrinkHoldNext(true, in);
    CHECK(holding);
    CHECK(!FollowDrinkHoldBreaks(in));
    CHECK(FollowDrinkHoldStaysSeated(in.playerLed, in.raid, true, holding,
        FollowDrinkHoldBreaks(in)));
    // A food-only meal in a player-led party also keeps its seat.
    CHECK(FollowDrinkHoldStaysSeated(true, false, true, false, false));
}

// At 90% the hold ends, but the bot is not made to stand up beside a standing
// player: drink and food run to their end.
static void Test90StaysSeated()
{
    FollowDrinkHoldInput in = Ready();
    in.manaPct = 90;
    CHECK(!FollowDrinkHoldNext(true, in)); // hold ends
    CHECK(!FollowDrinkHoldBreaks(in));     // not a break reason
    CHECK(FollowDrinkHoldStaysSeated(true, false, true, false, false));
    // Once the meal aura is gone, the normal stand is allowed again.
    CHECK(!FollowDrinkHoldStaysSeated(true, false, false, false, false));
}

// A resumed drink at 65-89% within 5 s after the last one keeps the same hold.
static void TestNewDrinkWithin5sKeepsHold()
{
    FollowDrinkHoldInput in = Ready();
    in.drinkingNow = false;
    in.msSinceDrinkAura = kDrinkHoldAuraGapMs;
    in.manaPct = 70;
    CHECK(FollowDrinkHoldNext(true, in)); // waiting for the resumed drink
    CHECK(FollowDrinkHoldStaysSeated(true, false, false, true, false));
    in.msSinceDrinkAura = kDrinkHoldAuraGapMs + 1;
    CHECK(!FollowDrinkHoldNext(true, in));

    in.drinkingNow = true;
    in.msSinceDrinkAura = 0;
    in.manaPct = 70;
    CHECK(FollowDrinkHoldNext(true, in)); // same hold goes on at 65-89%
    in.manaPct = 89;
    CHECK(FollowDrinkHoldNext(true, in));
    in.manaPct = 70;
    CHECK(!FollowDrinkHoldNext(false, in)); // fresh hold does not start above 60%
    in.manaPct = 90;
    CHECK(!FollowDrinkHoldNext(true, in));
}

// The player walking past 60 yd (61 yd) stands the bot at once.
static void TestPlayerWalks61YdUpAtOnce()
{
    FollowDrinkHoldInput in = Ready();
    in.masterDistanceYd = 61.0f;
    CHECK(!FollowDrinkHoldNext(true, in));
    CHECK(FollowDrinkHoldBreaks(in));
    CHECK(!FollowDrinkHoldStaysSeated(true, false, true, true, true));
}

// A fight stands the bot at once too.
static void TestFightUpAtOnce()
{
    FollowDrinkHoldInput in = Ready();
    in.anyoneInCombat = true;
    CHECK(!FollowDrinkHoldNext(true, in));
    CHECK(FollowDrinkHoldBreaks(in));
    CHECK(!FollowDrinkHoldStaysSeated(true, false, true, true, true));
}

// An explicit order of the player who leads during the drink breaks the hold
// at once and stands the bot.
static void TestOrderDuringDrinkBreaksIt()
{
    FollowDrinkHoldInput in = Ready();
    CHECK(FollowDrinkHoldNext(false, in));
    in.msSincePlayerOrder = 0;
    in.msPlayerStill = 0;
    in.masterDistanceYd = 25.0f; // the bot has not arrived yet
    CHECK(FollowDrinkHoldOrderBlocks(in));
    CHECK(!FollowDrinkHoldNext(true, in));
    CHECK(FollowDrinkHoldBreaks(in));
    CHECK(!FollowDrinkHoldStaysSeated(true, false, true, true, FollowDrinkHoldBreaks(in)));
}

// For the next 20 s while walking no new drink starts and no hold latches.
static void TestNoNewDrinkIn20sWhileWalking()
{
    FollowDrinkHoldInput in = Ready();
    in.drinkingNow = false;
    in.masterDistanceYd = 30.0f;
    in.msPlayerStill = 0;
    for (std::uint32_t ms = 0; ms < kDrinkHoldOrderGapMs; ms += 500)
    {
        in.msSincePlayerOrder = ms;
        CHECK(FollowDrinkHoldOrderBlocks(in));
        CHECK(!FollowDrinkHoldNext(false, in));
        CHECK(!FollowDrinkHoldNext(true, in));
    }
    in = Ready();
    in.manaPct = 55;
    in.masterDistanceYd = 30.0f;
    in.msPlayerStill = 0;
    in.msSincePlayerOrder = kDrinkHoldOrderGapMs - 1;
    CHECK(FollowDrinkHoldOrderBlocks(in));
    CHECK(!FollowDrinkHoldNext(false, in));
    in.msSincePlayerOrder = kDrinkHoldOrderGapMs;
    CHECK(!FollowDrinkHoldOrderBlocks(in));
    CHECK(FollowDrinkHoldNext(false, in));
}

// The hold-off lifts once the bot has arrived within 10 yd, the player has
// stood still for 5 s and nobody fights.
static void TestDrinkAllowedAfterArrival()
{
    FollowDrinkHoldInput in = Ready();
    in.manaPct = 40;
    in.msSincePlayerOrder = 3000;
    in.masterDistanceYd = kDrinkHoldArrivedYd;
    in.msPlayerStill = kDrinkHoldPlayerStillMs - 1;
    CHECK(FollowDrinkHoldOrderBlocks(in));
    CHECK(!FollowDrinkHoldNext(true, in));
    in.msPlayerStill = kDrinkHoldPlayerStillMs;
    CHECK(!FollowDrinkHoldOrderBlocks(in));
    CHECK(!FollowDrinkHoldBreaks(in));
    CHECK(FollowDrinkHoldNext(false, in));

    in.masterDistanceYd = kDrinkHoldArrivedYd + 0.1f;
    CHECK(FollowDrinkHoldOrderBlocks(in));
    CHECK(!FollowDrinkHoldNext(true, in));

    in.masterDistanceYd = kDrinkHoldArrivedYd;
    in.anyoneInCombat = true;
    CHECK(FollowDrinkHoldOrderBlocks(in));
    CHECK(FollowDrinkHoldBreaks(in));

    in.anyoneInCombat = false;
    in.masterOnSameMap = false;
    CHECK(FollowDrinkHoldOrderBlocks(in));
    CHECK(FollowDrinkHoldBreaks(in));
}

// rest, drink, eat and stay said by the player clear the order at once.
static void TestRestOrderClears()
{
    for (char const* word : { "rest", "drink", "eat", "stay" })
        CHECK(FollowDrinkHoldClearsOrder(word));
    for (char const* word : { "follow", "come", "summon", "attack", "tank attack" })
        CHECK(FollowDrinkHoldStampsOrder(word));
    CHECK(!FollowDrinkHoldStampsOrder("guard"));
    CHECK(!FollowDrinkHoldStampsOrder("rest"));
    CHECK(!FollowDrinkHoldClearsOrder("follow"));
    CHECK(!FollowDrinkHoldClearsOrder("come"));
    // A dungeon run's rest clears it as the player's does; the run's stay, and any other order of a run, does not.
    CHECK(FollowDrinkHoldOrderClears(true, "rest"));
    CHECK(!FollowDrinkHoldOrderClears(true, "stay"));
    CHECK(!FollowDrinkHoldOrderClears(true, "follow"));
    for (char const* word : { "rest", "drink", "eat", "stay" })
        CHECK(FollowDrinkHoldOrderClears(false, word));
    CHECK(!FollowDrinkHoldOrderClears(false, "follow"));

    FollowDrinkHoldInput in = Ready();
    in.masterDistanceYd = 30.0f;
    in.msSincePlayerOrder = 5000;
    CHECK(FollowDrinkHoldOrderBlocks(in));
    in.msSincePlayerOrder = kDrinkHoldOrderGapMs + 1; // the stamp is taken away
    CHECK(!FollowDrinkHoldOrderBlocks(in));
    CHECK(FollowDrinkHoldNext(false, in));
    in.restToFull = true;
    in.manaPct = 95;
    CHECK(FollowDrinkHoldNext(true, in)); // rest to full still runs to full
}

// Without an order the hold is exactly as before: latch below the start line
// and finish at 90 % while the player stays within 60 yd.
static void TestNoOrderUnchanged()
{
    FollowDrinkHoldInput in = Ready();
    CHECK(in.msSincePlayerOrder > kDrinkHoldOrderGapMs);
    in.masterDistanceYd = 59.0f;
    in.msPlayerStill = 0;
    CHECK(!FollowDrinkHoldOrderBlocks(in));
    CHECK(!FollowDrinkHoldBreaks(in));
    CHECK(FollowDrinkHoldNext(false, in));
    in.manaPct = 89;
    CHECK(FollowDrinkHoldNext(true, in));
    in.manaPct = 90;
    CHECK(!FollowDrinkHoldNext(true, in));
    in.manaPct = 55;
    in.masterDistanceYd = 30.0f;
    in.msPlayerStill = 0;
    CHECK(FollowDrinkHoldNext(false, in));
}

// In a five-player dungeon led by a real player, a player more than 25 yd
// away for 4 s, or more than 35 yd away at once, ends the hold; below 25 yd
// it stays as it was.
static void TestDungeonFarPlayerEndsHold()
{
    FollowDrinkHoldInput in = Ready();
    in.followingDungeonMaster = true;
    in.masterDistanceYd = 24.0f;
    in.msPlayerFar = 60000;
    CHECK(!FollowDrinkHoldBreaks(in));
    CHECK(FollowDrinkHoldNext(false, in));
    in.masterDistanceYd = 25.0f;
    CHECK(!FollowDrinkHoldBreaks(in));

    in.masterDistanceYd = 26.0f;
    in.msPlayerFar = 3000;
    CHECK(!FollowDrinkHoldBreaks(in));
    CHECK(FollowDrinkHoldNext(true, in));
    in.msPlayerFar = 3999;
    CHECK(!FollowDrinkHoldBreaks(in));
    in.msPlayerFar = 4000;
    CHECK(FollowDrinkHoldBreaks(in));
    CHECK(!FollowDrinkHoldNext(true, in));
    in.msPlayerFar = 5000;
    CHECK(FollowDrinkHoldBreaks(in));

    in = Ready();
    in.followingDungeonMaster = true;
    in.masterDistanceYd = 36.0f;
    in.msPlayerFar = 0;
    CHECK(FollowDrinkHoldBreaks(in));
    CHECK(!FollowDrinkHoldNext(true, in));

    in = Ready();
    in.followingDungeonMaster = true;
    in.manaPct = 55;
    CHECK(FollowDrinkHoldNext(false, in));

    // The healer and another mana user share the rule; outside the dungeon
    // and as a raid it stays as it was.
    in = Ready();
    in.healer = false;
    in.manaPct = 30;
    in.followingDungeonMaster = true;
    in.masterDistanceYd = 36.0f;
    CHECK(FollowDrinkHoldBreaks(in));
    in = Ready();
    in.masterDistanceYd = 50.0f;
    in.msPlayerFar = 60000;
    CHECK(!FollowDrinkHoldBreaks(in));
    CHECK(FollowDrinkHoldNext(false, in));
    in.followingDungeonMaster = true;
    in.raid = true;
    CHECK(!FollowDrinkHoldBreaks(in));
    CHECK(!FollowDrinkHoldDungeonBreak(in));
    in.raid = false;
    in.playerLed = false;
    CHECK(!FollowDrinkHoldDungeonBreak(in));
}

static void TestDungeonMealBreaksWithoutHold()
{
    for (bool drinking : {false, true})
    {
        FollowDrinkHoldInput in = Ready();
        in.followingDungeonMaster = true;
        in.usesMana = drinking;
        in.drinkingNow = drinking;
        in.manaPct = 70;
        in.masterDistanceYd = 30.0f;
        in.msPlayerStill = 5000;
        CHECK(!FollowDrinkHoldNext(false, in));
        std::optional<std::uint32_t> since;
        std::uint32_t seen = 0;
        for (std::uint32_t now : {1000u, 3000u, 4999u, 5000u})
        {
            in.msPlayerFar = FollowDrinkHoldFarMs(in, now, since, seen);
            CHECK(FollowDrinkHoldDungeonBreak(in) == (now == 5000));
        }
        in.masterDistanceYd = 24.0f;
        in.anyoneBelowHealth = true;
        CHECK(FollowDrinkHoldBreaks(in));
        CHECK(!FollowDrinkHoldDungeonBreak(in));
    }
}

static void TestDungeonFarClockRestarts()
{
    FollowDrinkHoldInput in = Ready();
    in.followingDungeonMaster = true;
    in.masterDistanceYd = 26.0f;
    std::optional<std::uint32_t> since;
    std::uint32_t seen = 0;
    auto sample = [&](std::uint32_t now)
    {
        in.msPlayerFar = FollowDrinkHoldFarMs(in, now, since, seen);
        return FollowDrinkHoldDungeonBreak(in);
    };
    CHECK(!sample(0));
    CHECK(!sample(2000));
    CHECK(sample(4000));

    // An ineligible sample clears the clock before a new separation.
    FollowDrinkHoldFarMs({}, 4100, since, seen);
    CHECK(!sample(4200));
    CHECK(!sample(6200));
    CHECK(sample(8200));

    // SetMaster clears the clock when another player takes over.
    since.reset();
    CHECK(!sample(8300));
    CHECK(!sample(10300));
    CHECK(sample(12300));

    in.masterDistanceYd = 25.0f;
    CHECK(!sample(12400));
    in.masterDistanceYd = 26.0f;
    CHECK(!sample(12500));
    CHECK(!sample(14500));
    CHECK(sample(16500));

    in.anyoneInCombat = true;
    CHECK(!sample(16600));
    in.anyoneInCombat = false;
    CHECK(!sample(16700));
    CHECK(!sample(18700));
    CHECK(sample(20700));
    CHECK(!sample(22701));
}

static void TestDungeonFollowerDoesNotStartAnotherMealWhileFar()
{
    for (float const distance : {30.0f, 40.0f})
    {
        FollowDrinkHoldInput in = Ready();
        in.followingDungeonMaster = true;
        in.masterDistanceYd = distance;
        std::optional<std::uint32_t> since;
        std::uint32_t seen = 0;
        for (std::uint32_t now : {1000u, 2000u, 3000u, 4000u, 5000u, 6000u, 7000u})
        {
            in.msPlayerStill = 5000u + now;
            in.msPlayerFar = FollowDrinkHoldFarMs(in, now, since, seen);
            CHECK(since.has_value());
            if (FollowDrinkHoldDungeonBreak(in))
                in.drinkingNow = false;
            CHECK(in.drinkingNow == (distance == 30.0f && now < 5000u));
        }
        in.masterDistanceYd = 25.0f;
        CHECK(FollowDrinkHoldFarMs(in, 8000u, since, seen) == 0u);
        CHECK(!since.has_value());
    }
}

static void TestDungeonDistanceKeepsAPlayerOrderedMeal()
{
    FollowDrinkHoldInput in = Ready();
    in.masterDistanceYd = 40.0f;
    CHECK(FollowDrinkHoldNext(true, in));
    CHECK(!FollowDrinkHoldDungeonFar(in));
    CHECK(!FollowDrinkHoldDungeonBreak(in));

    in.followingDungeonMaster = true;
    in.restToFull = true;
    CHECK(FollowDrinkHoldNext(true, in));
    CHECK(!FollowDrinkHoldDungeonFar(in));
    CHECK(!FollowDrinkHoldDungeonBreak(in));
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

int main()
{
    TestMeasuredPatternOneDrink();
    TestPlayerBeyond60Ends();
    TestFightOrWoundedEnds();
    TestNoNewDrinkOnRunning();
    TestRoleThresholds();
    TestBotLedAndRaidUnchanged();
    TestRestToFullUntouched();
    TestMealSleepEndedAt70GoesOn();
    Test90StaysSeated();
    TestNewDrinkWithin5sKeepsHold();
    TestPlayerWalks61YdUpAtOnce();
    TestFightUpAtOnce();
    TestOrderDuringDrinkBreaksIt();
    TestNoNewDrinkIn20sWhileWalking();
    TestDrinkAllowedAfterArrival();
    TestRestOrderClears();
    TestNoOrderUnchanged();
    TestDungeonFarPlayerEndsHold();
    TestDungeonMealBreaksWithoutHold();
    TestDungeonFarClockRestarts();
    TestDungeonFollowerDoesNotStartAnotherMealWhileFar();
    TestDungeonDistanceKeepsAPlayerOrderedMeal();
    TestPartyShapes();
    std::printf("ok %d checks\n", checks);
    return 0;
}
