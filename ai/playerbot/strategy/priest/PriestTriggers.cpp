#include "playerbot/playerbot.h"
#include "PriestTriggers.h"
#include "PriestActions.h"
#include "PriestMultipliers.h"
#include "playerbot/policy/class/PriestCombatPolicy.h"
#include "playerbot/policy/heal/ShadowformHealPolicy.h"
#include "playerbot/strategy/values/AoeHealReach.h"
#include "playerbot/strategy/values/HealerCoverage.h"
#include "playerbot/strategy/actions/BossTacticsActions.h"
#include "playerbot/strategy/actions/EnemyAreaSpell.h"
#include "playerbot/strategy/values/TargetValue.h"
#include "../../../runtime/policy/class/PriestFadePolicy.h"
#include "playerbot/policy/class/PriestHealLinePolicy.h"
#include "CombatManager.h"
#include "Map.h"

#include <algorithm>

using namespace ai;

Unit* ai::PriestHolyNovaTarget(PlayerbotAI* ai, bool requirePack, float& radius)
{
    Player* const bot = ai->GetBot();
    AiObjectContext* const context = ai->GetAiObjectContext();
    uint32 const spellId = AI_VALUE2(uint32, "spell id", "holy nova");
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    bool atTarget = false;
    if (!EnemyAreaOf(info, atTarget, radius) || atTarget || radius <= 0.0f)
        return nullptr;

    CcGuard guard(ai);
    unsigned nearby = 0;
    Unit* nearest = nullptr;
    float nearestDistanceSquared = 0.0f;
    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "attackers"))
    {
        Unit* enemy = ai->GetUnit(guid);
        if (!enemy || !enemy->IsAlive() || enemy->FindMap() != bot->FindMap())
            continue;

        float const distance = enemy->GetExactDist2d(bot);
        float const height = enemy->GetPositionZ() - bot->GetPositionZ();
        if (!SpellHitsUnit(distance, height, radius, enemy->GetCombatReach()) || !guard.FightsGroup(enemy))
            continue;

        ++nearby;
        float const distanceSquared = distance * distance + height * height;
        if (!nearest || distanceSquared < nearestDistanceSquared)
        {
            nearest = enemy;
            nearestDistanceSquared = distanceSquared;
        }
    }

    if (!requirePack)
        return nearest;

    bool const breakableCc = nearby >= PriestHolyNovaMinEnemies && guard.BreakableCcNear(bot, radius);
    return PriestHolyNovaAllowed(nearby, breakableCc) ? nearest : nullptr;
}

bool PriestHolyNovaTrigger::IsActive()
{
    float radius = 0.0f;
    return HealerShouldAttackTrigger::IsActive() && PriestHolyNovaTarget(ai, true, radius);
}

bool ai::PriestPartyBuffAllowed(PlayerbotAI* ai)
{
    Player* const bot = ai->GetBot();
    if (!bot->IsInCombat() && !ai->IsStateActive(BotState::BOT_STATE_COMBAT))
        return true;

    float const manaPct = bot->GetPowerPct(POWER_MANA);
    if (manaPct < PriestCombatBuffMinMana)
        return false;

    auto const hasElite = [](Player* member)
    {
        for (auto const& [guid, ref] : member->GetCombatManager().GetPvECombatRefs())
        {
            Unit const* enemy = ref && !ref->IsSuppressedFor(member) ? ref->GetOther(member) : nullptr;
            Creature const* creature = enemy ? enemy->ToCreature() : nullptr;
            if (creature && creature->IsAlive() && creature->IsElite())
                return true;
        }
        return false;
    };

    Map const* map = bot->FindMap();
    bool const inInstance = map && (map->IsDungeon() || map->IsRaid());
    bool eliteEngaged = inInstance && hasElite(bot);
    float lowestHealthPct = bot->GetHealthPct();
    for (Player* member : LiveGroupMembers(bot->GetGroup()))
    {
        if (member == bot)
            continue;
        lowestHealthPct = std::min(lowestHealthPct, member->IsAlive() ? member->GetHealthPct() : 0.0f);
        eliteEngaged = eliteEngaged || (inInstance && member->FindMap() == map && hasElite(member));
    }

    return PriestCombatPartyBuffAllowed(manaPct, lowestHealthPct, inInstance, eliteEngaged);
}

bool TankRenewTrigger::IsActive()
{
    if (!ai->HasSpell("renew"))
        return false;

    Unit* tank = AI_VALUE(Unit*, "main tank");
    if (!tank || tank == bot || !sServerFacade.IsAlive(tank) || tank->GetMapId() != bot->GetMapId())
        return false;
    if (tank->GetHealthPct() >= sPlayerbotAIConfig.almostFullHealth)
        return false;
    if (ai->HasAura("renew", tank))
        return false;
    if (sServerFacade.GetDistance2d(bot, tank) > ai->GetRange("heal") || !sServerFacade.IsWithinLOSInMap(bot, tank))
        return false;

    // Out of combat, the tank's Renew is a top-up like the almost-full band:
    // a low-mana healer finishes its drink first instead of standing up for
    // the HoT (HealerRestPolicy.h).
    return HealTopUpAllowedFor(ai, bot, tank) && !HealerRestDefersTopUp(ai);
}

bool PrayerOfMendingTrigger::TankCanTakePrayer()
{
    if (!SpellCanBeCastedTrigger::IsActive())
        return false;

    Unit* tank = GetTarget();
    if (!tank || tank->GetMapId() != bot->GetMapId() ||
        sServerFacade.GetDistance2d(bot, tank) > ai->GetRange("heal") || !sServerFacade.IsWithinLOSInMap(bot, tank))
        return false;

    // Out of combat the prayer is a pre-pull cast, not a buff refreshed on an idle party: it waits for the tank to be fighting, for the
    // top-up mana rule (mediumMana and a live heal reserve) to allow it, and for the bot not to be drinking or eating.
    if (ai->IsStateActive(BotState::BOT_STATE_NON_COMBAT))
    {
        if (!tank->IsInCombat() || !HealTopUpAllowedFor(ai, bot, tank))
            return false;
        if (ai->HasAura("drink", bot) || ai->HasAura("food", bot))
            return false;
    }

    return true;
}

bool PrayerOfMendingTrigger::PrayerIsOut(Group* group)
{
    for (Player* member : LiveGroupMembers(group))
    {
        if (!member)
            continue;
        if (ai->HasMyAura("prayer of mending", member))
            return true;
        // The prayer jumps to pets too.
        Pet* const pet = member->GetPet();
        if (pet && pet->GetMapId() == bot->GetMapId() && ai->HasMyAura("prayer of mending", pet))
            return true;
    }

    return false;
}

bool PrayerOfMendingTrigger::IsActive()
{
    if (!TankCanTakePrayer())
        return false;

    Group* group = bot->GetGroup();
    return group && !PrayerIsOut(group);
}

bool PrayerOfMendingFirstTrigger::IsActive()
{
    Group* const group = bot->GetGroup();
    if (!group || group->isRaidGroup() || bot->InBattleground() || (bot->GetMap() && bot->GetMap()->IsRaid()))
        return false;
    if (!TankCanTakePrayer())
        return false;

    float lowest = 100.0f;
    for (Player* member : LiveGroupMembers(group))
    {
        if (member && sServerFacade.IsAlive(member) && member->GetMapId() == bot->GetMapId() &&
            sServerFacade.GetDistance2d(bot, member) <= ai->GetRange("heal"))
            lowest = std::min(lowest, member->GetHealthPct());
    }

    return PriestPrayerFirst(PrayerIsOut(group), lowest, AI_VALUE2(uint8, "mana", "self target"));
}

bool PrayerOfHealingPartyTrigger::IsActive()
{
    // Forever's Prayer of Healing heals the target's party within 40 yd of
    // the target. Count around the target, not the priest: the spell's area
    // stays on the ally the action will cast at.
    Unit* target = AI_VALUE(Unit*, "party member to heal");
    if (!target || !target->IsPlayer())
        return false;

    unsigned hurt = CountHurtGroupMembersInReach(ai, target, 40.0f,
        float(sPlayerbotAIConfig.mediumHealth), true);
    return PrayerOfHealingWorth(hurt);
}

bool ai::PriestPackLoose(PlayerbotAI* ai)
{
    Player* bot = ai->GetBot();
    if (!bot || !bot->GetGroup())
        return false;

    // Attackers whose victim is not a tank (a pet, a healer, a DPS).
    uint32 offTank = 0;
    for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers")->Get())
    {
        Unit* attacker = ai->GetUnit(guid);
        if (!attacker || !attacker->IsAlive())
            continue;
        Unit* victim = attacker->GetVictim();
        if (!victim)
            continue;
        Player* victimPlayer = victim->IsPlayer() ? static_cast<Player*>(victim) : nullptr;
        if (victimPlayer && PlayerbotAI::IsTank(victimPlayer))
            continue;
        if (++offTank >= 2)
            return true;
    }
    return false;
}

bool PriestFadeThreatTrigger::IsActive()
{
    if (!MediumThreatTrigger::IsActive())
        return false;

    TortoiseBots::PriestFadeInputs in;
    in.mediumThreat = true;
    Unit* target = AI_VALUE(Unit*, "current target");
    in.tankHoldsMob = target && AI_VALUE2(float, "tank threat", "current target") > 0.0f;
    return TortoiseBots::ShouldPriestFadeOnThreat(in);
}

bool ShadowWordDeathFinisherTrigger::IsActive()
{
    return ai->HasSpell("shadow word: death") && ShadowWordDeathWouldFinish(ai, AI_VALUE(Unit*, "current target"));
}

bool InnerFireTrigger::IsActive()
{
    return BuffTrigger::IsActive();
}

bool ShadowformTrigger::IsActive()
{
    return ai->HasSpell("shadowform") && !ai->HasAura("shadowform", bot);
}

// Touch of Weakness and Shadowguard overwrite each other: both are priest
// family 6 upkeep buffs with an identical effect signature (effect 6 APPLY_AURA,
// aura 42 PROC_TRIGGER_SPELL, misc 0, item type 0), so the core's generic
// non-stacking rule removes one when the other lands. Stand down while the
// sibling is up, or each upkeep trigger re-fires forever.
bool TouchOfWeaknessTrigger::IsActive()
{
    return BuffTrigger::IsActive() && !ai->HasAura("shadowguard", bot);
}

bool ShadowguardTrigger::IsActive()
{
    return BuffTrigger::IsActive() && !ai->HasAura("touch of weakness", bot);
}
bool FearWardOnTankTrigger::IsActive()
{
    uint32 spellId = AI_VALUE2(uint32, "spell id", spell);
    if (!spellId || !sServerFacade.IsSpellReady(bot, spellId))
        return false;

    // Explicit orders win: a wardable manual buff target is served by the
    // generic row. With a non-empty list FearWardTrigger checks only manual
    // targets (no self fallback), so mirror that check here: stand down iff
    // a manual target would take the ward. (FearWardTrigger::IsActive is
    // private engine-side, hence the inline mirror of its list branch.)
    const std::list<ObjectGuid>& manualTargets = AI_VALUE(std::list<ObjectGuid>, "buff targets");
    if (!manualTargets.empty())
    {
        FearWardTrigger probe(ai);
        for (const ObjectGuid& guid : manualTargets)
        {
            if (probe.IsTargetValid(ai->GetUnit(guid)))
                return false;
        }
    }

    return BuffOnTankTrigger::IsActive();
}

bool InnerFocusForHealTrigger::IsActive()
{
    // Untalented bots (low level, holy without the 21-point disc talent)
    // must never queue this; BuffTrigger's own HasSpell gate is bypassed
    // because this trigger carries the mana + heal-target conditions.
    if (!ai->HasSpell("inner focus"))
        return false;

    uint32 spellId = AI_VALUE2(uint32, "spell id", "inner focus");
    if (!spellId || !sServerFacade.IsSpellReady(bot, spellId))
        return false;

    // Buff already up: nothing to pre-cast.
    if (ai->HasAura("inner focus", bot))
        return false;

    if (!(AI_VALUE2(bool, "has mana", "self target") &&
        AI_VALUE2(uint8, "mana", "self target") < sPlayerbotAIConfig.mediumMana))
        return false;

    Unit* healTarget = AI_VALUE(Unit*, "party member to heal");
    if (!healTarget || !healTarget->IsAlive())
        return false;

    return AI_VALUE2(uint8, "health", "party member to heal") < sPlayerbotAIConfig.mediumHealth;
}

bool PriestWandBlocksCastTrigger::IsActive()
{
    if (!IsWanding())
        return false;

    // Heals first: a wanding priest must never sit on a heal its rows want.
    // Every priest heals itself below "low health" (PriestStrategy); holy
    // and discipline heal the party below "medium health" and keep Renew up
    // below "almost full"; offheal heals the party below "medium health".
    bool const healerSpec = ai->ContainsStrategy(STRATEGY_TYPE_HEAL);
    Unit* healTarget = nullptr;
    Unit* renewTarget = nullptr;
    if (AI_VALUE2(uint8, "health", "self target") < sPlayerbotAIConfig.lowHealth)
        healTarget = bot;
    else if (healerSpec || ai->HasStrategy("offheal", BotState::BOT_STATE_COMBAT))
    {
        Unit* member = AI_VALUE(Unit*, "party member to heal");
        if (member && member->IsAlive())
        {
            uint8 const health = AI_VALUE2(uint8, "health", "party member to heal");
            if (ShadowformOffhealYields(ai->HasAura("shadowform", bot), healerSpec,
                member->GetHealthPct() < float(sPlayerbotAIConfig.lowHealth),
                AnotherHealerCoversAlly(ai, member, HealReachLimit(ai))))
            {
                // D1 leaves this Renew to the covering healer, so the wand
                // keeps running: stopping it would only restart it one swing
                // later. The self branch above is unchanged.
            }
            else if (health < sPlayerbotAIConfig.mediumHealth)
                healTarget = member;
            // Between medium and almost full only the "party member almost
            // full health -> renew on party" row fires, so probe Renew there:
            // a castable Flash/Lesser Heal says nothing about it.
            else if (healerSpec && health < sPlayerbotAIConfig.almostFullHealth && !ai->HasAura("renew", member))
                renewTarget = member;
        }
    }

    // Heals are probed without the form check: every heal row drops
    // Shadowform first ("remove shadowform" prerequisite).
    WandSpellProbe bestHeal = WandSpellProbe::Blocked;
    if (healTarget)
        bestHeal = BetterWandSpellProbe(ProbeSpell("flash heal", healTarget, false),
            ProbeSpell(PriestSlowHealProbeSpell(PriestShouldSuppressLesserHeal(ai)), healTarget, false));
    else if (renewTarget)
        bestHeal = ProbeSpell("renew", renewTarget, false);

    // Nukes: shadow always fights; holy/discipline only through offdps, and
    // there only while "healer should attack" (nobody to heal, mana
    // comfortable) - below that "healer should wand" wands on purpose.
    WandSpellProbe bestNuke = WandSpellProbe::Blocked;
    Unit* target = AI_VALUE(Unit*, "current target");
    if (target && target->IsAlive())
    {
        bool nukeWanted = !healerSpec;
        if (!nukeWanted && ai->HasStrategy("offdps", BotState::BOT_STATE_COMBAT))
        {
            Trigger* shouldAttack = context->GetTrigger("healer should attack");
            nukeWanted = shouldAttack && shouldAttack->IsActive();
        }

        if (nukeWanted)
        {
            // Mind Flay and Smite have no cooldown of their own, so a
            // NOT_READY answer is the GCD. Smite can never be cast in
            // Shadowform (ProbeSpell's form check would refuse it too), so
            // it is not probed there.
            bestNuke = ProbeSpell("mind flay", target);
            if (!ai->HasAura("shadowform", bot))
                bestNuke = BetterWandSpellProbe(bestNuke, ProbeSpell("smite", target));
        }
    }

    // Priests have no raid "has aggro -> shoot" row. Near the tank's threat
    // the "threat" multiplier vetoes the nukes (Smite falls back to the
    // wand); heals are never threat-gated, so a wanted heal still stops it.
    bool const nukeThreatVetoed = bestNuke != WandSpellProbe::Blocked && ThreatVetoesNuke();
    WandState state{true, bestNuke, false, NoManaRowActive(), bestHeal, nukeThreatVetoed};
    // A healer stops its wand as soon as the wand is no longer allowed
    // (HealerMayWand): somebody needs a heal, or the mob left the party.
    // The heal probes above only see heals below "medium health" or a
    // missing Renew; the auto-repeat would otherwise keep shooting.
    state.healerMustStop = healerSpec && !HealerWandAllowed(ai, target);
    return ShouldStopWandToCast(state);
}

bool PriestHealerWandNotAllowedTrigger::IsActive()
{
    Spell* autoRepeat = bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL);
    if (!autoRepeat || !autoRepeat->m_spellInfo || autoRepeat->m_spellInfo->Id != WAND_SHOOT_SPELL_ID)
        return false;
    if (!IsGroupedHealer(ai))
        return false;
    return !HealerWandAllowed(ai, AI_VALUE(Unit*, "current target"));
}
