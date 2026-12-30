#pragma once

#include <cmath>
#include <cstddef>

namespace ai
{
    inline float BehindChaseAngle(std::size_t index, std::size_t count)
    {
        constexpr float pi = 3.14159265358979323846f;
        constexpr float halfSpread = 50.0f * pi / 180.0f;
        if (count <= 1 || index >= count)
            return pi;

        return pi - halfSpread + 2.0f * halfSpread * static_cast<float>(index) / static_cast<float>(count - 1);
    }

    template <class BotPosition, class TargetPosition>
    inline float ReachChaseAngle(BotPosition const* bot, TargetPosition const* target, bool keepsSide)
    {
        if (!target)
            return 0.0f;
        // With ChaseKeepsSide off, keep feeding the legacy world bearing into the core's target-relative slot.
        if (!keepsSide)
            return bot->GetAbsoluteAngle(target);

        constexpr float twoPi = 6.28318530717958647692f;
        float const angle = std::fmod(target->GetRelativeAngle(bot), twoPi);
        return angle < 0.0f ? angle + twoPi : angle;
    }
}
