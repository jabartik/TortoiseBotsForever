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
}
