#pragma once

#include <cstdint>

// The affliction warlock brings Curse of the Elements by itself: it sits in the
// Curse slot beside Bane of Agony and raises the magic damage an enemy takes.
// Only on an elite, only when another party member deals magic damage, and only
// while nothing the player chose holds the Curse slot. Another warlock's
// Elements on the target is the debuff trigger's own test.
// Pure functions of already-read facts, unit-tested on their own
// (tools/test_warlock_elements_policy.cpp).

namespace TortoiseBots
{

// Does this party member gain from the curse? Client class ids.
inline bool WarlockElementsProfits(std::uint8_t classId, bool ranged, bool healer)
{
    switch (classId)
    {
        case 8:   // mage
        case 9:   // warlock
            return true;
        case 5:   // priest
        case 7:   // shaman
        case 11:  // druid
            return ranged && !healer;
        default:
            return false;
    }
}

struct WarlockElementsInputs
{
    bool curseSlotChosen = false;   // a saved order or a manual row for a Curse
    bool ownCurseOnTarget = false;  // this warlock's Curse slot is taken there
    bool eliteTarget = false;
    bool casterInParty = false;     // another member who profits
};

inline bool WarlockElementsByItself(WarlockElementsInputs const& in)
{
    return !in.curseSlotChosen && !in.ownCurseOnTarget && in.eliteTarget && in.casterInParty;
}

}  // namespace TortoiseBots
