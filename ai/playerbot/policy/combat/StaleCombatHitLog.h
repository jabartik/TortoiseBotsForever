#pragma once

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <utility>

// #1265: "something happened to it": a hit on a creature or by it, counted for the creatures the stale-combat rule is looking
// at. The core's damage hook fires for every one: an instant spell between two looks, damage over time, a swing at a dummy
// whose script takes the damage away, area damage by a creature that has no victim. Nothing is locked unless the rule looked
// at some creature in the last kStaleHitWatchMs. tools/test_stale_combat_mob_policy.cpp tests it.

namespace ai
{
    inline constexpr std::uint32_t kStaleHitWatchMs = 30000; // a creature nobody looked at for this long is forgotten

    class StaleHitLog
    {
    public:
        // The rule's look: watches the creature (guids repeat across instances) and says how many hits it has counted.
        std::uint32_t Watch(std::uint32_t instance, std::uint64_t creature, std::uint32_t nowMs)
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (auto it = watched_.begin(); it != watched_.end();)
                if (nowMs - it->second.lookedMs > kStaleHitWatchMs)
                    it = watched_.erase(it);
                else
                    ++it;
            auto const [it, added] = watched_.try_emplace({ instance, creature });
            Watched& entry = it->second;
            // A new entry counts from its birth time, so a look that had an older one sees a change and starts its clock again
            // (after a stall longer than the watch a hit is forgotten with its entry).
            if (added)
                entry.hits = nowMs;
            entry.lookedMs = nowMs;
            until_.store(nowMs + kStaleHitWatchMs, std::memory_order_relaxed);
            armed_.store(true, std::memory_order_relaxed);
            return entry.hits;
        }

        // The lock-free gate of the damage hook.
        bool Watching(std::uint32_t nowMs) const
        {
            return armed_.load(std::memory_order_relaxed) &&
                static_cast<std::int32_t>(until_.load(std::memory_order_relaxed) - nowMs) > 0;
        }

        // One end of a hit (the attacker or the victim).
        void Note(std::uint32_t instance, std::uint64_t creature)
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto const it = watched_.find({ instance, creature });
            if (it != watched_.end())
                ++it->second.hits;
        }

    private:
        struct Watched
        {
            std::uint32_t lookedMs = 0;
            std::uint32_t hits = 0;
        };
        std::mutex mutex_;
        std::atomic<bool> armed_{ false };
        std::atomic<std::uint32_t> until_{ 0 };
        std::map<std::pair<std::uint32_t, std::uint64_t>, Watched> watched_;
    };

    // One log for the module: the bots' looks and the damage hook run on map threads.
    inline StaleHitLog& StaleHits()
    {
        static StaleHitLog log;
        return log;
    }
}
