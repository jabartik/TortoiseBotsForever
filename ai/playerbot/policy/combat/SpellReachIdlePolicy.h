#pragma once

#include "MoveOutCollisionPolicy.h"
#include "RangedApproachPolicy.h"

namespace ai
{
    inline bool SpellReachIdleApplies(bool playerLedDungeon, bool ranged, bool healer, bool hostile, bool ordered,
        bool attacksBot)
    {
        return playerLedDungeon && (ranged || healer) && hostile && !ordered && !attacksBot;
    }

    struct SpellReachRetry
    {
        std::uint64_t target = 0;
        ApproachPoint position;
        std::uint32_t refusedMs = 0;
    };

    inline bool SpellReachSearchDue(SpellReachRetry const& retry, std::uint64_t target, ApproachPoint const& position,
        std::uint32_t nowMs)
    {
        constexpr float movedYd = 3.0f;
        bool const same = retry.target != 0 && retry.target == target &&
            ApproachDistanceSq(retry.position, position) <= movedYd * movedYd;
        return MoveOutCollisionSearchDue(same, retry.refusedMs, nowMs);
    }

    inline ApproachPoint SpellReachStopPoint(ApproachPoint const& from, ApproachPoint const& target, float distance)
    {
        auto const stop = StandPullMeleeHitSpot(from.x, from.y, from.z, target.x, target.y, target.z, distance);
        return {stop.x, stop.y, stop.z};
    }

    template <typename LosFn, typename ClearFn>
    RangedApproachChoice SelectClearSpellReachPoint(std::vector<ApproachPoint> const& points,
        RangedApproachChoice const& choice, ApproachPoint const& target, float distance, LosFn seesTarget, ClearFn clear)
    {
        if (clear(choice.point))
            return choice;
        return StepBackToAcceptedPoint(points, choice.point, target, distance, seesTarget, nullptr, 0, clear);
    }
}
