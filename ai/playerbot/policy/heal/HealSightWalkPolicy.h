#pragma once

#include "../combat/RangedApproachPolicy.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// On a dungeon run a healer whose hurt friend is in spell range but out of sight walks the navmesh path towards him
// until he sees him, then stops and heals (AiPlayerbot.HealerSightWalk; outside a run nothing changes). The walk to a fraction of the distance never got around a corner
// for a near friend, and the stand pull's leash walked the healer back behind it (Stratholme living step 32, 12-24:
// 43 s without a heal, the tank died).

namespace ai
{
    constexpr float kHealSightSampleYd = 1.0f;   // how finely the path is read
    constexpr float kHealSightPastYd = 1.5f;     // past the first spot with sight, so the corner's edge does not hide him again
    constexpr float kHealSightDropYd = 2.0f;     // a path leg falling more than this, and more than it runs, is a ledge
    constexpr float kHealSightMaxWalkYd = 40.0f; // of walking: a friend a floor below is near in yards and far by path

    struct HealSightFacts
    {
        bool keyOn = false;
        bool inRun = false;           // a dungeon run's member
        bool healer = false;          // the healer role: damage dealers keep their walks
        bool friendNeeds = false;     // a friendly target that is hurt or dead
        bool inRange = false;         // within the spell's range
        bool inSight = false;
        bool pullNotArrived = false;  // the run holds him for a pull the enemy has not reached yet
        bool sightPull = false;       // the run moves or holds the party out of the shooters' view
    };

    // A sight pull keeps the healer behind the corner: no walk of any kind to a friend he does not see.
    inline bool HealSightHeldByPull(HealSightFacts const& f)
    {
        return f.keyOn && f.inRun && f.healer && f.sightPull && !f.inSight;
    }

    constexpr std::uint32_t kHealSightRefusedMs = 10000;

    // A friend whose walk was refused does not go before the members in view until he is seen or this time is over.
    inline bool HealSightStillRefused(bool refused, std::uint32_t sinceMs, bool seen)
    {
        return refused && !seen && sinceMs < kHealSightRefusedMs;
    }

    inline bool HealSightWalkWanted(HealSightFacts const& f)
    {
        return f.keyOn && f.inRun && f.healer && f.friendNeeds && f.inRange && !f.inSight && !f.pullNotArrived;
    }

    // The stand pull's walk back does not take a healer to a spot blind to a friend who needs him.
    inline bool HealSightKeepsOffLeash(HealSightFacts const& f, bool backPointSees)
    {
        return f.keyOn && f.inRun && f.healer && f.friendNeeds && f.inRange && !f.pullNotArrived && !backPointSees;
    }

    // What the reach does: walk to the spot, hold where he is (a door, ledge or cloud in the way, or no spot within the
    // cap: instant heals go on), or (not this case) the reach's other walks. A wanted walk never falls back to those.
    enum class HealSightStep : std::uint8_t { Other, Walk, Hold };

    inline HealSightStep HealSightStepFor(bool held, bool wanted, bool walking)
    {
        if (held)
            return HealSightStep::Hold;
        if (!wanted)
            return HealSightStep::Other;
        return walking ? HealSightStep::Walk : HealSightStep::Hold;
    }

    // Checked every tick of the walk: in sight with more than the last step left (the friend came into view early).
    inline bool HealSightWalkStops(bool inSight, float leftYd)
    {
        return inSight && leftYd > kHealSightPastYd + 0.5f;
    }

    // The walk also ends when the heal pick moves to another unit or the friend needs nothing any more.
    inline bool HealSightWalkEnds(bool pickChanged, bool friendNeeds, bool inSight, float leftYd)
    {
        return pickChanged || !friendNeeds || HealSightWalkStops(inSight, leftYd);
    }

    inline bool HealSightDrop(ApproachPoint const& from, ApproachPoint const& to)
    {
        float const drop = from.z - to.z;
        float const dx = to.x - from.x, dy = to.y - from.y;
        return drop > kHealSightDropYd && drop * drop > dx * dx + dy * dy;
    }

    // `path` runs from the healer (front) towards the friend (back). The spot is the first one that sees him, a step
    // further on. stepOk(from, to) refuses a leg (door, ledge, cloud): nothing past it is walked to, and nothing past
    // maxWalkYd of walking.
    template <typename SeesFn, typename StepFn>
    inline RangedApproachChoice SelectHealSightPoint(std::vector<ApproachPoint> const& path, SeesFn sees, StepFn stepOk,
        float maxWalkYd = kHealSightMaxWalkYd)
    {
        RangedApproachChoice choice;
        float past = 0.0f;
        float walked = 0.0f;
        for (std::size_t i = 1; i < path.size(); ++i)
        {
            ApproachPoint const& a = path[i - 1];
            ApproachPoint const& b = path[i];
            if (HealSightDrop(a, b))
                return choice;
            int const steps = static_cast<int>(std::sqrt(ApproachDistanceSq(a, b)) / kHealSightSampleYd) + 1;
            ApproachPoint from = a;
            for (int s = 1; s <= steps; ++s)
            {
                float const t = static_cast<float>(s) / static_cast<float>(steps);
                ApproachPoint to;
                to.x = a.x + (b.x - a.x) * t;
                to.y = a.y + (b.y - a.y) * t;
                to.z = a.z + (b.z - a.z) * t;
                walked += std::sqrt(ApproachDistanceSq(from, to));
                if (walked > maxWalkYd || !stepOk(from, to))
                    return choice;
                if (sees(to))
                {
                    if (choice.valid)
                        past += std::sqrt(ApproachDistanceSq(from, to));
                    choice.valid = true;
                    choice.point = to;
                    if (past >= kHealSightPastYd)
                        return choice;
                }
                else if (choice.valid)
                    return choice;
                from = to;
            }
        }
        return choice;
    }

    // --- the same walk for a ranged damage dealer in a bot-led dungeon run (find-willey-L-1224: a hunter stood 52 s
    // without sight of Cannon Master Willey; "reach spell" was useless because he was in range).

    constexpr std::uint32_t kRangedSightWaitMs = 2000;   // out of sight for longer than this before he walks
    constexpr float kRangedSightMaxWalkYd = 25.0f;
    constexpr float kRangedSightPackMarginYd = 5.0f;     // added to a sleeping pack's waking range
    constexpr std::uint32_t kRangedSightAsideMs = 8000;  // a target with no spot is left this long, then tried again

    struct RangedSightFacts
    {
        bool botLedRun = false;
        bool rangedDps = false;   // neither tank nor healer, fighting from range
        bool fighting = false;    // the bot and its hostile target are in combat
        bool inRange = false;     // within the bot's spell or shot range
        bool inSight = false;     // by the reach's ray and by the cast's, which runs from the target
        bool heldByPull = false;  // a sight pull, a stand pull not arrived, or a "stay"
    };

    inline bool RangedSightWanted(RangedSightFacts const& f)
    {
        return f.botLedRun && f.rangedDps && f.fighting && f.inRange && !f.inSight && !f.heldByPull;
    }

    struct RangedSightClock
    {
        std::uint64_t target = 0;
        std::uint32_t sinceMs = 0;
    };

    inline bool RangedSightDue(RangedSightClock& clock, std::uint64_t target, bool wanted, std::uint32_t nowMs)
    {
        if (!wanted)
        {
            clock = RangedSightClock();
            return false;
        }
        if (clock.target != target)
        {
            clock.target = target;
            clock.sinceMs = nowMs;
        }
        return nowMs - clock.sinceMs > kRangedSightWaitMs;
    }

    // The targets this bot found no spot to see: while one is left, the picks take the next one of the kill order.
    struct RangedSightAside
    {
        static constexpr std::size_t kSlots = 4;
        std::uint64_t target[kSlots] = {};
        std::uint32_t sinceMs[kSlots] = {};

        bool Holds(std::uint64_t key, std::uint32_t nowMs) const
        {
            for (std::size_t i = 0; i < kSlots; ++i)
                if (key && target[i] == key)
                    return nowMs - sinceMs[i] < kRangedSightAsideMs;
            return false;
        }

        void Put(std::uint64_t key, std::uint32_t nowMs)
        {
            std::size_t slot = 0; // its own slot, else a free one, else the oldest
            for (std::size_t i = 0; i < kSlots; ++i)
            {
                if (target[i] == key)
                {
                    slot = i;
                    break;
                }
                if (target[slot] && (!target[i] || nowMs - sinceMs[i] > nowMs - sinceMs[slot]))
                    slot = i;
            }
            target[slot] = key;
            sinceMs[slot] = nowMs;
        }

        void Drop(std::uint64_t key)
        {
            for (std::size_t i = 0; i < kSlots; ++i)
                if (target[i] == key)
                    target[i] = 0;
        }
    };

    // Whether a target set aside is still passed over: not while he sees it again, and not when it is all there is.
    inline bool RangedSightLeaves(bool aside, bool seen, bool otherTarget)
    {
        return aside && !seen && otherTarget;
    }
}
