// Raid consumables for bots (issue #22 round 2): the trigger that fires when the table says one of the bot's categories is
// due. The due answer is the host's own (`.tb state consmiss=` asks the same list): feature on, the map of the category
// (a raid, a dungeon with the key, or the open world for levelling food), alive, out of combat, a role, the level of the
// row, no aura of the category held, a held flask covering both elixirs and a held elixir keeping the flask away, and a
// group that holds a real player - except for the open-world levelling food of #1074, which needs no group. Round 1 owns
// every one of those rules (ai/playerbot/policy/raid/RaidConsumablePolicy.h + forever/src/host/TbRaidConsumables.cpp); the
// trigger never restates them.
//
// The three-second interval is the spec's "one action per 3 s per bot" and what bounds a forty-bot raid: at most forty cheap
// due scans in any three seconds, not one per engine tick. The answer is a category list, so no state is kept here.
//
#pragma once
#include <string>
#include <vector>

#include "host/TbRaidConsumables.h"
#include "playerbot/policy/raid/RaidConsumablePolicy.h"
#include "playerbot/strategy/Trigger.h"

namespace ai
{
    // The categories due on this bot now, in the table's order: in a group that holds a real player, plus the open-world
    // levelling food of a bot below the maximum level on a plain outdoor map (#1074), which needs no group.
    inline std::vector<int> RaidConsDue(Player* bot)
    {
        std::vector<int> due;
        // A real player in the group is the raid/dungeon ticket; the open-world levelling food needs none (#1074).
        bool const grouped = TortoiseBots::raidcons::GroupHasRealPlayer(bot);
        if (!grouped && !TortoiseBots::raidcons::OpenWorldLevellingFood(bot, raidcons::Category::Food))
            return due;
        for (std::string const& word : TortoiseBots::raidcons::MissingCategories(bot))
        {
            raidcons::Category category = raidcons::Category::Count;
            if (!raidcons::CategoryFromWord(word, category))
                continue;
            if (!grouped && !TortoiseBots::raidcons::OpenWorldLevellingFood(bot, category))
                continue;
            due.push_back(static_cast<int>(category));
        }
        return due;
    }

    class RaidConsumableDueTrigger : public Trigger
    {
    public:
        RaidConsumableDueTrigger(PlayerbotAI* ai) : Trigger(ai, "raid consumable due", 3) {}

        bool IsActive() override
        {
            return bot && !RaidConsDue(bot).empty();
        }
    };
}
