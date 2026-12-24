#pragma once

// Declarations for the player-led formation slot-clear rule's world glue (FormationSlotClearPolicy.h), defined in
// strategy/actions/ReachTargetActions.cpp. Kept out of that action header so engine files do not pull the reach
// actions in.

#include "playerbot/FormationSlotClearPolicy.h"

class Player;
class PlayerbotAI;
class Unit;

namespace ai
{
    struct FormationStationMemory;

    // The real player leading this bot under the slot-clear rule, or null when the rule does not apply (another
    // leader, another map, a run, a raid, a battleground, the open world, stealth or a fight).
    Player* FormationSlotClearPlayer(PlayerbotAI* ai, Player* bot, Unit* leader);
    bool FormationSlotClearApplies(PlayerbotAI* ai, Player* bot, Unit* leader);

    // Reads the idle living groups into the state at most once every kFormationSlotClearScanMs (cached otherwise).
    void FormationSlotClearReadPacks(PlayerbotAI* ai, Player* bot, FormationSlotClearState& state);

    // Ends a follow or station walk to an old place when the rule switches the place.
    void FormationSlotClearEndMove(Player* bot, Unit* leader, FormationStationMemory const& station);
}
