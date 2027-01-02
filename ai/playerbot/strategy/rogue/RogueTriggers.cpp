
#include "playerbot/playerbot.h"
#include "host/TbLiveKeys.h"
#include "RogueTriggers.h"
#include "RogueActions.h"
#include "playerbot/strategy/values/PossibleAttackTargetsValue.h"
#include "../../../runtime/policy/class/RogueThreatPolicy.h"
#include "../../../runtime/policy/class/RogueShankPolicy.h"

using namespace ai;

bool RiposteCastTrigger::IsActive()
{
	Unit* target = GetTarget();
	if (!target)
		return false;

	bool isMelee = true;
	if (target->IsPlayer())
	{
		isMelee = !ai->IsRanged((Player*)target);
	}

	return SpellCanBeCastedTrigger::IsActive() && isMelee;
}

bool ShadowOfDeathTrigger::IsActive()
{
	// Tortoise 52710 banks a share of damage dealt during the sigil, capped by
	// AP x CP/2, then detonates. Only spend the 60s cooldown and full CP bar
	// on a target durable enough to pay it back.
	if (!SpellCanBeCastedTrigger::IsActive())
		return false;

	if (AI_VALUE2(uint8, "combo", "current target") < 5)
		return false;

	return AI_VALUE2(uint8, "health", "current target") > 30;
}

bool MarkForDeathTrigger::IsActive()
{
	// Tortoise 52538: 3min party-support opener. Gate on a fresh, durable
	// target so the buff window covers a real fight, not a dying add.
	if (!SpellCanBeCastedTrigger::IsActive())
		return false;

	return AI_VALUE2(uint8, "health", "current target") > 50;
}

bool DeathMarkTrigger::IsActive()
{
	// The stored damage lands 6 s later: spend the 10 s cooldown and the full
	// combo bar only on a target that will still be there to take it. Same
	// gate as the Tortoise delayed-detonation finisher it replaces on Forever.
	if (!SpellCanBeCastedTrigger::IsActive())
		return false;

	if (AI_VALUE2(uint8, "combo", "current target") < 5)
		return false;

	return AI_VALUE2(uint8, "health", "current target") > 30;
}

bool SubtletySliceAndDiceTrigger::IsActive()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    Aura const* aura = target && RogueLevel60Pve(ai) ? ai->GetAura("slice and dice", bot, true) : nullptr;
    if (aura && target->IsAlive() && target->GetHealthPct() > 40.0f)
    {
        uint8 const combo = AI_VALUE2(uint8, "combo", "current target");
        if (!combo || combo > 3 || aura->GetDuration() < 0)
            return false;
        SpellInfo const* info = sSpellMgr->GetSpellInfo(AI_VALUE2(uint32, "spell id", "slice and dice"), DIFFICULTY_NONE);
        int32 const base = info ? info->GetDuration() : 0;
        int32 const duration = info ? base + (info->GetMaxDuration() - base) * combo / 5 : 0;
        return (aura->GetDuration() < 2000 || duration >= aura->GetMaxDuration() + 3000) &&
            ai->CanCastSpell("slice and dice", target, true, nullptr, true);
    }
    return target && target->IsAlive() && target->GetHealthPct() > 40.0f &&
        AI_VALUE2(uint8, "combo", "current target") <= 3 && SliceAndDiceTrigger::IsActive() &&
        ai->CanCastSpell("slice and dice", target, true, nullptr, true);
}

bool SubtletyGarroteTrigger::IsActive()
{
    Unit* target = GetTarget();
    return target && RogueLevel60Pve(ai) && !target->HasInArc(M_PI_F, bot) &&
        !ai->GetAura("garrote", target, true) && SpellCanBeCastedTrigger::IsActive();
}

bool SubtletyRuptureTrigger::IsActive()
{
    return RuptureTrigger::IsActive() && AI_VALUE2(float, "estimated lifetime", "current target") >= 8.0f;
}

bool SubtletyEviscerateTrigger::IsActive()
{
    return AI_VALUE2(uint8, "combo", "current target") >= 5 && SpellCanBeCastedTrigger::IsActive();
}

bool SubtletyBackstabTrigger::IsActive()
{
    return !ai->HasSpell("hemorrhage") && BackstabTrigger::IsActive();
}

bool SubtletySinisterStrikeTrigger::IsActive()
{
    if (!ai->HasSpell("hemorrhage") && ai->HasSpell("backstab"))
    {
        Unit* target = GetTarget();
        Item* weapon = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
        ItemTemplate const* proto = weapon ? weapon->GetTemplate() : nullptr;
        bool const dagger = proto && proto->GetClass() == ITEM_CLASS_WEAPON &&
            proto->GetSubClass() == ITEM_SUBCLASS_WEAPON_DAGGER;
        // Sinister Strike would spend the energy before Backstab could fire.
        if (RogueBackstabCastable(dagger, target && !target->HasInArc(M_PI_F, bot)))
            return false;
    }
    return SpellCanBeCastedTrigger::IsActive();
}

bool RogueShankTrigger::IsActive()
{
    // On by default; refreshed on `.reload config` through TbLiveKeys.
    if (!tbhost::livekeys::Get().rogueShank)
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return false;

    Item* offHand = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
    ItemTemplate const* offHandProto = offHand ? sObjectMgr->GetItemTemplate(offHand->GetEntry()) : nullptr;

    uint32 const spellId = AI_VALUE2(uint32, "spell id", "shank");

    TortoiseBots::RogueShankInputs in;
    in.toggleOn = true;
    in.inCombat = sServerFacade.IsInCombat(bot);
    in.stealthed = ai->HasAura("stealth", bot);
    in.hasLiveTarget = true;
    in.offHandWeapon = offHandProto && offHandProto->GetClass() == ITEM_CLASS_WEAPON;
    in.energy = AI_VALUE2(uint8, "energy", "self target");
    in.flashOfSteel = bot->HasSpell(1329284);
    in.knowsSpell = spellId != 0;
    in.spellReady = in.knowsSpell && sServerFacade.IsSpellReady(bot, spellId);
    in.targetInSpellRange = bot->IsWithinMeleeRange(target);

    if (!TortoiseBots::ShouldRogueShank(in))
        return false;

    // Catch the remaining cast blockers (cooldown, power, CC denial).
    return SpellCanBeCastedTrigger::IsActive();
}

bool AlmostDeadFinisherTrigger::IsActive()
{
    // Any banked combo point qualifies (donor: no CP gate); the target must
    // actually be nearly dead so healthy targets keep building to SnD/4CP.
    if (AI_VALUE2(uint8, "combo", "current target") < 1)
        return false;
    if (!sServerFacade.IsSpellReady(bot, 2098))
        return false;
    return AI_VALUE2(uint8, "health", "current target") <= 25;
}

bool ExposeArmorTrigger::IsActive()
{
    if (!NoDebuffAndComboPointsAvailableTrigger::IsActive())
        return false;

    // Donor: mod-playerbots ExposeArmorTrigger skips when sunder armor is on the
    // target. Our own Expose upkeep is unchanged (the base trigger above
    // already goes quiet while our Expose is up).
    // Not ai->HasAura(): its IsRealAura filter hides another caster's stackable
    // debuff on a hostile unit until max stacks, so a warrior's 1-4 stack
    // Sunder read as absent and Expose overwrote it. Check every Sunder Armor
    // spell id directly (any rank, any caster, any stack count).
    Unit* target = AI_VALUE(Unit*, "current target");
    if (target)
    {
        for (uint32 spellId : chat->SpellIds("sunder armor"))
        {
            if (target->HasAura(spellId))
                return false;
        }
    }

    return true;
}

bool MainHandWeaponNoEnchantTrigger::IsActive()
{
    if ((deadlyFallback && !RogueLevel60Pve(ai)) || !OrderedPoisonWord(ai, true).empty())
        return false;
    Item* weapon = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    if (!weapon || weapon->GetEnchantmentId(IMBUE_ENCHANTMENT_SLOT) ||
        (RogueLevel60Pve(ai) && weapon->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT)))
        return false;
    static const uint32 mhPoisons[] = { 6947, 6949, 6950, 8926, 8927, 8928, 21927, 2892, 2893, 8984, 8985, 20844, 22053, 22054, 10918, 10920, 10921, 10922, 22055, 3775, 3776, 5237, 6951, 9186 };
    return (!ai->PoolPoisonSupplies() || ai->PoolPoisonDue(weapon)) && HasUsablePoisonItem(ai, bot, mhPoisons);
}

bool OffHandWeaponNoEnchantTrigger::IsActive()
{
    if (!OrderedPoisonWord(ai, false).empty())
        return false;
    Item* weapon = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
    if (!weapon || weapon->GetEnchantmentId(IMBUE_ENCHANTMENT_SLOT) ||
        (RogueLevel60Pve(ai) && weapon->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT)))
        return false;

    static const uint32 ohPoisons[] = { 2892, 2893, 8984, 8985, 20844, 22053, 22054, 6947, 6949, 6950, 8926, 8927, 8928, 21927, 10918, 10920, 10921, 10922, 22055, 3775, 3776, 5237, 6951, 9186 };
    return (!ai->PoolPoisonSupplies() || ai->PoolPoisonDue(weapon)) && HasUsablePoisonItem(ai, bot, ohPoisons);
}

bool ChoicePoisonTrigger::IsActive()
{
    std::string const word = OrderedPoisonWord(ai, mainHand);
    if (word.empty())
        return false;
    Item* weapon = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, mainHand ? EQUIPMENT_SLOT_MAINHAND : EQUIPMENT_SLOT_OFFHAND);
    if (!weapon)
        return false;
    // Without the item (and without the item cheat) the current poison stays.
    if (!HasUsablePoisonItem(ai, bot, ChoicePoisonItemIds(word)))
        return false;
    if (ai->PoolPoisonSupplies())
        return ai->PoolPoisonDue(weapon);
    uint32 const current = weapon->GetEnchantmentId(IMBUE_ENCHANTMENT_SLOT);
    if (RogueLevel60Pve(ai))
        return !current && !weapon->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT);
    if (!current)
        return true;
    std::vector<uint32> const wanted = ChoicePoisonEnchantIds(word);
    return std::find(wanted.begin(), wanted.end(), current) == wanted.end();
}

bool SapCcMarkTrigger::IsActive()
{
    if (sServerFacade.IsInCombat(bot))
        return false;

    // Player switch: `.bot action sap off` adds "no sap" (on by default).
    if (ai->HasStrategy("no sap", BotState::BOT_STATE_NON_COMBAT))
        return false;

    const uint32 spellId = AI_VALUE2(uint32, "spell id", "sap");
    if (!spellId || !sServerFacade.IsSpellReady(bot, spellId))
        return false;

    // Only the assigned mark: no mark, "rti cc none" or a mark out of sight
    // or line of sight leaves this empty.
    Unit* target = AI_VALUE(Unit*, "rti cc target");
    if (!target || !target->IsCreature() || sServerFacade.IsInCombat(target))
        return false;

    // Vanilla Sap: humanoids only, never a mob already in combat.
    if (target->GetCreatureType() != CREATURE_TYPE_HUMANOID)
        return false;

    // Already held (our Sap, another rogue's, a Polymorph, a Shackle...).
    if (PossibleAttackTargetsValue::HasBreakableCC(target, bot) ||
        PossibleAttackTargetsValue::HasUnBreakableCC(target, bot) ||
        ai->HasAura("sap", target))
        return false;

    // The approach found no route clear of the pack (ReachSapAction): the tank pulls instead.
    if (TortoiseBots::SapSkipActive(
            static_cast<uint32>(AI_VALUE2(int32, "manual int", TortoiseBots::kSapSkipTargetKey)),
            target->GetGUID().GetCounter(),
            static_cast<uint32>(AI_VALUE2(int32, "manual int", TortoiseBots::kSapSkipUntilKey)),
            WorldTimer::getMSTime()))
        return false;

    return true;
}

bool BladeFlurryNearCcTrigger::IsActive()
{
    // Aura first: only a rogue with Blade Flurry up pays for the scan.
    if (!ai->HasAura("blade flurry", bot))
        return false;
    return BladeFlurryNearCc(ai, bot, CcBladeFlurryCancelRadius);
}

// Cheap gates first (toggle, map, group, tank): the threat value is only read
// once a grouped 5-man dungeon with a living tank in the fight is confirmed.
static bool BuildRogueDungeonThreatInputs(PlayerbotAI* ai, Player* bot, TortoiseBots::RogueThreatInputs& in)
{
    in.toggleOn = sPlayerbotAIConfig.rogueDungeonThreatDrops;
    if (!in.toggleOn)
        return false;

    Map* map = bot->GetMap();
    in.inFiveManDungeon = map && map->IsDungeon() && !map->IsRaid();
    if (!in.inFiveManDungeon)
        return false;

    in.grouped = bot->GetGroup() != nullptr;
    if (!in.grouped)
        return false;

    Unit* tank = ai->GetAiObjectContext()->GetValue<Unit*>("main tank")->Get();
    in.otherTankInFight = tank && tank != bot && tank->IsAlive() && sServerFacade.IsInCombat(tank);
    if (!in.otherTankInFight)
        return false;

    // The tank must hold the mob: the threat value reads 100 for an in-combat
    // mob the tank has no threat on, so a loose add would look critical.
    Unit* target = ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target)
        return false;
    in.tankHoldsMob = target->GetVictim() == tank ||
        ai->GetAiObjectContext()->GetValue<float>("tank threat", "current target")->Get() > 0.0f;
    return in.tankHoldsMob;
}

bool RogueDungeonFeintTrigger::IsActive()
{
    if (!sPlayerbotAIConfig.rogueDungeonThreatDrops || !ai->HasSpell("feint"))
        return false;

    TortoiseBots::RogueThreatInputs in;
    if (!BuildRogueDungeonThreatInputs(ai, bot, in))
        return false;

    in.mediumThreat = MediumThreatTrigger::IsActive();
    return TortoiseBots::ShouldRogueDungeonFeint(in);
}

bool RogueDungeonVanishTrigger::IsActive()
{
    if (!sPlayerbotAIConfig.rogueDungeonThreatDrops || !ai->HasSpell("vanish"))
        return false;

    TortoiseBots::RogueThreatInputs in;
    if (!BuildRogueDungeonThreatInputs(ai, bot, in))
        return false;

    in.highThreat = HighThreatTrigger::IsActive();
    if (!in.highThreat)
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    Unit* victim = target ? target->GetVictim() : nullptr;
    in.victimIsTankOrRogue = victim && (victim == bot || victim == AI_VALUE(Unit*, "main tank"));
    return TortoiseBots::ShouldRogueDungeonVanish(in);
}

bool RogueRaidVanishTrigger::IsActive()
{
    if (!HighThreatTrigger::IsActive())
        return false;
    return AI_VALUE2(float, "tank threat", "current target") > 0.0f;
}
