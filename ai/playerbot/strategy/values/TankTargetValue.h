#pragma once
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/Value.h"
#include "TargetValue.h"
#include "RtiTargetValue.h"
#include "TargetChangeNote.h"

namespace ai
{
    // The living boss named by its own kill_first row that has this tank as its victim, in a bot-led run; null: none.
    Unit* HeldKillFirstBoss(PlayerbotAI* ai, Player* bot);
    // Whether the tank holding `boss` may still taunt or walk to `foe` (AttackerOfNonTankPolicy.h HeldBossTankMayTake).
    bool HeldBossLetsTankTake(PlayerbotAI* ai, Player* bot, Unit* boss, Unit* foe);

    // The living kill-first boss of the run's row that binds this tank bot (TankBoundToKillFirstBoss), or null: what the
    // tank's target and its taunt pick read, so both keep the same rule.
    Unit* BoundKillFirstBoss(PlayerbotAI* ai, Player* bot);

    class TankTargetValue : public RtiTargetValue
	{
	public:
        TankTargetValue(PlayerbotAI* ai, std::string type = "rti", std::string name = "tank target") : RtiTargetValue(ai, type, name) {}

    public:
        Unit* Calculate() override;

    private:
        TargetPickNote lastTargetPick;
    };
}
