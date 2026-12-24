
#include "playerbot/playerbot.h"
#include "WorldPacketHandlerStrategy.h"

using namespace ai;

WorldPacketHandlerStrategy::WorldPacketHandlerStrategy(PlayerbotAI* ai) : PassTroughStrategy(ai)
{
    supported.push_back("loot start roll");
    supported.push_back("loot vote");
    supported.push_back("quest update add kill");
    supported.push_back("quest update add item");
    supported.push_back("quest update failed");
    supported.push_back("quest update failed timer");
    supported.push_back("quest update complete");
    supported.push_back("party command");
    supported.push_back("ready check");
    supported.push_back("uninvite");
    supported.push_back("random bot update");
    supported.push_back("inventory change failure");
    supported.push_back("bg status");
    supported.push_back("confirm quest");
    supported.push_back("quest details");
}

void WorldPacketHandlerStrategy::InitNonCombatTriggers(std::list<TriggerNode*> &triggers)
{
    PassTroughStrategy::InitNonCombatTriggers(triggers);

    triggers.push_back(new TriggerNode(
        "check mount state",
        NextAction::array(0, new NextAction("check mount state", 2.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "not enough money",
        NextAction::array(0, new NextAction("tell not enough money", relevance), NULL)));

    triggers.push_back(new TriggerNode(
        "not enough reputation",
        NextAction::array(0, new NextAction("tell not enough reputation", relevance), NULL)));

    triggers.push_back(new TriggerNode(
        "cannot equip",
        NextAction::array(0, new NextAction("tell cannot equip", relevance), NULL)));

    triggers.push_back(new TriggerNode(
        "activate taxi",
        NextAction::array(0, new NextAction("remember taxi", relevance), new NextAction("taxi", relevance), NULL)));

    triggers.push_back(new TriggerNode(
        "taxi done",
        NextAction::array(0, new NextAction("taxi", relevance), NULL)));

    triggers.push_back(new TriggerNode(
        "loot response",
        NextAction::array(0, new NextAction("store loot", relevance), NULL)));

    triggers.push_back(new TriggerNode(
        "item push result",
        NextAction::array(0, new NextAction("query item usage", relevance), new NextAction("equip upgrades", relevance), NULL)));

    triggers.push_back(new TriggerNode(
        "loot roll won",
        NextAction::array(0, new NextAction("log roll won", relevance), new NextAction("equip upgrades", relevance), NULL)));
    // Deferred ready-check confirm (SOC-S5): the trigger only fires while a
    // confirm is held, and the action replies once buffs settle or the cap
    // hits. Inert unless AiPlayerbot.ForceRebuffOnReadyCheck is on. Relevance
    // sits below party buffs (donor: 6.0f) so remaining buffs win the queue
    // over the reply once the grace window opens.
    triggers.push_back(new TriggerNode(
        "force rebuff pending",
        NextAction::array(0, new NextAction("ready reply", 6.0f), NULL)));
}

void WorldPacketHandlerStrategy::InitCombatTriggers(std::list<TriggerNode*>& triggers)
{
    InitNonCombatTriggers(triggers);
}

void WorldPacketHandlerStrategy::InitDeadTriggers(std::list<TriggerNode*>& triggers)
{
    InitNonCombatTriggers(triggers);
}

void ReadyCheckStrategy::InitNonCombatTriggers(std::list<TriggerNode*> &triggers)
{
    triggers.push_back(new TriggerNode(
        "timer",
        NextAction::array(0, new NextAction("ready check", relevance), NULL)));
}

void ReadyCheckStrategy::InitCombatTriggers(std::list<TriggerNode*>& triggers)
{
    InitNonCombatTriggers(triggers);
}

void ReadyCheckStrategy::InitDeadTriggers(std::list<TriggerNode*>& triggers)
{
    InitNonCombatTriggers(triggers);
}
