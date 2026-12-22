#pragma once

// What the boss plan (runtime/BossPlanQuery.h) asks the damage dealers' target pick, so a plan never sends a bot where the pick's
// own rules would not. Defined in strategy/values/DpsTargetValue.cpp.

class PlayerbotAI;
class Player;
class Unit;

namespace ai
{
    // An encounter's own logic (Fankriss, Viscidus, the Four Horsemen), a possessed ally or a die-together group picks the target.
    bool TargetPickedByHardRule(PlayerbotAI* ai, Player* bot);

    // A live attack order that is not the bot-led run's own.
    bool TargetOrderedByPlayer(PlayerbotAI* ai, Player* bot);

    // A live raid mark on this bot's focus that no bot-led run set. `yieldsToTank`: it is the skull, and the tank fights another mob.
    bool TargetMarkedByPlayer(PlayerbotAI* ai, Player* bot, bool& yieldsToTank);

    // Whether the pick's own rules let this damage dealer attack the unit now: alive, attackable, reachable, in sight (the current
    // target may be behind a pillar for a moment), not held, not crowd-controlled or marked for it, no pack woken on the way.
    bool DamageDealerMayAttack(PlayerbotAI* ai, Player* bot, Unit* unit);
}
