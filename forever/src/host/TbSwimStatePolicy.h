#pragma once

#include "../../../ai/playerbot/policy/move/BotSwimPolicy.h"

namespace TortoiseBots::swim
{
    inline constexpr float kWaterEdgeYd = 1.2f;

    inline bool ShouldSwim(bool inWater, float z, float surface, float floor, float bodyHeight)
    {
        return ai::BotSwimPolicy::IsDeep(surface, floor, bodyHeight) &&
            (inWater || (z >= surface && z <= surface + kWaterEdgeYd && z > floor + kWaterEdgeYd));
    }

    inline float BreathSurfaceZ(bool haveLevel, float level, float z, float bodyHeight)
    {
        float const base = ai::BotSwimPolicy::SurfaceTargetZ(haveLevel, level, z);
        float const cap = level - ai::BotSwimPolicy::kSwimFrac * bodyHeight;
        return haveLevel && cap >= z + 0.5f ? std::min(base, cap) : base;
    }
}
