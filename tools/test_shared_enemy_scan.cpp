// The enemy lists' scan clock (ai/playerbot/SharedEnemyScanPolicy.h): three lists of one bot, with the key off (one clock,
// each list its own result) and on (one raw result every list filters). The value cache is the real one.
#include "../ai/playerbot/SharedEnemyScanPolicy.h"
#include "../ai/playerbot/strategy/ValueRefreshPolicy.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>

#define CHECK(x, what) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " << what << "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

namespace
{
    float const kShared = 60.0f;

    struct List
    {
        float range;
        std::time_t checked;
        std::uint32_t dataMs;
        std::uint32_t maxAgeMs;
    };

    struct Result
    {
        std::uint32_t maxAgeMs[3];
        std::uint32_t wideScans;    // grid scans at the shared range
        std::uint32_t shortScans;   // grid scans at a list's own shorter range
    };

    // `stepMs` between AI updates, `seconds` long. Each update reads the three lists in order: two 60 yd lists and one of
    // 8 yd (`order` rotates who reads first).
    Result Run(bool keyOn, bool fullRate, std::uint32_t stepMs, std::uint32_t seconds, std::uint32_t phaseMs, int order)
    {
        List lists[3] = { { 60.0f, 0, 0, 0 }, { 60.0f, 0, 0, 0 }, { 8.0f, 0, 0, 0 } };
        EnemyScanStamp stored;
        std::uint32_t lastScanMs = 0;
        std::uint32_t const start = 100000;
        std::uint32_t update = 0;
        Result result{ { 0, 0, 0 }, 0, 0 };
        for (List& list : lists)
            list.dataMs = start;
        for (std::uint32_t now = start; now < start + seconds * 1000; now += stepMs)
        {
            ++update;
            std::time_t const second = static_cast<std::time_t>(now / 1000);
            for (int i = 0; i < 3; ++i)
            {
                int const index = (i + order) % 3;
                List& list = lists[index];
                if (ValueNeedsRefresh(second, list.checked, 2, false, true))
                {
                    list.checked = second;
                    if (keyOn)
                    {
                        EnemyScanRead const read{ now, update, 1, 0, phaseMs, list.range, fullRate };
                        switch (PlanEnemyScan(stored, read, kShared))
                        {
                            case EnemyScanPlan::UseStored:
                                list.dataMs = stored.timeMs;
                                break;
                            case EnemyScanPlan::ScanStored:
                                stored = EnemyScanStamp{ now, update, 1, 0, kShared };
                                list.dataMs = now;
                                ++result.wideScans;
                                break;
                            case EnemyScanPlan::ScanOwn:
                                list.dataMs = now;
                                ++(list.range < kShared ? result.shortScans : result.wideScans);
                                break;
                            default:
                                break;
                        }
                    }
                    else if (fullRate || !EnemyScanClockFresh(lastScanMs != 0, now - lastScanMs, now, phaseMs))
                    {
                        lastScanMs = now;
                        list.dataMs = now;
                        ++(list.range < kShared ? result.shortScans : result.wideScans);
                    }
                }
                list.maxAgeMs = std::max(list.maxAgeMs, now - list.dataMs);
            }
        }
        for (int i = 0; i < 3; ++i)
            result.maxAgeMs[i] = lists[i].maxAgeMs;
        return result;
    }
}

int main()
{
    // The cadence itself.
    CHECK(!EnemyScanClockFresh(false, 0, 500, 0), "a bot that never scanned scans");
    CHECK(EnemyScanClockFresh(true, 999, 500, 0), "a 999 ms old scan stands");
    CHECK(!EnemyScanClockFresh(true, 1000, 500, 0), "a second old scan is renewed");
    CHECK(!EnemyScanClockFresh(true, 10, 1050, 0), "the bot's phase window renews");
    CHECK(!EnemyScanClockFresh(true, 1500, 500, 0), "never older than the cap");

    // Today (key off), one think a second and a phase window never hit: the first list is fresh, the others starve.
    for (int order = 0; order < 3; ++order)
    {
        Result const off = Run(false, false, 1000, 60, 500, order);
        CHECK(off.maxAgeMs[order] < 1500, "key off: the first list read is fresh");
        CHECK(off.maxAgeMs[(order + 1) % 3] >= 9000, "key off: the second list goes stale for many seconds");
        CHECK(off.maxAgeMs[(order + 2) % 3] >= 9000, "key off: the third list goes stale for many seconds");
    }

    // Key on: no list is older than the first list is today, at any cadence, phase or read order.
    for (std::uint32_t step : { 50u, 100u, 700u, 1000u, 1300u })
        for (std::uint32_t phase : { 0u, 500u, 950u })
            for (int order = 0; order < 3; ++order)
            {
                Result const off = Run(false, false, step, 120, phase, order);
                Result const on = Run(true, false, step, 120, phase, order);
                for (int i = 0; i < 3; ++i)
                {
                    if (on.maxAgeMs[i] > std::max(off.maxAgeMs[order], kEnemyScanMaxAgeMs))
                    {
                        std::cerr << "list " << i << " served " << on.maxAgeMs[i] << " ms old (step " << step
                                  << ", phase " << phase << ", order " << order << ")\n";
                        CHECK(false, "key on: every list is as fresh as the first list is today");
                    }
                }
                CHECK(on.wideScans <= 120, "key on: at most one wide scan a second");
            }

    // An 8 yd scan never counts as the 60 yd scan.
    {
        EnemyScanStamp const none;
        EnemyScanRead read{ 5000, 3, 1, 0, 500, 8.0f, false };
        CHECK(PlanEnemyScan(none, read, kShared) == EnemyScanPlan::ScanOwn, "a short list with nothing stored scans only its own range");
        EnemyScanStamp const shortStored{ 5000, 3, 1, 0, 8.0f };
        read.range = 60.0f;
        CHECK(PlanEnemyScan(shortStored, read, kShared) == EnemyScanPlan::ScanStored, "an 8 yd result never serves a 60 yd list");
        read.range = 100.0f;
        EnemyScanStamp const wide{ 5000, 3, 1, 0, kShared };
        CHECK(PlanEnemyScan(wide, read, kShared) == EnemyScanPlan::ScanOwn, "a longer range scans for itself");
    }

    // In combat (full rate) a stored result serves the same AI update only.
    {
        EnemyScanStamp const wide{ 5000, 7, 1, 0, kShared };
        EnemyScanRead read{ 5002, 7, 1, 0, 500, 60.0f, true };
        CHECK(PlanEnemyScan(wide, read, kShared) == EnemyScanPlan::UseStored, "same update: shared");
        read.range = 8.0f;
        CHECK(PlanEnemyScan(wide, read, kShared) == EnemyScanPlan::UseStored, "same update: a short list shares too");
        read.range = 60.0f;
        read.update = 8;
        read.nowMs = 5050;
        CHECK(PlanEnemyScan(wide, read, kShared) == EnemyScanPlan::ScanStored, "the next update scans again");
        read.range = 8.0f;
        CHECK(PlanEnemyScan(wide, read, kShared) == EnemyScanPlan::ScanOwn, "the next update: a short list scans its range");
        // A read between two AI updates (another bot's run facts) does not stretch "the same update" in time.
        read = EnemyScanRead{ 5000 + kEnemyScanSameUpdateMs, 7, 1, 0, 500, 60.0f, true };
        CHECK(PlanEnemyScan(wide, read, kShared) == EnemyScanPlan::ScanStored, "same update number, later: scan");

        Result const off = Run(false, true, 50, 30, 500, 0);
        Result const on = Run(true, true, 50, 30, 500, 0);
        CHECK(off.wideScans == 60 && off.shortScans == 30, "combat today: each list scans each second");
        CHECK(on.wideScans == 30 && on.shortScans == 0, "combat key on: one scan a second serves the three lists");
        for (int i = 0; i < 3; ++i)
            CHECK(on.maxAgeMs[i] == off.maxAgeMs[i], "combat: the same age as today");
    }

    // Out of combat a stored result stands at most for the cadence, and never across maps.
    {
        EnemyScanStamp const wide{ 5000, 7, 1, 4, kShared };
        EnemyScanRead read{ 5900, 25, 1, 4, 500, 60.0f, false };
        CHECK(PlanEnemyScan(wide, read, kShared) == EnemyScanPlan::UseStored, "900 ms later: shared");
        read.instanceId = 5;
        CHECK(PlanEnemyScan(wide, read, kShared) == EnemyScanPlan::ScanStored, "another instance: scan");
        read = EnemyScanRead{ 5900, 25, 0, 4, 500, 60.0f, false };
        CHECK(PlanEnemyScan(wide, read, kShared) == EnemyScanPlan::ScanStored, "another map: scan");
        read = EnemyScanRead{ 6500, 25, 1, 4, 700, 8.0f, false };
        CHECK(PlanEnemyScan(wide, read, kShared) == EnemyScanPlan::ScanOwn, "1.5 s later: too old");
    }

    // A sight distance with a fraction: the whole-yard qualifier still counts as the wide scan.
    {
        EnemyScanStamp const none;
        EnemyScanRead const read{ 5000, 3, 1, 0, 500, 60.0f, false };
        CHECK(PlanEnemyScan(none, read, 60.5f) == EnemyScanPlan::ScanStored, "60 of 60.5 yd is the wide scan");
    }

    // The counters behind `.tb perf`.
    {
        EnemyScanStats stats;
        stats.Scan(EnemyScanList::Adds);
        stats.Shared(EnemyScanList::Adds);
        stats.Served(EnemyScanList::Adds, 100);
        stats.Served(EnemyScanList::Adds, 301);
        EnemyScanListStats const& adds = stats.Of(EnemyScanList::Adds);
        CHECK(adds.scans == 1 && adds.shared == 1 && adds.served == 2, "counts");
        CHECK(adds.AverageAgeMs() == 200 && adds.ageMaxMs == 301, "ages");
        CHECK(stats.Of(EnemyScanList::Targets).served == 0 && stats.Of(EnemyScanList::Targets).AverageAgeMs() == 0, "per list");
    }

    std::cout << "shared enemy scan: PASS\n";
    return 0;
}
