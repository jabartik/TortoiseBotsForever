// Standalone test for trading with a hired companion.
//
//   g++ -std=c++17 -Wall -Wextra -I. tools/test_hire_trade_policy.cpp -o /tmp/test_hire_trade_policy

#include "../forever/src/host/player/TbPlayerAuthPure.h"
#include "../runtime/policy/hire/HireTradePolicy.h"

#include <cstdio>
#include <cstdlib>

using namespace TortoiseBots;
using namespace TortoiseBots::hiretrade;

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

    // Start money the hire has spent is gone: what it loots afterwards is its to give.
    CHECK(StartMoneyAfter(100, 40) == 40);
    CHECK(StartMoneyAfter(100, 150) == 100);
    CHECK(StartMoneyAfter(kStartMoneyUnknown, 40) == kStartMoneyUnknown);
    CHECK(MoneyMayLeave(true, 30, 70, StartMoneyAfter(100, 40)));    // spent down to 40, then looted 30
    CHECK(!MoneyMayLeave(true, 31, 70, StartMoneyAfter(100, 40)));

    // An ended hire's number counts only on a hire account: a player's own character may have been given it again.
    CHECK(HireTradesNobody(false, false, true, true, kStartMoneyUnknown));
    CHECK(!HireTradesNobody(false, false, true, false, kStartMoneyUnknown));

    std::printf("PASS test_hire_trade_policy: %d checks\n", checks);
    return 0;
}
