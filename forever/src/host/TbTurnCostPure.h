#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace ai::turncost
{
using Clock = std::chrono::steady_clock;
using Microseconds = std::chrono::microseconds;
using Duration = Clock::duration;

struct TriggerTime
{
    std::uint64_t calls = 0;
    Duration total{};
};

struct Counts
{
    std::uint64_t turns = 0;
    std::uint64_t nested = 0;
    std::uint64_t lookups = 0;
    std::uint64_t lookupNew = 0;
    std::uint64_t pushes = 0;
    std::uint64_t pushMerged = 0;
    std::uint64_t triggers = 0;
    std::uint64_t triggerHits = 0;
    std::uint64_t actionsTried = 0;
    std::uint64_t actionsRun = 0;
    Duration turnTotal{};
    Duration turnMax{};
    std::map<std::string, TriggerTime> triggerTimes;

    void NoteTrigger(std::string const& name, Duration elapsed)
    {
        auto& time = triggerTimes[name];
        ++time.calls;
        time.total += elapsed;
    }

    void Add(Counts const& other)
    {
        turns += other.turns;
        nested += other.nested;
        lookups += other.lookups;
        lookupNew += other.lookupNew;
        pushes += other.pushes;
        pushMerged += other.pushMerged;
        triggers += other.triggers;
        triggerHits += other.triggerHits;
        actionsTried += other.actionsTried;
        actionsRun += other.actionsRun;
        turnTotal += other.turnTotal;
        turnMax = std::max(turnMax, other.turnMax);
        for (auto const& [name, time] : other.triggerTimes)
        {
            auto& total = triggerTimes[name];
            total.calls += time.calls;
            total.total += time.total;
        }
    }

    std::vector<std::string> Lines(std::chrono::seconds elapsed) const
    {
        auto const mean = turns ? turnTotal / static_cast<Duration::rep>(turns) : Duration{};
        std::ostringstream summary;
        summary << "[TURNCOST] secs=" << elapsed.count() << " turns=" << turns
            << " lookups=" << lookups << " lookup_new=" << lookupNew << " pushes=" << pushes
            << " push_merged=" << pushMerged << " triggers=" << triggers << " trigger_hits=" << triggerHits
            << " actions_tried=" << actionsTried << " actions_run=" << actionsRun
            << " turn_us_mean=" << std::chrono::duration_cast<Microseconds>(mean).count()
            << " turn_us_max=" << std::chrono::duration_cast<Microseconds>(turnMax).count()
            << " nested=" << nested;

        std::vector<decltype(triggerTimes)::const_iterator> ranked;
        for (auto it = triggerTimes.begin(); it != triggerTimes.end(); ++it)
            ranked.push_back(it);
        auto const end = ranked.begin() + std::min<std::size_t>(10, ranked.size());
        std::partial_sort(ranked.begin(), end, ranked.end(), [](auto left, auto right)
        {
            if (left->second.total != right->second.total)
                return left->second.total > right->second.total;
            return left->first < right->first;
        });
        std::ostringstream top;
        top << "[TURNCOST] top_triggers";
        for (auto it = ranked.begin(); it != end; ++it)
        {
            auto const& [name, time] = **it;
            top << " name=" << std::quoted(name) << " calls=" << time.calls
                << " total_us=" << std::chrono::duration_cast<Microseconds>(time.total).count();
        }
        return {summary.str(), top.str()};
    }
};

struct Turn
{
    Counts& counts;
    bool sampleTriggers;
};

class Recorder
{
    struct Window
    {
        std::atomic<std::uint64_t> epoch{0};
        Counts counts;
    };

public:
    struct Thread
    {
        Window windows[2];
        std::atomic<std::uint64_t> activeEpoch{0};
        std::uint64_t turnNumber = 0;
        unsigned depth = 0;
        Thread* next = nullptr;
    };

    ~Recorder()
    {
        for (Thread* thread = threads.load(); thread;)
        {
            Thread* const next = thread->next;
            delete thread;
            thread = next;
        }
    }

    Thread& RegisterThread()
    {
        auto* thread = new Thread;
        thread->next = threads.load();
        while (!threads.compare_exchange_weak(thread->next, thread)) {}
        return *thread;
    }

    Turn Begin(Thread& thread)
    {
        std::uint64_t current;
        if (thread.depth++ == 0)
        {
            // Recheck after publishing so a reporter cannot read this bank while a turn starts in it.
            do
            {
                current = epoch.load();
                thread.activeEpoch.store(current);
            } while (current != epoch.load());

            auto& window = thread.windows[current % 2];
            if (window.epoch.load(std::memory_order_relaxed) != current)
            {
                window.counts = {};
                window.epoch.store(current, std::memory_order_relaxed);
            }
        }
        else
            current = thread.activeEpoch.load(std::memory_order_relaxed);
        return {thread.windows[current % 2].counts, ++thread.turnNumber % 16 == 0};
    }

    void End(Thread& thread, Turn turn, Duration elapsed)
    {
        if (--thread.depth == 0)
        {
            ++turn.counts.turns;
            turn.counts.turnTotal += elapsed;
            turn.counts.turnMax = std::max(turn.counts.turnMax, elapsed);
            thread.activeEpoch.store(0);
        }
        else
            ++turn.counts.nested;
    }

    // The host tick is the only reader. After flipping banks it retries on later ticks while turns
    // are still writing to the reporting interval.
    std::vector<std::string> TakeLines(Clock::time_point now, std::uint32_t seconds)
    {
        if (!seconds)
        {
            windowStart.reset();
            pendingEpoch = 0;
            restartWindow = true;
            return {};
        }
        if (!windowStart)
        {
            if (std::exchange(restartWindow, false))
                epoch.fetch_add(1);
            windowStart = now;
        }
        if (!pendingEpoch)
        {
            windowSeconds = std::chrono::duration_cast<std::chrono::seconds>(now - *windowStart);
            if (windowSeconds < std::chrono::seconds(seconds))
                return {};
            pendingEpoch = epoch.fetch_add(1);
            windowStart = now;
        }

        Thread* const first = threads.load();
        for (Thread* thread = first; thread; thread = thread->next)
            if (thread->activeEpoch.load() == pendingEpoch)
                return {};

        Counts total;
        for (Thread* thread = first; thread; thread = thread->next)
        {
            auto& window = thread->windows[pendingEpoch % 2];
            // A turn from a discarded interval can still be using this bank on its thread.
            if (window.epoch.load(std::memory_order_relaxed) != pendingEpoch)
                continue;
            total.Add(window.counts);
            window.counts = {};
        }
        pendingEpoch = 0;
        return total.Lines(windowSeconds);
    }

private:
    std::atomic<Thread*> threads{nullptr};
    std::atomic<std::uint64_t> epoch{1};
    std::uint64_t pendingEpoch = 0;
    bool restartWindow = false;
    std::optional<Clock::time_point> windowStart;
    std::chrono::seconds windowSeconds{};
};

inline Recorder globalRecorder;

class TurnScope
{
public:
    explicit TurnScope(Turn*& slot)
        : thread(ThreadState()), turn(globalRecorder.Begin(thread)), slot(slot),
          previous(std::exchange(slot, &turn)), start(Clock::now()) {}

    ~TurnScope()
    {
        auto const elapsed = Clock::now() - start;
        slot = previous;
        globalRecorder.End(thread, turn, elapsed);
    }

    TurnScope(TurnScope const&) = delete;
    TurnScope& operator=(TurnScope const&) = delete;

private:
    static Recorder::Thread& ThreadState()
    {
        thread_local Recorder::Thread& thread = globalRecorder.RegisterThread();
        return thread;
    }

    Recorder::Thread& thread;
    Turn turn;
    Turn*& slot;
    Turn* previous;
    Clock::time_point start;
};
}
