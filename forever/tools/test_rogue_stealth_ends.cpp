// Build and run with python3 -m unittest forever/tools/test_rogue_stealth_ends.py.

#include <cstdlib>
#include <iostream>
#include <list>
#include <memory>
#include <string_view>

namespace
{
struct NextAction
{
    NextAction(std::string_view name, float relevance) : name(name), relevance(relevance) {}

    static NextAction* array(int, NextAction* action, NextAction*) { return action; }

    std::string_view name;
    float relevance;
};

struct TriggerNode
{
    TriggerNode(std::string_view name, NextAction* action) : name(name), action(action) {}

    std::string_view name;
    std::unique_ptr<NextAction> action;
};

#include "rogue_stealth_triggers.h"

using InitTriggers = void (*)(std::list<TriggerNode*>&);

std::string_view FirstStealthAction(InitTriggers initTriggers, bool hasAura, bool behind, bool openerHasEnergy)
{
    std::list<TriggerNode*> triggers;
    initTriggers(triggers);

    std::string_view first;
    float priority = 0;
    for (TriggerNode* row : triggers)
    {
        std::string_view const trigger = row->name;
        bool const active = (trigger == "no stealth" && !hasAura) ||
            (hasAura && openerHasEnergy && trigger == (behind ? "behind target" : "not behind target"));
        if (active && row->action->relevance > priority)
        {
            first = row->action->name;
            priority = row->action->relevance;
        }
        delete row;
    }
    return first;
}

void Check(std::string_view action, std::string_view expected, char const* scenario)
{
    if (action != expected)
    {
        std::cerr << scenario << ": expected '" << expected << "', got '" << action << "'\n";
        std::exit(1);
    }
}
}

int main()
{
    Check(FirstStealthAction(InitCombatTriggers, false, true, true), "check stealth", "own swing broke Stealth");
    Check(FirstStealthAction(InitCombatTriggers, false, false, true), "check stealth", "damage broke Stealth");
    Check(FirstStealthAction(InitNonCombatTriggers, false, false, true), "check stealth",
        "aura lost out of combat");
    Check(FirstStealthAction(InitCombatTriggers, true, false, true), "cheap shot", "wrong side for Ambush");
    Check(FirstStealthAction(InitCombatTriggers, true, true, false), "", "no energy for an opener");
    Check(FirstStealthAction(InitCombatTriggers, true, true, true), "ambush", "still in Stealth");
}
