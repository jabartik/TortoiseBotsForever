#pragma once

#include <cstdint>

namespace ai
{
    // A quest the bot has not turned in yet: still in the log with its objectives
    // unfinished (incomplete) or finished and waiting for the turn-in (complete).
    // A rewarded, failed or absent quest asks for no stock.
    inline bool QuestAwaitsTurnIn(bool inLog, bool incomplete, bool complete, bool rewarded)
    {
        return inLog && !rewarded && (incomplete || complete);
    }

    // The copies one item objective adds to a waiting quest's keep: the objective's
    // amount when it asks for the item, else nothing.
    inline std::uint32_t QuestItemObjectiveKeep(std::uint32_t itemId, std::uint32_t objectiveItemId,
        std::uint32_t objectiveAmount)
    {
        return objectiveItemId == itemId ? objectiveAmount : 0;
    }

    // Adds one ask to the copies a waiting quest keeps: its turn-in items and its
    // source item of the same quest add up, never replace each other.
    inline std::uint32_t QuestKeepAsk(std::uint32_t kept, std::uint32_t objectiveKeep)
    {
        return kept + objectiveKeep;
    }

    // The copies the whole log keeps for one item: every waiting quest's ask adds up,
    // because each waits for its own turn-in, so a later ask never replaces an earlier one.
    template <class It>
    inline std::uint32_t QuestLogKeepSum(It begin, It end)
    {
        std::uint32_t total = 0;
        for (; begin != end; ++begin)
            total += *begin;
        return total;
    }

    // Copies of one stack the between-runs vendor may take: 0 for a quest starter
    // (using it starts a quest, so it is never stock), else the bag total above what
    // every waiting quest still needs, capped at the stack. A stack is sold whole when
    // all of it is surplus; otherwise only its surplus copies leave and the rest stays.
    inline std::uint32_t QuestStockSellCount(bool startsQuest, std::uint32_t heldTotal,
        std::uint32_t stackCount, std::uint32_t questNeeded)
    {
        if (startsQuest)
            return 0;

        std::uint32_t const surplus = heldTotal > questNeeded ? heldTotal - questNeeded : 0;
        return surplus < stackCount ? surplus : stackCount;
    }
}
