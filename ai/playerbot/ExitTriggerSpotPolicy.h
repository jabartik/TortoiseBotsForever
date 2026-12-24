#pragma once

// No follow, formation or step-aside spot of a bot may lie in an area trigger
// that teleports out of its instance (City of Dalaran: bots took formation
// spots beside a player at the entrance and walked out). The core takes any
// unit standing in a server-side trigger, a bot too. The caller supplies the
// trigger test, so the rules stay testable in
// tools/test_exit_trigger_spot_policy.cpp.
//
// No core includes.

#include <cmath>

namespace ai
{
    // A spot this close to the shape counts as in it: a walk ends a little off its point.
    constexpr float kExitSpotMarginYd = 1.0f;
    // The last ring of candidates: right beside the leader.
    constexpr float kExitSpotBesideYd = 1.0f;
    // A walk this short is about straight, so its line is judged too.
    constexpr float kExitWalkJudgedYd = 15.0f;
    constexpr float kExitWalkSampleYd = 0.5f;

    template <class InExit>
    bool ExitSpotHit(float x, float y, float z, InExit const& inExit)
    {
        return inExit(x, y, z) || inExit(x + kExitSpotMarginYd, y, z) || inExit(x - kExitSpotMarginYd, y, z) ||
            inExit(x, y + kExitSpotMarginYd, z) || inExit(x, y - kExitSpotMarginYd, z);
    }

    // Whether the straight line enters an exit, whatever its length. A unit already inside is the core's to take.
    template <class InExit>
    bool ExitLineCrosses(float fromX, float fromY, float fromZ, float toX, float toY, float toZ, InExit const& inExit)
    {
        float const dx = toX - fromX, dy = toY - fromY;
        float const length = std::sqrt(dx * dx + dy * dy);
        if (!std::isfinite(length) || inExit(fromX, fromY, fromZ))
            return false;
        int const steps = static_cast<int>(length / kExitWalkSampleYd) + 1;
        for (int i = 1; i <= steps; ++i)
        {
            float const t = static_cast<float>(i) / static_cast<float>(steps);
            if (inExit(fromX + dx * t, fromY + dy * t, fromZ + (toZ - fromZ) * t))
                return true;
        }
        return false;
    }

    // Whether the straight walk of a unit that stands outside leads through an exit. A long walk follows its own path and is
    // judged when that path is launched (ExitPathCrosses).
    template <class InExit>
    bool ExitWalkCrosses(float fromX, float fromY, float fromZ, float toX, float toY, float toZ, InExit const& inExit)
    {
        float const dx = toX - fromX, dy = toY - fromY;
        return std::sqrt(dx * dx + dy * dy) <= kExitWalkJudgedYd &&
            ExitLineCrosses(fromX, fromY, fromZ, toX, toY, toZ, inExit);
    }

    // The path about to be walked, from where the unit stands: a detour or a cached route may cross an exit though both its
    // ends lie clear.
    template <class Points, class InExit>
    bool ExitPathCrosses(float x, float y, float z, Points const& path, InExit const& inExit)
    {
        if (inExit(x, y, z))
            return false;
        for (auto const& p : path)
        {
            if (ExitLineCrosses(x, y, z, p.x, p.y, p.z, inExit))
                return true;
            x = p.x;
            y = p.y;
            z = p.z;
        }
        return false;
    }

    // A spot a walker is not sent to: it lies in (or a margin beside) an exit, or the short walk there leads through one.
    template <class InExit>
    bool ExitRefusesWalk(float fromX, float fromY, float fromZ, float x, float y, float z, InExit const& inExit)
    {
        return ExitSpotHit(x, y, z, inExit) || ExitWalkCrosses(fromX, fromY, fromZ, x, y, z, inExit);
    }

    // The replacement of a refused spot, nearest first: the wanted spot's distance from the leader on bearings stepping away
    // from it to both sides, then half that distance, then beside the leader (which is his side away from the trigger).
    // `tryAt(x, y)` judges and takes a candidate; false when none is free.
    template <class Try>
    bool SpotOutsideExit(float leadX, float leadY, float wantX, float wantY, Try const& tryAt)
    {
        constexpr float kStep = 0.39269908f; // 22.5 degrees
        float const dx = wantX - leadX, dy = wantY - leadY;
        float const want = std::sqrt(dx * dx + dy * dy);
        float const bearing = want > 0.01f ? std::atan2(dy, dx) : 0.0f;
        float const rings[3] = { want, want * 0.5f, kExitSpotBesideYd };
        for (float const radius : rings)
        {
            for (int i = 0; i <= 8; ++i)
            {
                for (int side = 1; side >= -1; side -= 2)
                {
                    if (side < 0 && (i == 0 || i == 8))
                        continue;
                    float const angle = bearing + static_cast<float>(side * i) * kStep;
                    if (tryAt(leadX + std::cos(angle) * radius, leadY + std::sin(angle) * radius))
                        return true;
                }
            }
        }
        return false;
    }

    // How far ahead of the spot a moving leader's core follow may aim (FollowMovementGenerator looks ahead by time).
    constexpr float kExitFollowLeadYd = 10.0f;

    // Whether an exit (its centre, the radius round its shape and the bot's combat reach the core adds) reaches into the
    // disc a core follow of `reach` round the leader can put a bot in.
    inline bool ExitWithinFollow(float leadX, float leadY, float reach, float exitX, float exitY, float footprint,
        float unitReach)
    {
        float const dx = exitX - leadX, dy = exitY - leadY;
        return std::sqrt(dx * dx + dy * dy) <= reach + kExitFollowLeadYd + kExitSpotMarginYd + footprint + unitReach;
    }
}
