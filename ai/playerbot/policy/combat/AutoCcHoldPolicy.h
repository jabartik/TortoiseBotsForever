#pragma once

// The mob each bot holds with automatic crowd control ("auto cc"), shared by
// its group: the chooser reserves the mob for one caster before the cast, so
// the others leave it alone and no second caster takes it, and it counts the
// holds the party broke. Core-free so tools/test_auto_cc_policy.cpp compiles
// it; the caller owns the lock and the clock.

#include <cstdint>
#include <iterator>
#include <unordered_map>

namespace ai
{
namespace autocc
{
    // A reservation its caster stopped confirming (dead, out of the fight,
    // cannot cast) frees the mob after this long. The chooser runs about once
    // a second, but not while the caster finishes a long cast.
    inline constexpr std::uint32_t HoldFreshMs = 5000;
    // How long the party waits for the cast: one finishing cast, the crowd
    // control and one retry. After it a mob that is still free is fought.
    inline constexpr std::uint32_t HoldLandMs = 10000;
    // The aura left with more than this still to run: something broke it.
    inline constexpr std::uint32_t HoldBreakSlackMs = 2500;
    // Holds the party may break on one mob before it is left to be killed.
    inline constexpr std::uint8_t HoldMaxBreaks = 2;
    // Records (and their break counts) older than this belong to a past fight.
    inline constexpr std::uint32_t HoldForgetMs = 60000;

    struct AutoCcHold
    {
        std::uint64_t caster = 0;
        std::uint64_t group = 0;
        std::uint32_t waitingSinceMs = 0; // the party has waited for the cast since
        std::uint32_t confirmedMs = 0;
        std::uint32_t auraSeenMs = 0;
        std::uint32_t auraLeftMs = 0;
        bool landed = false;
        std::uint8_t breaks = 0;
    };

    class AutoCcHolds
    {
    public:
        // The live reservation on `mob` inside `group`, null when it is free.
        AutoCcHold const* Find(std::uint64_t mob, std::uint64_t group, std::uint32_t nowMs) const
        {
            auto const it = byMob.find(mob);
            return it != byMob.end() && Live(it->second, nowMs) && it->second.group == group ? &it->second : nullptr;
        }

        // The mob `caster` has reserved, 0 for none.
        std::uint64_t MobOf(std::uint64_t caster, std::uint32_t nowMs) const
        {
            for (auto const& [mob, hold] : byMob)
                if (hold.caster == caster && Live(hold, nowMs))
                    return mob;
            return 0;
        }

        // Reserve or confirm. False while another caster of the group has it.
        bool Take(std::uint64_t caster, std::uint64_t mob, std::uint64_t group, std::uint32_t nowMs)
        {
            if (AutoCcHold const* held = Find(mob, group, nowMs); held && held->caster != caster)
                return false;
            Prune(nowMs);
            for (auto& [otherMob, other] : byMob)
                if (otherMob != mob && other.caster == caster)
                {
                    // Its own next cast took the hold off, not the party.
                    other.landed = false;
                    other.caster = 0;
                }
            AutoCcHold& hold = byMob[mob];
            bool const landed = hold.landed;
            Book(hold, nowMs);
            if (hold.caster != caster || hold.group != group || !Live(hold, nowMs))
            {
                hold.caster = caster;
                hold.group = group;
                hold.waitingSinceMs = nowMs;
            }
            else if (landed)
                hold.waitingSinceMs = nowMs;
            hold.confirmedMs = nowMs;
            return true;
        }

        // The caster's aura is on its reserved mob with `leftMs` to run.
        void Landed(std::uint64_t caster, std::uint64_t mob, std::uint32_t leftMs, std::uint32_t nowMs)
        {
            auto const it = byMob.find(mob);
            if (it == byMob.end() || it->second.caster != caster)
                return;
            it->second.landed = true;
            it->second.auraSeenMs = it->second.confirmedMs = nowMs;
            it->second.auraLeftMs = leftMs;
        }

        // The caster lets its mob go; the break count stays with the mob.
        // `auraUp`: the crowd control itself is still on it, so nobody broke it.
        void Release(std::uint64_t caster, std::uint32_t nowMs, bool auraUp = false)
        {
            for (auto& [mob, hold] : byMob)
                if (hold.caster == caster)
                {
                    if (auraUp)
                        hold.landed = false;
                    Book(hold, nowMs);
                    hold.caster = 0;
                }
        }

        // Breaks so far, one that Take has not booked yet included.
        std::uint8_t Breaks(std::uint64_t mob, std::uint32_t nowMs) const
        {
            auto const it = byMob.find(mob);
            if (it == byMob.end() || nowMs - it->second.confirmedMs > HoldForgetMs)
                return 0;
            AutoCcHold const& hold = it->second;
            return static_cast<std::uint8_t>(hold.breaks + (BrokenNow(hold, nowMs) ? 1 : 0));
        }

    private:
        static bool BrokenNow(AutoCcHold const& hold, std::uint32_t nowMs)
        {
            return hold.landed && hold.auraLeftMs > nowMs - hold.auraSeenMs + HoldBreakSlackMs;
        }

        // The aura was there and is gone: count it when it ended early.
        static void Book(AutoCcHold& hold, std::uint32_t nowMs)
        {
            if (BrokenNow(hold, nowMs))
                ++hold.breaks;
            hold.landed = false;
        }

        static bool Live(AutoCcHold const& hold, std::uint32_t nowMs)
        {
            return hold.caster != 0 && nowMs - hold.confirmedMs <= HoldFreshMs;
        }

        void Prune(std::uint32_t nowMs)
        {
            for (auto it = byMob.begin(); it != byMob.end();)
                it = nowMs - it->second.confirmedMs > HoldForgetMs ? byMob.erase(it) : std::next(it);
        }

        std::unordered_map<std::uint64_t, AutoCcHold> byMob;
    };
}
}
