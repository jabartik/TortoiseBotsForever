#pragma once

#include <cstdint>

// Pure decision rule for the druid out-of-combat resurrection port (DRU-1):
// a druid that does not know Revive (learned at level 12 in Forever) has only
// Rebirth (30 min cooldown, usable in combat). Burning it out of combat is only
// right when nobody else in the group can do the job: a living party member
// with a normal out-of-combat resurrect is always preferred. A druid that
// knows Revive casts that instead (`party member dead` -> `revive`).
//
// No core includes: callers in strategy/ translate game state into these
// plain inputs, so the rule stays testable in
// tools/test_ooc_rebirth_policy.cpp without the server.
//
// Donor: mod-playerbots `GenericDruidNonCombatStrategy.cpp:116-118`
// (`party member dead` -> `revive`). This rule is the fallback without Revive.
// Combat rebirth is unchanged (existing `rebirth` rows fire regardless).

namespace ai
{
    struct OocRebirthState
    {
        bool partyMemberDead;        // someone in the group needs a rez
        bool botKnowsRebirth;        // the druid has Rebirth trained
        bool botAlive;               // the druid itself is alive
        bool botInCombat;            // out-of-combat row: must be false
        bool livingResurrector;      // a living member with a normal rez that
                                     // could actually rez: same map and in
                                     // spell range of the corpse
    };

    // True when the druid should burn Rebirth out of combat: someone is
    // dead, we know the spell and are alive and out of combat, and nobody
    // better (a living resurrecting class) can do it instead.
    inline bool ShouldCastOocRebirth(OocRebirthState const& state)
    {
        if (!state.partyMemberDead)
            return false;
        if (!state.botKnowsRebirth || !state.botAlive || state.botInCombat)
            return false;
        return !state.livingResurrector;
    }
}
