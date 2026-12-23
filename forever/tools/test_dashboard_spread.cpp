// Standalone check for the telemetry sender's pacing (forever/src/dash/TbDashboardSpreadPure.h):
//   g++ -std=c++17 -Wall -Wextra forever/tools/test_dashboard_spread.cpp -o /tmp/test_dashboard_spread && /tmp/test_dashboard_spread
#include "../src/dash/TbDashboardSpreadPure.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace TortoiseBots::dashboard_spread;

namespace
{
// Runs one window the way the sender does: the cycle's tick, then one world tick of `tickMs` after the other until the next
// cycle is due, which first sends whatever is left. Returns the most datagrams any one tick sent.
std::size_t Window(std::size_t total, std::uint32_t tickMs, std::uint32_t intervalMs, std::vector<int>& times, std::size_t& left)
{
    std::size_t sent = 0, most = 0;
    for (std::uint32_t elapsed = 0; elapsed < intervalMs; elapsed += tickMs)
    {
        std::size_t const due = Due(total, elapsed, intervalMs);
        CHECK(due >= sent && due <= total);
        most = std::max(most, due - sent);
        for (; sent < due; ++sent)
            ++times[sent];
    }
    left = total - sent;
    for (; sent < total; ++sent)
        ++times[sent];
    return most;
}

void TestEveryDatagramOncePerWindowAndFewATick()
{
    for (std::size_t total : { std::size_t(1), std::size_t(3), std::size_t(12), std::size_t(25) })
        for (std::uint32_t tickMs : { 10u, 50u, 100u })
        {
            std::vector<int> times(total, 0);
            std::size_t left = 0;
            std::size_t const most = Window(total, tickMs, 2000, times, left);
            for (int const count : times)
                CHECK(count == 1);
            CHECK(left == 0);                       // nothing is pushed into the next cycle's tick
            CHECK(most <= 1 + total * tickMs / 1800);
        }
    // 450 bots in batches of 40 at 50 ms ticks: one batch a tick instead of twelve.
    std::vector<int> times(12, 0);
    std::size_t left = 0;
    std::size_t const most = Window(12, 50, 2000, times, left);
    std::cout << "450 bots, 50 ms ticks: at most " << most << " of 12 batches in one tick\n";
    CHECK(most == 1);
    CHECK(Due(12, 0, 2000) == 1);                   // the first goes with the heartbeat
    CHECK(Due(0, 0, 2000) == 0);
    CHECK(Due(12, 5000, 2000) == 12);               // a long tick: everything that is left
}

// 450 bots at a 15 s interval: the daemon drops a cycle that is not complete 10 s after its first batch.
void TestALongIntervalStillFinishesBeforeTheDaemonGivesUp()
{
    std::size_t sent = 0;
    std::uint32_t last = 0;
    for (std::uint32_t elapsed = 0; elapsed < 15000 && sent < 12; elapsed += 50)
        if (std::size_t const due = Due(12, elapsed, 15000); due > sent)
        {
            sent = due;
            last = elapsed;
        }
    std::cout << "15 s interval: the last of 12 batches goes out at " << last << " ms\n";
    CHECK(sent == 12);
    CHECK(last < 10000);
}

// Nothing listens: the host answers each sent datagram "port unreachable", and the next send gets that answer instead of
// going out. So every other heartbeat is refused; the sender must stay quiet through the ones that are not.
void TestQuietWhileNothingListens()
{
    Listener listener;
    CHECK(!NoteBeat(listener, false) && !listener.quiet);
    CHECK(!NoteBeat(listener, true) && listener.quiet);
    for (int i = 0; i < 20; ++i)
    {
        CHECK(!NoteBeat(listener, i % 2 == 1));
        CHECK(listener.quiet);
    }
    // Somebody listens again: three heartbeats in a row go out unrefused, and the full feed is back.
    CHECK(!NoteBeat(listener, false) && listener.quiet);
    CHECK(!NoteBeat(listener, false) && listener.quiet);
    CHECK(NoteBeat(listener, false) && !listener.quiet);
    CHECK(!NoteBeat(listener, false) && !listener.quiet);
}
}

// The daemon restarts right after a refresh in quiet mode: it gets SERVER_INFO again on the next cycle, and that send is
// none of the hourly log's sixty and does not move the minute's clock.
void TestServerInfoAgainAfterARestart()
{
    InfoDue const first = ServerInfoDue(false, false, 2000);
    CHECK(first.send && first.counted);                             // the sender's first one, as ever

    Listener listener;
    CHECK(!NoteBeat(listener, true) && listener.quiet);             // the daemon is gone; the refresh has just gone out
    CHECK(!NoteBeat(listener, false));
    CHECK(!NoteBeat(listener, false));
    CHECK(NoteBeat(listener, false));                               // it is back
    InfoDue const again = ServerInfoDue(false, true, 8000);
    CHECK(again.send && !again.counted);
    InfoDue const quietMinute = ServerInfoDue(true, false, 10000);
    CHECK(!quietMinute.send && !quietMinute.counted);
    InfoDue const minute = ServerInfoDue(true, false, 60000);
    CHECK(minute.send && minute.counted);
    InfoDue const both = ServerInfoDue(false, true, 60000);         // back on the very cycle the minute is due: not skipped
    CHECK(both.send && both.counted);
}

int main()
{
    TestServerInfoAgainAfterARestart();
    TestEveryDatagramOncePerWindowAndFewATick();
    TestALongIntervalStillFinishesBeforeTheDaemonGivesUp();
    TestQuietWhileNothingListens();
    std::cout << "dashboard spread: PASS\n";
    return 0;
}
