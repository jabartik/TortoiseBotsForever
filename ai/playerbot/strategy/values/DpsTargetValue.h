#pragma once
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/Value.h"
#include "RtiTargetValue.h"
#include "TargetValue.h"
#include "TargetChangeNote.h"

namespace ai
{
    // Shared runner guard for dungeon runs and player-led dungeon parties with the matching setting enabled.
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
        Unit* PickEngagedTarget(std::list<ObjectGuid> const& candidates);

    private:
        Unit* PickTournament(bool skullAllowed, std::list<ObjectGuid> const* candidates = nullptr);
        // The melee tank-enemy fallback clock: per bot and target, reset on a fight end, target change, step or wipe
        // (stuckFightKey is the run/step/step-pass key; 0 outside a run).
        ObjectGuid stuckTarget;
        std::uint32_t stuckSinceMs = 0;
        std::uint64_t stuckFightKey = 0;
        TargetPickNote lastTargetPick;
    };

    class DpsAoeTargetValue : public RtiTargetValue
    {
    public:
        DpsAoeTargetValue(PlayerbotAI* ai, std::string type = "rti", std::string name = "dps aoe target") : RtiTargetValue(ai, type, name) {}

    public:
        Unit* Calculate() override;
    };
}
