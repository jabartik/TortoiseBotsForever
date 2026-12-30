#include "playerbot/playerbot.h"
#include "SayStrategy.h"
#include "Player.h"

using namespace ai;

void SayStrategy::InitCombatTriggers(std::list<TriggerNode*> &triggers)
{
    triggers.push_back(new TriggerNode(
        "critical health",
        NextAction::array(0, new NextAction("say::critical health", ACTION_NORMAL), NULL)));

    triggers.push_back(new TriggerNode(
        "low health",
        NextAction::array(0, new NextAction("say::low health", ACTION_NORMAL), NULL)));

    triggers.push_back(new TriggerNode(
        "low mana",
        NextAction::array(0, new NextAction("say::low mana", ACTION_NORMAL), NULL)));

    triggers.push_back(new TriggerNode(
        "ranged medium aoe",
        NextAction::array(0, new NextAction("say::aoe", ACTION_NORMAL), NULL)));
}

void SayStrategy::InitNonCombatTriggers(std::list<TriggerNode*>& triggers)
{
    if (ai->GetBot()->GetClass() != CLASS_HUNTER)
        return;
    // The hunter's equip-ammo trigger requires spare ammo, so it cannot report fully empty bags.
    triggers.push_back(new TriggerNode(
        "ammo warning empty",
        NextAction::array(0, new NextAction("say::no ammo", ACTION_NORMAL), NULL)));
}
