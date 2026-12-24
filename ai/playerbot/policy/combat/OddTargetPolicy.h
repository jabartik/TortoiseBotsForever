#pragma once

// A bot does not pick a friendly or neutral quest giver on its own. The reaction is the party's player's
// (the bot's when no player is there). An explicit player order, a target the dungeon run names, a PvP
// target and a training dummy are left out. Pure and stateless: the core glue feeds the facts.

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
    };

    inline bool FriendlyQuestGiverOffLimits(FriendlyQuestGiverFacts const& f)
    {
        return f.questGiver && f.friendlyOrNeutral && !f.playerOrdered && !f.runNamed &&
            !f.playerVersusPlayer && !f.trainingDummy;
    }

    // A real player's attack counts as their explicit order only when the unit is the player's own victim (GetVictim);
    // threat alone (a heal received, an AoE touch) does not order the bots onto the unit.
    inline bool RealPlayerAttackCountsAsOrder(bool isRealPlayer, bool isPlayerVictim)
    {
        return isRealPlayer && isPlayerVictim;
    }

    // A player's pull carries the explicit attack target only when the friendly quest-giver rule would otherwise
    // refuse the pull. Every other pull is left as it was.
    inline bool PlayerPullNeedsExplicitAttackTarget(bool playerOrdered, FriendlyQuestGiverFacts f)
    {
        if (!playerOrdered)
            return false;
        f.playerOrdered = false;
        return FriendlyQuestGiverOffLimits(f);
    }
}
