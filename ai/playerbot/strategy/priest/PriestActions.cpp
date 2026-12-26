
#include "playerbot/playerbot.h"
#include "Unit.h"
#include "PriestActions.h"
#include "PriestTriggers.h"
#include "playerbot/strategy/values/HealerCoverage.h"
#include "../../../../runtime/policy/class/ShadowWordDeathPolicy.h"

using namespace ai;

bool CastHolyNovaAction::isPossible()
{
    return (!requirePack || PriestHolyNovaInPlace(ai)) && CastSpellAction::isPossible();
}

bool PriestPartyBuffAction::isUseful()
{
    return (playerOrder || PriestPartyBuffAllowed(ai)) && BuffOnPartyAction::isUseful();
}

bool ai::ShadowWordDeathWouldFinish(PlayerbotAI* ai, Unit* target)
{
    Player* bot = ai->GetBot();
    if (!target || !target->IsAlive())
        return false;

    TortoiseBots::ShadowWordDeathInputs inputs;
    inputs.targetHealth = target->GetHealth();
    inputs.selfHealth = bot->GetHealth();
    inputs.selfMaxHealth = bot->GetMaxHealth();
    if (inputs.selfHealth * 2 <= inputs.selfMaxHealth)
        return false;

    uint32 const spellId = ai->GetAiObjectContext()->GetValue<uint32>("spell id", "shadow word: death")->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE) : nullptr;
    if (!info)
        return false;

    inputs.targetShielded = target->HasAuraType(SPELL_AURA_SCHOOL_ABSORB) || target->HasAuraType(SPELL_AURA_MANA_SHIELD);
    for (SpellEffectInfo const& effect : info->GetEffects())
    {
        // The rank's backlash share sits in a dummy third effect.
        if (effect.EffectIndex == EFFECT_2 && effect.Effect != SPELL_EFFECT_SCHOOL_DAMAGE)
            inputs.backlashPct = uint32(std::max<int32>(0, effect.CalcValueAsInt(bot)));
        if (effect.Effect != SPELL_EFFECT_SCHOOL_DAMAGE)
            continue;
        // With the roll handed out, a spell-school hit's value stays unrolled:
        // the average, to which the damage bonuses apply as on the cast.
        float roll = 0.0f;
        int32 const base = int32(effect.CalcValue(bot, nullptr, target, &roll));
        if (base <= 0)
            continue;
        int32 const done = bot->SpellDamageBonusDone(target, info, base, SPELL_DIRECT_DAMAGE, effect);
        int32 const taken = target->SpellDamageBonusTaken(bot, info, done, SPELL_DIRECT_DAMAGE);
        inputs.leastHit = TortoiseBots::ShadowWordDeathLeastHit(taken, effect.Scaling.Variance);
    }
    return TortoiseBots::ShadowWordDeathFinishes(inputs);
}

bool ai::PriestShadowformHealGateOpen(PlayerbotAI* ai, std::string const& spell, Unit* target)
{
    Player* bot = ai->GetBot();
    if (!ai->HasAura("shadowform", bot))
        return true;
    if (!target)
        return false;

    uint32 spellId = ai->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* spellInfo = spellId ? sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE) : nullptr;
    if (!spellInfo)
        return false;

    SpellCastResult result = SPELL_CAST_OK;
    bool const castable = ai->CanCastSpell(spell, target, 0, nullptr, true, false, false, &result);
    SpellCastResult const formError = spellInfo->CheckShapeshift(bot->GetShapeshiftForm());
    bool const formOnly = !castable && result == formError && formError != SPELL_CAST_OK;
    FormHealProbe const probe = ClassifyFormHealProbe(castable, formOnly);

    bool blocked = false;
    if (spellInfo->PreventionType == SPELL_PREVENTION_TYPE_SILENCE &&
        bot->HasAuraType(SPELL_AURA_MOD_SILENCE))
        blocked = true;
    if (ai->SpellGlobalCooldownRemainingMs() > 0)
        blocked = true;

    return ShadowformHealGateOpen(true, probe, blocked);
}

bool CastRenewOnPartyAction::isUseful()
{
    Unit* target = GetTarget();
    if (target && ShadowformOffhealYields(ai->HasAura("shadowform", ai->GetBot()),
        ai->ContainsStrategy(STRATEGY_TYPE_HEAL),
        target->GetHealthPct() < sPlayerbotAIConfig.lowHealth,
        AnotherHealerCoversAlly(ai, target, HealReachLimit(ai))))
        return false;
    return PriestFormGatedHeal<CastRenewOnPartyActionBase>::isUseful();
}
