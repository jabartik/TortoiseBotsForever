#pragma once

#include "../../../ai/playerbot/policy/move/BotSwimPolicy.h"

namespace TortoiseBots::swim
{
    inline constexpr float kWaterEdgeMargin = 0.15f;

    inline bool ShouldSwim(bool hasLiquid, bool wasSwimming, float z, float surface, float floor, float bodyHeight)
    {
        float const margin = wasSwimming ? kWaterEdgeMargin : 0.0f;
        return hasLiquid && z <= surface + margin && !ai::BotSwimPolicy::UnderGround(z, floor) &&
            ai::BotSwimPolicy::IsDeep(surface, floor, bodyHeight - margin);
    }
}
