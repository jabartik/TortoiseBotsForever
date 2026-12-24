#pragma once

// Core glue for the odd-target rules (OddTargetPolicy.h): collects the facts from the live unit and the party's
// commands, feeds the attack watch from the damage hook, and answers the one "is this pick refused" question for the
// target paths. Kept out of the pure policy so tools/test_odd_target_policy.cpp can compile the rules standalone.

#include "playerbot/playerbot.h"
#include "playerbot/policy/combat/OddTargetPolicy.h"
#include "playerbot/policy/combat/AreaSpellSafetyPolicy.h"
#include "playerbot/strategy/actions/EnemyAreaSpell.h"
#include "playerbot/strategy/values/AttackersValue.h"
#include "playerbot/ServerFacade.h"
#include "host/TbGuidKey.h"
#include "runtime/BossPlanQuery.h"
#include "TbBotMgr.h"
#include "../../../../runtime/PlayerbotAIStorage.h"

#include <list>

namespace ai
{
namespace oddtarget
{
    inline std::uint64_t KeyOf(Unit* unit)
    {
        if (!unit)
            return 0;
        return TortoiseBots::guid::Key(unit->GetGUID()) ^
            (static_cast<std::uint64_t>(unit->GetInstanceId()) << 40);
    }

    inline PlayerbotAI* AiOf(Player* bot)
    {
        return bot ? PlayerbotAIStorage::Instance().GetAI(bot) : nullptr;
    }

    inline bool IsRealPlayer(Player* player)
    {
        return player && player->GetSession() && !player->GetSession()->IsBot();
    }

    inline bool InBotsParty(Player* bot, Player* player)
    {
        if (!bot || !player)
            return false;
        if (player == bot)
            return true;
        if (PlayerbotAI* ai = AiOf(bot))
            if (ai->GetMaster() == player)
                return true;
        Group* group = bot->GetGroup();
        return group && player->GetGroup() == group;
    }

    // Whether a real player of the bot's party attacks the unit now or has threat on it.
    inline bool RealPlayerAttacks(Player* bot, Unit* target)
    {
        if (!bot || !target)
            return false;
        if (Unit* victim = target->GetVictim())
        {
            Player* p = victim->GetCharmerOrOwnerPlayerOrPlayerItself();
            if (IsRealPlayer(p) && InBotsParty(bot, p))
                return true;
        }
        auto check = [&](Player* p)
        {
            return IsRealPlayer(p) && InBotsParty(bot, p) &&
                target->GetThreatManager().GetThreat(p) > 0.0f;
        };
        if (check(bot))
            return true;
        if (Group* group = bot->GetGroup())
            for (Group::MemberSlot const& slot : group->GetMemberSlots())
                if (Player* member = ObjectAccessor::FindPlayer(slot.guid))
                    if (check(member))
                        return true;
        if (PlayerbotAI* ai = AiOf(bot))
            if (check(ai->GetMaster()))
                return true;
        return false;
    }

    // Rule (a)/(b) facts for one candidate at this look. `explicitPlayerOrder` is set when the caller itself is a
    // player's direct attack order (AttackAction::Attack before the order is committed to the context).
    inline OddTargetFacts OddFactsOf(Unit* target, Player* bot, bool explicitPlayerOrder)
    {
        OddTargetFacts f;
        if (!target)
            return f;
        ObjectGuid const guid = target->GetGUID();
        f.alive = target->IsAlive();
        f.totem = target->IsTotem();
        f.trainingDummy = AttackersValue::IsTrainingDummyUnit(target);

        bool boss = false;
        bool immune = target->IsImmunedToDamage(SPELL_SCHOOL_MASK_ALL) || target->IsImmuneToAll();
        if (Creature* creature = target->ToCreature())
            boss = creature->IsDungeonBoss() || creature->isWorldBoss();
        f.bossImmunePhase = boss && immune;

        bool playerOrder = explicitPlayerOrder;
        bool runNamed = false;
        if (PlayerbotAI* ai = AiOf(bot))
        {
            if (AiObjectContext* context = ai->GetAiObjectContext())
            {
                ObjectGuid const explicitGuid = context->GetValue<ObjectGuid>("explicit attack target")->Get();
                ObjectGuid const automatedGuid = context->GetValue<ObjectGuid>("automated attack target")->Get();
                if (explicitGuid == guid)
                {
                    if (explicitGuid != automatedGuid)
                        playerOrder = true;
                    else
                        runNamed = true;
                }
                if (automatedGuid == guid)
                    runNamed = true;
            }
        }
        if (Group* group = bot ? bot->GetGroup() : nullptr)
        {
            for (uint8 icon = 0; icon < 8; ++icon)
                if (group->GetTargetIcon(icon) == guid)
                {
                    if (TortoiseBots::bossplan::IsRunMark(group, guid))
                        runNamed = true;
                    else
                        playerOrder = true;
                }
        }
        if (!playerOrder && RealPlayerAttacks(bot, target))
            playerOrder = true;
        f.playerOrdered = playerOrder;
        f.runNamed = runNamed;

        if (Unit* victim = target->GetVictim())
        {
            Player* p = victim->GetCharmerOrOwnerPlayerOrPlayerItself();
            if (p && InBotsParty(bot, p))
                f.attackedParty = true;
        }
        return f;
    }

    inline ProtectedTargetFacts ProtectedFactsOf(Unit* target, Player* bot, bool playerOrdered, std::uint64_t key)
    {
        ProtectedTargetFacts f;
        if (!target || !bot)
            return f;
        f.playerOrdered = playerOrdered;
        f.friendlyOrNeutral = target->GetReactionTo(bot) >= REP_NEUTRAL;
        f.questGiver = target->IsQuestGiver();
        Creature* creature = target->ToCreature();
        bool coreUnkillable = creature && creature->HasFlag(CREATURE_STATIC_FLAG_UNKILLABLE);
        f.cannotDie = coreUnkillable || OddTargets().ObservedImmortal(key);
        return f;
    }

    // The one question every target path asks: a protected unit is no bot's own pick, and a unit the watch dropped is
    // not picked again for 60 s. A player's explicit order (or attack/mark) passes both rules.
    inline bool BlocksPick(Unit* target, Player* bot, bool explicitPlayerOrder = false)
    {
        if (!target || !bot || !target->IsCreature() || !target->IsInWorld())
            return false;
        std::uint64_t const key = KeyOf(target);
        std::uint32_t const nowMs = WorldTimer::getMSTime();
        OddTargets().ObserveHealth(key, target->GetHealth(), nowMs);
        OddTargetFacts const base = OddFactsOf(target, bot, explicitPlayerOrder);
        ProtectedTargetFacts const protectedFacts = ProtectedFactsOf(target, bot, base.playerOrdered, key);
        if (ProtectedTargetNeverPicked(protectedFacts))
            return true;
        Creature* const creature = target->ToCreature();
        bool const lowHealth = creature &&
            (creature->GetHealth() <= 1 || creature->GetHealthPct() <= 1.0f);
        return OddTargets().Blocked(key, nowMs, base, lowHealth);
    }

    // Whether a threat-only area spell would touch a protected unit: reads the cached "possible targets no los" list
    // (every unfriendly unit within sight distance), so no extra grid search runs inside a cast decision.
    inline bool ProtectedUnitInArea(PlayerbotAI* ai, Player* bot, SpellInfo const* info, Unit* spellTarget)
    {
        if (!ai || !bot || !info || !spellTarget || !bot->IsInWorld())
            return false;
        bool atTarget = false;
        float radius = 0.0f, reach = 0.0f;
        if (!GuardedAreaOf(info, atTarget, radius, reach))
            return false;
        float x = 0.0f, y = 0.0f, z = 0.0f;
        if (atTarget)
        {
            if (!AreaSpellGroundPoint(ai, info, spellTarget, x, y, z))
            {
                x = spellTarget->GetPositionX();
                y = spellTarget->GetPositionY();
                z = spellTarget->GetPositionZ();
            }
        }
        else
        {
            x = bot->GetPositionX();
            y = bot->GetPositionY();
            z = bot->GetPositionZ();
        }
        AiObjectContext* context = ai->GetAiObjectContext();
        if (!context)
            return false;
        std::list<ObjectGuid> const& possible =
            context->GetValue<std::list<ObjectGuid>>("possible targets no los")->Get();
        for (ObjectGuid const& guid : possible)
        {
            Unit* unit = ai->GetUnit(guid);
            if (!unit || !unit->IsAlive() || unit == bot || !unit->IsCreature() ||
                unit->GetMapId() != bot->GetMapId())
                continue;
            Creature* creature = unit->ToCreature();
            bool const friendlyOrNeutral = unit->GetReactionTo(bot) >= REP_NEUTRAL;
            bool const questGiver = unit->IsQuestGiver();
            bool const cannotDie = creature->HasFlag(CREATURE_STATIC_FLAG_UNKILLABLE) ||
                OddTargets().ObservedImmortal(KeyOf(unit));
            if (!((friendlyOrNeutral && questGiver) || cannotDie))
                continue;
            if (!SpellHitsUnit(unit->GetExactDist2d(x, y), unit->GetPositionZ() - z, radius, unit->GetCombatReach()))
                continue;
            OddTargetFacts const base = OddFactsOf(unit, bot, false);
            if (!base.playerOrdered)
                return true;
        }
        return false;
    }

    // The damage hook: a bot or its pet/guardian hit a creature (the party attacked it in range), or a creature hit a
    // player/player pet (it attacked the party). Thread-safe through the watch.
    inline void NoteDamage(Unit* attacker, Unit* victim, std::uint32_t nowMs)
    {
        if (!attacker || !victim || attacker == victim || !OddTargets().Watching(nowMs))
            return;
        if (victim->IsCreature())
        {
            Player* const owner = attacker->IsPlayer()
                ? attacker->ToPlayer() : attacker->GetCharmerOrOwnerPlayerOrPlayerItself();
            if (owner && TortoiseBots::BotMgr::Instance().IsBot(owner->GetGUID()) &&
                attacker->IsWithinDistInMap(victim, sPlayerbotAIConfig.sightDistance))
                OddTargets().NoteBotAttack(KeyOf(victim), nowMs);
        }
        if (attacker->IsCreature() && !attacker->IsPlayer())
        {
            Unit* const owner = victim->IsPlayer() ? victim : victim->GetCharmerOrOwnerPlayerOrPlayerItself();
            if (owner && owner->IsPlayer())
                OddTargets().NotePartyAttack(KeyOf(attacker), nowMs);
        }
    }
}
}
