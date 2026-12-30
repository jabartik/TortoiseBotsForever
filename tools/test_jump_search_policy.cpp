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
int Try(ai::JumpSearchBudget& budget, std::uint64_t turn, int wanted, std::uint32_t costMs, bool order = false)
{
    ai::JumpSearchMeter meter(budget, turn, &Clock, order);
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

// Two players order a jump in one turn and the first uses the time up: the second is kept and served in the next turn,
// before the bots' own searches. One pot: orders and bots together stay at 50 ms (13 searches of 4) a turn.
void TestOrderKept()
{
    ai::JumpSearchBudget& budget = ai::WorldJumpSearchBudget();
    ai::JumpOrderKept kept;
    CHECK(Try(budget, 1, 800, 4, true) == 13);
    {
        ai::JumpSearchMeter second(budget, 1, &Clock, true);
        CHECK(!second.MaySearch());
        CHECK(!second.Tried()); // no wait for a try that was none
        kept.After(second.Short(), false, 1000, false);
    }
    CHECK(kept.Due(1050, false));
    for (int i = 0; i < 40; ++i)
        CHECK(Try(budget, 2, 800, 4) == 0); // the bots' own searches leave turn 2 to the orders
    CHECK(Try(budget, 2, 5, 4, true) == 5);
    kept.After(false, true, 1050, false);
    CHECK(!kept.Due(1060, false));
    CHECK(Try(budget, 3, 800, 4) == 13);
    CHECK(Try(budget, 3, 800, 4, true) == 0);
    // Also one that got only the rest of a turn comes short; one that had a whole turn's time does not.
    CHECK(Try(budget, 4, 800, 4) == 0); // the order of turn 3 came short
    CHECK(Try(budget, 5, 12, 4) == 12);
    ai::JumpSearchMeter rest(budget, 5, &Clock, true);
    CHECK(rest.MaySearch());
    g_now += 4;
    CHECK(!rest.MaySearch() && rest.Short());
    ai::JumpSearchMeter whole(budget, 6, &Clock, true);
    while (whole.MaySearch())
        g_now += 4;
    CHECK(!whole.Short());
    // Two seconds from the first time, however often it comes short again; a new order starts anew.
    kept.After(true, false, 5000, false);
    kept.After(true, true, 6500, false);
    CHECK(kept.Due(6999, false));
    CHECK(!kept.Due(7000, false));
    kept.After(true, false, 8000, false);
    kept.After(true, false, 9500, false);
    CHECK(kept.Due(11000, false));
}

// One try from the bot's own spot as CanJumpFromHere runs it, only +90 degrees working: the straight direction, then
// the other seven from where the last try stopped.
bool Plus90(std::uint64_t turn, ai::JumpSearchResume& resume, float botX = 0.0f, float targetX = 40.0f)
{
    ai::JumpSearchBudget budget;
    ai::JumpSearchMeter meter(budget, turn, &Clock);
    resume.Start(botX, 0.f, 0.f, targetX, 0.f, 0.f);
    auto const ask = [&](int direction) { if (!meter.MaySearchOwnSpot()) return false; g_now += 4; return ai::JumpDirectionTurn(direction) == 2; };
    ai::JumpSearchResume straight;
    if (ai::JumpDirectionsFrom(meter, straight, 1, [&](int, int) { return ask(0); }))
        return true;
    return ai::JumpDirectionsFrom(meter, resume, ai::kJumpDirections - 1, [&](int d, int) { return ask(1 + d); });
}

void TestResume()
{
    ai::JumpSearchResume resume;
    CHECK(!Plus90(1, resume)); // six searches: straight and 45 degrees either side
    CHECK(resume.stopped);
    CHECK(Plus90(2, resume, 2.0f, 42.0f)); // both moved 2 yd: it goes on at 90 degrees
    CHECK(!resume.stopped);
    CHECK(!Plus90(3, resume));
    CHECK(!Plus90(4, resume, 3.5f)); // the bot moved more than 3 yd: from the start
    CHECK(!Plus90(5, resume, 3.5f, 44.0f)); // so did the target
    CHECK(Plus90(6, resume, 3.5f, 44.0f));
}

// 'jump tome' got no time, then 'jump inplace': the kept order is gone.
void TestNewOrderDrops()
{
    ai::JumpOrderKept kept;
    kept.After(true, false, 1000, false);
    kept.Heard(false, false); // the bot's own jump
    kept.Heard(true, true);   // the kept order's retry
    CHECK(kept.Due(1100, false));
    kept.Heard(true, false);
    CHECK(!kept.Due(1200, false));
}

// A fight begun after the order drops it; an order given in a fight is still tried again in it.
void TestFightDrops()
{
    ai::JumpOrderKept kept;
    kept.After(true, false, 1000, false);
    CHECK(kept.Due(1100, false));
    CHECK(!kept.Due(1200, true));
    CHECK(!kept.Due(1300, false));
    kept.After(true, false, 2000, true);
    CHECK(kept.Due(2100, true));
    kept.After(true, true, 2200, true);
    CHECK(kept.Due(2300, true));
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
    TestOrderKept();
    TestResume();
    TestNewOrderDrops();
    TestFightDrops();
    TestPause();
    TestCheapTests();
    std::cout << "test_jump_search_policy: OK\n";
    return 0;
}
