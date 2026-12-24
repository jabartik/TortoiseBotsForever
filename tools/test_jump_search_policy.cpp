#include "../ai/playerbot/JumpSearchPolicy.h"

#include <cstdint>
#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

namespace
{
std::uint32_t g_now = 1000;
std::uint32_t Clock() { return g_now; }

// One bot's try as the action runs it: up to `wanted` searches of `costMs` each. Returns how many ran.
int Try(ai::JumpSearchBudget& budget, std::uint64_t turn, int wanted, std::uint32_t costMs)
{
    ai::JumpSearchMeter meter(budget, turn, &Clock);
    int ran = 0;
    while (ran < wanted && meter.MaySearch())
    {
        g_now += costMs;
        ++ran;
    }
    return ran;
}

// `bots` bots all try in one server turn: the searches together stop at the budget, however many ask.
void CheckOneTurn(int bots)
{
    ai::JumpSearchBudget budget;
    int searches = 0;
    for (int i = 0; i < bots; ++i)
        searches += Try(budget, 7, 800, 4);
    CHECK(searches == 13); // the last one starts under 50 ms and ends at 52
    CHECK(!budget.Left(7));
    CHECK(Try(budget, 8, 800, 4) == 13); // the next turn has its own 50 ms
}

void TestBudget()
{
    CheckOneTurn(5);
    CheckOneTurn(40);

    // What one bot leaves over, the next one gets.
    ai::JumpSearchBudget budget;
    CHECK(Try(budget, 1, 5, 4) == 5); // 20 ms
    CHECK(Try(budget, 1, 800, 4) == 8); // 20 + 32 = 52
    CHECK(Try(budget, 1, 800, 4) == 0);

    // The clock's wrap does not empty or refill the pot.
    g_now = 0xFFFFFFF0u;
    CHECK(Try(budget, 2, 800, 4) == 13);

    // The time of the last search is charged also when the try ends without asking again.
    ai::JumpSearchBudget last;
    CHECK(Try(last, 3, 1, 60) == 1);
    CHECK(!last.Left(3));

    // A try says whether it got a search at all (none: it was no try) and whether the budget cut it.
    ai::JumpSearchBudget empty;
    empty.Charge(4, 50);
    ai::JumpSearchMeter refused(empty, 4, &Clock);
    CHECK(!refused.MaySearch());
    CHECK(refused.Cut());
    CHECK(!refused.Searched());
    ai::JumpSearchMeter served(empty, 5, &Clock);
    CHECK(!served.Cut());
    CHECK(served.MaySearch());
    CHECK(served.Searched());
}

// A player above the bots: no random point needs a search, only probes. The loop still ends when the pot is empty,
// and does not start on an empty one.
void TestProbingWithoutSearches()
{
    ai::JumpSearchBudget budget;
    ai::JumpSearchMeter meter(budget, 1, &Clock);
    int probes = 0;
    while (probes < 500 && meter.TimeLeft())
    {
        g_now += 2;
        ++probes;
    }
    CHECK(probes == 25);
    CHECK(!meter.Searched());
    CHECK(meter.Tried()); // it used the pot up, so the bot waits as after any failed try
    ai::JumpSearchMeter next(budget, 1, &Clock);
    CHECK(!next.TimeLeft());
    CHECK(!next.MaySearch());
    CHECK(!next.Tried()); // the time was gone before it began
}

// Only a few searches from the bot's own spot, the line to the target first; the other take-offs keep the rest.
void TestOwnSpot()
{
    ai::JumpSearchBudget budget;
    ai::JumpSearchMeter meter(budget, 1, &Clock);
    int own = 0;
    while (own < 18 && meter.MaySearchOwnSpot())
    {
        g_now += 4;
        ++own;
    }
    CHECK(own == 6);
    CHECK(!meter.Cut());
    CHECK(meter.MaySearch()); // a random point is still searched
    CHECK(ai::JumpDirectionTurn(0) == 0);
    CHECK(ai::JumpDirectionTurn(1) == 1);
    CHECK(ai::JumpDirectionTurn(2) == -1);
    bool seen[8] = {};
    for (int i = 0; i < ai::kJumpDirections; ++i)
        seen[(ai::JumpDirectionTurn(i) + 8) % 8] = true;
    for (bool one : seen)
        CHECK(one);
}

// The automatic tries of a turn do not take a player's order's time.
void TestOrderPot()
{
    CHECK(Try(ai::WorldJumpSearchBudget(false), 9, 800, 4) == 13);
    CHECK(!ai::WorldJumpSearchBudget(false).Left(9));
    CHECK(Try(ai::WorldJumpSearchBudget(true), 9, 800, 4) == 13);
}

void TestPause()
{
    ai::JumpRetryPause pause;
    CHECK(!pause.Waits(5000, 0.f, 0.f, 0.f)); // never failed
    pause.Failed(5000, 100.f, 200.f, 30.f);
    CHECK(pause.Waits(5000, 100.f, 200.f, 30.f));
    CHECK(pause.Waits(14999, 100.f, 200.f, 30.f));
    CHECK(!pause.Waits(15000, 100.f, 200.f, 30.f)); // 10 s are over
    CHECK(pause.Waits(6000, 110.f, 200.f, 30.f)); // the player moved 10 yd: still waits
    CHECK(!pause.Waits(6000, 110.1f, 200.f, 30.f)); // more than 10 yd: try again
    CHECK(!pause.Waits(6000, 100.f, 200.f, 41.f)); // also up or down
    pause.Clear(); // a try worked
    CHECK(!pause.Waits(6000, 100.f, 200.f, 30.f));
    pause.Failed(0xFFFFFF00u, 0.f, 0.f, 0.f); // the clock wraps during the pause
    CHECK(pause.Waits(0x00000100u, 0.f, 0.f, 0.f));
}

void TestCheapTests()
{
    float const rise = ai::JumpMaxRise(7.96f);
    CHECK(rise > 1.6f && rise < 1.7f);
    CHECK(ai::JumpCanRiseTo(95.f, 96.6f, rise));
    CHECK(!ai::JumpCanRiseTo(95.f, 96.7f, rise));
    CHECK(ai::JumpCanRiseTo(95.f, 40.f, rise)); // down is always a jump
    CHECK(ai::JumpLandingCanWalk(45.f, 40.f)); // snapped path ends may be a little shorter than the straight line
    CHECK(!ai::JumpLandingCanWalk(45.1f, 40.f));
}
}

int main()
{
    TestBudget();
    TestProbingWithoutSearches();
    TestOwnSpot();
    TestOrderPot();
    TestPause();
    TestCheapTests();
    std::cout << "test_jump_search_policy: OK\n";
    return 0;
}
