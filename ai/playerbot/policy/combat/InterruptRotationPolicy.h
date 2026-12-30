#pragma once

// The run-level interrupt rotation: which of the party's kickers takes a
// must-interrupt cast, and when the designated kicker's kick is already
// spent.
//
// The pick rules themselves stay in InterruptTargetPolicy.h (the single-target
// tier the class rows already use). This file adds what a party needs on top
// of it: a stable rank order of the members that can interrupt, a per-cast
// clock and claim, and the hand-off to the next member whose kick is ready.
//
// No core includes, so the rules and the registry are testable on their own
// (tools/test_interrupt_rotation_policy.cpp). The registry holds only guids,
// clocks and ranks: the callers translate the world into InterruptKicker
// inputs, and the bots of one process share the table (like BuffClaimRegistry).

#include "InterruptTargetPolicy.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <set>
#include <utility>
#include <vector>

namespace ai
{
    // The rotation's tiers, lower wins. The rejected tier is shared with the
    // pre-rotation rule in InterruptTargetPolicy.h.
    constexpr int kInterruptTargetListed = 0;
    constexpr int kInterruptTargetPriority = 1;
    constexpr int kInterruptTargetPlain = 2;

    // With AiPlayerbot.DungeonRunInterruptOrder on, a cast the plan (or a hand
    // row) lists as must-interrupt outranks everything; the old priority cast
    // follows it, a plain damage cast comes last.
    inline int InterruptTargetTierOrdered(bool priorityCast, bool listedCast, bool claimedByOther, bool offLimits)
    {
        if (offLimits || claimedByOther)
            return kInterruptTargetRejected;
        if (listedCast)
            return kInterruptTargetListed;
        return priorityCast ? kInterruptTargetPriority : kInterruptTargetPlain;
    }

    // The tier the pick actually uses: with the key off the pre-rotation rule
    // is returned untouched, so a listed cast changes nothing until the owner
    // turns the rotation on.
    inline int InterruptTargetTierFor(bool orderOn, bool priorityCast, bool listedCast, bool claimedByOther,
        bool offLimits)
    {
        return orderOn ? InterruptTargetTierOrdered(priorityCast, listedCast, claimedByOther, offLimits)
                       : InterruptTargetTier(priorityCast, claimedByOther, offLimits);
    }

    // Whether `spellId` is in a plan's `interrupt_spells` list.
    inline bool PlanInterruptListed(std::vector<std::uint32_t> const& spells, std::uint32_t spellId)
    {
        return spellId != 0 && std::find(spells.begin(), spells.end(), spellId) != spells.end();
    }

    // A hand-authored ai_boss_tactic interrupt row for the caster wins over the
    // plan list: when the caster's entry has any such row, only the spells that
    // row names are must-interrupt, and the plan list is not consulted.
    inline bool MustInterruptCast(bool handRowForCaster, bool handRowListed, bool planListed)
    {
        return handRowForCaster ? handRowListed : planListed;
    }

    // A fight is over for the rotation after this long without a call from a
    // member in combat. The next fight ranks the kickers again.
    constexpr std::uint32_t kInterruptFightIdleMs = 5000;
    // "No such clock" / "no rank": a value no real clock or index has.
    constexpr std::uint32_t kInterruptNoAge = 0xFFFFFFFFu;
    constexpr int kInterruptNoRank = -1;
    // Two casts whose start clocks differ by no more than this are one cast
    // bar: the core updates the countdown in ticks, so two bots reading the
    // same cast see its start a little differently. A recast is a GCD or more
    // after the previous start, which falls outside this window.
    constexpr std::uint32_t kInterruptCastStartToleranceMs = 500;
    // A pick holds the cast for this long before another ready kicker may take
    // it: the picker's cast attempt runs right after the pick, and one refused
    // attempt must not leave the cast unkicked for its whole duration.
    constexpr std::uint32_t kInterruptClaimHoldMs = 1000;
    // The same for a picker who has to swap stance first: the swap and its
    // global cooldown come before his kick.
    constexpr std::uint32_t kInterruptSwapHoldMs = 2500;
    // One event per kick: a real kick cannot come faster than the GCD, so a
    // second note inside this window is a duplicate or a miscount.
    constexpr std::uint32_t kInterruptNoteMinGapMs = 1000;

    // The start clock of a cast bar from the core's own numbers: `totalMs` is
    // Spell::GetCastTime (a channel's full duration) and `remainingMs`
    // Spell::GetTimer, which counts down. kInterruptNoAge when there is no bar
    // to time or the two numbers do not agree.
    inline std::uint32_t InterruptCastStartMs(std::uint32_t totalMs, std::uint32_t remainingMs, std::uint32_t nowMs)
    {
        if (!totalMs || remainingMs > totalMs)
            return kInterruptNoAge;
        std::uint32_t const elapsed = totalMs - remainingMs;
        return nowMs < elapsed ? 0 : nowMs - elapsed;
    }

    // What the value knows about one party member's interrupt at ranking time.
    // `ready`: off cooldown; `inRange`: the chosen caster is within the spell's
    // reach; `distance` to that caster. Only living members are in the list, so
    // an absent guid means dead or gone.
    struct InterruptKicker
    {
        std::uint64_t guid = 0;
        bool ready = false;
        bool inRange = false;
        float distance = 0.0f;
        bool needsSwap = false; // ready only after a stance swap (a warrior's Pummel)
    };

    // The party's kickers, best first: ready and in range, then ready, then the
    // rest; within each group the nearest caster, then the lowest guid, so the
    // order never depends on the order the group slots were read. One who has
    // to swap stance first ranks as not ready.
    inline std::vector<std::uint64_t> RankInterruptKickers(std::vector<InterruptKicker> kickers)
    {
        auto const classOf = [](InterruptKicker const& k)
        {
            bool const now = k.ready && !k.needsSwap;
            return now && k.inRange ? 0 : (now ? 1 : 2);
        };
        std::sort(kickers.begin(), kickers.end(), [&](InterruptKicker const& a, InterruptKicker const& b)
        {
            int const ca = classOf(a), cb = classOf(b);
            if (ca != cb)
                return ca < cb;
            if (a.distance != b.distance)
                return a.distance < b.distance;
            return a.guid < b.guid;
        });
        std::vector<std::uint64_t> order;
        order.reserve(kickers.size());
        for (InterruptKicker const& k : kickers)
        {
            if (!k.guid || std::find(order.begin(), order.end(), k.guid) != order.end())
                continue;
            order.push_back(k.guid);
        }
        return order;
    }

    // The kicker that takes the listed cast right now: the first member of the
    // latched order who is alive (present in `live`), off cooldown and in
    // reach of that cast. A member who stepped out of range passes the cast to
    // the next one that can still land it. 0 when no one can: the next tick
    // after a cooldown ends or a member walks back in finds the next one. A
    // member who has to swap stance first is taken only when nobody else can.
    inline std::uint64_t InterruptRotationPick(std::vector<std::uint64_t> const& order,
        std::vector<InterruptKicker> const& live)
    {
        for (bool const swap : { false, true })
            for (std::uint64_t guid : order)
                for (InterruptKicker const& k : live)
                    if (k.guid == guid && k.ready && k.inRange && k.needsSwap == swap)
                        return guid;
        return 0;
    }

    // AiPlayerbot.InterruptKeepForListed. The kicker that keeps its interrupt for one listed caster: the best one that
    // is ready and reaches him, in the rotation's rank; 0 when nobody does (he is immune, or out of everybody's reach).
    inline std::uint64_t InterruptReserveKicker(std::vector<InterruptKicker> const& kickers)
    {
        return InterruptRotationPick(RankInterruptKickers(kickers), kickers);
    }

    // Whether `self` keeps its interrupt instead of spending it on a cast nobody lists: only the reserve does. With
    // nobody ready against the listed caster (he is immune) nobody holds.
    inline bool InterruptKeptForListed(bool castListed, bool listedCasterAlive, std::uint64_t self,
        std::uint64_t reserve)
    {
        return !castListed && listedCasterAlive && reserve == self;
    }

    // A listed caster of the fight; `controlled`: held by crowd control, so he casts nothing now.
    struct ListedCaster
    {
        std::uint64_t guid = 0;
        bool controlled = false;
    };

    // The fight's reserve: of the free listed casters, by guid so that every bot walks them alike, the first that has
    // one (`reserveOf(guid)` is InterruptReserveKicker for that caster). 0 when none has.
    template <class ReserveOf>
    std::uint64_t FightReserve(std::vector<ListedCaster> casters, ReserveOf reserveOf)
    {
        std::sort(casters.begin(), casters.end(),
            [](ListedCaster const& a, ListedCaster const& b) { return a.guid < b.guid; });
        for (ListedCaster const& caster : casters)
            if (!caster.controlled)
                if (std::uint64_t const reserve = reserveOf(caster.guid))
                    return reserve;
        return 0;
    }

    // Shared by every bot in the process, keyed by group guid. One order per
    // fight: it is latched by the first listed cast any member sees and is kept
    // while the group fights, so a cooldown coming up mid-fight does not
    // reshuffle who is first. The member that takes each cast is read from the
    // live readiness, not from the latched order's positions: a dead or
    // cooling-down first kicker passes the cast to the next ready one at once.
    class InterruptRotationRegistry
    {
    public:
        // The member that takes the current listed cast. Latches the order on
        // the first listed cast of a fight (from `live`), then returns the first
        // alive+ready member of the stored order who has not already let this
        // cast's claim expire (0 when none is ready). A member that was dead or
        // absent when the order was latched joins its end, so a revive or a
        // late join still gets a turn. `caster`/`spellId` are the cast the claim
        // is for: the same key ClaimKick and MarkKicked use.
        static std::uint64_t PickKicker(std::uint64_t group, std::uint64_t caster, std::uint32_t spellId,
            bool inCombat, std::uint32_t nowMs, std::vector<InterruptKicker> const& live)
        {
            if (!group)
                return 0;
            std::lock_guard<std::mutex> lock(Mutex());
            Fight& fight = Table()[group];
            Expire(fight, nowMs, inCombat);
            if (!fight.latched && inCombat && !live.empty())
            {
                fight.order = RankInterruptKickers(live);
                fight.latched = !fight.order.empty();
                fight.lastCombatMs = nowMs;
            }
            if (!fight.latched)
                return 0;
            for (InterruptKicker const& k : live)
                if (k.guid && std::find(fight.order.begin(), fight.order.end(), k.guid) == fight.order.end())
                    fight.order.push_back(k.guid);
            Cast* cast = caster && spellId ? FindLiveCast(fight, caster, spellId, nowMs) : NULL;
            // The claim runs out without a kick: that member is done with this
            // cast, or it would keep being picked and the cast would stay
            // unkicked while a later ready kicker waits.
            if (cast && cast->kicker && !cast->kickedMs && !cast->notedMs && nowMs >= cast->claimMs &&
                nowMs - cast->claimMs >= cast->holdMs)
                cast->passedOver.insert(cast->kicker);
            std::vector<std::uint64_t> eligible;
            eligible.reserve(fight.order.size());
            for (std::uint64_t guid : fight.order)
                if (!cast || cast->passedOver.find(guid) == cast->passedOver.end())
                    eligible.push_back(guid);
            return InterruptRotationPick(eligible, live);
        }

        // The member's rank in the latched order, or kInterruptNoRank. A read:
        // it neither latches nor creates the group's entry.
        static int RankOf(std::uint64_t group, std::uint64_t member, bool inCombat, std::uint32_t nowMs)
        {
            if (!group || !member)
                return kInterruptNoRank;
            std::lock_guard<std::mutex> lock(Mutex());
            auto it = Table().find(group);
            if (it == Table().end())
                return kInterruptNoRank;
            Fight& fight = it->second;
            Expire(fight, nowMs, inCombat);
            if (!fight.latched)
                return kInterruptNoRank;
            for (std::size_t i = 0; i < fight.order.size(); ++i)
                if (fight.order[i] == member)
                    return static_cast<int>(i);
            return kInterruptNoRank;
        }

        // Observe a listed cast: `caster` is casting `spellId`, whose bar began
        // at `castStartMs` (kInterruptNoAge when unknown). Returns true when this
        // is a new cast instance; its claim and clock start over, so a second
        // listed cast of the same spell is never mistaken for the first.
        static bool ObserveListedCast(std::uint64_t group, std::uint64_t caster, std::uint32_t spellId,
            std::uint32_t castStartMs, std::uint32_t nowMs)
        {
            if (!group || !caster || !spellId)
                return false;
            std::lock_guard<std::mutex> lock(Mutex());
            Fight& fight = Table()[group];
            auto const key = std::make_pair(caster, spellId);
            auto it = fight.casts.find(key);
            bool fresh = it == fight.casts.end();
            if (!fresh)
            {
                Cast& cast = it->second;
                bool const aged = nowMs < cast.firstSeenMs || nowMs - cast.firstSeenMs > kInterruptFightIdleMs;
                bool const moved = castStartMs != kInterruptNoAge && cast.startMs != kInterruptNoAge &&
                    (castStartMs > cast.startMs ? castStartMs - cast.startMs : cast.startMs - castStartMs) >
                        kInterruptCastStartToleranceMs;
                fresh = aged || moved;
            }
            if (fresh)
            {
                Cast cast;
                cast.startMs = castStartMs;
                cast.firstSeenMs = nowMs;
                fight.casts[key] = cast;
            }
            return fresh;
        }

        // Take the current cast instance of (caster, spellId) for `member`.
        // False when no such listed cast is live, when somebody already kicked
        // it, or while another member's pick is still within
        // kInterruptClaimHoldMs (a refused attempt frees the cast for the next
        // ready kicker). `needsSwap`: the member swaps stance first, so he holds
        // it for kInterruptSwapHoldMs, and one who needs no swap takes it anyway.
        static bool ClaimKick(std::uint64_t group, std::uint64_t caster, std::uint32_t spellId,
            std::uint64_t member, std::uint32_t nowMs, bool needsSwap = false)
        {
            if (!group || !caster || !spellId || !member)
                return false;
            std::lock_guard<std::mutex> lock(Mutex());
            Cast* cast = FindLiveCast(group, caster, spellId, nowMs);
            if (!cast || cast->notedMs || cast->kickedMs)
                return false;
            if (cast->kicker)
            {
                // The same picker asking again is the value being read more
                // than once in one tick (the action's target checks), not a
                // second kicker: let it keep the cast.
                if (cast->kicker == member)
                    return true;
                bool const givesWay = cast->swapping && !needsSwap;
                if (!givesWay && nowMs >= cast->claimMs && nowMs - cast->claimMs < cast->holdMs)
                    return false;
            }
            cast->kicker = member;
            cast->claimMs = nowMs;
            cast->swapping = needsSwap;
            cast->holdMs = needsSwap ? kInterruptSwapHoldMs : kInterruptClaimHoldMs;
            return true;
        }

        // The core accepted the kick cast: the cast is spent for this instance
        // even before the landing is confirmed, so no other member claims it
        // again. True when this call is the one that spent it.
        static bool MarkKicked(std::uint64_t group, std::uint64_t member, std::uint64_t caster,
            std::uint32_t spellId, std::uint32_t nowMs)
        {
            if (!group || !member || !caster || !spellId)
                return false;
            std::lock_guard<std::mutex> lock(Mutex());
            Cast* cast = FindLiveCast(group, caster, spellId, nowMs);
            if (!cast || cast->kicker != member || cast->notedMs || cast->kickedMs)
                return false;
            cast->kickedMs = nowMs;
            return true;
        }

        // Record a kick whose effect landed (the victim's cast bar changed).
        // Returns the kicker's rank when the event should be written,
        // kInterruptNoRank when it should not: no listed cast is live, this
        // member did not kick it, the attempt was already recorded, or this
        // member noted a kick less than kInterruptNoteMinGapMs ago.
        static int NoteKick(std::uint64_t group, std::uint64_t member, std::uint64_t caster,
            std::uint32_t spellId, std::uint32_t nowMs)
        {
            if (!group || !member || !caster || !spellId)
                return kInterruptNoRank;
            std::lock_guard<std::mutex> lock(Mutex());
            Fight* fight = FindFight(group, nowMs);
            if (!fight)
                return kInterruptNoRank;
            Cast* cast = FindLiveCast(*fight, caster, spellId, nowMs);
            if (!cast || !cast->kickedMs || cast->kicker != member || cast->notedMs)
                return kInterruptNoRank;
            auto const last = fight->lastNote.find(member);
            if (last != fight->lastNote.end() && nowMs >= last->second &&
                nowMs - last->second < kInterruptNoteMinGapMs)
                return kInterruptNoRank;
            cast->notedMs = nowMs;
            fight->lastNote[member] = nowMs;
            for (std::size_t i = 0; i < fight->order.size(); ++i)
                if (fight->order[i] == member)
                    return static_cast<int>(i);
            // Not in the fight's order: the rank in the ring would be a lie.
            return kInterruptNoRank;
        }

        static void Clear(std::uint64_t group)
        {
            if (!group)
                return;
            std::lock_guard<std::mutex> lock(Mutex());
            Table().erase(group);
        }

    private:
        struct Cast
        {
            std::uint32_t startMs = kInterruptNoAge; // the cast bar's start clock
            std::uint32_t firstSeenMs = 0;
            std::uint64_t kicker = 0;                // the member whose pick holds it
            std::uint32_t claimMs = 0;
            std::uint32_t holdMs = kInterruptClaimHoldMs;
            bool swapping = false;                   // the pick was one who had to swap stance
            std::uint32_t kickedMs = 0;              // a cast the core accepted: no second kicker
            std::uint32_t notedMs = 0;               // set when the landing was recorded
            std::set<std::uint64_t> passedOver;      // claimants whose hold ran out without a kick
        };

        struct Fight
        {
            bool latched = false;
            std::uint32_t lastCombatMs = 0;
            std::vector<std::uint64_t> order;
            std::map<std::pair<std::uint64_t, std::uint32_t>, Cast> casts; // caster, spell -> cast
            std::map<std::uint64_t, std::uint32_t> lastNote;                // member -> last event clock
        };

        static void Expire(Fight& fight, std::uint32_t nowMs, bool inCombat)
        {
            if (fight.latched && (nowMs < fight.lastCombatMs ||
                    nowMs - fight.lastCombatMs > kInterruptFightIdleMs))
            {
                fight = Fight();
                return;
            }
            if (!fight.latched)
                return;
            if (inCombat)
                fight.lastCombatMs = nowMs;
            PruneCasts(fight, nowMs);
        }

        static void PruneCasts(Fight& fight, std::uint32_t nowMs)
        {
            for (auto it = fight.casts.begin(); it != fight.casts.end();)
            {
                if (nowMs < it->second.firstSeenMs ||
                    nowMs - it->second.firstSeenMs > kInterruptFightIdleMs)
                    it = fight.casts.erase(it);
                else
                    ++it;
            }
            for (auto it = fight.lastNote.begin(); it != fight.lastNote.end();)
            {
                if (nowMs < it->second || nowMs - it->second > kInterruptFightIdleMs)
                    it = fight.lastNote.erase(it);
                else
                    ++it;
            }
        }

        static Fight* FindFight(std::uint64_t group, std::uint32_t nowMs)
        {
            auto it = Table().find(group);
            if (it == Table().end())
                return NULL;
            PruneCasts(it->second, nowMs);
            return &it->second;
        }

        static Cast* FindLiveCast(std::uint64_t group, std::uint64_t caster, std::uint32_t spellId,
            std::uint32_t nowMs)
        {
            Fight* fight = FindFight(group, nowMs);
            return fight ? FindLiveCast(*fight, caster, spellId, nowMs) : NULL;
        }

        static Cast* FindLiveCast(Fight& fight, std::uint64_t caster, std::uint32_t spellId,
            std::uint32_t nowMs)
        {
            auto it = fight.casts.find(std::make_pair(caster, spellId));
            if (it == fight.casts.end())
                return NULL;
            if (nowMs < it->second.firstSeenMs || nowMs - it->second.firstSeenMs > kInterruptFightIdleMs)
            {
                fight.casts.erase(it);
                return NULL;
            }
            return &it->second;
        }

        static std::mutex& Mutex()
        {
            static std::mutex mutex;
            return mutex;
        }

        static std::map<std::uint64_t, Fight>& Table()
        {
            static std::map<std::uint64_t, Fight> table;
            return table;
        }
    };
} // namespace ai
