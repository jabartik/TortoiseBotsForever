// Standalone regression test for the travel future retire policy
// (ai/playerbot/policy/travel/TravelFutureRetirePolicy.h): a quest reload must
// not wait on a bot's pending async travel search.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_travel_future_retire.cpp -o /tmp/test_travel_future_retire
//   /tmp/test_travel_future_retire

#include "../ai/playerbot/policy/travel/TravelFutureRetirePolicy.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <thread>
#include <vector>

using namespace ai;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

static void TestPendingFutureRetireDoesNotWait()
{
    std::atomic<bool> started{ false };
    std::future<int> pending = std::async(std::launch::async, [&started] {
        started = true;
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        return 7;
    });
    while (!started)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));

    std::vector<std::future<int>> retired;
    auto const start = std::chrono::steady_clock::now();
    CHECK(RetirePendingFuture(std::move(pending), retired));
    auto const ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start).count();
    // Never waits for the still-running worker.
    CHECK(ms < 100);
    CHECK(!pending.valid());
    CHECK(retired.size() == 1);
    CHECK(retired[0].valid());

    // A still-running retired future stays in the list.
    SweepRetiredFutures(retired);
    CHECK(retired.size() == 1);

    // Once the worker is done, the sweep drops it without blocking.
    retired[0].wait();
    SweepRetiredFutures(retired);
    CHECK(retired.empty());
}

static void TestReadyFutureIsDroppedAtOnce()
{
    std::promise<int> readyPromise;
    readyPromise.set_value(3);
    std::future<int> ready = readyPromise.get_future();
    std::vector<std::future<int>> retired;
    CHECK(!RetirePendingFuture(std::move(ready), retired));
    CHECK(retired.empty());
    CHECK(!ready.valid());
}

static void TestDeferredFutureIsNotRun()
{
    std::atomic<bool> ran{ false };
    std::future<int> deferred = std::async(std::launch::deferred, [&ran] {
        ran = true;
        return 1;
    });
    std::vector<std::future<int>> retired;
    CHECK(!RetirePendingFuture(std::move(deferred), retired));
    CHECK(retired.empty());
    CHECK(!ran);
    CHECK(!deferred.valid());
}

static void TestDrainWaitsOnlyForRunningFutures()
{
    std::atomic<int> ran{ 0 };
    std::vector<std::future<int>> retired;
    retired.push_back(std::async(std::launch::async, [&ran] {
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
        ++ran;
        return 5;
    }));
    retired.push_back(std::async(std::launch::deferred, [&ran] {
        ++ran;
        return 6;
    }));
    DrainRetiredFutures(retired);
    CHECK(retired.empty());
    CHECK(ran == 1); // the async search finished; the deferred one never starts
}

static void TestSweepKeepsPendingAndDropsDone()
{
    std::vector<std::future<int>> retired;
    retired.push_back(std::async(std::launch::async, [] {
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        return 1;
    }));
    std::promise<int> done;
    done.set_value(2);
    retired.push_back(done.get_future());
    CHECK(retired.size() == 2);
    SweepRetiredFutures(retired);
    CHECK(retired.size() == 1);
    DrainRetiredFutures(retired);
    CHECK(retired.empty());
}

int main()
{
    TestPendingFutureRetireDoesNotWait();
    TestReadyFutureIsDroppedAtOnce();
    TestDeferredFutureIsNotRun();
    TestDrainWaitsOnlyForRunningFutures();
    TestSweepKeepsPendingAndDropsDone();
    std::printf("travel future retire: all %d checks passed\n", checks);
    return 0;
}
