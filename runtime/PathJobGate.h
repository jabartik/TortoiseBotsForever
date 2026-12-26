#pragma once

// The gate behind the travel path workers: when a queued long route may be searched off the world thread, and by how
// many threads at once.
//
// A route search reads the bot, its map, the terrain and the travel graph. None of that is safe to read while the map
// threads update or while the world thread runs other bots, so a worker only runs inside a slice: a short window the
// world thread opens at the start of its bot pass, before the map update, and waits out. In that window the world is
// still and the workers are the only threads reading it. A search longer than one slice is not cut short: its thread
// parks at its next checkpoint (between two navmesh searches) and goes on in a later slice, with its own stack. The
// world thread closes a slice by waiting until every worker is parked, so it waits at most one checkpoint-to-checkpoint
// stretch past the slice's end.
//
// Two kinds of work run inside a slice. A navmesh search (the bulk of a route's cost) reads its own bot and the shared
// terrain and navmesh, so several run at once, up to maxRunning. Everything between two searches (the travel graph walk,
// the bot's own values, the shared leg cache) runs under the logic token: one worker at a time, never two bots' value
// lookups together.
//
// Pure C++17 with no core types: tools/test_path_job_gate.cpp drives it with plain threads.

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>

namespace TortoiseBots
{
class PathJobGate
{
public:
    struct SliceStats
    {
        bool opened = false;
        std::uint64_t waitedUs = 0;       // the whole slice on the world thread, close included
        std::uint64_t closeWaitUs = 0;    // from the slice's end to the last worker parked
    };

    explicit PathJobGate(unsigned maxRunning, std::size_t maxActive)
        : _maxRunning(maxRunning ? maxRunning : 1), _maxActive(maxActive ? maxActive : 1) {}

    // World thread: queue a job. False when the queued and started jobs already reach the cap.
    bool Submit(std::uint64_t id)
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_stop || _active >= _maxActive)
            return false;
        _queue.push_back(id);
        ++_active;
        return true;
    }

    // World thread: drop a job that no worker has taken yet. False when it was already taken (or unknown).
    bool Unqueue(std::uint64_t id)
    {
        std::lock_guard<std::mutex> lock(_mutex);
        for (auto it = _queue.begin(); it != _queue.end(); ++it)
        {
            if (*it != id)
                continue;
            _queue.erase(it);
            --_active;
            _cv.notify_all();
            return true;
        }
        return false;
    }

    // Worker, idle: wait for a queued job inside an open slice. On return true the worker runs and holds the logic token.
    // False once Stop was called.
    bool TakeJob(std::uint64_t& id)
    {
        std::unique_lock<std::mutex> lock(_mutex);
        _cv.wait(lock, [this]
        {
            return _stop || (CanEnterSlice() && _running < _maxRunning && !_logicHeld && !_queue.empty());
        });
        if (_stop)
            return false;
        id = _queue.front();
        _queue.pop_front();
        ++_running;
        _logicHeld = true;
        return true;
    }

    // Worker: stop running (and give the logic token back when it held it). A slice that is closing finishes when the last
    // running worker leaves.
    void Leave(bool logic)
    {
        std::lock_guard<std::mutex> lock(_mutex);
        --_running;
        if (logic)
            _logicHeld = false;
        _cv.notify_all();
    }

    // Worker: run again (with the logic token when asked). Blocks until a slice is open and there is room. Returns false,
    // without running, once Stop was called: the caller abandons its job.
    bool Enter(bool logic)
    {
        std::unique_lock<std::mutex> lock(_mutex);
        _cv.wait(lock, [this, logic]
        {
            return _stop || (CanEnterSlice() && _running < _maxRunning && (!logic || !_logicHeld));
        });
        if (_stop)
            return false;
        ++_running;
        if (logic)
            _logicHeld = true;
        return true;
    }

    // Worker: its job ended (it ran it out, or abandoned it). Called while running with the logic token.
    void Finish()
    {
        std::lock_guard<std::mutex> lock(_mutex);
        --_running;
        _logicHeld = false;
        --_active;
        _cv.notify_all();
    }

    // Worker: its job ended while it was not running (parked when Stop came). Only the job count drops.
    void Abandon()
    {
        std::lock_guard<std::mutex> lock(_mutex);
        --_active;
        _cv.notify_all();
    }

    // World thread: open a slice for at most `budget`, or until no job is left, then wait for every worker to park.
    // No job, no slice: an idle server pays one lock.
    SliceStats RunSlice(std::chrono::microseconds budget, bool accountOverrun = true)
    {
        using Clock = std::chrono::steady_clock;
        SliceStats stats;
        std::unique_lock<std::mutex> lock(_mutex);
        if (_stop || budget.count() <= 0)
            return stats;
        auto const debtLimit = budget <= budget.max() / 10 ? budget * 10 : budget.max();
        if (accountOverrun)
        {
            _sliceDebt = std::min(_sliceDebt, debtLimit);
            auto const repaid = std::min(_sliceDebt, budget);
            _sliceDebt -= repaid;
            budget -= repaid;
        }
        if (_active == 0 || budget.count() == 0)
            return stats;
        Clock::time_point const start = Clock::now();
        _sliceDeadline = start + budget;
        stats.opened = true;
        _open = true;
        _cv.notify_all();
        _cv.wait_until(lock, _sliceDeadline, [this] { return _active == 0 || _stop; });
        _open = false;
        Clock::time_point const closing = Clock::now();
        _cv.wait(lock, [this] { return _running == 0; });
        Clock::time_point const end = Clock::now();
        auto const elapsed = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        if (accountOverrun && elapsed > budget)
            _sliceDebt = std::min(_sliceDebt + (elapsed - budget), debtLimit);
        stats.closeWaitUs = std::uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(end - closing).count());
        stats.waitedUs = std::uint64_t(elapsed.count());
        return stats;
    }

    // Shutdown: every waiting worker returns (TakeJob/Enter answer false) and nothing new is queued.
    void Stop()
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _stop = true;
        _cv.notify_all();
    }

    // Shutdown, after Stop: wait until every started job has ended.
    void WaitIdle()
    {
        std::unique_lock<std::mutex> lock(_mutex);
        _cv.wait(lock, [this] { return _running == 0 && _active == _queue.size(); });
    }

    std::size_t Active() const
    {
        std::lock_guard<std::mutex> lock(_mutex);
        return _active;
    }

private:
    bool CanEnterSlice() const
    {
        return _open && std::chrono::steady_clock::now() < _sliceDeadline;
    }

    unsigned const _maxRunning;
    std::size_t const _maxActive;
    mutable std::mutex _mutex;
    std::condition_variable _cv;
    std::deque<std::uint64_t> _queue;
    std::size_t _active = 0;     // queued + started, not yet finished
    unsigned _running = 0;       // workers inside the slice right now
    bool _logicHeld = false;
    bool _open = false;
    bool _stop = false;
    std::chrono::steady_clock::time_point _sliceDeadline;
    std::chrono::microseconds _sliceDebt{0};
};
}
