#pragma once

#include <cstdint>

// The affliction warlock brings Curse of the Elements by itself: it sits in the
// Curse slot beside Bane of Agony and raises the magic damage an enemy takes.
// Only on a boss above 60 % health (a cast repays itself only on a long fight),
// while the warlock is above 30 % mana, another party member profits and
// nothing the player chose holds the Curse slot. The first rank (below level
// 30) works on fire and frost only, so then only a mage counts. Another
// warlock's Elements on the target is the debuff trigger's own test.
// Pure functions of already-read facts, unit-tested on their own
// (tools/test_warlock_elements_policy.cpp).

namespace TortoiseBots
{

// Does this party member gain from the curse? Client class ids.
inline bool WarlockElementsProfits(std::uint8_t classId, bool ranged, bool healer, std::uint32_t warlockLevel)
{
    if (warlockLevel < 30)
        return classId == 8;    // mage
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
    bool bossTarget = false;
    float targetHealthPct = 0.0f;
    std::uint32_t ownManaPct = 0;
    bool casterInParty = false;     // another member who profits
};

inline bool WarlockElementsByItself(WarlockElementsInputs const& in)
{
    return !in.curseSlotChosen && !in.ownCurseOnTarget && in.bossTarget && in.targetHealthPct > 60.0f &&
           in.ownManaPct > 30 && in.casterInParty;
}

}  // namespace TortoiseBots
