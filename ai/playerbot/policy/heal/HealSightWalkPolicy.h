#pragma once

#include "../combat/RangedApproachPolicy.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// On a dungeon run a healer whose hurt friend is in spell range but out of sight walks the navmesh path towards him
// until he sees him, then stops and heals (AiPlayerbot.HealerSightWalk). The fractional walk never got around a corner
// for a near friend, and the stand pull's leash walked the healer back behind it (Stratholme living step 32, 12-24:
// 43 s without a heal, the tank died).

namespace ai
{
    constexpr float kHealSightSampleYd = 1.0f;   // how finely the path is read
    constexpr float kHealSightPastYd = 1.5f;     // past the first spot with sight, so the corner's edge does not hide him again
    constexpr float kHealSightDropYd = 2.0f;     // a path leg falling more than this, and more than it runs, is a ledge
    constexpr float kHealSightMaxWalkYd = 40.0f; // of walking: a friend a floor below is near in yards and far by path

    inline bool HealSightUrgentPatient(bool playerDungeonHealer, std::uint32_t mana, float healthPct, bool fighting,
        float ordinaryHealth = 100.0f, float bestHealth = 100.0f)
    {
        return playerDungeonHealer && mana && fighting &&
            ordinaryHealth >= 80.0f && healthPct < 80.0f && healthPct < bestHealth;
    }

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

    // No ledge step for a healer while a stand or sight pull is still on its way (a drop off a dais lands him among the
    // shooters). Once the fight is on he steps down as any member: stuck on an island he would heal that friend never.
    inline bool HealSightNoLedgeStep(HealSightFacts const& f)
    {
        return f.keyOn && f.inRun && f.healer && f.pullNotArrived;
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

    constexpr std::size_t kHealSightTries = 3;   // sight spots whose walk is judged, per walk
    constexpr float kHealSightNextYd = 3.0f;     // of walking between a refused spot and the next one tried

    // `path` runs from the healer (front) towards the friend (back). The spot is the first one that sees him, a step
    // further on. stepOk(from, to) refuses a leg (door, ledge, cloud): nothing past it is walked to, and nothing past
    // maxWalkYd of walking. clear(spot) judges the whole walk to a spot and its end: refused, the first spot
    // with sight and then later ones are tried, kHealSightTries in all. None: no walk.
    // A caller keeping the path prefix gets the first clear sample and its segment, without the extra step past sight.
    template <typename SeesFn, typename StepFn, typename ClearFn>
    inline RangedApproachChoice SelectHealSightPoint(std::vector<ApproachPoint> const& path, SeesFn sees, StepFn stepOk,
        ClearFn clear, float maxWalkYd = kHealSightMaxWalkYd, std::size_t* nearestSegment = nullptr)
    {
        std::vector<ApproachPoint> seen;   // every spot with sight, in walking order
        std::vector<float> at;             // the yards walked to each
        std::size_t stretch = 0;           // how many of them before sight is first lost again
        float walked = 0.0f;
        bool open = true, lost = false;
        for (std::size_t i = 1; open && i < path.size(); ++i)
        {
            ApproachPoint const& a = path[i - 1];
            ApproachPoint const& b = path[i];
            if (HealSightDrop(a, b))
                break;
            int const steps = static_cast<int>(std::sqrt(ApproachDistanceSq(a, b)) / kHealSightSampleYd) + 1;
            ApproachPoint from = a;
            for (int s = 1; open && s <= steps; ++s)
            {
                float const t = static_cast<float>(s) / static_cast<float>(steps);
                ApproachPoint to;
                to.x = a.x + (b.x - a.x) * t;
                to.y = a.y + (b.y - a.y) * t;
                to.z = a.z + (b.z - a.z) * t;
                walked += std::sqrt(ApproachDistanceSq(from, to));
                open = walked <= maxWalkYd && stepOk(from, to);
                if (open && sees(to))
                {
                    if (!nearestSegment)
                    {
                        seen.push_back(to);
                        at.push_back(walked);
                        if (!lost)
                            stretch = seen.size();
                    }
                    else if (clear(to))
                    {
                        *nearestSegment = i;
                        return {true, to};
                    }
                }
                else
                    lost = !seen.empty();
                from = to;
            }
        }

        RangedApproachChoice choice;
        if (seen.empty())
            return choice;
        std::size_t first = 0;
        while (first + 1 < stretch && at[first] - at[0] < kHealSightPastYd)
            ++first;
        std::size_t tries = 0;
        auto const takes = [&](std::size_t i)
        {
            ++tries;
            if (!clear(seen[i]))
                return false;
            choice.valid = true;
            choice.point = seen[i];
            return true;
        };
        if (takes(first) || (first > 0 && takes(0)))
            return choice;
        float last = at[first];
        for (std::size_t i = first + 1; i < seen.size() && tries < kHealSightTries; ++i)
        {
            if (at[i] - last < kHealSightNextYd)
                continue;
            if (takes(i))
                break;
            last = at[i];
        }
        return choice;
    }

    // --- the same walk for a ranged damage dealer in a bot-led dungeon run (find-willey-L-1224: a hunter stood 52 s
    // without sight of Cannon Master Willey; "reach spell" was useless because he was in range).

    constexpr std::uint32_t kRangedSightWaitMs = 2000;   // out of sight for longer than this before he walks
    constexpr std::uint32_t kLedgeSightWaitMs = 3000;
    constexpr float kRangedSightMaxWalkYd = 25.0f;
    constexpr float kRangedSightPackMarginYd = 5.0f;     // added to a sleeping pack's waking range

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

    inline bool RangedSightInRange(float distance, float minRange, float maxRange)
    {
        return distance >= minRange && distance < maxRange;
    }

    inline bool RangedSightDue(RangedSightClock& clock, std::uint64_t target, bool wanted, std::uint32_t nowMs,
        std::uint32_t waitMs = kRangedSightWaitMs + 1)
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
        return nowMs - clock.sinceMs >= waitMs;
    }

    // What a run holds the member to (TortoiseBots.Run.RangedWalkForSight). He walks inside it or stays: no target is
    // ever changed for want of sight.
    struct SightWalkFence
    {
        bool closed = false;   // a "stay", a sight pull, a ledge line or a stand-pull row
        bool point = false;    // the run has a fight point: the spot must see it (the same side of the corner)
        float pointX = 0.0f, pointY = 0.0f, pointZ = 0.0f;
    };

    template <typename SeesFn, typename StepFn>
    inline RangedApproachChoice SelectHealSightPoint(std::vector<ApproachPoint> const& path, SeesFn sees, StepFn stepOk,
        float maxWalkYd = kHealSightMaxWalkYd)
    {
        return SelectHealSightPoint(path, sees, stepOk, [](ApproachPoint const&) { return true; }, maxWalkYd);
    }
}
