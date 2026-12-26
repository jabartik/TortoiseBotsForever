#pragma once

#include "RangedApproachPolicy.h"

#include <cstdint>

namespace ai
{
    class PlayerLeashHoldNotice
    {
    public:
        bool ShouldTell(std::uint32_t instance, ApproachPoint const& point)
        {
            if (instance == lastInstance && told && ApproachDistanceSq(lastPoint, point) <= 1.0f)
                return false;
            lastInstance = instance;
            lastPoint = point;
            told = true;
            return true;
        }

    private:
        std::uint32_t lastInstance = 0;
        ApproachPoint lastPoint{};
        bool told = false;
    };
}
