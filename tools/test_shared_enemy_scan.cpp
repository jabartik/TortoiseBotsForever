// The enemy lists' scan clock (ai/playerbot/SharedEnemyScanPolicy.h): three lists of one bot, with the key off (one clock,
// each list its own result) and on (one raw result every list filters). The value cache is the real one.
#include "../ai/playerbot/SharedEnemyScanPolicy.h"
#include "../ai/playerbot/strategy/ValueRefreshPolicy.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <vector>

// Every failed check is named; the run fails at the end.
static int failed = 0;
#define CHECK(x, what) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " << what << "\n"; \
        ++failed; \
    } \
} while (0)

using namespace ai;

namespace
{
    float const kShared = 60.0f;

    struct List
    {
        float range;
        std::time_t checked = 0;
        EnemyScanCopy copy;
        std::uint32_t maxAgeMs = 0;
        bool full = false;      // holds units
    };

    // One bot's enemy lists as PossibleTargetsValue runs them: the real value cache, then the real policy.
    struct Bot
    {
        bool keyOn;
        std::uint32_t phaseMs;
        EnemyScanStamp stored;
        std::uint64_t transition = 0;
        std::uint32_t lastScanMs = 0;
        std::uint32_t wideScans = 0;    // grid scans at the shared range
        std::uint32_t shortScans = 0;   // grid scans at a list's own shorter range
        bool pending = false;           // a teleport is not yet acknowledged: nothing can be searched

        Bot(bool on, std::uint32_t phase) : keyOn(on), phaseMs(phase) {}

        void Read(List& list, std::uint32_t now, std::uint32_t update, bool fullRate, bool raiseRoute = false)
        {
            std::time_t const second = static_cast<std::time_t>(now / 1000);
            bool const due = ValueNeedsRefresh(second, list.checked, 2, false, true);
            EnemyScanReuse const reuse = keyOn ? PlanEnemyScanReuse(list.copy, stored, transition, now)
                                               : EnemyScanReuse::Serve;
            if (due || reuse != EnemyScanReuse::Serve)
            {
                list.checked = second;
                if (pending)
                {
                    if (keyOn && !EnemyScanKeepsWithoutScan(reuse))
                    {
                        list.full = false;
                        list.checked = 0;   // stays due
                    }
                }
                else if (keyOn)
                {
                    EnemyScanRead const read{ now, update, 1, 0, phaseMs, list.range, fullRate, transition,
                        !due && reuse == EnemyScanReuse::Refilter };
                    std::uint32_t dataMs = now;
                    switch (PlanEnemyScan(stored, read, kShared))
                    {
                        case EnemyScanPlan::UseStored:
                            dataMs = stored.timeMs;
                            break;
                        case EnemyScanPlan::ScanStored:
                            stored = EnemyScanStamp{ now, update, 1, 0, kShared, transition };
                            ++wideScans;
                            break;
                        case EnemyScanPlan::ScanOwn:
                            ++(list.range < kShared ? shortScans : wideScans);
                            break;
                    }
                    list.copy = EnemyScanCopy{ dataMs, transition, stored };
                    list.full = true;
                }
                else if (raiseRoute || fullRate || !EnemyScanClockFresh(lastScanMs != 0, now - lastScanMs, now, phaseMs))
                {
                    if (!raiseRoute)
                        lastScanMs = now;
                    list.copy.dataMs = now;
                    list.full = true;
                    ++(list.range < kShared ? shortScans : wideScans);
                }
            }
            if (list.checked)
                list.maxAgeMs = std::max(list.maxAgeMs, now - list.copy.dataMs);
        }
    };

    struct Result
    {
        std::uint32_t maxAgeMs[3];
        std::uint32_t wideScans;
        std::uint32_t shortScans;
    };

    // `stepMs` between AI updates, `seconds` long: two 60 yd lists and one of 8 yd. Each update reads list i when it is
    // its turn (every `every[i]` updates); `order` rotates who reads first.
    Result Run(bool keyOn, bool fullRate, std::uint32_t stepMs, std::uint32_t seconds, std::uint32_t phaseMs, int order,
        std::vector<std::uint32_t> const& every = { 1, 1, 1 })
    {
        List lists[3] = { { 60.0f }, { 60.0f }, { 8.0f } };
        Bot bot(keyOn, phaseMs);
        std::uint32_t const start = 100000;
        std::uint32_t update = 0;
        for (List& list : lists)
            list.copy.dataMs = start;
        for (std::uint32_t now = start; now < start + seconds * 1000; now += stepMs)
        {
            ++update;
            for (int i = 0; i < 3; ++i)
            {
                int const index = (i + order) % 3;
                if (update % every[index] == 0)
                    bot.Read(lists[index], now, update, fullRate);
            }
        }
        return Result{ { lists[0].maxAgeMs, lists[1].maxAgeMs, lists[2].maxAgeMs }, bot.wideScans, bot.shortScans };
    }

    // The filter's view of a unit.
    struct FakeUnit
    {
        bool inWorld;
        int phase;
        bool passes;
        bool IsInWorld() const { return inWorld; }
        bool InSamePhase(int const& other) const { return phase == other; }
    };
}

int main()
{
    // The cadence itself.
    CHECK(!EnemyScanClockFresh(false, 0, 500, 0), "a bot that never scanned scans");
    CHECK(EnemyScanClockFresh(true, 999, 500, 0), "a 999 ms old scan stands");
    CHECK(!EnemyScanClockFresh(true, 1000, 500, 0), "a second old scan is renewed");
    CHECK(!EnemyScanClockFresh(true, 10, 1050, 0), "the bot's phase window renews");
    CHECK(!EnemyScanClockFresh(true, 1500, 500, 0), "never older than the cap");

    {
        Bot bot(false, 500);
        List attack{8.0f}, ordinaryRoute{60.0f}, safetyRoute{60.0f};
        bot.Read(attack, 100000, 1, false);
        bot.Read(ordinaryRoute, 100001, 1, false);
        bot.Read(safetyRoute, 100001, 1, false, true);
        CHECK(attack.full && !ordinaryRoute.full, "the short list uses the clock before a cold ordinary route list");
        CHECK(safetyRoute.full && safetyRoute.copy.dataMs == 100001, "the trail's first safety read scans independently");
        CHECK(bot.lastScanMs == 100000, "the safety read leaves the ordinary clock alone");
    }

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
                // The 8 yd list ("nearest adds") takes the stored scan when a 60 yd list reads before it. Read first, it
                // may scan its own range on top of the wide scan of that second, never more.
                if (order == 2)
                    CHECK(on.shortScans <= 120, "key on: at most one short scan a second");
                else
                    CHECK(on.shortScans == 0, "key on: a short list read after a 60 yd list never scans");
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

    // Neither a newer-scan refilter nor the same AI update takes a scan over to another map or instance copy.
    {
        EnemyScanStamp const wide{ 5000, 7, 1, 4, kShared };
        for (bool refilter : { false, true })
            for (bool fullRate : { false, true })
            {
                EnemyScanRead read{ 5002, 7, 1, 4, 500, 60.0f, fullRate };
                read.refilter = refilter;
                CHECK(PlanEnemyScan(wide, read, kShared) == EnemyScanPlan::UseStored, "same place: shared");
                read.instanceId = 5;
                CHECK(PlanEnemyScan(wide, read, kShared) == EnemyScanPlan::ScanStored, "another instance copy, same update: scan");
                read.instanceId = 4;
                read.mapId = 0;
                CHECK(PlanEnemyScan(wide, read, kShared) == EnemyScanPlan::ScanStored, "another map, same update: scan");
            }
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

    // A same-instance teleport: the movement check before the next AI update takes nothing from before it, neither the
    // stored scan of this update nor a list filtered from it.
    {
        Bot bot(true, 500);
        List before{ 60.0f }, check{ 60.0f };
        bot.Read(before, 100000, 7, false);
        ++bot.transition;
        bot.Read(check, 100020, 7, true);
        CHECK(check.copy.dataMs == 100020, "teleport: a list calculated after the landing scans the landing");
        Bot again(true, 500);
        List cached{ 60.0f };
        again.Read(cached, 100000, 7, false);
        ++again.transition;
        again.Read(cached, 100020, 7, true);
        CHECK(cached.copy.dataMs == 100020, "teleport: a list cached before the landing is not served after it");
    }

    // A dungeon revival acknowledges its teleport itself: the cached list and a fresh one read after it take nothing from
    // before it (key off: the acknowledgement changes nothing, as today).
    {
        CHECK(!EnemyScanForgetsAtDirectAck(false), "key off: a direct acknowledgement changes nothing");
        Bot bot(true, 500);
        List cached{ 60.0f }, fresh{ 60.0f };
        bot.Read(cached, 100000, 7, false);
        if (EnemyScanForgetsAtDirectAck(true))
        {
            ++bot.transition;
            bot.stored = {};
        }
        bot.Read(fresh, 100020, 7, false);
        bot.Read(cached, 100040, 7, false);
        CHECK(fresh.copy.dataMs == 100020, "direct acknowledgement: a fresh list searches the landing");
        CHECK(cached.copy.dataMs >= 100020, "direct acknowledgement: a cached list is not served from before it");
    }

    // A teleport is pending and the list's result has expired: nothing to serve, and the first read after landing searches.
    {
        for (bool acked : { true, false })
        {
            Bot bot(true, 500);
            List list{ 60.0f };
            bot.Read(list, 100000, 1, false);
            bot.pending = true;
            bot.Read(list, 100400, 2, false);
            CHECK(list.full, "pending, result still young: kept");
            bot.Read(list, 102000, 3, false);
            CHECK(!list.full, "pending, result 2 s old: an empty list, not the old one");
            bot.pending = false;
            if (acked)
                ++bot.transition;
            bot.Read(list, 102050, 4, false);
            CHECK(list.full && list.copy.dataMs == 102050, "first read after landing searches, within the same second too");
        }
    }

    // No list is ever served older than the cap, however the reads are spread over the updates.
    {
        std::uint32_t oldest = 0;
        for (std::uint32_t step : { 50u, 130u, 370u, 700u, 1000u, 1300u })
            for (std::uint32_t phase : { 0u, 500u, 950u })
                for (std::vector<std::uint32_t> const& every : { std::vector<std::uint32_t>{ 1, 1, 1 },
                         std::vector<std::uint32_t>{ 1, 3, 2 }, std::vector<std::uint32_t>{ 7, 1, 5 },
                         std::vector<std::uint32_t>{ 3, 11, 1 } })
                {
                    Result const on = Run(true, false, step, 120, phase, 0, every);
                    for (std::uint32_t age : on.maxAgeMs)
                        oldest = std::max(oldest, age);
                    // In combat a newer scan is filtered, never searched again: no more scans than today.
                    Result const fight = Run(true, true, step, 60, phase, 0, every);
                    Result const today = Run(false, true, step, 60, phase, 0, every);
                    CHECK(fight.wideScans + fight.shortScans <= today.wideScans + today.shortScans,
                        "combat: never more scans than today");
                    for (std::uint32_t age : fight.maxAgeMs)
                        oldest = std::max(oldest, age);
                }
        if (oldest >= 1500)
            std::cerr << "oldest list served: " << oldest << " ms\n";
        CHECK(oldest < 1500, "key on: no list is served 1.5 s old or older");
    }

    // A follower standing at a pack hold: the blocking pack goes at 103 s and a patrol takes its place.
    {
        for (bool keyOn : { false, true })
        {
            Bot bot(keyOn, 500);
            List follower{ 60.0f };
            bot.Read(follower, 100000, 1, false);
            std::uint32_t update = 1;
            for (std::uint32_t now = 100130; now <= 104600; now += 130)
                if (!EnemyScanReadsCached(true, keyOn))
                    bot.Read(follower, now, ++update, false);
            if (keyOn)
                CHECK(follower.copy.dataMs >= 103000, "key on: the standing follower sees the patrol");
            else
                CHECK(follower.copy.dataMs == 100000, "key off: the standing follower keeps its list, as today");
        }
    }

    // "nearest adds" with nothing fresh stored: read first it costs one scan of its own on top of the wide one (two where
    // key off does one), read second it costs nothing; a second read of either list costs nothing.
    for (bool addsFirst : { true, false })
    {
        Bot bot(true, 500);
        List targets{ 60.0f }, adds{ 8.0f };
        bot.Read(addsFirst ? adds : targets, 100000, 1, false);
        bot.Read(addsFirst ? targets : adds, 100000, 1, false);
        CHECK(bot.wideScans == 1 && bot.shortScans == (addsFirst ? 1u : 0u), "nearest adds: scans of the first update");
        bot.Read(adds, 100050, 2, false);
        bot.Read(targets, 100050, 2, false);
        CHECK(bot.wideScans == 1 && bot.shortScans == (addsFirst ? 1u : 0u), "nearest adds: no scan for a second read");
    }

    // The filter between the stored scan and a list.
    {
        FakeUnit units[] = { { true, 1, true }, { false, 1, true }, { true, 2, true }, { true, 1, false }, { true, 1, true } };
        std::vector<int> const guids{ 0, 1, 2, 3, 4, 9 };
        std::vector<FakeUnit*> out;
        int const botPhase = 1;
        auto passes = [](FakeUnit* unit) { return unit->passes; };
        FilterStoredEnemies(guids, [&](int guid) { return guid < 5 ? &units[guid] : nullptr; }, botPhase, passes, out);
        CHECK(out.size() == 2 && out[0] == &units[0] && out[1] == &units[4],
            "gone, out of the world, another phase or failing the scan's test: left out, the rest in order");
    }

    if (failed)
        return 1;
    std::cout << "shared enemy scan: PASS\n";
    return 0;
}
