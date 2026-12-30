#pragma once

// A dead party member in a party led by a real player (design 24 Dec, R1).
// Inside a five-man dungeon a healer goes to a body farther than SightDistance
// when nobody on the map is fighting; outdoors the same rule stops at
// ReactDistance. The player is raised before a nearer bot, a body whose way
// wakes an idle pack is passed over until something moves (RaiseBlocks), and a raiser below the spell's
// mana does not walk (its follow stands down for at most 60 s per body so
// drinking can happen).
//
// Pure and core-free: forever/tools/test_party_res_policy.cpp includes it.
// The glue owns the world reads (master, group, map, spells, packs).

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace partyraise
{
    // A party line is said and a blocked way held once per death: the body and when it died make the key.
    using RaiseTargetKey = std::pair<std::uint64_t, std::uint64_t>;

    inline RaiseTargetKey RaiseKeyFor(std::uint64_t bodyGuid, std::uint64_t deathTime)
    {
        return { bodyGuid, deathTime };
    }

    enum class RaiseScope : std::uint8_t
    {
        None,
        Dungeon,
        Outdoors,
    };

    // A refused way (a pack on it, or no way at all) is read again when the body, the player or one of those creatures
    // has moved, and after kBlockedMs when nothing has; never sooner than kBlockedReadMs after the last read.
    inline constexpr std::uint32_t kBlockedMs = 20000;
    inline constexpr std::uint32_t RaiseRetryMs(RaiseScope scope)
    {
        return scope == RaiseScope::Dungeon ? 15000 : kBlockedMs;
    }
    inline constexpr std::uint32_t kBlockedReadMs = 1000;
    // A refusal that stopped a walk already begun holds this long, so a wandering creature does not send her out,
    // stop her and send her out again; only the death of a creature on the way (or the player's order) ends it sooner.
    inline constexpr std::uint32_t kStoppedWalkHoldMs = 10000;
    inline constexpr float kRaiseMovedYd = 3.0f;
    inline constexpr std::uint32_t kPendingReadMs = 1000; // the next look when a read has not tried every stand yet
    inline constexpr std::uint32_t kManaHoldMs = 60000;
    // How long a reach action's "unreachable body" note is trusted by the follow hold.
    inline constexpr std::uint32_t kUnreachableNoteMs = 5000;
    inline constexpr std::uint32_t kDeadBoundMs = 300000;
    // An unreachable body holds the healer's follow for at most this much in all,
    // and after a hold ends (or a player says follow/summon) not again for this long.
    inline constexpr std::uint32_t kFollowHoldMs = 30000;
    inline constexpr std::uint32_t kFollowAgainMs = 60000;
    // A creature wakes on a member from up to ~45-50 yd (attack distance cap plus both bodies' reaches).
    inline constexpr float kMaxWakeYd = 52.0f;
    inline constexpr float kMinLegYd = 5.0f;

    inline RaiseScope RaiseScopeFor(bool realPlayerMaster, bool masterInGroup, bool inFiveManDungeon,
        bool inRaid, bool inBattleground, bool inLiveRun)
    {
        if (!realPlayerMaster || !masterInGroup || inRaid || inBattleground || inLiveRun)
            return RaiseScope::None;
        return inFiveManDungeon ? RaiseScope::Dungeon : RaiseScope::Outdoors;
    }

    struct RaiseCandidate
    {
        std::uint64_t bodyKey = 0;
        bool isPlayer = false;
        float distanceYd = 0.0f;
        bool deadUnreleased = false;
        bool skipped = false;
        bool sameInstanceCopy = false;
    };

    struct RaiseFacts
    {
        RaiseScope scope = RaiseScope::None;
        bool botInCombat = false;
        bool livingMemberFighting = false;
        float sightYd = 60.0f;
        float outdoorYd = 150.0f;
    };

    inline bool RaiseRuleActive(RaiseScope scope, bool botInCombat)
    {
        return scope != RaiseScope::None && !botInCombat;
    }

    inline float RaiseLimitYd(RaiseFacts const& f)
    {
        if (f.scope == RaiseScope::None || f.botInCombat || f.livingMemberFighting)
            return f.sightYd;
        if (f.scope == RaiseScope::Outdoors)
            return f.outdoorYd;
        return std::numeric_limits<float>::infinity();
    }

    // The player master first, then the nearest; 0 when no candidate is left.
    inline std::uint64_t PickRaiseTarget(RaiseFacts const& f, std::vector<RaiseCandidate> const& candidates)
    {
        if (!RaiseRuleActive(f.scope, f.botInCombat))
            return 0;
        float const limit = RaiseLimitYd(f);
        std::uint64_t player = 0, nearest = 0;
        float playerDist = 0.0f, nearestDist = 0.0f;
        for (RaiseCandidate const& c : candidates)
        {
            if (!c.bodyKey || !c.deadUnreleased || !c.sameInstanceCopy || c.skipped || c.distanceYd > limit)
                continue;
            if (c.isPlayer)
            {
                if (!player || c.distanceYd < playerDist)
                {
                    player = c.bodyKey;
                    playerDist = c.distanceYd;
                }
            }
            else if (!nearest || c.distanceYd < nearestDist)
            {
                nearest = c.bodyKey;
                nearestDist = c.distanceYd;
            }
        }
        return player ? player : nearest;
    }

    inline bool RaiseSkipActive(std::uint32_t nowMs, std::uint32_t untilMs)
    {
        return untilMs != 0 && static_cast<std::int32_t>(untilMs - nowMs) > 0;
    }

    inline bool RaiseManaShort(int mana, int cost)
    {
        return cost > 0 && mana < cost;
    }

    inline bool RaiseManaHoldActive(bool belowCost, std::uint32_t nowMs, bool latched, std::uint32_t sinceMs)
    {
        return belowCost && latched && static_cast<std::uint32_t>(nowMs - sinceMs) < kManaHoldMs;
    }

    // The healer's own mana hold: one start time while bodies wait, so a second body does
    // not restart the 60 s; belowCost false (mana back, or no body waiting) resets it.
    struct RaiseManaHold
    {
        std::uint32_t sinceMs = 0;

        bool Active(bool belowCost, std::uint32_t nowMs)
        {
            if (!belowCost)
            {
                sinceMs = 0;
                return false;
            }
            if (!sinceMs)
                sinceMs = nowMs ? nowMs : 1;
            return RaiseManaHoldActive(true, nowMs, true, sinceMs);
        }

        void Reset()
        {
            sinceMs = 0;
        }
    };

    // A walk leg stays short enough that every pack the leg could wake is
    // already inside the idle-pack scan's read (the scan radius is SightDistance).
    inline float RaiseWalkLegYd(float scanRadiusYd)
    {
        float const leg = scanRadiusYd - kMaxWakeYd;
        return leg < kMinLegYd ? kMinLegYd : leg;
    }

    struct RaiseStallWatch
    {
        static constexpr float kProgressYd = 10.0f;
        static constexpr std::uint32_t kStallMs = 30000;
        // Combat can suspend reach checks without resetting the watch.
        static constexpr std::uint32_t kMaxCheckGapMs = 10000;

        RaiseTargetKey key{};
        float bestYd = 0.0f;
        std::uint32_t sinceMs = 0;
        std::uint32_t lastMs = 0;

        bool Watch(RaiseTargetKey const& body, float wayYd, std::uint32_t nowMs)
        {
            if (key != body || wayYd <= bestYd - kProgressYd || nowMs - lastMs > kMaxCheckGapMs)
            {
                key = body;
                bestYd = wayYd;
                sinceMs = nowMs;
            }
            lastMs = nowMs;
            return nowMs - sinceMs >= kStallMs;
        }

        void Reset() { *this = {}; }
    };

    struct RaiseSpot
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
    };

    inline float RaiseSpotYd(RaiseSpot const& a, RaiseSpot const& b)
    {
        float const x = b.x - a.x, y = b.y - a.y, z = b.z - a.z;
        return std::sqrt(x * x + y * y + z * z);
    }

    // How far along `way` its point nearest to `at` lies. False: `at` is more than offYd from the way.
    inline bool RaiseAlongWay(std::vector<RaiseSpot> const& way, RaiseSpot const& at, float offYd, float& alongYd)
    {
        float walked = 0.0f, best = offYd;
        bool on = false;
        for (std::size_t i = 1; i < way.size(); ++i)
        {
            RaiseSpot const& a = way[i - 1];
            float const x = way[i].x - a.x, y = way[i].y - a.y, z = way[i].z - a.z;
            float const length = x * x + y * y + z * z;
            float t = length > 0.0f ? ((at.x - a.x) * x + (at.y - a.y) * y + (at.z - a.z) * z) / length : 0.0f;
            t = std::clamp(t, 0.0f, 1.0f);
            float const off = RaiseSpotYd(at, RaiseSpot{ a.x + x * t, a.y + y * t, a.z + z * t });
            if (off < best || (!on && off <= best))
            {
                best = off;
                alongYd = walked + std::sqrt(length) * t;
                on = true;
            }
            walked += std::sqrt(length);
        }
        return on;
    }

    // A claimed walk that gets no step closer for this long gives the body to another healer, and she does not take it
    // again for a while.
    inline constexpr std::uint32_t kClaimStallMs = 8000;
    inline constexpr std::uint32_t kClaimYieldMs = 15000;

    inline constexpr float kClaimStepYd = 2.0f;
    inline constexpr float kClaimOffWayYd = 3.0f;

    // Only her own steps start the clock again: she has gone kClaimStepYd along her way since it last started. A way
    // read anew, a new part, another stop distance or a change of sight does not.
    struct RaiseClaimStall
    {
        RaiseTargetKey key{};
        RaiseSpot mark;
        std::vector<RaiseSpot> way; // the one the steps from the mark are measured on
        std::uint32_t sinceMs = 0;
        std::uint32_t lastMs = 0;

        // at: where she stands; ahead: her way to the body as last read, empty when none was. A long gap between checks
        // starts anew.
        bool Stalled(RaiseTargetKey const& body, RaiseSpot const& at, std::vector<RaiseSpot> const& ahead, bool stands,
            std::uint32_t nowMs)
        {
            if (key != body || stands || nowMs - lastMs > RaiseStallWatch::kMaxCheckGapMs)
            {
                key = body;
                mark = at;
                way = ahead;
                sinceMs = nowMs;
            }
            else
            {
                float here = 0.0f, then = 0.0f;
                if (RaiseAlongWay(way, at, kClaimOffWayYd, here) && RaiseAlongWay(way, mark, kClaimOffWayYd, then))
                {
                    if (here - then >= kClaimStepYd && RaiseSpotYd(mark, at) >= kClaimStepYd)
                    {
                        mark = at;
                        way = ahead;
                        sinceMs = nowMs;
                    }
                }
                // Off that way: the next steps are measured from here, the clock goes on. Not when the mark still lies
                // ahead of her: she went back, and has those steps to make up first.
                else if (!RaiseAlongWay(ahead, mark, kClaimOffWayYd, then) || then <= kClaimOffWayYd)
                {
                    mark = at;
                    way = ahead;
                }
            }
            lastMs = nowMs;
            return nowMs - sinceMs >= kClaimStallMs;
        }

        // A wait on purpose: no stall.
        void Stand(std::uint32_t nowMs) { sinceMs = nowMs; }
        void Reset() { *this = {}; }
    };

    // Whether a way that ends near a body lets her raise it. A path that stops short of it (the far side of a thin wall)
    // counts only when the body is in sight from there or from where she stands; a close body out of sight counts only
    // with a path that arrives on it and is short.
    inline constexpr float kBlindNearYd = 5.0f;
    inline constexpr float kBlindWayYd = 12.0f;
    inline constexpr float kPlayerPartyDetourYd = 80.0f;

    inline bool RaiseWayReaches(bool seesNow, bool arrives, bool seesFromEnd, float straightYd, float wayYd,
        float blindWayYd = kBlindWayYd)
    {
        if (seesNow)
            return true;
        if (arrives)
            return straightYd > kBlindNearYd || wayYd <= blindWayYd;
        return seesFromEnd;
    }

    struct RaisePackSeen
    {
        RaiseSpot at;
        bool alive = false;
        bool fighting = false;
    };

    // What a refusal was judged on: where the body and the player were, and the creatures on the way (in Block's order).
    struct RaiseScene
    {
        RaiseSpot body, player;
        std::vector<RaisePackSeen> packs;
        std::uint32_t doors = 0; // which doors near her are shut; 0: none
    };

    inline bool RaiseSpotMoved(RaiseSpot const& then, RaiseSpot const& now)
    {
        float const x = now.x - then.x, y = now.y - then.y, z = now.z - then.z;
        return x * x + y * y + z * z > kRaiseMovedYd * kRaiseMovedYd;
    }

    inline bool RaiseSceneChanged(RaiseScene const& then, RaiseScene const& now)
    {
        if (RaiseSpotMoved(then.body, now.body) || RaiseSpotMoved(then.player, now.player) ||
            then.packs.size() != now.packs.size() || then.doors != now.doors)
            return true;
        for (std::size_t i = 0; i < then.packs.size(); ++i)
            if (then.packs[i].alive != now.packs[i].alive || then.packs[i].fighting != now.packs[i].fighting ||
                RaiseSpotMoved(then.packs[i].at, now.packs[i].at))
                return true;
        return false;
    }

    inline bool RaiseBlockerDied(RaiseScene const& then, RaiseScene const& now)
    {
        for (std::size_t i = 0; i < then.packs.size() && i < now.packs.size(); ++i)
            if (then.packs[i].alive && !now.packs[i].alive)
                return true;
        return false;
    }

    // A way judged blocked stays judged: she stays beside the player. The whole way is read again only when the scene
    // has changed or after kBlockedMs, without a walk, and the body is open again when that read finds it free, when
    // she already stands in reach of it, on the player's order, or with a new death. `packs` are the creatures that
    // blocked it.
    template <class Pack>
    class RaiseBlocks
    {
    public:
        void Note(RaiseTargetKey const& key, std::uint32_t nowMs, float rangeYd, std::vector<Pack> packs, RaiseScene scene,
            bool stoppedWalk = false)
        {
            if (blocks_.size() > 64)
                blocks_.clear();
            blocks_[key.first] = Block{ key.second, nowMs, rangeYd, std::move(packs), std::move(scene), stoppedWalk, nowMs, nowMs };
        }

        // A refusal of this death is held: no read has found the way free since.
        bool Has(RaiseTargetKey const& key) const
        {
            auto const itr = blocks_.find(key.first);
            return itr != blocks_.end() && itr->second.death == key.second;
        }

        // inReach(rangeYd): she sees the body from within reach. sceneNow(packs): what the refusal is judged on, now.
        // stillBlocked(rangeYd, packs): the whole way, read now.
        template <class InReach, class SceneNow, class StillBlocked>
        bool Blocked(RaiseTargetKey const& key, std::uint32_t nowMs, InReach inReach, SceneNow sceneNow,
            StillBlocked stillBlocked, std::uint32_t retryMs = kBlockedMs)
        {
            auto const itr = blocks_.find(key.first);
            if (itr == blocks_.end())
                return false;
            Block& block = itr->second;
            if (block.death == key.second && !inReach(block.rangeYd))
            {
                std::uint32_t const age = nowMs - block.judgedMs;
                if (block.stoppedWalk && static_cast<std::uint32_t>(nowMs - block.refusedMs) < kStoppedWalkHoldMs &&
                    !RaiseBlockerDied(block.scene, sceneNow(block.packs)))
                    return true;
                if (age < kBlockedReadMs || (age < retryMs && !RaiseSceneChanged(block.scene, sceneNow(block.packs))))
                    return true;
                block.judgedMs = nowMs;
                if (stillBlocked(block.rangeYd, block.packs))
                {
                    block.scene = sceneNow(block.packs);
                    return true;
                }
            }
            blocks_.erase(itr);
            return false;
        }

        // The read just made is not done: read again after inMs, not after kBlockedMs. 0: the tick had no search left
        // for it, so the next one goes on, past a broken-off walk's hold that had already ended.
        void ReadAgainSoon(RaiseTargetKey const& key, std::uint32_t nowMs, std::uint32_t inMs = kPendingReadMs,
            std::uint32_t retryMs = kBlockedMs)
        {
            auto const itr = blocks_.find(key.first);
            if (itr == blocks_.end())
                return;
            itr->second.judgedMs = nowMs - (retryMs - inMs);
            if (!inMs)
                itr->second.stoppedWalk = false;
        }

        // The body's way had its turn of the tick's path searches.
        void MarkRead(RaiseTargetKey const& key, std::uint32_t nowMs)
        {
            auto const itr = blocks_.find(key.first);
            if (itr != blocks_.end())
                itr->second.readMs = nowMs;
        }

        // How long ago that was; the largest number when the way was never judged, for this death.
        std::uint32_t UnreadMs(RaiseTargetKey const& key, std::uint32_t nowMs) const
        {
            auto const itr = blocks_.find(key.first);
            if (itr == blocks_.end() || itr->second.death != key.second)
                return UINT32_MAX;
            return nowMs - itr->second.readMs;
        }

        void Clear()
        {
            blocks_.clear();
        }

    private:
        struct Block
        {
            std::uint64_t death = 0;
            std::uint32_t judgedMs = 0;
            float rangeYd = 0.0f;
            std::vector<Pack> packs;
            RaiseScene scene;
            bool stoppedWalk = false;
            std::uint32_t refusedMs = 0;
            std::uint32_t readMs = 0;
        };
        std::map<std::uint64_t, Block> blocks_;
    };

    inline std::string RaiseManaLine(std::string const& bodyName)
    {
        return "I need mana first, then I raise " + bodyName + ".";
    }

    // A stalled or missing route has its own bit, so enemies found later can still be reported.
    inline constexpr std::uint8_t kRaiseNoWaySaid = 4;

    // Its own bit too: an enemy or a missing way may be reported for the same death.
    inline constexpr std::uint8_t kRaiseShutDoorSaid = 8;

    inline std::string RaiseShutDoorLine(std::string const& bodyName)
    {
        return "I cannot reach " + bodyName + ", a shut door is in between.";
    }

    inline constexpr char kRaiseReleaseAdvice[] = " You can wait, or release and come back in.";
    inline constexpr char kRaiseStallAdvice[] = " You can wait while I keep trying.";

    inline std::string RaiseNoWayLine(std::string const& bodyName, bool stalled)
    {
        if (stalled)
            return "I am not getting closer to " + bodyName + ".";
        return "I cannot reach " + bodyName + ", I find no way there.";
    }

    inline bool RaiseLineFresh(std::map<RaiseTargetKey, std::uint8_t>& said, RaiseTargetKey const& key, std::uint8_t bit)
    {
        std::uint8_t& bits = said[key];
        if (bits & bit)
            return false;
        bits |= bit;
        return true;
    }

    // Per-body follow hold while a raise is wanted: at most kFollowHoldMs in
    // all, and after it ends (a cap or a player order) not again for kFollowAgainMs.
    struct RaiseFollowClock
    {
        RaiseTargetKey key{ 0, 0 };
        std::uint32_t heldMs = 0;
        std::uint32_t lastMs = 0;
        std::uint32_t endedMs = 0;
        bool active = false;
    };

    // The hold for this body ended a moment ago (its cap, or the player said follow): the healer goes with the player for
    // kFollowAgainMs, so the walk back to the body waits as long as the follow hold does.
    inline bool RaiseWalkPaused(RaiseFollowClock const& clock, RaiseTargetKey const& key, std::uint32_t nowMs)
    {
        return clock.key == key && clock.endedMs && static_cast<std::uint32_t>(nowMs - clock.endedMs) < kFollowAgainMs;
    }

    // The 30 s follow-hold cap is only for a walk to an unreachable body; a reachable
    // walk and the 60 s mana wait keep the hold.
    inline bool RaiseFollowCapped(bool manaShort, bool unreachable)
    {
        return !manaShort && unreachable;
    }

    inline bool RaiseFollowHold(RaiseFollowClock& clock, RaiseTargetKey const& key, std::uint32_t nowMs, bool want,
        bool capped = true)
    {
        if (clock.key != key)
        {
            clock = RaiseFollowClock();
            clock.key = key;
        }
        if (!want)
        {
            clock.active = false;
            return false;
        }
        if (clock.endedMs && static_cast<std::uint32_t>(nowMs - clock.endedMs) < kFollowAgainMs)
            return false;
        if (!capped)
        {
            // A reachable walk or the mana wait does not spend the unreachable body's 30 s budget.
            clock.active = false;
            return true;
        }
        if (clock.heldMs >= kFollowHoldMs)
            return false;
        if (!clock.active)
        {
            clock.active = true;
            clock.lastMs = nowMs;
        }
        else
        {
            std::uint32_t const dt = nowMs - clock.lastMs;
            clock.lastMs = nowMs;
            clock.heldMs = clock.heldMs + dt >= kFollowHoldMs ? kFollowHoldMs : clock.heldMs + dt;
        }
        if (clock.heldMs >= kFollowHoldMs)
        {
            clock.active = false;
            clock.endedMs = nowMs ? nowMs : 1;
            return false;
        }
        return true;
    }

    inline void RaiseFollowEnd(RaiseFollowClock& clock, std::uint32_t nowMs)
    {
        if (clock.key.first || clock.key.second)
        {
            clock.active = false;
            clock.endedMs = nowMs ? nowMs : 1;
        }
    }

    // A departing raiser cancels the dead body's 300 s bound only while it
    // keeps coming nearer or is casting its raise.
    inline bool RaiserApproaching(bool havePrevious, float previousYd, float nowYd, bool casting)
    {
        return casting || (havePrevious && nowYd + 0.25f < previousYd);
    }

    inline std::string RaiseEnemiesLine(std::string const& bodyName)
    {
        return "I cannot reach " + bodyName + ", there are enemies in between.";
    }

    inline std::string RaiseBlockerLine(std::string const& bodyName, std::string const& enemy, unsigned distanceYd)
    {
        return RaiseEnemiesLine(bodyName) + " " + enemy + " is " + std::to_string(distanceYd) + " yd away.";
    }
}
}
