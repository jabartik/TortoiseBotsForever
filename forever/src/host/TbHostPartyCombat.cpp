#include "host/TbPartyCombat.h"
#include "host/TbAoeKeepLanding.h"
#include "host/TbCoreGlue.h"
#include "host/TbIgnore.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/actions/ReachTargetActions.h"
#include "playerbot/strategy/values/AttackersValue.h"
#include "playerbot/strategy/values/PossibleAttackTargetsValue.h"
#include "playerbot/strategy/values/TargetValue.h"

namespace tbhost
{
bool LivePartyEnemy(Player* bot, Unit* enemy)
{
    Creature* const creature = enemy ? enemy->ToCreature() : nullptr;
    return creature && creature->IsAlive() && creature->IsInWorld() && creature->GetMap() == bot->GetMap() &&
        creature->IsInCombat() && !creature->IsInEvadeMode() && !creature->CanNotReachTarget() &&
        bot->IsValidAttackTarget(creature) && bot->IsWithinDistInMap(creature, sPlayerbotAIConfig.sightDistance) &&
        !TortoiseBots::i13::IsIgnored(bot, creature->GetGUID());
}

namespace
{
template<class Visit>
bool VisitPartyAttackers(Player* bot, Visit&& visit)
{
    for (Player* member : LiveGroupMembers(bot->GetGroup()))
    {
        if (!member->IsInWorld() || !member->IsAlive() || member->GetMap() != bot->GetMap())
            continue;
        for (Unit* enemy : member->getAttackers())
            if (enemy->GetVictim() == member && visit(enemy))
                return true;
        if (Pet* pet = member->GetPet(); pet && pet->IsAlive() && pet->IsInWorld() && pet->GetMap() == bot->GetMap())
            for (Unit* enemy : pet->getAttackers())
                if (enemy->GetVictim() == pet && visit(enemy))
                    return true;
    }
    return false;
}
}

bool HasLivePartyAttacker(Player* bot)
{
    return TortoiseBots::aoe::PlayerLedDungeon(bot) && VisitPartyAttackers(bot, [bot](Unit* enemy)
    {
        return LivePartyEnemy(bot, enemy) && !ai::AttackersValue::IgnoreTarget(enemy, bot);
    });
}

bool PartyRecoveryTargetAllowed(PlayerbotAI* botAi, ai::CcGuard& cc, Unit* enemy)
{
    Player* const bot = botAi->GetBot();
    if (!LivePartyEnemy(bot, enemy) || !cc.FightsGroup(enemy) ||
        ai::FindNonCcTargetStrategy::IsCrowdControlled(botAi, enemy) || cc.IsHeldCcMark(enemy) ||
        cc.GroupCastsCcAt(enemy) || ai::PossibleAttackTargetsValue::HasUnBreakableCC(enemy, bot) ||
        enemy->IsImmunedToDamage(SPELL_SCHOOL_MASK_ALL) || ai::AttackersValue::IgnoreTarget(enemy, bot) ||
        !ai::PossibleAttackTargetsValue::IsValid(enemy, bot, sPlayerbotAIConfig.sightDistance, false, false) ||
        ai::OpeningHoldFor(botAi, bot, enemy))
        return false;

    bool const ranged = botAi->IsRanged(bot) && !PlayerbotAI::IsTank(bot);
    if ((bot->IsWithinMeleeRange(enemy) || (ranged && bot->IsWithinDistInMap(enemy, botAi->GetRange("spell")))) &&
        bot->IsWithinLOSInMap(enemy, LINEOFSIGHT_ALL_CHECKS))
        return true;
    if (!botAi->CanMove() || botAi->HasStrategy("stay", BotState::BOT_STATE_COMBAT) ||
        ai::GroundFightHeld(botAi, enemy) || ai::PlayerChaseHeld(botAi, bot, enemy))
        return false;

    WorldPosition const end(enemy);
    auto const route = end.getPathStepFrom(WorldPosition(bot), bot);
    if (!end.isPathTo(route, bot->GetMeleeRange(enemy)))
        return false;
    std::vector<G3D::Vector3> points;
    points.reserve(route.size());
    for (WorldPosition const& step : route)
        points.push_back(step.GetVector3());
    return !ai::HealSightWalkWakes(botAi, bot, end, &points, true);
}

std::list<ObjectGuid> PartyRecoveryTargets(PlayerbotAI* botAi)
{
    std::list<ObjectGuid> candidates;
    ai::CcGuard cc(botAi);
    VisitPartyAttackers(botAi->GetBot(), [&](Unit* enemy)
    {
        if (PartyRecoveryTargetAllowed(botAi, cc, enemy))
            candidates.push_back(enemy->GetGUID());
        return false;
    });
    return candidates;
}

bool CastsAtParty(PlayerbotAI* ai, Unit* enemy)
{
    Player* const bot = ai->GetBot();
    if (!enemy || !enemy->IsAlive() || !enemy->IsInWorld() || enemy->GetMap() != bot->GetMap() ||
        !enemy->IsInCombat() || !bot->IsValidAttackTarget(enemy) || ai->AvoidsHeldTarget(enemy) ||
        TortoiseBots::i13::IsIgnored(bot, enemy->GetGUID()))
        return false;

    ai::CcGuard cc(ai);
    if (!cc.FightsGroup(enemy) || cc.IsHeldCcMark(enemy) || cc.GroupCastsCcAt(enemy) ||
        ai::FindNonCcTargetStrategy::IsCrowdControlled(ai, enemy))
        return false;

    for (CurrentSpellTypes slot : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL})
    {
        Spell const* cast = enemy->GetCurrentSpell(slot);
        if (!cast || !cast->m_spellInfo || (cast->getState() != SPELL_STATE_CHANNELING &&
            (cast->getState() != SPELL_STATE_PREPARING || (slot == CURRENT_GENERIC_SPELL && !cast->GetCastTime()))))
            continue;
        if (cast->m_spellInfo->IsPositive())
            return false;
        ObjectGuid const guid = cast->m_targets.GetUnitTargetGUID();
        if (Unit* target = guid.IsEmpty() ? nullptr : ai->GetUnit(guid))
            if (Player* member = target->GetCharmerOrOwnerPlayerOrPlayerItself();
                member && bot->GetGroup()->IsMember(member->GetGUID()))
                return true;
        // Enemy area casts such as Frostbolt Volley can have no unit target.
        return (guid.IsEmpty() || guid == enemy->GetGUID()) && cast->m_spellInfo->IsAffectingArea();
    }
    return false;
}

bool PlayerInterruptReady(Player* player, Unit* enemy)
{
    // Base spell IDs cover the class interrupts with a direct target.
    constexpr uint32 interrupts[] = {1766, 6552, 72, 2139, 15487, 8042};
    if (player->IsNonMeleeSpellCast(false))
        return false;
    for (uint32 id : interrupts)
    {
        if (!player->HasSpell(id) || !sServerFacade.IsSpellReady(player, id))
            continue;
        if (SpellInfo const* info = sSpellMgr->GetSpellInfo(id, DIFFICULTY_NONE))
        {
            Spell probe(player, info, TRIGGERED_NONE);
            probe.m_targets.SetUnitTarget(enemy);
            if (probe.CheckCast(true) == SPELL_CAST_OK)
                return true;
        }
    }
    return false;
}
}
