// The trainer affordability answers ("trainable spells", "train cost").
//
// The full build's TrainerValues.cpp owns both and scans the trainer templates into a spell map. ForeverCore's trainer
// store has no template rows, and this build's class/trade/pet catalogs in forever/src/host/TbHostTravelPurposes.cpp
// already hold the rows, the learn-now rule and the per-bot cache; defining the two answers on top of that list keeps one
// source of truth with the trainer trip and the visit. The map and "available trainers" values stay unregistered: nothing
// on the slice reads them, and the chooser asks the host directly.

#include "playerbot/playerbot.h"
#include "playerbot/ChatHelper.h"
#include "playerbot/PlayerbotHelpMgr.h"
#include "playerbot/strategy/values/TrainerValues.h"
#include "host/TbHostTravelPurposes.h"
#include "host/TbTownHelpers.h"

#include <cstdlib>

using namespace ai;

namespace
{
// An empty qualifier means every trainer type, as the full build's -1 did. A non-numeric qualifier answers the same
// instead of throwing out of Calculate.
uint32_t TrainerTypeOf(std::string const& qualifier)
{
    if (qualifier.empty())
        return 4;
    return uint32_t(std::strtoul(qualifier.c_str(), nullptr, 10));
}
}

std::vector<TrainerSpell const*> TrainableSpellsValue::Calculate()
{
    return tbhost::travel::TrainableSpellRows(bot, TrainerTypeOf(getQualifier()));
}

std::string TrainableSpellsValue::Format()
{
    std::vector<std::string> parts;
    for (TrainerSpell const* row : value)
    {
        std::string name = ChatHelper::formatSpell(row->spell);
        if (!name.empty())
            parts.push_back(name);
    }
    return sPlayerbotHelpMgr.makeList(parts, "[<part>]");
}

uint32 TrainCostValue::Calculate()
{
    return tbhost::travel::TrainableSpellCost(bot, TrainerTypeOf(getQualifier()));
}
