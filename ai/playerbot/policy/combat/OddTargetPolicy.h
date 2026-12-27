#pragma once

// A bot does not pick a friendly or neutral quest giver on its own. He is a valid target when his victim is
// a member of the group (or a pet of one), when a group member who is the player or a tank really fights him
// (that member's own victim), or when an order names him. A target the dungeon run names, a PvP target and
// a training dummy are left out. Pure and stateless: the core glue feeds the facts; every path asks this one
// function.

namespace ai
{
    struct FriendlyQuestGiverFacts
    {
        bool questGiver = false;
        bool friendlyOrNeutral = false;
        bool playerOrdered = false;
        bool runNamed = false;
        bool playerVersusPlayer = false;
        bool trainingDummy = false;
        bool victimIsGroupMemberOrPet = false;
        bool playerOrTankFightsHim = false;
    };

    inline bool FriendlyQuestGiverOffLimits(FriendlyQuestGiverFacts const& f)
    {
        if (!f.questGiver || !f.friendlyOrNeutral)
            return false;
        return !f.victimIsGroupMemberOrPet && !f.playerOrTankFightsHim && !f.playerOrdered && !f.runNamed &&
            !f.playerVersusPlayer && !f.trainingDummy;
    }

    // A real player's attack counts as their explicit order only when the unit is the player's own victim (GetVictim);
    // threat alone (a heal received, an AoE touch) does not order the bots onto the unit.
    inline bool RealPlayerAttackCountsAsOrder(bool isRealPlayer, bool isPlayerVictim)
    {
        return isRealPlayer && isPlayerVictim;
    }

}
