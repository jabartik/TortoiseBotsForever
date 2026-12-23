
#include "playerbot/playerbot.h"
#include "RacialsStrategy.h"
#include "playerbot/policy/PerTurnPolicy.h"

using namespace ai;

void RacialsStrategy::InitNonCombatTriggers(std::list<TriggerNode*> &triggers)
{
    // Only the rows of the bot's own race: each one is checked on every turn, and "perception" reads the attackers.
    Player* const bot = ai->GetBot();
    std::uint8_t const race = bot ? bot->GetRace() : 0;
    auto const own = [race](char const* row) { return RacialRowApplies(race, row); };
    // No draenei on Tortoise WoW: gift of the naaru removed (was an unresolvable
    // NextAction). Tauren war stomp below is the live AoE racial here.
    if (own("melee medium aoe"))
        triggers.push_back(new TriggerNode(
            "melee medium aoe",
            NextAction::array(0, new NextAction("war stomp", 71.0f), NULL)));

    if (own("war stomp"))
        triggers.push_back(new TriggerNode(
            "war stomp",
            NextAction::array(0, new NextAction("war stomp", 71.0f), NULL)));

    if (own("cannibalize"))
        triggers.push_back(new TriggerNode(
            "cannibalize",
            NextAction::array(0, new NextAction("cannibalize", 71.0f), NULL)));

    if (own("perception"))
        triggers.push_back(new TriggerNode(
            "perception",
            NextAction::array(0, new NextAction("perception", 71.0f), NULL)));

    if (own("rooted"))
        triggers.push_back(new TriggerNode(
            "rooted",
            NextAction::array(0, new NextAction("escape artist", 71.0f), NULL)));

    if (own("will of the forsaken"))
        triggers.push_back(new TriggerNode(
            "will of the forsaken",
            NextAction::array(0, new NextAction("will of the forsaken", 71.0f), NULL)));

    /*triggers.push_back(new TriggerNode(
        "shadowmeld",
        NextAction::array(0, new NextAction("shadowmeld", 71.0f), NULL)));*/

    if (own("generic boost"))
        triggers.push_back(new TriggerNode(
            "generic boost",
            NextAction::array(0, new NextAction("berserking", 58.0f), new NextAction("blood fury", 71.0f), NULL)));

    if (own("stoneform"))
        triggers.push_back(new TriggerNode(
            "stoneform",
            NextAction::array(0, new NextAction("stoneform", 71.0f), NULL)));

    if (own("mana tap"))
        triggers.push_back(new TriggerNode(
            "mana tap",
            NextAction::array(0, new NextAction("mana tap", 71.0f), NULL)));

    if (own("arcane torrent"))
        triggers.push_back(new TriggerNode(
            "arcane torrent",
            NextAction::array(0, new NextAction("arcane torrent", 71.0f), NULL)));
}

void RacialsStrategy::InitCombatTriggers(std::list<TriggerNode*>& triggers)
{
    InitNonCombatTriggers(triggers);
}
