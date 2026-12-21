#pragma once

#include <chrono>
#include <cstddef>
#include <future>
#include <utility>
#include <vector>

// Quest destination reloads retire pending travel searches (#1301): destroying an
// async std::future (or move-assigning over it) waits for its worker to finish,
// which on the world thread blocked `.reload quest` for every bot in turn. The
// destination generation already invalidates those results; here a still-running
// worker is moved to a retired list (never waited on) and a ready or deferred
// future is dropped at once. Sweep drops retired futures once they finish.
namespace ai
{
    template <typename T>
    inline bool RetirePendingFuture(std::future<T> future, std::vector<std::future<T>>& retired)
    {
        if (!future.valid())
            return false;
        if (future.wait_for(std::chrono::seconds(0)) != std::future_status::timeout)
            return false; // ready or never-started deferred: its destructor does not wait
        retired.push_back(std::move(future));
        return true;
    }

    template <typename T>
    inline void SweepRetiredFutures(std::vector<std::future<T>>& retired)
    {
        std::size_t i = 0;
        while (i < retired.size())
        {
            if (retired[i].valid() && retired[i].wait_for(std::chrono::seconds(0)) == std::future_status::timeout)
            {
                ++i;
                continue;
            }
            if (i + 1 < retired.size())
                retired[i] = std::move(retired.back()); // the target is done or moved-from: no wait
            retired.pop_back();
        }
    }

    template <typename T>
    inline void DrainRetiredFutures(std::vector<std::future<T>>& retired)
    {
        for (auto& future : retired)
            if (future.valid() && future.wait_for(std::chrono::seconds(0)) == std::future_status::timeout)
                future.wait();
        retired.clear();
    }
}
