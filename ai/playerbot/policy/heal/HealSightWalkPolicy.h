#pragma once

#include "../combat/RangedApproachPolicy.h"

#include <cmath>
#include <cstddef>
#include <vector>

// A healer whose hurt friend is in spell range but out of sight walks the navmesh path towards him until he sees him,
// then stops and heals (AiPlayerbot.HealerSightWalk). The walk to a fraction of the distance never got around a corner
// for a near friend, and the stand pull's leash walked the healer back behind it (Stratholme living step 32, 12-24:
// 43 s without a heal, the tank died).

namespace ai
{
    constexpr float kHealSightSampleYd = 1.0f;   // how finely the path is read
    constexpr float kHealSightPastYd = 1.5f;     // past the first spot with sight, so the corner's edge does not hide him again
    constexpr float kHealSightDropYd = 2.0f;     // a path leg falling more than this, and more than it runs, is a ledge

    struct HealSightFacts
    {
        bool keyOn = false;
        bool healer = false;          // the healer role: damage dealers keep their walks
        bool friendNeeds = false;     // a friendly target that is hurt or dead
        bool inRange = false;         // within the spell's range
        bool inSight = false;
        bool pullNotArrived = false;  // the run holds him for a pull the enemy has not reached yet
    };

    inline bool HealSightWalkWanted(HealSightFacts const& f)
    {
        return f.keyOn && f.healer && f.friendNeeds && f.inRange && !f.inSight && !f.pullNotArrived;
    }

    // The stand pull's walk back does not take a healer to a spot blind to a friend who needs him.
    inline bool HealSightKeepsOffLeash(HealSightFacts const& f, bool backPointSees)
    {
        return f.keyOn && f.healer && f.friendNeeds && f.inRange && !f.pullNotArrived && !backPointSees;
    }

    // Checked every tick of the walk: in sight with more than the last step left (the friend came into view early).
    inline bool HealSightWalkStops(bool inSight, float leftYd)
    {
        return inSight && leftYd > kHealSightPastYd + 0.5f;
    }

    inline bool HealSightDrop(ApproachPoint const& from, ApproachPoint const& to)
    {
        float const drop = from.z - to.z;
        float const dx = to.x - from.x, dy = to.y - from.y;
        return drop > kHealSightDropYd && drop * drop > dx * dx + dy * dy;
    }

    // `path` runs from the healer (front) towards the friend (back). The spot is the first one that sees him, a step
    // further on. stepOk(from, to) refuses a leg (door, ledge, cloud): nothing past it is walked to.
    template <typename SeesFn, typename StepFn>
    inline RangedApproachChoice SelectHealSightPoint(std::vector<ApproachPoint> const& path, SeesFn sees, StepFn stepOk)
    {
        RangedApproachChoice choice;
        float past = 0.0f;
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
                if (!stepOk(from, to))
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
}
