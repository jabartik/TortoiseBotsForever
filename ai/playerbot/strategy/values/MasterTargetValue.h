#pragma once
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/Value.h"
#include "../../../../runtime/CommandedGroupQuery.h"
#include "forever/src/host/run/TbRunFollowPure.h"

namespace ai
{
    class MasterTargetValue : public UnitCalculatedValue
	{
	public:
        MasterTargetValue(PlayerbotAI* ai, std::string name = "master target") : UnitCalculatedValue(ai, name) {}

        virtual Unit* Calculate() override
        {
            Player* const bot = ai->GetBot();
            ObjectGuid const runLead = bot ? TortoiseBots::BotCommands::BotLedRunLead(bot) : ObjectGuid::Empty;
            Unit* lead = runLead.IsEmpty() ? nullptr : ai->GetUnit(runLead);
            if (lead && !lead->IsPlayer())
                lead = nullptr;
            switch (TortoiseBots::run::ChooseMasterTarget(!runLead.IsEmpty(), runLead == (bot ? bot->GetGUID() : ObjectGuid::Empty),
                lead != nullptr))
            {
                case TortoiseBots::run::MasterTarget::RunLead:
                    // A member of a live bot-led run follows the run's lead, whatever `.tb master` bound it to.
                    return lead;
                case TortoiseBots::run::MasterTarget::LeadUnreadable:
                {
                    // The lead cannot be read (another map, a ghost out of the world, logged out): the commander is never
                    // the fallback, or the crew walks out of the run with it. The group master when that is someone
                    // else, else the bot itself (stand still).
                    Player* const groupMaster = ai->GetGroupMaster();
                    if (TortoiseBots::run::ChooseLeadFallback(groupMaster != nullptr, groupMaster == ai->GetMaster()) ==
                        TortoiseBots::run::LeadFallbackChoice::GroupMaster)
                        return groupMaster;
                    return bot;
                }
                case TortoiseBots::run::MasterTarget::Nobody:
                    // The run's lead: itself, never the commander the binding named.
                    return bot;
                case TortoiseBots::run::MasterTarget::GroupMaster:
                    break;
            }
            // A commanded bot follows its commander when the commander is in the world on the bot's map;
            // otherwise it follows the group master.
            if (bot && TortoiseBots::BotCommands::IsInCommandedGroup(bot))
            {
                Player* const commander = ai->GetMaster();
                if (commander && commander != bot && commander->IsInWorld() && commander->GetMapId() == bot->GetMapId())
                    return commander;
            }
            return ai->GetGroupMaster();
        }
    };
}
