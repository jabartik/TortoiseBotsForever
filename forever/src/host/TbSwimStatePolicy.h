#pragma once

#include "../../../ai/playerbot/policy/move/BotSwimPolicy.h"

namespace TortoiseBots::swim
{
    inline constexpr float kWaterEdgeYd = 1.2f;
    inline constexpr float kFloorProbeRaiseYd = 0.1f;

    inline bool ShouldSwim(bool inWater, float z, float surface, float floor, float bodyHeight, float support)
    {
        if (inWater && support <= z + kFloorProbeRaiseYd && z - support <= kWaterEdgeYd)
            floor = std::max(floor, support);
        return ai::BotSwimPolicy::IsDeep(surface, floor, bodyHeight) &&
            (inWater || (z >= surface && z <= surface + kWaterEdgeYd && z > floor + kWaterEdgeYd));
    }

    inline bool KeepSwimWhileMoving(bool touchesWater, bool pointMove, bool splineRunning)
    {
        return touchesWater && (pointMove || splineRunning);
    }
}
