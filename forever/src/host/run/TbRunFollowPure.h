// Who a live bot-led run's party follows, and who may be moved to its master.
//
// `.tb master party <leader> <commander>` binds every host bot of the party, the leader included. Its commander is the
// party's commander for orders, but it is never a movement target: Turtle's binding kept the durable master out of the
// deal ("Nothing here touches a bot's durable master: the followers follow the lead bot through their per-bot 'manual
// follow target' value", commands/Commander.cpp), while the port writes a real master for every bound bot. A run's lead
// that took the bound commander as its `master target` followed it out of the instance (the commander wandered to the
// exit) and the run then paused `lead-off-map`, so the run's own party is the only authority on where the crew walks.
//
// The decision is core-free and tested by forever/tools/test_834_run_lead_follow.cpp.
#pragma once

namespace TortoiseBots
{
namespace run
{
// What a bot takes as its "master target" (the value `follow target` reads, and the anchor of the master-bound
// rescues) while a bot-led run is live.
enum class MasterTarget
{
    GroupMaster,    // the ordinary rule: the group master (a commanded bot's commander only when the binding names one on its map)
    RunLead,        // a member of the run: the run's lead, whatever the binding says
    LeadUnreadable, // a member whose lead cannot be read: ChooseLeadFallback, never the commander's branch
    Nobody          // the run's lead: itself, so it follows nobody and is put next to nobody
};

// `botLedRun`: the bot's party is in a live bot-led run (a player-led run is the player's). `isLead`: botLedRun and the
// bot is that run's leader. `leadReadable`: the run's lead resolves to a player the bot's map can see (another map, a
// ghost out of the world or a logged-out lead is not). Outside a bot-led run the binding's ordinary rule stands.
inline MasterTarget ChooseMasterTarget(bool botLedRun, bool isLead, bool leadReadable)
{
    if (!botLedRun)
        return MasterTarget::GroupMaster;
    if (isLead)
        return MasterTarget::Nobody;
    return leadReadable ? MasterTarget::RunLead : MasterTarget::LeadUnreadable;
}

// What a member follows when its run's lead cannot be read (another map, a ghost at a graveyard, logged out): the group
// master when that is someone else, else nothing (the bot stands still). The binding's commander is never the answer,
// or the crew would walk out of the run with it.
enum class LeadFallbackChoice
{
    GroupMaster,
    StandStill
};

inline LeadFallbackChoice ChooseLeadFallback(bool groupMasterReadable, bool groupMasterIsCommander)
{
    return groupMasterReadable && !groupMasterIsCommander ? LeadFallbackChoice::GroupMaster : LeadFallbackChoice::StandStill;
}

// The catch-up teleport (BotMgr::Think) puts a bot beside its durable master, the `.tb master` commander. While a
// bot-led run is live NO member of its party is moved there, the lead no more than any other: the lead belongs on the
// plan map, and a member belongs wherever the run's plan put it (its `master target` is the run's lead; the navmesh
// rescue already lands a member beside that lead). Cross-map regrouping is the run's, never the commander's.
inline bool MasterMoveAllowed(bool botLedRun)
{
    return !botLedRun;
}
}
}
