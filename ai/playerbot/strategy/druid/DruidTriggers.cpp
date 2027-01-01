
#include "playerbot/playerbot.h"
#include "playerbot/policy/combat/CcAreaGuardPolicy.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/strategy/actions/EnemyAreaSpell.h"
#include "playerbot/strategy/values/TargetValue.h"
#include "playerbot/strategy/values/InterruptTargetValue.h"
#include "playerbot/policy/heal/OocRebirthPolicy.h"
#include "playerbot/policy/class/BearRagePolicy.h"
#include "playerbot/policy/class/DruidRootsKitePolicy.h"
#include "playerbot/policy/class/DruidRotationPolicy.h"
#include "PlayerbotAIStorage.h"
#include "SpellAuraEffects.h"
#include "DruidTriggers.h"
#include "DruidActions.h"

#include <initializer_list>

using namespace ai;

bool BerserkTrigger::IsBonusTarget(Unit* target) const
{
    return !ai->IsTank(bot) && bot->GetShapeshiftForm() == FORM_CAT_FORM && BoostTrigger::IsBonusTarget(target);
}

bool EntanglingRootsKiteTrigger::IsActive()
{
	if (!DebuffTrigger::IsActive())
		return false;

    Unit* target = GetTarget();
    if (!target)
        return false;

    bool hasOwnRootsOnAttacker = false;
    std::list<ObjectGuid> attackers = context->GetValue<std::list<ObjectGuid>>("attackers")->Get();
    for (std::list<ObjectGuid>::iterator i = attackers.begin(); i != attackers.end(); i++)
    {
        Unit* unit = ai->GetUnit(*i);
        if (!unit || !sServerFacade.IsAlive(unit))
            continue;

        if (ai->HasMyAura("entangling roots", unit))
        {
            hasOwnRootsOnAttacker = true;
            break;
        }
    }

    return RootsKiteAllowed(target->GetVictim() == bot, AI_VALUE(uint8, "attackers count"),
        target->GetPowerType() == POWER_MANA, hasOwnRootsOnAttacker, HasMaxDebuffs());
}

bool InFeralFormTrigger::IsActive()
{
    return ai->HasAura("bear form", bot) || ai->HasAura("dire bear form", bot) || ai->HasAura("cat form", bot);
}

bool FaerieFireRaidTrigger::IsActive()
{
    if (!FaerieFireTrigger::IsActive())
        return false;
    Unit* target = GetTarget();
    Creature* creature = target ? dynamic_cast<Creature*>(target) : nullptr;
    if (!creature || !creature->isWorldBoss())
        return false;
    return AI_VALUE2(uint8, "mana", "self target") >= 80;
}

bool RejuvenationSpreadTrigger::IsActive()
{
    if (!ai->HasSpell("rejuvenation"))
        return false;
    return FindRejuvenationSpreadTarget(ai, bot) != nullptr;
}
Value<Unit*>* ThornsOnMainTankTrigger::GetTargetValue()
{
    return context->GetValue<Unit*>("main tank");
}

bool ThornsOnTankTrigger::IsActive()
{
    if (!BuffOnTankTrigger::IsActive())
        return false;
    // Don't apply thorns if fire shield (conflict) is on the tank.
    Unit* target = GetTarget();
    return target && !ai->HasAura("fire shield", target);
}

bool FerociousBiteExecuteTrigger::IsActive()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return false;

    if (!ai->HasSpell("ferocious bite"))
        return false;

    if (AI_VALUE2(uint8, "combo", "current target") < 1)
        return false;

    // Dying target a bite can matter against: HP% alone would fire 1-CP
    // bites on sub-25% bosses all execute phase, eating every combo point
    // before Rip (CP>=3) can refresh — Rip falls off for the whole phase.
    // The donor's absolute gate (remaining < 20000, tuned for WotLK bite
    // damage) is scaled to vanilla pools (~4000: top-rank bite hits an
    // order of magnitude softer here), so bosses keep Rip while trash and
    // near-dead targets still eat early bites.
    if (target->GetHealth() >= 4000)
        return false;

    return AI_VALUE2(uint8, "health", "current target") < 25;
}

bool FerociousBiteTimeTrigger::IsActive()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return false;

    if (!ai->HasSpell("ferocious bite"))
        return false;

    if (AI_VALUE2(uint8, "combo", "current target") < 5)
        return false;

    // At 5 CP bite only when Rip is absent (bleed-immune). With Rip up, five
    // points arrive as a 12 s Rip expires, and when Rip is missing and
    // castable Rip is the better finisher and outranks the bite.
    Aura* rip = ai->GetAura("rip", target, true);
    return ShouldBiteWithoutRip(rip != nullptr);
}

namespace
{
bool KnowsNormalResurrection(Player* member, bool isRealPlayer)
{
    auto const knows = [member, isRealPlayer](char const* spell, std::initializer_list<uint32> ranks)
    {
        if (isRealPlayer)
        {
            for (uint32 rank : ranks)
                if (member->HasSpell(rank))
                    return true;
            return false;
        }
        PlayerbotAI* memberAi = PlayerbotAIStorage::Instance().GetAI(member);
        return memberAi && memberAi->HasSpell(spell);
    };

    // Spell ranks come from forever/data/spell-audit/class-spells.csv.
    switch (member->GetClass())
    {
        case CLASS_PRIEST:
            return knows("resurrection", {2006, 2010, 10880, 10881, 20770});
        case CLASS_PALADIN:
            return knows("redemption", {7328, 10322, 10324, 20772, 20773});
        case CLASS_SHAMAN:
            return knows("ancestral spirit", {2008, 20609, 20610, 20776, 20777});
        case CLASS_DRUID:
            return knows("revive", {437138, 1237948, 1237949, 1237950, 1237951});
        default:
            return false;
    }
}
}

bool OocRebirthTrigger::IsTargetValid(Unit* target)
{
    if (!RebirthTrigger::IsTargetValid(target))
        return false;
    // Revive raises the same body without spending the 30 min cooldown.
    if (ai->HasSpell("revive"))
        return false;
    // A nearby healer should never override an explicit revive order.
    if (!AI_VALUE(std::list<ObjectGuid>, "revive targets").empty())
        return true;
    OocRebirthState state{};
    state.partyMemberDead = true;
    state.botKnowsRebirth = ai->HasSpell("rebirth");
    state.botAlive = sServerFacade.IsAlive(bot);
    state.botInCombat = sServerFacade.IsInCombat(bot);
    state.livingResurrector = false;
    Group* group = bot->GetGroup();
    if (group && target)
    {
        for (Player* member : LiveGroupMembers(group))
        {
            if (!member || member == bot || !sServerFacade.IsAlive(member))
                continue;
            if (member->GetMapId() != bot->GetMapId())
                continue;
            if (sServerFacade.GetDistance2d(member, target) > sPlayerbotAIConfig.sightDistance)
                continue;
            if (!KnowsNormalResurrection(member, ai->IsRealPlayer(member)))
                continue;
            state.livingResurrector = true;
            break;
        }
    }
    return ShouldCastOocRebirth(state);
}

bool NoOffdpsTrigger::IsActive()
{
    return !ai->HasStrategy("offdps", BotState::BOT_STATE_COMBAT);
}

bool SavageBiteTrigger::IsActive()
{
    if (!SpellCanBeCastedTrigger::IsActive())
        return false;

    return ShouldSavageBite(AI_VALUE2(uint8, "rage", "self target"), ai->HasAura("clearcasting", bot));
}

bool PrimalBiteTrigger::IsActive()
{
    if (!SpellCanBeCastedTrigger::IsActive())
        return false;

    return ShouldPrimalBite(AI_VALUE2(uint8, "rage", "self target"), ai->HasAura("clearcasting", bot), BearKeptBashRage(ai));
}

bool LacerateTrigger::IsActive()
{
    if (!SpellCanBeCastedTrigger::IsActive())
        return false;

    Unit* target = GetTarget();
    if (!target)
        return false;

    uint8 stacks = 0;
    uint32 remainingMs = 0;
    // Only the lacerate this bot stacked counts: another druid's bleed is neither this bot's stack nor its refresh.
    uint32 const spellId = AI_VALUE2(uint32, "spell id", "lacerate");
    if (Aura* aura = ai->GetAura(spellId, target, true))
    {
        stacks = aura->GetStackAmount();
        // A duration that is not running (an infinite or unset one reads as a negative value) leaves no time-to-expiry to refresh on.
        int32 const duration = aura->GetDuration();
        remainingMs = duration > 0 ? uint32(duration) : 0u;
    }
    return ShouldLacerate(AI_VALUE2(uint8, "rage", "self target"), stacks, remainingMs, BearKeptBashRage(ai));
}

bool DemoralizingRoarOnEliteTrigger::IsActive()
{
    if (!DebuffTrigger::IsActive())
        return false;

    Unit* target = GetTarget();
    Creature* creature = target ? target->ToCreature() : nullptr;
    if (!creature || !creature->IsElite())
        return false;

    // A warrior's shout at least as strong would keep the roar off, to be cast again every global cooldown.
    Aura* shout = ai->GetAura("demoralizing shout", target);
    AuraEffect const* reduction = shout ? shout->GetEffect(EFFECT_0) : nullptr;
    uint32 const roarId = AI_VALUE2(uint32, "spell id", "demoralizing roar");
    SpellInfo const* roar = roarId ? sSpellMgr->GetSpellInfo(roarId, DIFFICULTY_NONE) : nullptr;
    return roar && !ShoutCoversRoar(reduction ? reduction->GetAmountAsInt() : 0,
        int32(roar->GetEffect(EFFECT_0).CalcValue(bot, nullptr, target)));
}

bool HurricaneChannelCheckTrigger::IsActive()
{
    Spell* spell = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    if (!spell || !spell->m_spellInfo ||
        (!IsEnemyAreaSpell(spell->m_spellInfo) && ai::AreaGuardRadius(spell->m_spellInfo->Id, 0.0f) <= 0.0f))
        return false;
    CcGuard ccGuard(ai);
    return ccGuard.AreaChannelStop(spell);
}

bool ShiftingPowerTrigger::IsActive()
{
    if (!SpellCanBeCastedTrigger::IsActive())
        return false;

    if (!ai->HasAura("cat form", bot))
        return false;

    if (!ShouldShiftForEnergy(AI_VALUE2(uint8, "energy", "self target")))
        return false;

    return AI_VALUE2(uint8, "mana", "self target") >= sPlayerbotAIConfig.lowMana;
}

Unit* BearStunTargetValue::Calculate()
{
    return CastStunPick(ai, "bash");
}
