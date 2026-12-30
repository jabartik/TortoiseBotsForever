// Standalone regression test for the travel path workers' gate (runtime/PathJobGate.h): workers run only inside a slice
// the world thread opens, never more than maxRunning at once, never two holding the logic token, a slice closes only once
// every worker is parked, a job longer than a slice goes on in the next one, the cap on queued jobs holds, an unqueued job
// never runs, and Stop releases every waiting worker.
//
// Build and run:
//   g++ -std=c++17 -O1 -Wall -Wextra -pthread tools/test_path_job_gate.cpp -o /tmp/test_path_job_gate
//   /tmp/test_path_job_gate

#include "../runtime/PathJobGate.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

using namespace TortoiseBots;
using namespace std::chrono_literals;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

namespace
{
// What the workers saw: how many ran at once, how many held the logic token at once, and whether any ran while the
// world thread said the world was not still.
struct Probe
{
    std::atomic<int> running{0};
    std::atomic<int> maxRunning{0};
    std::atomic<int> logic{0};
    std::atomic<int> maxLogic{0};
    std::atomic<bool> worldBusy{true};
    std::atomic<int> ranOutsideSlice{0};
    std::atomic<int> stepsDone{0};
    std::atomic<int> jobsDone{0};

    void Bump(std::atomic<int>& now, std::atomic<int>& max)
    {
        int const v = ++now;
        int m = max.load();
        while (v > m && !max.compare_exchange_weak(m, v)) {}
    }
    void Work(bool withLogic)
    {
        if (worldBusy.load())
            ++ranOutsideSlice;
        Bump(running, maxRunning);
        if (withLogic)
            Bump(logic, maxLogic);
        std::this_thread::sleep_for(300us);
        if (withLogic)
            --logic;
        --running;
    }
};

// One job: logic, then `steps` navmesh searches with logic between them, the way a route search alternates.
void RunJob(PathJobGate& gate, Probe& probe, int steps)
{
    probe.Work(true);
    for (int s = 0; s < steps; ++s)
    {
        gate.Leave(true);
        if (!gate.Enter(false))
            return;
        probe.Work(false);
        ++probe.stepsDone;
        gate.Leave(false);
        if (!gate.Enter(true))
            return;
        probe.Work(true);
    }
    ++probe.jobsDone;   // before Finish: the slice ends the moment the last job finishes, and the test reads this then
    gate.Finish();
}

std::vector<std::thread> StartWorkers(PathJobGate& gate, Probe& probe, int count, int steps)
{
    std::vector<std::thread> threads;
    for (int i = 0; i < count; ++i)
        threads.emplace_back([&gate, &probe, steps]
        {
            std::uint64_t id = 0;
            while (gate.TakeJob(id))
                RunJob(gate, probe, steps);
        });
    return threads;
}

// The world thread's side: slices of `sliceUs`, the world "busy" between them, until every job is done.
int DriveSlices(PathJobGate& gate, Probe& probe, std::chrono::microseconds slice, int maxSlices)
{
    int slices = 0;
    while (gate.Active() > 0 && slices < maxSlices)
    {
        probe.worldBusy = false;
        PathJobGate::SliceStats const stats = gate.RunSlice(slice);
        CHECK(probe.running.load() == 0);   // closed means parked: nobody runs once RunSlice returned
        probe.worldBusy = true;
        if (stats.opened)
            ++slices;
        std::this_thread::sleep_for(200us);   // the bot pass and the map update
    }
    return slices;
}
}

static void TestNoJobNoSlice()
{
    PathJobGate gate(3, 8);
    PathJobGate::SliceStats const stats = gate.RunSlice(5ms);
    CHECK(!stats.opened);
    CHECK(stats.waitedUs == 0);
}

static void TestWorkersOnlyInsideSlicesWithLimits()
{
    PathJobGate gate(3, 64);
    Probe probe;
    std::vector<std::thread> workers = StartWorkers(gate, probe, 6, 5);
    for (std::uint64_t id = 1; id <= 12; ++id)
        CHECK(gate.Submit(id));
    std::this_thread::sleep_for(5ms);
    CHECK(probe.stepsDone.load() == 0);   // nothing runs before the first slice
    int const slices = DriveSlices(gate, probe, 2ms, 10000);
    CHECK(gate.Active() == 0);
    CHECK(probe.jobsDone.load() == 12);
    CHECK(probe.stepsDone.load() == 60);
    CHECK(probe.ranOutsideSlice.load() == 0);
    CHECK(probe.maxRunning.load() <= 3);
    CHECK(probe.maxRunning.load() >= 2);   // the searches did overlap
    CHECK(probe.maxLogic.load() == 1);
    CHECK(slices > 1);                     // longer than one slice: the jobs went on in later ones
    gate.Stop();
    for (std::thread& t : workers)
        t.join();
}

static void TestSliceEndsEarlyWhenDone()
{
    PathJobGate gate(2, 8);
    Probe probe;
    std::vector<std::thread> workers = StartWorkers(gate, probe, 2, 0);
    CHECK(gate.Submit(7));
    probe.worldBusy = false;
    PathJobGate::SliceStats const stats = gate.RunSlice(std::chrono::microseconds(2000000));
    probe.worldBusy = true;
    CHECK(stats.opened);
    CHECK(stats.waitedUs < 1000000);   // the one job ended: no need to sit out the 2 s
    CHECK(probe.jobsDone.load() == 1);
    gate.Stop();
    for (std::thread& t : workers)
        t.join();
}

static void TestCapAndUnqueue()
{
    PathJobGate gate(1, 2);
    CHECK(gate.Submit(1));
    CHECK(gate.Submit(2));
    CHECK(!gate.Submit(3));   // the cap on queued + started jobs
    CHECK(gate.Unqueue(1));
    CHECK(!gate.Unqueue(1));
    CHECK(gate.Active() == 1);
    CHECK(gate.Submit(3));
    Probe probe;
    std::vector<std::thread> workers = StartWorkers(gate, probe, 1, 1);
    DriveSlices(gate, probe, 2ms, 1000);
    CHECK(probe.jobsDone.load() == 2);
    gate.Stop();
    for (std::thread& t : workers)
        t.join();
}

static void TestStopReleasesParkedWorkers()
{
    PathJobGate gate(2, 8);
    Probe probe;
    std::atomic<int> abandoned{0};
    std::vector<std::thread> workers;
    for (int i = 0; i < 2; ++i)
        workers.emplace_back([&]
        {
            std::uint64_t id = 0;
            while (gate.TakeJob(id))
            {
                // A job that parks at its first checkpoint and is never resumed by a slice.
                gate.Leave(true);
                if (!gate.Enter(false))
                {
                    ++abandoned;
                    gate.Abandon();   // parked when Stop came: no slot to give back, only the job
                    break;
                }
                gate.Leave(false);
                gate.Enter(true);
                gate.Finish();
            }
        });
    CHECK(gate.Submit(1));
    CHECK(gate.Submit(2));
    // A slice so short the jobs at most start; a started one parks at its checkpoint, waiting for the next slice.
    gate.RunSlice(std::chrono::microseconds(1));
    std::this_thread::sleep_for(2ms);
    gate.Stop();
    gate.WaitIdle();
    for (std::thread& t : workers)
        t.join();   // a worker parked in Enter or idle in TakeJob would hang here without Stop
    CHECK(!gate.Submit(9));
    CHECK(abandoned.load() <= 2);
}

static void TestSlowSearchUsesFollowingSliceBudgets()
{
    PathJobGate gate(1, 2);
    std::atomic<bool> searchStarted{false};
    std::thread worker([&]
    {
        std::uint64_t id = 0;
        if (!gate.TakeJob(id))
            return;
        gate.Leave(true);
        if (gate.Enter(false))
        {
            searchStarted = true;
            std::this_thread::sleep_for(65ms);
            gate.Leave(false);
        }
        gate.Abandon();
    });
    CHECK(gate.Submit(1));
    for (int pass = 0; pass < 100 && !searchStarted.load(); ++pass)
        gate.RunSlice(15ms);
    CHECK(searchStarted.load());
    worker.join();

    Probe probe;
    std::vector<std::thread> workers = StartWorkers(gate, probe, 1, 1);
    CHECK(gate.Submit(2));
    CHECK(!gate.RunSlice(8ms).opened);
    CHECK(!gate.RunSlice(8ms).opened);
    CHECK(probe.stepsDone.load() == 0);
    DriveSlices(gate, probe, 8ms, 1000);
    CHECK(probe.stepsDone.load() == 1);
    CHECK(gate.Active() == 0);
    gate.Stop();
    for (std::thread& thread : workers)
        thread.join();
}

static std::chrono::microseconds RunSlowJob(PathJobGate& gate, std::chrono::microseconds budget,
    std::chrono::microseconds work)
{
    CHECK(gate.Submit(1));
    std::thread worker([&]
    {
        std::uint64_t id = 0;
        if (gate.TakeJob(id))
        {
            std::this_thread::sleep_for(work);
            gate.Finish();
        }
    });
    auto const stats = gate.RunSlice(budget);
    CHECK(gate.Active() == 0);
    CHECK(stats.opened);
    CHECK(stats.waitedUs >= static_cast<std::uint64_t>(work.count()));
    worker.join();
    return std::chrono::microseconds(stats.waitedUs);
}

static void TestLongOverrunClosesTenPasses()
{
    PathJobGate gate(1, 1);
    RunSlowJob(gate, 8ms, 1508ms);
    CHECK(gate.Submit(2));
    for (int pass = 0; pass < 10; ++pass)
        CHECK(!gate.RunSlice(8ms).opened);
    CHECK(gate.RunSlice(8ms).opened);
}

static void TestSeveralSmallOverruns()
{
    PathJobGate gate(1, 1);
    auto debt = 0us;
    for (int pass = 0; pass < 3; ++pass)
        debt += RunSlowJob(gate, 100ms, 115ms) - 100ms;
    CHECK(gate.Submit(2));
    CHECK(!gate.RunSlice(debt).opened);
    CHECK(gate.RunSlice(8ms).opened);
}

static void TestChangedBudgetRepaysWhileIdle()
{
    PathJobGate gate(1, 1);
    RunSlowJob(gate, 20ms, 150ms);
    for (int pass = 0; pass < 9; ++pass)
        CHECK(!gate.RunSlice(8ms).opened);
    CHECK(gate.Submit(2));
    CHECK(!gate.RunSlice(8ms).opened);
    CHECK(gate.RunSlice(8ms).opened);
}

int main()
{
    TestNoJobNoSlice();
    TestWorkersOnlyInsideSlicesWithLimits();
    TestSliceEndsEarlyWhenDone();
    TestCapAndUnqueue();
    TestStopReleasesParkedWorkers();
    TestSlowSearchUsesFollowingSliceBudgets();
    TestLongOverrunClosesTenPasses();
    TestSeveralSmallOverruns();
    TestChangedBudgetRepaysWhileIdle();
    std::printf("test_path_job_gate: %d checks passed\n", checks);
    return 0;
}
