// Standalone regression test for FutureDestinations' reload state
// (ai/playerbot/policy/travel/TravelFutureDestinations.h) and the invalid-future log reason
// (ai/playerbot/TravelRepickPolicy.h). Assign -> invalidate -> reassign, plus a reload that
// advances the retained generation without retiring any quest entry (held stale future).

#include "../ai/playerbot/TravelRepickPolicy.h"
#include "../ai/playerbot/policy/travel/TravelFutureDestinations.h"

#include <cstdio>
#include <cstdlib>
#include <future>

using namespace ai;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

int main()
{
    // A fresh (never requested) value is invalid, not a reload.
    {
        FutureDestinations fresh;
        CHECK(!fresh.valid());
        CHECK(!fresh.reloaded());
        CHECK(TravelInvalidFutureReason(fresh.reloaded()) == "invalid");
    }

    std::promise<PartitionedTravelList> firstPromise;
    std::promise<PartitionedTravelList> secondPromise;
    FutureDestinations future;

    // Assignment: the pending search is current and its invalid-future row (if it ever lands there) is "invalid".
    future = firstPromise.get_future();
    CHECK(future.valid());
    CHECK(!future.reloaded());
    CHECK(TravelInvalidFutureReason(future.reloaded()) == "invalid");

    // Invalidation: the reload discarded the pending search, so the reason is "reloaded".
    future.InvalidateForReload();
    CHECK(!future.valid());
    CHECK(future.reloaded());
    CHECK(TravelInvalidFutureReason(future.reloaded()) == "reloaded");

    // Reassignment: a new request clears the reload state again.
    future = secondPromise.get_future();
    CHECK(future.valid());
    CHECK(!future.reloaded());
    CHECK(TravelInvalidFutureReason(future.reloaded()) == "invalid");

    // A reload that retires no quest entries only advances the generation. The held future is stale
    // (invalid) and must still report "reloaded", not "invalid".
    std::uint64_t const before = future.generation();
    std::uint64_t const after = AdvanceTravelDestinationGeneration();
    CHECK(after != before);
    CHECK(!future.valid());
    CHECK(future.reloaded());
    CHECK(TravelInvalidFutureReason(future.reloaded()) == "reloaded");

    // A request made after the reload is current and no longer reports a reload.
    std::promise<PartitionedTravelList> thirdPromise;
    future = thirdPromise.get_future();
    CHECK(future.valid());
    CHECK(!future.reloaded());
    CHECK(TravelInvalidFutureReason(future.reloaded()) == "invalid");

    std::printf("PASS test_travel_future_reload: %d checks\n", checks);
    return 0;
}
