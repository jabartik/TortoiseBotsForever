#pragma once

// AiPlayerbot.SharedEnemyScan: one raw enemy scan per bot. The raw result of the widest usual scan (guids and time) stays
// on the bot and every enemy list filters it with its own live checks. Pure policy, no game types, so
// tools/test_shared_enemy_scan.cpp can compile it on its own.

#include <cmath>
#include <cstdint>

namespace ai
{
    // The bot's scan cadence out of combat (TortoiseBots #175): at most one scan a second, at a per-bot phase, and never
    // older than the cap.
    inline constexpr std::uint32_t kEnemyScanIntervalMs = 1000;
    inline constexpr std::uint32_t kEnemyScanMaxAgeMs = 1500;
    // In a full-rate state a stored result serves only the AI update that took it, and no longer than this (a read between
    // two AI updates keeps the last update's number).
    inline constexpr std::uint32_t kEnemyScanSameUpdateMs = 100;

    // True while a scan taken `ageMs` ago still stands. `phaseMs` spreads the bots over the second.
    inline bool EnemyScanClockFresh(bool scanned, std::uint32_t ageMs, std::uint32_t nowMs, std::uint32_t phaseMs)
    {
        if (!scanned || ageMs >= kEnemyScanMaxAgeMs)
            return false;
        return ageMs < kEnemyScanIntervalMs && ((nowMs + phaseMs) % kEnemyScanIntervalMs) >= 100;
    }

    // What is known about the stored raw result. range 0 = nothing stored.
    struct EnemyScanStamp
    {
        std::uint32_t timeMs = 0;
        std::uint32_t update = 0;   // the bot's AI update it was taken in
        std::uint32_t mapId = 0;
        std::uint32_t instanceId = 0;
        float range = 0.0f;
    };

    // One list asking for its units now.
    struct EnemyScanRead
    {
        std::uint32_t nowMs = 0;
        std::uint32_t update = 0;
        std::uint32_t mapId = 0;
        std::uint32_t instanceId = 0;
        std::uint32_t phaseMs = 0;
        float range = 0.0f;
        bool fullRate = false;      // in combat, dead, hurt, in the revive/teleport grace or near a human
    };

    enum class EnemyScanPlan
    {
        UseStored,  // filter the stored raw result
        ScanStored, // scan at the shared range, store it, filter it
        ScanOwn     // scan the asked range only and store nothing
    };

    // What a list does when it recalculates with the key on. It never keeps an older result of its own.
    inline EnemyScanPlan PlanEnemyScan(EnemyScanStamp const& stored, EnemyScanRead const& read, float sharedRange)
    {
        std::uint32_t const age = read.nowMs - stored.timeMs;
        bool const covers = stored.range > 0.0f && read.range <= stored.range && stored.mapId == read.mapId &&
            stored.instanceId == read.instanceId;
        bool const sameUpdate = stored.update == read.update && age < kEnemyScanSameUpdateMs;
        if (covers && (sameUpdate || (!read.fullRate && EnemyScanClockFresh(true, age, read.nowMs, read.phaseMs))))
            return EnemyScanPlan::UseStored;
        // Only the widest usual scan is kept: a shorter list never renews it, a longer one is nobody else's. A qualifier
        // names whole yards, so a sight distance with a fraction is asked for without it.
        bool const wide = read.range <= sharedRange && read.range >= std::floor(sharedRange);
        return wide ? EnemyScanPlan::ScanStored : EnemyScanPlan::ScanOwn;
    }

    // The counters `.tb perf` prints, per enemy list, filled only while AiPlayerbot.PerfMonEnabled is on. World thread only.
    enum class EnemyScanList
    {
        Targets,    // possible targets
        NoLos,      // possible targets no los
        Ranged,     // possible targets::<range>:<unchecked>
        All,        // all targets
        Adds,       // nearest adds
        Count
    };

    struct EnemyScanListStats
    {
        std::uint64_t scans = 0;    // grid scans
        std::uint64_t shared = 0;   // results filtered from the stored scan
        std::uint64_t served = 0;   // reads
        std::uint64_t ageSumMs = 0;
        std::uint32_t ageMaxMs = 0;
        std::uint32_t AverageAgeMs() const { return served ? static_cast<std::uint32_t>(ageSumMs / served) : 0; }
    };

    struct EnemyScanStats
    {
        EnemyScanListStats lists[static_cast<int>(EnemyScanList::Count)];
        EnemyScanListStats const& Of(EnemyScanList list) const { return lists[static_cast<int>(list)]; }
        void Scan(EnemyScanList list) { ++lists[static_cast<int>(list)].scans; }
        void Shared(EnemyScanList list) { ++lists[static_cast<int>(list)].shared; }
        void Served(EnemyScanList list, std::uint32_t ageMs)
        {
            EnemyScanListStats& stats = lists[static_cast<int>(list)];
            ++stats.served;
            stats.ageSumMs += ageMs;
            if (ageMs > stats.ageMaxMs)
                stats.ageMaxMs = ageMs;
        }
    };

    inline EnemyScanStats& EnemyScanWindow()
    {
        static EnemyScanStats window;
        return window;
    }
}
