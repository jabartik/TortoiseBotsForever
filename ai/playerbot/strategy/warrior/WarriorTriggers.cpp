
#include "playerbot/playerbot.h"
#include "playerbot/GroupMembers.h"
#include "WarriorTriggers.h"
#include "WarriorActions.h"
#include "playerbot/strategy/actions/PatchwerkSoakerActions.h"

using namespace ai;

bool SweepingStrikesNearCcTrigger::IsActive()
{
    // Aura first: only a warrior with Sweeping Strikes up pays for the scan.
    if (!ai->HasAura("sweeping strikes", bot))
        return false;
    return SweepingStrikesNearCc(ai, bot, CcSweepingStrikesRadius);
}

bool SlamTrigger::IsActive()
{
    uint32 const slamId = AI_VALUE2(uint32, "spell id", "slam");
    SpellInfo const* slam = slamId ? sSpellMgr->GetSpellInfo(slamId, DIFFICULTY_NONE) : nullptr;
    if (!slam)
        return false;

    int32 castTime = int32(slam->CalcCastTime());
    bot->ModSpellCastTime(slam, castTime);

    uint32 const strikeId = AI_VALUE2(uint32, "spell id", "mortal strike");
    SpellInfo const* strike = strikeId ? sSpellMgr->GetSpellInfo(strikeId, DIFFICULTY_NONE) : nullptr;
    uint32 const strikeLeftMs = strike ? uint32(bot->GetSpellHistory()->GetRemainingCooldown(strike).count()) : 0;

    // Before the cast check: that one stops a free bot that is still walking.
    bool const moving = bot->m_movementInfo.HasMovementFlag(MOVEMENTFLAG_MASK_MOVING) || !bot->movespline->Finalized();
    if (!ShouldSlam(moving, AI_VALUE2(uint8, "health", "current target"), strike != nullptr, strikeLeftMs,
            std::max(uint32(std::max(castTime, 0)), slam->StartRecoveryTime), AI_VALUE2(uint8, "rage", "self target")))
        return false;

    return SpellCanBeCastedTrigger::IsActive();
}

bool BattleStanceTrigger::IsActive()
{
    return !ai->IsTank(bot) && BuffTrigger::IsActive();
}

bool DefensiveStanceTrigger::IsActive()
{
    return ai->IsTank(bot) && BuffTrigger::IsActive();
}

bool BerserkerStanceTrigger::IsActive()
{
    return !ai->IsTank(bot) && BuffTrigger::IsActive();
}

namespace
{
    bool InFiveManParty(Player* bot)
    {
        Group* const group = bot->GetGroup();
        return group && !group->isRaidGroup() && !bot->InBattleground() && !(bot->GetMap() && bot->GetMap()->IsRaid());
    }

    bool HasOtherTank(PlayerbotAI* ai, Player* bot)
    {
        Group* const group = bot->GetGroup();
        if (!group)
            return false;
        for (Player* member : LiveGroupMembers(group))
        {
            if (member && member != bot && member->IsAlive() && member->GetMapId() == bot->GetMapId() && ai->IsTank(member))
                return true;
        }
        return false;
    }
}

bool ThunderClapTrigger::IsActive()
{
    return ThunderClapStanceAvailable(ai->HasAura("battle stance", bot), ai->HasAura("defensive stance", bot)) &&
        DebuffTrigger::IsActive();
}

bool ThunderClapSnareTrigger::IsActive()
{
    return ThunderClapStanceAvailable(ai->HasAura("battle stance", bot), ai->HasAura("defensive stance", bot)) &&
        SnareTargetTrigger::IsActive();
}

bool ThunderClapOnPackTrigger::IsActive()
{
    uint32 enemies = 0;
    uint32 onMe = 0;
    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "attackers"))
    {
        Unit* const enemy = ai->GetUnit(guid);
        if (enemy && enemy->IsAlive() && bot->GetDistance(enemy) <= WARRIOR_THUNDER_CLAP_RADIUS_YD)
        {
            ++enemies;
            if (enemy->GetVictim() == bot)
                ++onMe;
        }
    }
    return ShouldThunderClapPack(enemies, onMe, InFiveManParty(bot), HasOtherTank(ai, bot)) &&
        SpellCanBeCastedTrigger::IsActive();
}

bool UrgentShieldBlockTrigger::IsActive()
{
    uint32 meleeAttackers = 0;
    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "attackers"))
    {
        Unit* const enemy = ai->GetUnit(guid);
        if (enemy && enemy->IsAlive() && enemy->GetVictim() == bot && bot->IsWithinMeleeRange(enemy))
            ++meleeAttackers;
    }
    return ShouldShieldBlockFirst(meleeAttackers, AI_VALUE2(uint8, "health", "self target"), InFiveManParty(bot)) &&
        BuffTrigger::IsActive();
}

bool ShieldBlockTrigger::IsActive()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    return target && target->IsAlive() && target->GetVictim() == bot &&
        sServerFacade.IsHostileTo(bot, target) && bot->IsWithinMeleeRange(target) &&
        BuffTrigger::IsActive();
}


bool BloodrageBuffTrigger::IsActive()
{
    if (ai::BuffTriggerMountGated(bot, ai))
        return false;
    if (!ai->HasSpell("bloodrage"))
        return false;

    uint32 spellId = AI_VALUE2(uint32, "spell id", "bloodrage");
    bool spellReady = spellId && sServerFacade.IsSpellReady(bot, spellId);

    return ShouldBloodrage(
        spellReady,
        sServerFacade.IsInCombat(bot),
        AI_VALUE2(uint8, "health", "self target"),
        AI_VALUE2(uint8, "rage", "self target"));
}

void SunderArmorDebuffTrigger::AnnounceFullStack(Unit* target)
{
    if (!sPlayerbotAIConfig.announceSunderStacks || announcedTarget == target->GetGUID())
        return;

    Creature* creature = target->IsCreature() ? static_cast<Creature*>(target) : nullptr;
    if (!creature || !creature->IsElite())
        return;

    announcedTarget = target->GetGUID();

    Group* group = bot->GetGroup();
    if (!group || ai->GetPlayersInGroup().empty())
        return;

    // One voice per target: of the warrior bots fighting it, the lowest guid speaks.
    for (Player* member : LiveGroupMembers(group))
    {
        if (member && member != bot && member->GetClass() == CLASS_WARRIOR && member->GetVictim() == target &&
            member->GetGUID().GetCounter() < bot->GetGUID().GetCounter() && PlayerbotAIStorage::Instance().GetAI(member))
            return;
    }

    std::string const msg = "5 Sunders on " + std::string(creature->GetName());
    if (group->isRaidGroup())
        ai->SayToRaid(msg);
    else
        ai->SayToParty(msg);
}

bool SunderArmorDebuffTrigger::IsActive()
{
    if (!ai->HasSpell("sunder armor"))
        return false;

    Unit* target = GetTarget();
    if (!target)
        return false;

    // Sunder still builds threat at five stacks: an assigned Patchwerk tank
    // needs it as filler while its stronger threat builders are unavailable.
    if (PatchwerkThreatTank(ai, target))
        return true;

    // Stop at a full 5-stack, but re-arm to refresh an expiring stack
    // (donor refreshes at <=6s remaining): without this the 5-stack falls
    // off completely before the trigger fires again.
    if (Aura* aura = ai->GetAura("sunder armor", target))
    {
        if (aura->GetStackAmount() >= 5)
        {
            AnnounceFullStack(target);
            return aura->GetDuration() <= 6000;
        }
        return true;
    }

    if (ai->IsTank(bot) && !target->IsPlayer())
        return true;

    return !ai->HasAura("sunder armor", target, true) && !HasMaxDebuffs();
}

bool PatchwerkShieldSlamTrigger::IsActive()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    return PatchwerkThreatTank(ai, target) && ai->CanCastSpell("shield slam", target);
}

bool VictoryRushTrigger::IsActive()
{
    // The usable window a killing blow opens for Victory Rush: the spell itself
    // refuses the cast without this aura, so the id is its readiness signal.
    // Cheap state first: without the window the cast probe below can never pass
    // and only notes a failure every tick.
    uint32 const VICTORY_RUSH_WINDOW = 402975;
    if (!ai->HasAura(VICTORY_RUSH_WINDOW, bot))
        return false;

    if (!SpellCanBeCastedTrigger::IsActive())
        return false;

    Unit* target = GetTarget();
    return target && bot->IsWithinMeleeRange(target);
}

bool SpearingStrikeTrigger::HasFuryWindow()
{
    Unit* target = GetTarget();
    if (bot->GetLevel() != 60 || ai->IsTank(bot) || !ai->HasSpell("spearing strike") ||
        !target || target->GetHealthPct() <= 20.0f || !bot->IsWithinMeleeRange(target))
        return false;
    for (char const* strike : {"bloodthirst", "whirlwind"})
    {
        uint32 const id = AI_VALUE2(uint32, "spell id", strike);
        SpellInfo const* info = id ? sSpellMgr->GetSpellInfo(id, DIFFICULTY_NONE) : nullptr;
        if (info && bot->GetSpellHistory()->GetRemainingCooldown(info).count() < 1500)
            return false;
    }
    return true;
}

bool FuryHeroicStrikeTrigger::IsActive()
{
    return (ai->IsTank(bot) || ShouldHeroicStrikeForFury(bot->GetLevel(), AI_VALUE2(uint8, "rage", "self target")))
        && HeroicStrikeTrigger::IsActive();
}

bool DeathWishTrigger::IsActive()
{
    if (ai->IsTank(bot) || AI_VALUE2(bool, "trigger active", "healer low mana"))
        return false;
    return BoostTrigger::IsActive() && ai->CanCastSpell(spell, bot, 0, nullptr, true);
}

bool RecklessnessTrigger::IsActive()
{
    uint32 dw = AI_VALUE2(uint32, "spell id", "death wish");
    uint32 reck = AI_VALUE2(uint32, "spell id", "recklessness");
    SpellInfo const* dwInfo = dw ? sSpellMgr->GetSpellInfo(dw, DIFFICULTY_NONE) : nullptr;
    SpellInfo const* reckInfo = reck ? sSpellMgr->GetSpellInfo(reck, DIFFICULTY_NONE) : nullptr;
    bool shared = dwInfo && reckInfo && dwInfo->GetCategory() && dwInfo->GetCategory() == reckInfo->GetCategory();
    return !(shared && dw != 0) && BoostTrigger::IsActive();
}

bool RecklessnessTrigger::IsBonusTarget(Unit* target) const
{
    // Recklessness increases damage taken, so the boss alone should not prompt a tank to use it.
    return !ai->IsTank(bot) && BoostTrigger::IsBonusTarget(target);
}

bool FuryDeathWishTrigger::IsBonusTarget(Unit* target) const
{
    return target != nullptr;
}
