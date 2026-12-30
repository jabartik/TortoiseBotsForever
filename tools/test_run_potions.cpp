// Standalone tests for the run's potions (runtime/RunPotionPolicy.h): who of the party gets how many of which potion, at
// the start and at a rest, when the run takes them back, and the health line a run's tank drinks a healing potion at.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra -I. -Iruntime tools/test_run_potions.cpp -o /tmp/test_run_potions

#include "ai/playerbot/policy/heal/HealerRestPolicy.h"
#include "runtime/RunPotionPolicy.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace TortoiseBots::RunPotions;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

static Member Bot(std::uint8_t level, bool manaUser)
{
    Member m;
    m.hostBot = true;
    m.onRoster = true;
    m.level = level;
    m.manaUser = manaUser;
    return m;
}

// The required level of every potion of the two ladders, as the server's item data has it (ItemSparse.db2, core
// 0.1.43). A bot is never given a potion above its level, at any level a run is played on.
struct PotionLevel
{
    std::uint32_t item;
    std::uint8_t required;
};
static constexpr PotionLevel kRequired[] = {
    { 118, 1 }, { 858, 3 }, { 929, 12 }, { 1710, 21 }, { 3928, 35 }, { 13446, 45 },           // healing
    { 2455, 5 }, { 3385, 14 }, { 3827, 22 }, { 6149, 31 }, { 13443, 41 }, { 13444, 49 },      // mana
};

static unsigned RequiredLevelOf(std::uint32_t item)
{
    for (PotionLevel const& row : kRequired)
        if (row.item == item)
            return row.required;
    return 255;     // a potion of the ladder that this table does not know
}

static void EveryLevelCanDrinkWhatItIsGiven()
{
    for (unsigned level = 1; level <= 60; ++level)
    {
        std::vector<Order> const orders = PlanStock(true, false, true, { Bot(std::uint8_t(level), true) });
        for (Order const& order : orders)
            CHECK(RequiredLevelOf(order.item) <= level);
        if (level >= 13)
            CHECK(orders.size() == 2);      // a healing and a mana potion from 13 up
    }
}

static void WhoGetsWhat()
{
    // A warrior and a priest at 60: 5 Major Healing each, 5 Major Mana for the priest alone.
    std::vector<Member> const party = { Bot(60, false), Bot(60, true) };
    std::vector<Order> const out = PlanStock(true, false, true, party);
    CHECK(out.size() == 3);
    CHECK(out[0].member == 0 && out[0].item == 13446 && out[0].count == 5);
    CHECK(out[1].member == 1 && out[1].item == 13446 && out[1].count == 5);
    CHECK(out[2].member == 1 && out[2].item == 13444 && out[2].count == 5);
    // The best for the level, from the ladder the hired bots use.
    std::vector<Order> const low = PlanStock(true, false, true, { Bot(22, true) });
    CHECK(low.size() == 2 && low[0].item == 1710 && low[1].item == 3827);
    // Under level 5 there is no mana potion.
    CHECK(PlanStock(true, false, true, { Bot(4, true) }).size() == 1);
}

static void NotForTheseAndNotWithAPlayer()
{
    Member hired = Bot(60, true);
    hired.hired = true;
    Member ownAlt = Bot(60, true);
    ownAlt.playersOwn = true;
    Member character = Bot(60, true);
    character.hostBot = false;
    Member offRoster = Bot(60, true);
    offRoster.onRoster = false;
    CHECK(PlanStock(true, false, true, { hired, ownAlt, character, offRoster }).empty());
    CHECK(PlanStock(true, false, false, { hired, ownAlt, character, offRoster }).empty());
    // A real player in the party: nobody gets anything, at the start or at a rest.
    CHECK(PlanStock(true, true, true, { Bot(60, true) }).empty());
    CHECK(PlanStock(true, true, false, { Bot(60, true) }).empty());
    // The key off.
    CHECK(PlanStock(false, false, true, { Bot(60, true) }).empty());
    CHECK(PlanStock(false, false, false, { Bot(60, true) }).empty());
}

static void NothingTwice()
{
    Member full = Bot(60, true);
    full.healingHeld = 5;
    full.manaHeld = 5;
    CHECK(PlanStock(true, false, true, { full }).empty());
    CHECK(PlanStock(true, false, false, { full }).empty());
    // At a rest only the kind with fewer than 2 left comes again.
    Member some = Bot(60, true);
    some.healingHeld = 2;
    some.manaHeld = 1;
    std::vector<Order> const rest = PlanStock(true, false, false, { some });
    CHECK(rest.size() == 1 && rest[0].item == 13444 && rest[0].count == 5);
    // The start tops every bot that holds less than a full set.
    CHECK(PlanStock(true, false, true, { some }).size() == 2);
}

static void TankAndBags()
{
    // A tank gets no mana potions, whatever its class.
    Member tank = Bot(60, true);
    tank.tank = true;
    std::vector<Order> const out = PlanStock(true, false, true, { tank });
    CHECK(out.size() == 1 && out[0].item == 13446);
    // A stack never takes one of the last 4 free bag slots.
    CHECK(BagsTakeAStack(5));
    CHECK(!BagsTakeAStack(4));
    CHECK(!BagsTakeAStack(0));
}

static void TakeBack()
{
    CHECK(!TakesBack(false, true));
    CHECK(TakesBack(false, false));   // the bot left the run's party
    CHECK(TakesBack(true, true));     // a real player joined
}

static void DrinkLines()
{
    // The tank: below 30 % health, only in a run the server leads, with the key on.
    CHECK(TankPotionDue(true, true, true, 29));
    CHECK(!TankPotionDue(true, true, true, 30));
    CHECK(!TankPotionDue(false, true, true, 10));
    CHECK(!TankPotionDue(true, false, true, 10));
    CHECK(!TankPotionDue(true, true, false, 25));
    // The healer's mana potion line is already above the 35 % asked for, so no run raises it: it stays as it is.
    static_assert(ai::HealerRestStartManaPct >= 35, "the mana potion's high-water line fell below 35 %");
}

int main()
{
    EveryLevelCanDrinkWhatItIsGiven();
    WhoGetsWhat();
    NotForTheseAndNotWithAPlayer();
    NothingTwice();
    TankAndBags();
    TakeBack();
    DrinkLines();
    std::printf("test_run_potions: %d checks passed\n", checks);
    return 0;
}
