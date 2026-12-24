#pragma once
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/Value.h"
#include "TargetValue.h"
#include "RtiTargetValue.h"

namespace ai
{
    // The living kill-first boss of the run's row that binds this tank bot (TankBoundToKillFirstBoss), or null: what the
    // tank's target and its taunt pick read, so both keep the same rule.
    Unit* BoundKillFirstBoss(PlayerbotAI* ai, Player* bot);

    class TankTargetValue : public RtiTargetValue
	{
	public:
        TankTargetValue(PlayerbotAI* ai, std::string type = "rti", std::string name = "tank target") : RtiTargetValue(ai, type, name) {}

    public:
        Unit* Calculate() override;
    };
}
