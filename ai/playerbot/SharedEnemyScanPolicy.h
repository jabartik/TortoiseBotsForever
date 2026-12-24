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
    // two AI updates keeps the last update's number). Filtering a newer scan for an older result is exempt (refilter).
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
        std::uint64_t transition = 0;   // teleports acknowledged when it was taken
        bool operator==(EnemyScanStamp const& o) const
        {
            return timeMs == o.timeMs && update == o.update && mapId == o.mapId && instanceId == o.instanceId &&
                range == o.range && transition == o.transition;
        }
    };

    // What a list's filtered result was made from.
    struct EnemyScanCopy
    {
        std::uint32_t dataMs = 0;       // when its units were searched
        std::uint64_t transition = 0;   // teleports acknowledged then
        EnemyScanStamp stored;          // the bot's stored scan then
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
        std::uint64_t transition = 0;
        bool refilter = false;      // a newer stored scan passed the list's result by: filter that one
    };

    enum class EnemyScanReuse
    {
        Serve,      // the filtered result stands
        Refilter,   // a newer stored scan passed it by
        Recalculate // too old, or from before a teleport
    };

    // Asked before a list's filtered result is served again (the value cache alone kept it for a whole second more).
    inline EnemyScanReuse PlanEnemyScanReuse(EnemyScanCopy const& copy, EnemyScanStamp const& stored, std::uint64_t transition,
        std::uint32_t nowMs)
    {
        if (copy.transition != transition || nowMs - copy.dataMs >= kEnemyScanMaxAgeMs)
            return EnemyScanReuse::Recalculate;
        return copy.stored == stored ? EnemyScanReuse::Serve : EnemyScanReuse::Refilter;
    }

    // A follower standing at a pack hold asks for its cached list only; with the shared scan it reads as any other, or a
    // patrol that takes the pack's place stays unseen.
    inline bool EnemyScanReadsCached(bool standing, bool sharedScan)
    {
        return standing && !sharedScan;
    }

    // No search is possible (the bot is between two places): may the list's result still be served?
    inline bool EnemyScanKeepsWithoutScan(EnemyScanReuse reuse)
    {
        return reuse != EnemyScanReuse::Recalculate;
    }

    // Code that acknowledges a teleport itself, past PlayerbotAI::HandleTeleportAck: does the scan have to be forgotten there?
    // With the key off the acknowledgement stays as it was: no queue drain for it.
    inline bool EnemyScanForgetsAtDirectAck(bool sharedScan)
    {
        return sharedScan;
    }

    // The filter between the stored scan and a list: each unit still in the world, in the bot's phase, and passing the scan's
    // own test (alive, in range, not friendly) now.
    template <class Guids, class Resolve, class Phase, class Check, class Units>
    inline void FilterStoredEnemies(Guids const& guids, Resolve&& resolve, Phase const& phase, Check& inScan, Units& units)
    {
        for (auto const& guid : guids)
        {
            auto* unit = resolve(guid);
            if (unit && unit->IsInWorld() && unit->InSamePhase(phase) && inScan(unit))
                units.push_back(unit);
        }
    }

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
            stored.instanceId == read.instanceId && stored.transition == read.transition;
        bool const sameUpdate = stored.update == read.update && age < kEnemyScanSameUpdateMs;
        if (covers && (read.refilter || sameUpdate ||
            (!read.fullRate && EnemyScanClockFresh(true, age, read.nowMs, read.phaseMs))))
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
