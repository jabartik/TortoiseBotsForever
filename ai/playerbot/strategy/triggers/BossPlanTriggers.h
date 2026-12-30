#pragma once
#include "playerbot/strategy/Trigger.h"

namespace ai
{
    // The tank holds a boss whose plan names a spot, and has to walk there or wait for the boss there.
    class BossPlanTankSpotTrigger : public Trigger
    {
    public:
        BossPlanTankSpotTrigger(PlayerbotAI* ai) : Trigger(ai, "boss plan tank spot", 1) {}
        bool IsActive() override;
    };
}
