// Build with the slice enabled and link against the module and game libraries.
// The inputs are the observed aura and opener state after each event.
#include "playerbot/playerbot.h"
#include "playerbot/strategy/rogue/RogueStrategy.h"

#include <cstdlib>
#include <iostream>

namespace
{
std::string FirstStealthAction(BotState state, bool hasAura, bool behind, bool openerHasEnergy)
{
    ai::RogueStealthedStrategy strategy(nullptr);
    std::list<ai::TriggerNode*> triggers;
    strategy.InitTriggers(triggers, state);

    std::string first;
    float priority = 0;
    for (ai::TriggerNode* row : triggers)
    {
        std::string const trigger = row->GetName();
        bool const active = (trigger == "no stealth" && !hasAura) ||
            (hasAura && openerHasEnergy && trigger == (behind ? "behind target" : "not behind target"));
        if (active)
        {
            ai::NextAction const& action = *row->OwnActions()[0];
            if (action.GetRelevance() > priority)
            {
                first = action.GetName();
                priority = action.GetRelevance();
            }
        }
        delete row;
    }
    return first;
}

void Check(std::string const& action, char const* expected, char const* scenario)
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
    Check(FirstStealthAction(BotState::BOT_STATE_COMBAT, false, true, true), "check stealth", "own swing broke Stealth");
    Check(FirstStealthAction(BotState::BOT_STATE_COMBAT, false, false, true), "check stealth", "damage broke Stealth");
    Check(FirstStealthAction(BotState::BOT_STATE_NON_COMBAT, false, false, true), "check stealth",
        "aura lost out of combat");
    Check(FirstStealthAction(BotState::BOT_STATE_COMBAT, true, false, true), "cheap shot", "wrong side for Ambush");
    Check(FirstStealthAction(BotState::BOT_STATE_COMBAT, true, true, false), "", "no energy for an opener");
    Check(FirstStealthAction(BotState::BOT_STATE_COMBAT, true, true, true), "ambush", "still in Stealth");
}
