// The travel request rows: which of them still read their need while a trip runs, and that the answer "does this request
// run" is the same as before for every case that can end or replace a trip.
// g++ -std=c++17 -Wall -Wextra -I. tools/test_travel_request_gate_policy.cpp
#include "ai/playerbot/policy/travel/TravelRequestGatePolicy.h"

#include <cstdio>
#include <string>
#include <vector>

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL line %d: %s\n", __LINE__, #cond); ++failures; } } while (0)

// Every request row of TravelStrategy::InitNonCombatTriggers (test_travel_request_gate_wiring.py compares the list).
static char const* const kRows[] = {
    // ROWS BEGIN
    "request travel target::4096",   // Grind, leaving an outgrown zone
    "request travel target::1024",   // AH
    "request travel target::512",    // Vendor
    "request travel target::256",    // Repair
    "request travel target::2048",   // Mail (money)
    "request travel target::4096",   // Grind (money)
    "request travel target::2048",   // Mail
    "request travel target::32768",  // GatherMining
    "request travel target::65536",  // GatherHerbalism
    "request travel target::131072", // GatherFishing
    "request travel target::8192",   // Boss
    "request travel target::4096",   // Grind
    "request travel target::262144", // Explore
    "request travel target::64",     // GenericRpg
    "request named travel target::trainer class",
    "request named travel target::trainer pet",
    "request named travel target::trainer mount",
    "request named travel target::mount",
    "request named travel target::city",
    "request quest travel target",   // focus quest
    "request named travel target::pvp",
    "request named travel target::guild meeting",
    "request named travel target::petition",
    "request named travel target::order vendor",
    "request named travel target::order focus",
    "request named travel target::guild order",
    "request quest travel target",   // should get money
    "request named travel target::trainer trade",
    "request quest travel target",   // rewardable finished quest
    "request quest travel target",   // quest
    // ROWS END
};

static bool IsOrderRow(std::string const& row)
{
    return row == "request named travel target::order vendor" || row == "request named travel target::order focus" ||
        row == "request named travel target::guild order";
}

// What RequestTravelTargetAction::isUseful does about a running trip (ChooseTravelTargetAction.cpp): refused, except an
// order's own leg and a vendor errand of a parked bot.
static bool PassesRunningTrip(std::string const& row, bool tripRunning, bool vendorParked)
{
    if (!tripRunning)
        return true;
    if (row == "request travel target::512" && vendorParked)
        return true;
    return IsOrderRow(row);
}

struct Turn
{
    bool ran;
    int needReads;
};

// Before: every row read its need and pushed its request; the refusal came afterwards.
static Turn Before(std::string const& row, bool need, bool tripRunning, bool vendorParked)
{
    int reads = 1;
    return { need && PassesRunningTrip(row, tripRunning, vendorParked), reads };
}

// After: a row that does not ask during a trip reads the trip first.
static Turn After(std::string const& row, bool need, bool tripRunning, bool vendorParked)
{
    int reads = 0;
    auto read = [&] { ++reads; return need; };
    bool const pushed = ai::TravelRowAsksDuringTrip(row) ? read()
        : ai::TravelRequestWanted([&] { return tripRunning; }, read);
    return { pushed && PassesRunningTrip(row, tripRunning, vendorParked), reads };
}

int main()
{
    // What can end or replace a running trip, and the rows that serve it.
    struct Case
    {
        char const* what;
        bool tripRunning;
        bool vendorParked;
    };
    Case const cases[] = {
        { "a trip running, nothing special", true, false },
        { "an order's leg replaces the trip (higher priority need)", true, false },
        { "bags full while parked at the destination (vendor errand)", true, true },
        { "the target expired or its conditions fell (quest reload, death, arrival)", false, false },
        { "a purpose park or cooldown ran out after the trip", false, false },
        { "forced travel: a pinned trip blocks every request in isUseful", true, false },
        { "after combat, no trip", false, false },
        { "a player's order cleared the trip", false, false },
        { "a dungeon run: isUseful refuses inside the instance", false, false },
    };
    for (Case const& c : cases)
        for (char const* row : kRows)
            for (bool need : { false, true })
            {
                bool const before = Before(row, need, c.tripRunning, c.vendorParked).ran;
                bool const after = After(row, need, c.tripRunning, c.vendorParked).ran;
                if (before != after)
                {
                    std::printf("FAIL %s: %s need=%d before=%d after=%d\n", c.what, row, int(need), int(before), int(after));
                    ++failures;
                }
            }

    // The rows that can interrupt a running trip keep asking during it.
    for (char const* row : { "request named travel target::order vendor", "request named travel target::order focus",
             "request named travel target::guild order", "request named travel target::guild meeting",
             "request travel target::512" })
        CHECK(ai::TravelRowAsksDuringTrip(row));
    // Rows whose question keeps something warm keep asking: node probe, trainer reach probe, the 60 s mail value.
    for (char const* row : { "request travel target::32768", "request travel target::65536",
             "request travel target::131072", "request travel target::2048",
             "request named travel target::trainer class", "request named travel target::trainer pet",
             "request named travel target::trainer mount", "request named travel target::trainer trade" })
        CHECK(ai::TravelRowAsksDuringTrip(row));
    // Rows that are not requests are never gated.
    CHECK(ai::TravelRowAsksDuringTrip("refresh travel target"));
    CHECK(ai::TravelRowAsksDuringTrip("use exit portal"));
    CHECK(ai::TravelRowTrigger("val::not::travel target active", "refresh travel target") ==
        "val::not::travel target active");
    CHECK(ai::TravelRowTrigger("val::need travel purpose::1024", "request travel target::1024") ==
        "travel request::need travel purpose::1024");
    CHECK(ai::TravelRowTrigger("val::need travel purpose::512", "request travel target::512") ==
        "val::need travel purpose::512");
    CHECK(ai::TravelRowTrigger("val::and::{has strategy::rpg quest,should get money}", "request quest travel target") ==
        "travel request::and::{has strategy::rpg quest,should get money}");

    // Needs read per 100 turns, all rows, the bot travelling in every turn and in none.
    int before[2] = { 0, 0 };
    int after[2] = { 0, 0 };
    for (int trip = 0; trip < 2; ++trip)
        for (int turn = 0; turn < 100; ++turn)
            for (char const* row : kRows)
            {
                before[trip] += Before(row, true, trip == 1, false).needReads;
                after[trip] += After(row, true, trip == 1, false).needReads;
            }
    std::printf("need reads per 100 turns: idle %d -> %d, trip running %d -> %d\n", before[0], after[0], before[1], after[1]);
    CHECK(before[0] == 3000 && after[0] == 3000);
    CHECK(before[1] == 3000 && after[1] == 1400);

    std::printf("%s\n", failures ? "FAILED" : "PASS");
    return failures ? 1 : 0;
}
