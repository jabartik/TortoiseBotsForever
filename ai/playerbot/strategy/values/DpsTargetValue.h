#pragma once
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/Value.h"
#include "RtiTargetValue.h"
#include "TargetValue.h"

namespace ai
{
    // TortoiseBots.Run.RunnerGuard (RunnerGuardPolicy.h; DpsTargetValue.cpp). Every one is false / null with the key off
    // or outside a running dungeon run.
    // `target` runs beside an idle pack: nobody walks to it, no pet is sent. A player's own attack order is obeyed.
    bool RunnerGuardBeside(PlayerbotAI* ai, Player* bot, Unit* target);
    // The same, and `bot` would have to walk: it does not hit the runner from where it stands.
    bool RunnerGuardStopsWalk(PlayerbotAI* ai, Player* bot, Unit* target);
    // The runner this bot should slow or stun now.
    Unit* RunnerGuardSlowTarget(PlayerbotAI* ai, Player* bot);
    // Frost Nova around `bot` would wake no idle pack.
    bool RunnerGuardNovaSafe(PlayerbotAI* ai, Player* bot);

    class DpsTargetValue : public RtiTargetValue
	{
	public:
        DpsTargetValue(PlayerbotAI* ai, std::string type = "rti", std::string name = "dps target") : RtiTargetValue(ai, type, name) {}

    public:
        Unit* Calculate() override;

    private:
        // A melee damage dealer whose own target cannot be reached or seen takes the tank's enemy after kMeleeTankFallbackMs.
        ObjectGuid stuckTarget;
        std::uint32_t stuckSinceMs = 0;
    };

    class DpsAoeTargetValue : public RtiTargetValue
    {
    public:
        DpsAoeTargetValue(PlayerbotAI* ai, std::string type = "rti", std::string name = "dps aoe target") : RtiTargetValue(ai, type, name) {}

    public:
        Unit* Calculate() override;
    };
}
