// Standalone tests for the multi-trace policy (runtime/RunTraceMulti.h): up to
// four run traces at once, each bot in at most one trace, routing a hook by
// bot guid, and choosing which trace a stop ends.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_run_trace_multi.cpp -o /tmp/test_run_trace_multi
//   /tmp/test_run_trace_multi

#include "../runtime/RunTraceMulti.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace TortoiseBots::RunTrace;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)
#define CHECK_EQ(a, b) do { \
    ++checks; \
    if (!((a) == (b))) { \
        std::fprintf(stderr, "FAIL %s:%d: %s == %s\n", __FILE__, __LINE__, #a, #b); \
        std::exit(1); \
    } \
} while (0)

static TraceSlotInfo Slot(std::string const& runId, std::vector<uint64_t> const& scope,
    uint64_t requester = 1, uint64_t anchor = 100, bool wholeParty = true)
{
    TraceSlotInfo info;
    info.runId = runId;
    info.scope = scope;
    info.requesterGuid = requester;
    info.anchorGuid = anchor;
    info.wholeParty = wholeParty;
    return info;
}

// Two traces at once: each bot routes to its own trace, and a scope update
// never lets the other trace take it.
static void TestTwoTracesRecordOwnBots()
{
    MultiTraceRegistry reg;
    reg.Begin(0, Slot("r1", {11, 12}));
    reg.Begin(1, Slot("r2", {21, 22}));

    CHECK_EQ(reg.Route(11), 0u);
    CHECK_EQ(reg.Route(12), 0u);
    CHECK_EQ(reg.Route(21), 1u);
    CHECK_EQ(reg.Route(22), 1u);
    CHECK(reg.Route(99) == MultiTraceRegistry::kNoSlot);

    std::vector<uint64_t> accepted = reg.AssignScope(1, {12, 21, 23});
    CHECK(accepted.size() == 2);
    CHECK_EQ(accepted[0], 21u);
    CHECK_EQ(accepted[1], 23u);
    CHECK_EQ(reg.Route(12), 0u);
    CHECK_EQ(reg.Route(23), 1u);
}

// A bot already in one trace refuses a second trace and names the first.
static void TestRefusalForBotInTwoTraces()
{
    MultiTraceRegistry reg;
    reg.Begin(0, Slot("r1", {11, 12}));

    StartCheck busy = reg.CheckStart({12, 30});
    CHECK(busy.status == StartStatus::BotBusy);
    CHECK_EQ(busy.busyRunId, std::string("r1"));

    StartCheck ok = reg.CheckStart({30, 31});
    CHECK(ok.status == StartStatus::Ok);
}

// Stopping by run id ends that trace only.
static void TestStopByNameLeavesOtherRunning()
{
    MultiTraceRegistry reg;
    reg.Begin(0, Slot("r1", {11}));
    reg.Begin(1, Slot("r2", {21}));

    StopChoice pick = reg.FindStopById("r1");
    CHECK(pick.kind == StopKind::One);
    CHECK_EQ(pick.slot, 0u);
    reg.End(pick.slot);

    CHECK(!reg.Running(0));
    CHECK(reg.Running(1));
    CHECK(reg.Route(11) == MultiTraceRegistry::kNoSlot);
    CHECK_EQ(reg.Route(21), 1u);
    CHECK(reg.FindRunning("r1") == -1);
    CHECK(reg.FindRunning("r2") == 1);

    StopChoice missing = reg.FindStopById("nope");
    CHECK(missing.kind == StopKind::NotFound);
    CHECK(missing.runIds.size() == 1);
    CHECK_EQ(missing.runIds[0], std::string("r2"));
}

// Stop without a name: the only running trace, or the caller's one; with two
// running and none (or several) matching the caller it refuses and lists them.
static void TestStopWithoutNameTwoRunning()
{
    MultiTraceRegistry reg;
    reg.Begin(0, Slot("r1", {11}, 1));
    reg.Begin(1, Slot("r2", {21}, 2));

    std::array<bool, kMaxTraces> none{};
    StopChoice ambiguous = reg.FindStopOwn(none);
    CHECK(ambiguous.kind == StopKind::Ambiguous);
    CHECK(ambiguous.runIds.size() == 2);
    CHECK_EQ(ambiguous.runIds[0], std::string("r1"));
    CHECK_EQ(ambiguous.runIds[1], std::string("r2"));

    std::array<bool, kMaxTraces> own{};
    own[1] = true;
    StopChoice one = reg.FindStopOwn(own);
    CHECK(one.kind == StopKind::One);
    CHECK_EQ(one.slot, 1u);

    own[0] = true;
    CHECK(reg.FindStopOwn(own).kind == StopKind::Ambiguous);

    reg.End(0);
    reg.End(1);
    reg.Begin(2, Slot("r3", {31}, 3));
    StopChoice only = reg.FindStopOwn(none);
    CHECK(only.kind == StopKind::One);
    CHECK_EQ(only.slot, 2u);

    reg.End(2);
    CHECK(reg.FindStopOwn(none).kind == StopKind::None);
}

// Shutdown ends every running trace and clears every route.
static void TestShutdownWithTwo()
{
    MultiTraceRegistry reg;
    reg.Begin(0, Slot("r1", {11, 12}));
    reg.Begin(1, Slot("r2", {21}));
    reg.EndAll();

    CHECK(!reg.Running(0));
    CHECK(!reg.Running(1));
    CHECK(reg.Route(11) == MultiTraceRegistry::kNoSlot);
    CHECK(reg.Route(21) == MultiTraceRegistry::kNoSlot);
    CHECK(reg.RunningIds().empty());
}

// Four traces are the limit; the fifth is refused until one ends.
static void TestFifthIsRefused()
{
    MultiTraceRegistry reg;
    for (size_t i = 0; i < kMaxTraces; ++i)
        reg.Begin(i, Slot("r" + std::to_string(i), {100 + i}));
    StartCheck fifth = reg.CheckStart({200});
    CHECK(fifth.status == StartStatus::Full);

    reg.End(2);
    CHECK(reg.CheckStart({200}).status == StartStatus::Ok);
}

int main()
{
    TestTwoTracesRecordOwnBots();
    TestRefusalForBotInTwoTraces();
    TestStopByNameLeavesOtherRunning();
    TestStopWithoutNameTwoRunning();
    TestShutdownWithTwo();
    TestFifthIsRefused();
    std::printf("test_run_trace_multi: %d checks passed\n", checks);
    return 0;
}
