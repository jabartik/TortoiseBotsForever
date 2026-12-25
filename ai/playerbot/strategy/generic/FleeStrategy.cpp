
#include "playerbot/playerbot.h"
#include "FleeStrategy.h"
#include "playerbot/SurvivePolicy.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/Action.h"
#include "playerbot/strategy/values/LastMovementValue.h"

using namespace ai;

static_assert(CLASS_WARRIOR == 1 && CLASS_PALADIN == 2 && CLASS_HUNTER == 3 && CLASS_ROGUE == 4 && CLASS_PRIEST == 5 &&
    CLASS_SHAMAN == 7 && CLASS_MAGE == 8 && CLASS_WARLOCK == 9 && CLASS_DRUID == 11, "SoloPackPolicy.h: class ids");

bool ai::ReadSoloPackFight(PlayerbotAI* ai, SoloPackFight& fight)
{
    Player* const bot = ai->GetBot();
    // The cost gate: nothing below runs in a fight with one attacker.
    if (bot->getAttackers().size() < 2)
        return false;
    Map* const map = bot->GetMap();
    if (!SoloPackBotApplies(ai->IsRealPlayer(), ai->HasRealPlayerMaster(), bot->GetGroup() != nullptr,
            !map || map->Instanceable()))
        return false;
    for (Unit* attacker : bot->getAttackers())
    {
        if (!attacker || !attacker->IsAlive())
            continue;
        // PvP keeps its own rules.
        if (attacker->GetCharmerOrOwnerPlayerOrPlayerItself())
            return false;
        if (!attacker->ToCreature() || !attacker->IsHostileTo(bot))
            continue;
        SoloPackCount(fight, static_cast<int>(attacker->GetLevel()) - static_cast<int>(bot->GetLevel()),
            static_cast<int>(attacker->GetHealthPct()));
    }
    return fight.attackers >= 2;
}

bool ai::SoloPackHoldsAdd(PlayerbotAI* ai)
{
    SoloPackFight fight;
    return ReadSoloPackFight(ai, fight) && SoloPackThreatened(fight, static_cast<int>(ai->GetBot()->GetHealthPct()));
}

float SoloPackFleeMultiplier::GetValue(Action* action)
{
    if (!action || action->getName() != "flee")
        return 1.0f;
    SoloPackFight fight;
    if (!ReadSoloPackFight(ai, fight))
        return 1.0f;
    // Feral, retribution, protection, enhancement and under-10 druid bots carry no "flee" strategy: their run keeps that
    // strategy's gates all the same (no run while something on it can keep up). The others carry them already.
    if (!ai->HasStrategy("flee", BotState::BOT_STATE_COMBAT) && FleeMultiplier(ai).GetValue(action) == 0.0f)
        return 0.0f;
    bool const meleeClass = bot->GetClass() == CLASS_WARRIOR || bot->GetClass() == CLASS_ROGUE;
    LastMovement& lastMovement = AI_VALUE(LastMovement&, "last movement");
    return SoloPackFleeHeld(fight, static_cast<int>(bot->GetHealthPct()), lastMovement.soloFlee,
        WorldTimer::getMSTime(), !ShouldGrantPoolFlee(sPlayerbotAIConfig.poolMeleeHoldGround, meleeClass)) ? 0.0f : 1.0f;
}

void SoloPackStrategy::InitCombatMultipliers(std::list<Multiplier*> &multipliers)
{
    multipliers.push_back(new SoloPackFleeMultiplier(ai));
}

void SoloPackStrategy::InitCombatTriggers(std::list<TriggerNode*> &triggers)
{
    int const classId = ai->GetBot()->GetClass();

    // One after the other: a tool that cannot be cast (cooldown, already on) leaves the tick to the next one. Above the
    // medium heals, below the critical ones.
    auto const add = [](NextAction** rows, char const* name, float relevance)
    {
        return NextAction::merge(rows, NextAction::array({ NextAction(name, relevance) }));
    };

    NextAction** tools = nullptr;
    float relevance = ACTION_MEDIUM_HEAL + 9;
    for (char const* name : SoloPackTools(classId))
    {
        tools = add(tools, name, relevance);
        relevance -= 0.5f;
    }
    if (tools)
        triggers.push_back(new TriggerNode("solo pack", tools));

    NextAction** fears = nullptr;
    for (char const* name : SoloPackFearTools(classId))
        fears = add(fears, name, ACTION_MEDIUM_HEAL + 9.5f);
    if (fears)
        triggers.push_back(new TriggerNode("solo pack fear", fears));

    // Below the flee line: the way out first, then the run. Potion and heals come before both: the run sits where the
    // "critical health no master" flee does.
    NextAction** escape = nullptr;
    relevance = ACTION_MEDIUM_HEAL + 0.9f;
    for (char const* name : SoloPackEscapeTools(classId))
    {
        escape = add(escape, name, relevance);
        relevance -= 0.1f;
    }
    triggers.push_back(new TriggerNode("solo pack escape", add(escape, "flee", ACTION_MEDIUM_HEAL)));
}

float FleeMultiplier::GetValue(Action* action)
{
    // Only the basic "flee" action (and its area-debuff twin) is dampened;
    // "runaway" / "flee to master" are untouched.
    if (!action || (action->getName() != "flee" && action->getName() != "flee from area"))
        return 1.0f;

    // Never let a flee interrupt a cast that is already underway: finishing the spell takes
    // priority. (Same predicate MoveTo() uses before it calls InterruptSpell().)
    if (bot->IsNonMeleeSpellCast(true))
        return 0.0f;

    // A run only gains ground when nothing on the bot can keep up (ai::FleeCanGainDistance): count the
    // attackers that hold the bot as victim, and those of them held in place or slower than the bot.
    // An area flee (standing in fire) is a step out, not an escape: it keeps its relevance.
    if (action->getName() == "flee")
    {
        int onBot = 0;
        int heldOrSlower = 0;
        float const botSpeed = bot->GetSpeed(MOVE_RUN);
        for (Unit* attacker : bot->getAttackers())
        {
            if (!attacker || attacker->GetVictim() != bot)
                continue;
            ++onBot;
            if (attacker->HasUnitState(UNIT_STATE_ROOT | UNIT_STATE_STUNNED | UNIT_STATE_FLEEING | UNIT_STATE_CONFUSED) ||
                attacker->GetSpeed(MOVE_RUN) < botSpeed)
                ++heldOrSlower;
        }
        if (!FleeCanGainDistance(onBot, heldOrSlower))
            return 0.0f;
    }

    // The subsequent-flee loop break only applies to ranged casters (mage/warlock/priest).
    // Melee bots and hunter-kite logic are left untouched.
    if (!ai->IsRanged(bot))
        return 1.0f;

    LastMovement& lastMovement = AI_VALUE(LastMovement&, "last movement");
    const time_t now = time(0);
    // Mirrors the flee timing scale in MovementAction::Flee() (fleeDelay = urand(2, window)).
    const time_t window = (time_t)(sPlayerbotAIConfig.returnDelay / 1000);

    // No recent flee within the window -> not a flee loop. Allow flee at full relevance so the
    // bot still makes a genuine attempt to gain distance (correct when the target is escapable
    // or about to be crowd-controlled).
    if (!lastMovement.lastFleeAttempt || (now - lastMovement.lastFleeAttempt) > window)
        return 1.0f;

    // Subsequent flee within the window: once the bot has already fled twice in a row with no
    // progress, suppress flee so the low-priority nukes (fireball/frostbolt) outrank it. The
    // bot then plants and casts instead of running forever; the cast, once started, is kept
    // alive by the IsNonMeleeSpellCasted guard above. Higher-priority reactions the bot is
    // programmed for (Frost Nova, Blast Wave, blink, ...) still win normally.
    if (lastMovement.fleeCount >= 2)
        return 0.01f;

    return 1.0f;
}

void FleeStrategy::InitCombatMultipliers(std::list<Multiplier*> &multipliers)
{
    multipliers.push_back(new FleeMultiplier(ai));
}

void FleeStrategy::InitCombatTriggers(std::list<TriggerNode*> &triggers)
{
    triggers.push_back(new TriggerNode(
        "panic",
        NextAction::array(0, new NextAction("flee", ACTION_EMERGENCY + 9), NULL)));

    triggers.push_back(new TriggerNode(
        "outnumbered",
        NextAction::array(0, new NextAction("flee", ACTION_EMERGENCY + 9), NULL)));

    // Restored donor node (mod-playerbots FleeStrategy.cpp:17, "critical
    // health" -> flee at ACTION_MEDIUM_HEAL): without it no low-HP escape
    // exists for a fighter that keeps its mana (PanicTrigger needs low/no
    // mana) or is gated out of OutNumberedTrigger (hunter/mage/priest
    // pre-10, solo priest). Pool-only via the trigger itself, so owned and
    // hired bots answering to a real player master never flee on their own -
    // their player decides, especially in dungeons and raids.
    triggers.push_back(new TriggerNode(
        "critical health no master",
        NextAction::array(0, new NextAction("flee", ACTION_MEDIUM_HEAL), NULL)));
}

void FleeFromAddsStrategy::InitCombatTriggers(std::list<TriggerNode*> &triggers)
{
    triggers.push_back(new TriggerNode(
        "has nearest adds",
        NextAction::array(0, new NextAction("runaway", 50.0f), NULL)));
}
