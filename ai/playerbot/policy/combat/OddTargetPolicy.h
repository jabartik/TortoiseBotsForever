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

    // The tank-assist pick (DpsTargetValue GetGroupTankTarget): a friendly or neutral quest giver the rule blocks is
    // no target from the tank's mere selection. The party assists once the tank really fights him (his victim, or he
    // is its victim); orders and the rule's other exemptions leave him unblocked already.
    inline bool TankAssistQuestGiverBlocked(FriendlyQuestGiverFacts const& f, bool tankFightsIt)
    {
        return FriendlyQuestGiverOffLimits(f) && !tankFightsIt;
    }

    // The pull preflight (TbOrders.cpp CheckPullUnit): a non-run order (the player's own) on a friendly or neutral
    // quest giver passes when the friendly quest-giver rule is the only reason the attack check refused it.
    inline bool PullPreflightPassesQuestGiver(bool fromRun, bool attackersValid, bool attackersValidIgnoringQuestGiver)
    {
        return attackersValid || (!fromRun && attackersValidIgnoringQuestGiver);
    }
}
