#pragma once

#include <cmath>

namespace ai
{
    template <class BotPosition, class TargetPosition>
    inline float ReachChaseAngle(BotPosition const* bot, TargetPosition const* target, bool keepsSide)
    {
        if (!target)
            return 0.0f;
        if (!keepsSide)
            return bot->GetAbsoluteAngle(target);

        constexpr float twoPi = 6.28318530717958647692f;
        float const angle = std::fmod(target->GetRelativeAngle(bot), twoPi);
        return angle < 0.0f ? angle + twoPi : angle;
    }
}
