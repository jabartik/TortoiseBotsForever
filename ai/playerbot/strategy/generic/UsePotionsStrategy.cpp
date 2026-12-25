
#include "playerbot/playerbot.h"
#include "UsePotionsStrategy.h"

using namespace ai;

class UsePotionsStrategyActionNodeFactory : public NamedObjectFactory<ActionNode>
{
public:
    UsePotionsStrategyActionNodeFactory()
    {
        creators["healthstone"] = &healthstone;
        creators["healing potion"] = &healing_potion;
        creators["dark rune"] = &dark_rune;
    }

private:
    ACTION_NODE_A(healthstone, "healthstone", "healing potion");

    ACTION_NODE_A(healing_potion, "healing potion", "use bandage");

    ACTION_NODE_A(dark_rune, "dark rune", "mana potion");
};

UsePotionsStrategy::UsePotionsStrategy(PlayerbotAI* ai) : Strategy(ai)
{
    actionNodeFactories.Add(std::make_unique<UsePotionsStrategyActionNodeFactory>());
}

void UsePotionsStrategy::InitCombatTriggers(std::list<TriggerNode*> &triggers)
{
    triggers.push_back(new TriggerNode(
        "medium mana",
        NextAction::array(0, new NextAction("mana potion", ACTION_CRITICAL_HEAL - 0.5f), NULL)));
    triggers.push_back(new TriggerNode(
        "medium mana",
        NextAction::array(0, new NextAction("dark rune", ACTION_CRITICAL_HEAL - 1), NULL)));
}

void UsePotionsStrategy::InitReactionTriggers(std::list<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode(
        "critical health",
        NextAction::array(0, new NextAction("healthstone", ACTION_CRITICAL_HEAL + 1), NULL)));

    triggers.push_back(new TriggerNode(
        "critical health",
        NextAction::array(0, new NextAction("healing potion", ACTION_CRITICAL_HEAL + 0.5f), NULL)));

    // The tank of a server-led dungeon run drinks it earlier, below 30 % health.
    triggers.push_back(new TriggerNode(
        "run tank potion",
        NextAction::array(0, new NextAction("healing potion", ACTION_CRITICAL_HEAL + 0.5f), NULL)));

    triggers.push_back(new TriggerNode(
        "critical health",
        NextAction::array(0, new NextAction("whipper root tuber", ACTION_CRITICAL_HEAL), NULL)));

    triggers.push_back(new TriggerNode(
        "low health",
        NextAction::array(0, new NextAction("use bandage", ACTION_MEDIUM_HEAL), NULL)));

    triggers.push_back(new TriggerNode(
        "has poison debuff",
        NextAction::array(0, new NextAction("anti-venom", ACTION_DISPEL), NULL)));
}
