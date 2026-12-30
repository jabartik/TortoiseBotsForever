// Standalone test for trading with a hired companion.
//
//   g++ -std=c++17 -Wall -Wextra -I. tools/test_hire_trade_policy.cpp -o /tmp/test_hire_trade_policy

#include "../forever/src/host/player/TbPlayerAuthPure.h"
#include "../runtime/policy/hire/HireTradePolicy.h"
#include "../runtime/policy/hire/HireBagPolicy.h"
#include "../runtime/policy/hire/HireStockPolicy.h"

#include <cstdio>
#include <cstdlib>

using namespace TortoiseBots;
using namespace TortoiseBots::hiretrade;
using TortoiseBots::hirebags::HireItemMayLeave;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

// The trade verdict as the host asks it for a hire on a hire account, for the character `trader`.
static player::Verdict Ask(std::uint64_t trader, bool hired, bool dismissing, bool playersSession, bool inRun = false,
    std::uint64_t startMoney = 0)
{
    player::Caller caller;
    caller.account = 7;
    caller.guid = trader;
    player::BotFacts bot;
    bot.isBot = true;
    bot.account = 99;           // the hire account, never the player's
    bot.inRun = inRun;
    bot.groupLeader = 200;      // another group member leads the party
    bot.hirer = TradingHirer(hired, dismissing, playersSession, 100, startMoney);
    return player::DecideOwnerOrHirer(caller, bot);
}

int main()
{
    // The current hirer trades with his hire.
    CHECK(Ask(100, true, false, true) == player::Verdict::Allowed);
    // Everybody else is refused: another player, the group leader, a former hirer, a dismissal under way, a session
    // that is not a player's own.
    CHECK(Ask(101, true, false, true) == player::Verdict::NotYours);
    CHECK(Ask(200, true, false, true) == player::Verdict::NotYours);
    CHECK(Ask(100, false, false, true) == player::Verdict::NotYours);
    CHECK(Ask(100, true, true, true) == player::Verdict::NotYours);
    CHECK(Ask(100, true, false, false) == player::Verdict::NotYours);
    // A running dungeon run still refuses.
    CHECK(Ask(100, true, false, true, true) == player::Verdict::InRun);

    // Money: never what the hire began its service with, only what came on top (looted, or handed over).
    CHECK(MoneyMayLeave(true, 0, 0, kStartMoneyUnknown));
    CHECK(!MoneyMayLeave(true, 100, 100, 100));                 // the start money
    CHECK(!MoneyMayLeave(true, 51, 150, 100));                  // one copper into it
    CHECK(MoneyMayLeave(true, 50, 150, 100));                   // exactly what came on top
    CHECK(!MoneyMayLeave(true, 1, 40, 100));                    // spent below the start: nothing
    CHECK(MoneyMayLeave(true, 150, 150, 0));                    // no start money: all of it was handed or looted
    CHECK(!MoneyMayLeave(true, 1, 150, kStartMoneyUnknown));    // not recorded yet: nothing
    CHECK(MoneyMayLeave(false, 100, 100, kStartMoneyUnknown));  // pool bot, alt: never asked


    // Not provisioned yet (no start money recorded): nobody trades, the hirer included.
    CHECK(Ask(100, true, false, true, false, kStartMoneyUnknown) == player::Verdict::NotYours);
    CHECK(HireTradesNobody(true, false, false, false, kStartMoneyUnknown));
    CHECK(!HireTradesNobody(true, false, false, false, 0));
    CHECK(HireTradesNobody(true, true, false, false, 0));       // dismissal under way
    CHECK(!HireTradesNobody(false, false, false, false, kStartMoneyUnknown));   // pool bot, alt

    // The whole sequence on a hire that began with 100.
    {
        std::uint64_t floor = 100, purse = 100;
        std::unordered_set<std::uint64_t> received{ 5 };     // the hirer handed over item 5, worth 30
        purse += 30;                                          // ordered to sell it
        CHECK(MoneyMayLeave(true, 30, purse, floor));         // hands the 30 to the hirer
        purse -= 30;
        CHECK(!MoneyMayLeave(true, 30, purse, floor));        // no buyback out of the start money
        CHECK(!MoneyMayLeave(true, 1, purse, floor));         // nor any other purchase
        // Were such a purchase to go through anyway, it frees none of the start money.
        floor = StartMoneyAfter(HireSpend::Purchase, floor, purse, purse - 30);
        CHECK(floor == 100);
        CHECK(!MoneyMayLeave(true, 1, purse - 30, floor));
        purse += 30;                                          // loots 30
        CHECK(MoneyMayLeave(true, 30, purse, floor));         // now the buyback is its own money
        floor = StartMoneyAfter(HireSpend::Purchase, floor, purse, purse - 30);
        purse -= 30;                                          // the buyback
        NoteBoughtBack(received, 5);
        CHECK(floor == 100);
        CHECK(received.count(5) == 0);                        // its own purchase now, not received
        CHECK(!HireItemMayLeave(true, received.count(5) != 0, false, false));
        CHECK(!MoneyMayLeave(true, 1, purse, floor));         // the start money is all that is left
    }

    // Only what the server charges for a service comes off the start money, by the part taken from it.
    CHECK(StartMoneyAfter(HireSpend::ServerCharge, 100, 100, 60) == 60);     // a repair out of the start money
    CHECK(StartMoneyAfter(HireSpend::ServerCharge, 100, 150, 120) == 100);   // paid from what came on top
    CHECK(StartMoneyAfter(HireSpend::ServerCharge, 100, 150, 80) == 80);     // partly from each
    CHECK(StartMoneyAfter(HireSpend::ServerCharge, 100, 40, 39) == 99);      // only the charge itself
    CHECK(StartMoneyAfter(HireSpend::Purchase, 100, 100, 70) == 100);        // nothing bought lowers it
    CHECK(StartMoneyAfter(HireSpend::ServerCharge, kStartMoneyUnknown, 100, 40) == kStartMoneyUnknown);

    // A two-leg flight: the first fare in the order's scope, the second taken by the server in flight.
    {
        std::uint64_t floor = 100;
        floor = StartMoneyAfter(SpendOf(true, false, 30, 0), floor, 100, 70);
        floor = StartMoneyAfter(SpendOf(false, true, 40, 40), floor, 70, 30);
        CHECK(floor == 30);                                       // the second leg's fare counts
        CHECK(SpendOf(false, true, 41, 40) == HireSpend::Purchase);    // another amount in flight
        CHECK(SpendOf(false, false, 40, 40) == HireSpend::Purchase);   // the same amount on the ground
    }

    // At the auction house: a restocked stack (stock, unbound, never received) is not for sale, however much money the
    // hire has, and what a sale pays in is handed over only above the start money, like any other coin.
    {
        std::uint64_t const floor = 100;
        std::uint64_t purse = 500;                                    // well above the start money
        CHECK(TortoiseBots::hirestock::IsStockEntry(159));            // the ration water
        CHECK(MoneyMayLeave(true, 30, purse, floor));                 // the deposit is no obstacle
        CHECK(!HireItemMayLeave(true, false, true, false));           // the fresh stack stays
        CHECK(!HireItemMayLeave(true, true, true, false));            // also when a player once topped it up
        purse += 70;                                                  // proceeds of a sale come in
        CHECK(StartMoneyAfter(HireSpend::Purchase, floor, purse - 70, purse) == floor);
        CHECK(MoneyMayLeave(true, purse - floor, purse, floor));
        CHECK(!MoneyMayLeave(true, purse - floor + 1, purse, floor));
    }

    // An ended hire's number counts only on a hire account: a player's own character may have been given it again.
    CHECK(HireTradesNobody(false, false, true, true, kStartMoneyUnknown));
    CHECK(!HireTradesNobody(false, false, true, false, kStartMoneyUnknown));

    std::printf("PASS test_hire_trade_policy: %d checks\n", checks);
    return 0;
}
