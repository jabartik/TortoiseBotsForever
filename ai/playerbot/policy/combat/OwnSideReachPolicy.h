#pragma once

#include "RangedApproachPolicy.h"

namespace ai
{
    enum class OwnSideReachStep { NormalChase, Stop, Walk, DodgeLeft, DodgeRight, Hold };

    constexpr bool OwnSideReachEligible(bool rangedOrHealer, bool tank, bool behind)
    {
        return rangedOrHealer && !tank && !behind;
    }

    constexpr OwnSideReachStep OwnSideReachStepFor(bool ownSide, bool inSight, bool inRange, bool belowMinRange)
    {
        if (!ownSide || (belowMinRange && !inSight))
            return OwnSideReachStep::NormalChase;
        if (belowMinRange)
            return OwnSideReachStep::Hold;
        return inSight && inRange ? OwnSideReachStep::Stop : OwnSideReachStep::Walk;
    }

    constexpr bool OwnSideDodgeFromBot(float pointX, float pointY, float hazardX, float hazardY)
    {
        return pointX == hazardX && pointY == hazardY;
    }

    struct OwnSideDodgeChoice
    {
        OwnSideReachStep step;
        ApproachPoint point;
    };

    constexpr OwnSideDodgeChoice OwnSideDodgeFor(ApproachPoint const& left, bool leftClear,
        ApproachPoint const& right, bool rightClear)
    {
        if (leftClear)
            return {OwnSideReachStep::DodgeLeft, left};
        if (rightClear)
            return {OwnSideReachStep::DodgeRight, right};
        return {OwnSideReachStep::Hold, {}};
    }
}
