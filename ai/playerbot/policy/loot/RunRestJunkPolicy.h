#pragma once

// Junk at a run's rests (TortoiseBots.Run.JunkAtRests, #1265): when a dungeon run rests with nobody in combat, a host bot with
// fewer than kRestJunkFreeSlotsFloor free bag slots throws away poor-quality (grey) stacks, cheapest first, until the floor is
// reached. It uses the run start's own keep-list (IsRunBagReliefEligible: quest items, ammunition, keys, bags, the hearthstone,
// profession tools, reagents and consumables a spell uses, anything pinned, soulbound or protected by the core, the plan's needs)
// and adds what only a rest must also keep: conjured food and water, an item the run gave or a player traded or mailed (as far
// as this server run noted it), a worn piece and an item in an open trade. Pure data rules, tested on their own (forever/tools/test_run_rest_junk_policy.cpp); the host supplies the
// facts (LootRollAction.cpp for the bags, TbRunRestJunk.cpp for the run).

#include "ai/playerbot/policy/loot/LootRollPolicy.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ai
{
    // The free plain-bag slots a rest clean-up works toward (the run start's floor is 12: the rest only keeps room for the loot
    // of the next pulls, it is not the start's sweep).
    inline constexpr std::uint32_t kRestJunkFreeSlotsFloor = 8;

    // The slots still to free: none at or above the floor.
    inline std::uint32_t RestJunkSlotsToFree(std::uint32_t freeSlots)
    {
        return freeSlots >= kRestJunkFreeSlotsFloor ? 0u : kRestJunkFreeSlotsFloor - freeSlots;
    }

    // What the run says: the clean-up runs at most once per rest, with the key on, a running run that is resting, nobody of the
    // party in combat, and a run that is the server's own (a player-led run, or one started on a player's binding, is his).
    struct RestJunkRunFacts
    {
        bool keyOn = false;
        bool running = false;           // the run's state is Running (not paused, not done)
        bool restPhase = false;         // the policy's phase is Rest
        bool anyInCombat = false;       // a living member or its pet is in combat
        bool doneThisRest = false;      // this rest already had its clean-up
        bool playerLed = false;         // a player leads and walks
        bool playerBound = false;       // a bot-led run started on a player's binding
    };

    inline bool RestJunkMayRun(RestJunkRunFacts const& f)
    {
        return f.keyOn && f.running && f.restPhase && !f.anyInCombat && !f.doneThisRest && !f.playerLed && !f.playerBound;
    }

    // Who holds a party member; each true: a real player. Asked anew at every rest: `.tb master` can hand a bound member, or the
    // lead, to a player while the run goes on.
    struct RestJunkHolders
    {
        bool beforeRun = false;         // its master before the run bound it
        bool commander = false;         // its commander now
        bool master = false;            // its host master now
    };

    inline bool RestJunkPlayersBot(RestJunkHolders const& h)
    {
        return h.beforeRun || h.commander || h.master;
    }

    // What one party member is: only a host bot of the server's own pool is cleaned.
    struct RestJunkBotFacts
    {
        bool hostBot = false;           // a bot of this host (not a real player's character)
        bool alive = false;
        bool hired = false;             // a hired companion keeps the bags its player filled
        bool autonomous = false;        // an autonomous alt throws nothing out
        bool testOrPoolAccount = false; // the bot's own account is a pool or test account (a real player's alt sits on his account)
        bool claimed = false;           // a player claimed this guild bot (it sits on a pool account all the same)
        bool playersBot = false;        // a real player was its master before the run bound it
    };

    inline bool RestJunkBotMayBeCleaned(RestJunkBotFacts const& b)
    {
        return b.hostBot && b.alive && !b.hired && !b.claimed && !b.playersBot && !b.autonomous && b.testOrPoolAccount;
    }

    // What only a rest keeps on top of the run start's keep-list.
    struct RestJunkItemFacts
    {
        bool conjured = false;          // ITEM_FLAG_CONJURED: conjured food and water in use
        bool runGiven = false;          // an instance the run itself handed out
        bool playerGiven = false;       // a player traded or mailed this bot the stack or one of its entry (since the server started)
        bool equipped = false;          // worn right now
        bool inTrade = false;           // in an open trade window
    };

    struct RestJunkCandidate
    {
        WonLootReliefCandidate base;
        RestJunkItemFacts extra;
    };

    inline bool IsRestJunkEligible(RestJunkCandidate const& c, std::uint32_t const* protectedIds, std::size_t protectedCount)
    {
        // Poor quality only: the run start also throws out plain white trash, a rest never does.
        if (c.base.quality != 0)
            return false;
        if (c.extra.conjured || c.extra.runGiven || c.extra.playerGiven || c.extra.equipped || c.extra.inTrade)
            return false;
        return IsRunBagReliefEligible(c.base, false, protectedIds, protectedCount);
    }

    // The cheapest eligible stack, or -1.
    inline int SelectRestJunkIndex(RestJunkCandidate const* candidates, std::size_t count,
        std::uint32_t const* protectedIds, std::size_t protectedCount)
    {
        int best = -1;
        for (std::size_t i = 0; i < count; ++i)
        {
            if (!IsRestJunkEligible(candidates[i], protectedIds, protectedCount))
                continue;
            if (best < 0 || candidates[i].base.stackSellValue < candidates[best].base.stackSellValue)
                best = static_cast<int>(i);
        }
        return best;
    }

    // The stacks to throw out for a bot with `freeSlots` free slots: cheapest first, one slot each, until the floor is reached
    // or no eligible stack is left. Nothing at or above the floor.
    inline std::vector<std::size_t> PlanRestJunk(std::vector<RestJunkCandidate> candidates, std::uint32_t freeSlots,
        std::vector<std::uint32_t> const& protectedIds)
    {
        std::vector<std::size_t> out;
        std::vector<std::size_t> index;
        for (std::size_t i = 0; i < candidates.size(); ++i)
            index.push_back(i);
        std::uint32_t const need = RestJunkSlotsToFree(freeSlots);
        while (out.size() < need)
        {
            int const pick = SelectRestJunkIndex(candidates.data(), candidates.size(), protectedIds.data(), protectedIds.size());
            if (pick < 0)
                break;
            out.push_back(index[static_cast<std::size_t>(pick)]);
            candidates.erase(candidates.begin() + pick);
            index.erase(index.begin() + pick);
        }
        return out;
    }
}
