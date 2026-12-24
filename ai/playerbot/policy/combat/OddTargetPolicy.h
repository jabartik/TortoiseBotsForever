#pragma once

// What a bot leaves alone in a fight besides normal enemies:
//  - a unit that attacks nobody of the party and loses no health for 15 s while at least one party bot in range attacks
//    it is dropped and not picked again for 60 s (a script-held quest character, a training dummy-like target whose script
//    takes every hit);
//  - a friendly or neutral quest giver, or a unit the core keeps alive at its health floor, is never picked on the bot's
//    own, even while it stands in combat with the party: only a player's explicit order picks it;
//  - an area shout or area damage used for threat is held while such a unit stands in its radius.
// Pure rules and state; the core glue feeds the facts (OddTargetHelpers.h). Tested standalone by
// tools/test_odd_target_policy.cpp.

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>

namespace ai
{
    inline constexpr std::uint32_t kOddTargetNoHealthLossMs = 15000;
    inline constexpr std::uint32_t kOddTargetIgnoreMs = 60000;
    inline constexpr std::uint32_t kOddTargetAttackFreshMs = 15000;
    inline constexpr std::uint32_t kOddTargetPartyAttackWindowMs = 15000;
    inline constexpr std::uint32_t kOddTargetForgetMs = 300000;
    inline constexpr std::size_t kOddTargetMaxEntries = 512;

    // Rule (a): a unit that made no progress under the party's attacks.
    struct OddTargetFacts
    {
        bool alive = true;
        bool attackedParty = false;        // it attacked a party member inside the window (or holds one as its victim)
        std::uint32_t msWithoutHealthLoss = 0; // time since it last lost health (or since the first bot attack)
        bool botAttackedInRange = false;   // at least one party bot in range attacked it now (recently)
        bool bossImmunePhase = false;      // a boss in an immune phase
        bool totem = false;
        bool playerOrdered = false;        // a player attacks it or marked it himself
        bool runNamed = false;             // the dungeon run named it
        bool trainingDummy = false;
    };

    inline bool OddTargetExempt(OddTargetFacts const& f)
    {
        return f.bossImmunePhase || f.totem || f.playerOrdered || f.runNamed || f.trainingDummy;
    }

    inline bool OddTargetNoProgress(OddTargetFacts const& f)
    {
        return f.alive && f.botAttackedInRange && !f.attackedParty &&
            f.msWithoutHealthLoss >= kOddTargetNoHealthLossMs;
    }

    inline bool OddTargetDrops(OddTargetFacts const& f)
    {
        return OddTargetNoProgress(f) && !OddTargetExempt(f);
    }

    // Rule (b): a protected unit is no bot's own pick.
    struct ProtectedTargetFacts
    {
        bool friendlyOrNeutral = false;    // friendly or neutral to the player (not hostile)
        bool questGiver = false;
        bool cannotDie = false;            // core's unkillable hold at 1 health, or observed held at its floor
        bool playerOrdered = false;        // a player's explicit order, attack or mark (not a run's order)
    };

    inline bool ProtectedTargetKind(ProtectedTargetFacts const& f)
    {
        return (f.friendlyOrNeutral && f.questGiver) || f.cannotDie;
    }

    inline bool ProtectedTargetNeverPicked(ProtectedTargetFacts const& f)
    {
        return ProtectedTargetKind(f) && !f.playerOrdered;
    }

    // Rule (c): an area threat spell is held while a protected unit stands in the blast.
    inline bool ProtectedAreaBlocks(bool protectedUnitInArea, bool playerOrder)
    {
        return protectedUnitInArea && !playerOrder;
    }

    // Per-unit observations made by the combat hooks and target checks. Every method is safe to call from any thread.
    class OddTargetWatch
    {
    public:
        void NoteBotAttack(std::uint64_t key, std::uint32_t nowMs)
        {
            std::lock_guard<std::mutex> lock(lock_);
            Prune(nowMs);
            Entry& e = entries_[key];
            if (!e.firstBotAttackMs || (e.lastBotAttackMs && nowMs - e.lastBotAttackMs > kOddTargetAttackFreshMs))
                e.firstBotAttackMs = nowMs;
            e.lastBotAttackMs = nowMs;
            NoteArmed(nowMs);
        }

        void NotePartyAttack(std::uint64_t key, std::uint32_t nowMs)
        {
            std::lock_guard<std::mutex> lock(lock_);
            Prune(nowMs);
            Entry& e = entries_[key];
            e.lastPartyAttackMs = nowMs;
            e.dropUntilMs = 0;
        }

        void ObserveHealth(std::uint64_t key, std::uint32_t health, std::uint32_t nowMs)
        {
            std::lock_guard<std::mutex> lock(lock_);
            NoteArmed(nowMs);
            Entry& e = entries_[key];
            if (!e.healthSeen)
            {
                e.healthSeen = true;
                e.lastHealth = health;
                return;
            }
            if (health < e.lastHealth)
            {
                e.lastHealthDropMs = nowMs;
                e.observedImmortal = false;
                e.dropUntilMs = 0;
                e.firstBotAttackMs = e.lastBotAttackMs;
            }
            e.lastHealth = health;
        }

        // The rule's one verdict at a target check. Fills the watch's observations into `base`; a drop records the 60 s
        // ignore, and a drop while `lowHealth` names the unit as held at its floor for the protected rule.
        bool Blocked(std::uint64_t key, std::uint32_t nowMs, OddTargetFacts base, bool lowHealth = false)
        {
            std::lock_guard<std::mutex> lock(lock_);
            NoteArmed(nowMs);
            Prune(nowMs);
            if (!base.alive)
            {
                entries_.erase(key);
                return false;
            }
            auto it = entries_.find(key);
            if (it == entries_.end())
            {
                OddTargetFacts const facts = base;
                if (OddTargetExempt(facts) || !OddTargetDrops(facts))
                    return false;
                Entry& e = entries_[key];
                e.firstBotAttackMs = nowMs;
                e.lastBotAttackMs = nowMs;
                e.dropUntilMs = nowMs + kOddTargetIgnoreMs;
                if (lowHealth)
                    e.observedImmortal = true;
                return true;
            }
            Entry& e = it->second;
            OddTargetFacts facts = base;
            facts.attackedParty = facts.attackedParty ||
                (e.lastPartyAttackMs != 0 && nowMs - e.lastPartyAttackMs < kOddTargetPartyAttackWindowMs);
            facts.botAttackedInRange = e.lastBotAttackMs != 0 &&
                nowMs - e.lastBotAttackMs <= kOddTargetAttackFreshMs;
            std::uint32_t const clockStart = e.lastHealthDropMs > e.firstBotAttackMs ? e.lastHealthDropMs : e.firstBotAttackMs;
            facts.msWithoutHealthLoss = (e.firstBotAttackMs != 0 && nowMs >= clockStart) ? nowMs - clockStart : 0;
            if (OddTargetExempt(facts))
            {
                e.dropUntilMs = 0;
                return false;
            }
            bool const healthDroppedRecently = e.lastHealthDropMs != 0 &&
                nowMs - e.lastHealthDropMs < kOddTargetNoHealthLossMs;
            if (facts.attackedParty || healthDroppedRecently)
                e.dropUntilMs = 0;
            if (nowMs < e.dropUntilMs)
                return true;
            if (OddTargetDrops(facts))
            {
                e.dropUntilMs = nowMs + kOddTargetIgnoreMs;
                if (lowHealth)
                    e.observedImmortal = true;
                return true;
            }
            return false;
        }

        bool ObservedImmortal(std::uint64_t key)
        {
            std::lock_guard<std::mutex> lock(lock_);
            auto it = entries_.find(key);
            return it != entries_.end() && it->second.observedImmortal;
        }

        void Forget(std::uint64_t key)
        {
            std::lock_guard<std::mutex> lock(lock_);
            entries_.erase(key);
        }

        void Clear()
        {
            std::lock_guard<std::mutex> lock(lock_);
            entries_.clear();
            until_.store(0, std::memory_order_relaxed);
        }

        // Lock-free gate for the damage hook: no lock runs while no bot's target check watched anything in the last
        // kOddTargetAttackFreshMs (the hook fires for every hit in the world).
        bool Watching(std::uint32_t nowMs) const
        {
            return armed_.load(std::memory_order_relaxed) &&
                static_cast<std::int32_t>(until_.load(std::memory_order_relaxed) - nowMs) > 0;
        }

    private:
        struct Entry
        {
            std::uint32_t firstBotAttackMs = 0;
            std::uint32_t lastBotAttackMs = 0;
            std::uint32_t lastPartyAttackMs = 0;
            std::uint32_t lastHealthDropMs = 0;
            std::uint32_t dropUntilMs = 0;
            std::uint32_t lastHealth = 0;
            bool healthSeen = false;
            bool observedImmortal = false;
        };

        void NoteArmed(std::uint32_t nowMs)
        {
            until_.store(nowMs + kOddTargetAttackFreshMs, std::memory_order_relaxed);
            armed_.store(true, std::memory_order_relaxed);
        }

        void Prune(std::uint32_t nowMs)
        {
            for (auto it = entries_.begin(); it != entries_.end();)
            {
                Entry const& e = it->second;
                bool const staleAttack = e.lastBotAttackMs == 0 ||
                    nowMs - e.lastBotAttackMs > kOddTargetForgetMs;
                if (nowMs >= e.dropUntilMs && staleAttack)
                    it = entries_.erase(it);
                else
                    ++it;
            }
            while (entries_.size() >= kOddTargetMaxEntries)
            {
                auto oldest = entries_.begin();
                for (auto it = entries_.begin(); it != entries_.end(); ++it)
                    if (it->second.lastBotAttackMs < oldest->second.lastBotAttackMs)
                        oldest = it;
                entries_.erase(oldest);
            }
        }

        std::mutex lock_;
        std::map<std::uint64_t, Entry> entries_;
        std::atomic<bool> armed_{ false };
        std::atomic<std::uint32_t> until_{ 0 };
    };

    inline OddTargetWatch& OddTargets()
    {
        static OddTargetWatch watch;
        return watch;
    }
}
