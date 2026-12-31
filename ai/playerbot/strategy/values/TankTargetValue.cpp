
#include "playerbot/playerbot.h"
#include "TankTargetValue.h"
#include "playerbot/strategy/actions/FankrissTankActions.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "playerbot/strategy/actions/ReachTargetActions.h"
#include "playerbot/strategy/generic/CombatStrategy.h"
#include "playerbot/FightTetherGlue.h"
#include "playerbot/LedgeHoldGlue.h"
#include "playerbot/policy/combat/StandPullLeashPolicy.h"
#include "host/TbLiveKeys.h"
#include "host/run/TbRunPlan.h"   // StandLeashOfMember, RunClockOfMember
#include "runtime/BossPlanQuery.h"   // IsRunMark
#include "playerbot/BossPlanTarget.h"   // DamageDealerRefusal
#include "playerbot/strategy/actions/PatchwerkSoakerActions.h"
#include "playerbot/policy/combat/AttackerOfNonTankPolicy.h"
#include "playerbot/policy/combat/RangedApproachPolicy.h"
#include "playerbot/policy/combat/TankPlayerPullPolicy.h"
#include "PossibleAttackTargetsValue.h"
#include "AttackersValue.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/CharmYieldPolicy.h"
#include "playerbot/FourHorsemenRotationPolicy.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/MainTankPolicy.h"
#include "host/TbGuidKey.h"
#include "playerbot/BossTacticsMgr.h"
#include "playerbot/DungeonPlanMgr.h"
#include "host/run/TbRunTuning.h"   // TankHoldsKillFirstBossOn
#include "TargetChangeNote.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Pet.h"
#include "Spell.h"
#include "SpellHistory.h"
#include "playerbot/strategy/actions/BossTacticsActions.h"
#include "playerbot/strategy/actions/GenericSpellActions.h"   // SpellInCastReach
#include "../../../../runtime/PlayerbotAIStorage.h"
#include "../../../../runtime/CommandedGroupQuery.h"

using namespace ai;

namespace
{
    TankTargetValue* TankRescueValue(PlayerbotAI* ai)
    {
        Map* const map = ai->GetBot()->GetMap();
        return map && map->IsNonRaidDungeon()
            ? dynamic_cast<TankTargetValue*>(ai->GetAiObjectContext()->GetValue<Unit*>("tank target")) : nullptr;
    }

    // Raid Main Tank: the group keeps it as MEMBER_FLAG_MAINTANK on the holder's member slot
    // (SetGroupMemberFlag moves it off the previous holder), so the bot is the explicit main
    // tank when the flagged slot is its own.
    bool IsExplicitMainTank(Player* bot)
    {
        Group* group = bot ? bot->GetGroup() : nullptr;
        if (!group)
            return false;
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (slot.flags & MEMBER_FLAG_MAINTANK)
                return slot.guid == bot->GetGUID();
        return false;
    }

    // Living tanks on the bot's map (donor GetGroupTankNum): decides whether
    // the explicit-MT pin applies. Ungrouped: this bot alone when a tank.
    unsigned GroupTankCount(PlayerbotAI* ai, Player* bot)
    {
        if (!bot || !ai->IsTank(bot))
            return 0;
        Group* group = bot->GetGroup();
        if (!group)
            return 1;
        unsigned count = 0;
        for (Player* member : LiveGroupMembers(group))
        {
            if (member && member->IsAlive() && member->IsInWorld() &&
                member->GetMapId() == bot->GetMapId() && ai->IsTank(member))
                ++count;
        }
        return count;
    }

    // Four Horsemen mark rotation: a rotating tank keeps the horseman at
    // its new corner the same way DPS does, or "tank assist" (via the tank
    // target) pulls it back to the group tank's horseman every tick while
    // the move walks it the other way. Same stored choice, same lapse
    // rules, shared helper; a stay order stands the override down.
    Unit* FourHorsemenRotationTarget(PlayerbotAI* ai, Player* bot)
    {
        if (bot->GetMapId() != 533)
            return nullptr;
        AiObjectContext* context = ai->GetAiObjectContext();
        const int fromIdx = context->GetValue<int32>("manual int", kFourHorsemenFromKey)->Get() - 1;
        const int toIdx = context->GetValue<int32>("manual int", kFourHorsemenToKey)->Get() - 1;
        auto getStacks = [&](uint32 markSpell) -> uint32
        {
            Aura* aura = ai->GetAura(markSpell, bot);
            return aura ? aura->GetStackAmount() : 0;
        };
        auto findHorseman = [&](int idx) -> Unit*
        {
            for (ObjectGuid const& guid : context->GetValue<std::list<ObjectGuid>>("attackers")->Get())
            {
                Unit* unit = ai->GetUnit(guid);
                if (unit && unit->IsAlive() && unit->GetEntry() == kFourHorsemenEntries[idx])
                    return unit;
            }
            return nullptr;
        };
        return FourHorsemenRotationTargetRaw<Unit>(fromIdx, toIdx, getStacks, findHorseman,
            ai->HasStrategy("stay", BotState::BOT_STATE_COMBAT));
    }

    // A loose add a tank_hold row lists (its own entry is the caster of a listed avoid_cast blast,
    // docs/play/boss-tactics.md) and that is on a non-tank player: the tank takes it before the nearest add. A ZG Mad
    // Voidwalker held by a non-tank channels, then shocks the whole raid (15 yd, ~1000-1200 shadow) once its target
    // walks away; a tank on it stops both. The preference is part of the boss tactics tactic, so it is armed only
    // while the bot runs "boss tactics" in combat: without it a comparison is exactly as on 5ef9e9771 (nearest loose
    // add first).
    bool IsTankHoldPickup(PlayerbotAI* ai, Unit* unit)
    {
        if (!unit || !ai->HasStrategy("boss tactics", BotState::BOT_STATE_COMBAT))
            return false;
        const std::vector<BossTacticRow>* rows = GetBossTactics().Rows(unit->GetMapId(), unit->GetEntry());
        if (!rows)
            return false;
        bool listed = false;
        for (const BossTacticRow& row : *rows)
        {
            if (row.kind == BossTacticKind::TankHold)
            {
                listed = true;
                break;
            }
        }
        if (!listed)
            return false;
        Player* victimPlayer = unit->GetVictim() ? dynamic_cast<Player*>(unit->GetVictim()) : nullptr;
        return victimPlayer && !ai->IsTank(victimPlayer);
    }

    // #846: a loose add whose victim is a live group member other than the tank (the tank's own mobs are not loose): the
    // mob landed on somebody the tank has to protect. The healer's mob ranks first (TankLooseAddVictimRank).
    int LooseAddVictimRank(PlayerbotAI* ai, Player* bot, Unit* unit)
    {
        Player* victim = unit ? dynamic_cast<Player*>(unit->GetVictim()) : nullptr;
        if (!victim || victim == bot || !victim->IsAlive() || !victim->IsInWorld() ||
            victim->GetMapId() != bot->GetMapId() || victim->GetGroup() != bot->GetGroup())
            return 0;
        if (ai->IsTank(victim))
            return 0;
        return ai::TankLooseAddVictimRank(true, PlayerbotAI::IsHeal(victim, true));
    }

    // Whether the mark's own entry is listed by a tank_hold row: it is then the loose caster the row covers.
    bool MarkHasTankHoldRow(Unit* mark)
    {
        const std::vector<BossTacticRow>* rows = GetBossTactics().Rows(mark->GetMapId(), mark->GetEntry());
        if (!rows)
            return false;
        for (const BossTacticRow& row : *rows)
        {
            if (row.kind == BossTacticKind::TankHold)
                return true;
        }
        return false;
    }

    // Whether a tank_hold pickup stands nearer to this bot than `mark`: the mark then yields, so the tank takes the
    // loose add the row covers (the tournament's loose bucket ranks pickups first) instead of walking to the skull.
    bool MarkYieldsToNearerPickup(PlayerbotAI* ai, Player* bot, Unit* mark)
    {
        if (!MarkHasTankHoldRow(mark))
            return false;
        const std::list<ObjectGuid> candidates =
            ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible attack targets")->Get();
        bool hasPickup = false;
        float nearestPickup = 0.0f;
        for (ObjectGuid const& guid : candidates)
        {
            Unit* unit = ai->GetUnit(guid);
            if (!unit || unit == mark || !IsTankHoldPickup(ai, unit))
                continue;
            float const distance = bot->GetDistance(unit);
            if (!hasPickup || distance < nearestPickup)
            {
                hasPickup = true;
                nearestPickup = distance;
            }
        }
        return !TankTakesMark(true, hasPickup, nearestPickup, bot->GetDistance(mark));
    }

    bool BossIsFirst(Player* bot, Unit* unit)
    {
        const std::vector<BossTacticRow>* rows = GetBossTactics().Rows(unit->GetMapId(), unit->GetEntry());
        if (!rows)
            return false;
        int first = 256;
        int own = 256;
        for (const BossTacticRow& row : *rows)
        {
            if (row.kind != BossTacticKind::KillFirst || !RowGateOpen(row, sPlayerbotAIConfig.dungeonRunAuraTactics,
                    int(unit->GetHealthPct()), row.botAura && bot->HasAura(row.botAura)))
                continue;
            first = std::min(first, int(row.priority));
            if (TacticSubjectEntry(row) == unit->GetEntry())
                own = std::min(own, int(row.priority));
        }
        return HeldBossIsFirst(own, first);
    }
} // namespace

Unit* ai::PlayerKillFirstBoss(PlayerbotAI* ai, Player* bot)
{
    Map const* const map = bot->FindMap();
    Group* const group = bot->GetGroup();
    if (!map || !map->IsNonRaidDungeon() || !group || group->GetMembersCount() > 5)
        return nullptr;
    Player* const leader = PlayerDungeonRealPlayer(ai, bot, true);
    if (!leader || !leader->IsAlive() || !leader->IsInCombat() ||
        !TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot).IsEmpty())
        return nullptr;
    Unit* boss = nullptr;
    for (auto const slot : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL, CURRENT_AUTOREPEAT_SPELL})
        if (Spell* const spell = leader->GetCurrentSpell(slot); spell && !spell->m_spellInfo->IsPositive())
        {
            boss = ai->GetUnit(spell->m_targets.GetUnitTargetGUID());
            if (boss)
                break;
        }
    if (!boss)
        boss = leader->GetVictim();
    if (!boss)
    {
        boss = ai->GetUnit(leader->GetTarget());
        if (!boss || !boss->IsCreature() || !leader->IsValidAttackTarget(boss))
            return nullptr;
    }
    return boss && boss->IsAlive() && boss->IsInMap(bot) && boss->IsInCombat() && boss->IsInCombatWith(leader) &&
        !boss->IsImmunedToDamage(SPELL_SCHOOL_MASK_ALL) &&
        DungeonPlanSnapshot()->IsBossEntry(boss->GetMapId(), boss->GetEntry(), /*requiresKillOrder=*/true) &&
        BossIsFirst(bot, boss) &&
        PossibleAttackTargetsValue::IsValid(boss, bot) ? boss : nullptr;
}

Unit* ai::HeldKillFirstBoss(PlayerbotAI* ai, Player* bot, Unit** blockedPlayerBoss)
{
    Map* const map = bot ? bot->GetMap() : nullptr;
    if (!ai || !map || !map->IsNonRaidDungeon() || !ai->IsTank(bot))
        return nullptr;
    if (TortoiseBots::BotCommands::BotLedRunLead(bot).IsEmpty())
    {
        if (Unit* const boss = PlayerKillFirstBoss(ai, bot))
        {
            if (boss->GetVictim() == bot || bot->IsWithinMeleeRange(boss) ||
                (!GroundReachHeld(ai, boss) && !GroundFightHeld(ai, boss)))
                return boss;
            if (blockedPlayerBoss)
                *blockedPlayerBoss = boss;
        }
        return nullptr;
    }
    if (!TortoiseBots::run::tuning::TankHoldsKillFirstBossOn())
        return nullptr;

    auto const plans = DungeonPlanSnapshot();
    for (Unit* unit : bot->getAttackers())
        if (unit && unit->IsAlive() && unit->GetVictim() == bot && !unit->IsImmunedToDamage(SPELL_SCHOOL_MASK_ALL) &&
            plans->IsBossEntry(unit->GetMapId(), unit->GetEntry()) && BossIsFirst(bot, unit))
            return unit;
    return nullptr;
}

bool ai::HeldBossLetsTankTake(PlayerbotAI* ai, Player* bot, Unit* boss, Unit* foe)
{
    if (!boss || !foe)
        return true;

    HeldBossFoeFacts facts;
    facts.bossOnTank = true;
    facts.isBoss = foe == boss;
    Unit* const victim = foe->GetVictim();
    Player* const member = victim ? victim->ToPlayer() : nullptr;
    facts.victimMember = member && (member == bot || (bot->GetGroup() && member->GetGroup() == bot->GetGroup()));
    if (TortoiseBots::BotCommands::BotLedRunLead(bot).IsEmpty())
        return facts.isBoss || PlayerChaseMarked(bot, foe) || StandPullPlayerOrdered(ai, foe) ||
            (facts.victimMember && member->IsAlive() && PlayerbotAI::IsHeal(member, true) &&
                foe->IsWithinMeleeRange(member));
    facts.tankHoldRow = MarkHasTankHoldRow(foe);
    if (facts.victimMember)
    {
        facts.inVictimMelee = foe->IsWithinMeleeRange(member);
    }
    return HeldBossTankMayTake(facts);
}

bool ai::PlayerOpeningYieldsToHealer(PlayerbotAI* ai, Unit* opened, Unit* candidate)
{
    Player* const bot = ai->GetBot();
    return PlayerOpeningYieldsToHealer(LooseAddVictimRank(ai, bot, opened), LooseAddVictimRank(ai, bot, candidate));
}

// mod-playerbots FindTankTargetSmartStrategy (a63c6b67, refined by 0a76fc1d):
// bucket attackers by GetIntervalLevel instead of a flat lowest-threat
// tournament. Loose mobs (nothing held) come first so adds get picked up;
// held mobs rank by melee reach, then lowest threat, so the tank finishes
// what it holds instead of ping-ponging. CC skips stay.
class FindTankTargetSmartStrategy : public FindNonCcTargetStrategy
{
public:
    FindTankTargetSmartStrategy(PlayerbotAI* ai, Unit* heldBoss = nullptr, Unit* opening = nullptr,
        std::vector<ObjectGuid> const* refused = nullptr, Unit* blockedBoss = nullptr)
        : FindNonCcTargetStrategy(ai), heldBoss(heldBoss), opening(opening), refused(refused), blockedBoss(blockedBoss) {}

public:
    virtual void CheckAttacker(Unit* attacker, ThreatManager* /*threatManager*/) override
    {
        Player* bot = ai->GetBot();
        AiObjectContext* context = ai->GetAiObjectContext();

        if (!attacker || attacker == blockedBoss || !attacker->IsAlive())
            return;

        if (refused && std::find(refused->begin(), refused->end(), attacker->GetGUID()) != refused->end())
            return;

        if (opening && (!PlayerOpeningYieldsToHealer(ai, opening, attacker) ||
            attacker->IsImmunedToDamage(SPELL_SCHOOL_MASK_ALL) || AttackersValue::IsKeepoutSetAside(attacker, bot)))
            return;

        // The tank keeps the boss's place while a possessed party member is being broken free: the damage dealers
        // take the member with single-target damage.
        if (AttackersValue::CharmedAllyDamageBreakCharmed(attacker, bot))
            return;

        if (IsCcTarget(attacker) || SkipsCrowdControlledTarget(ai, attacker)) return;

        // With a kill-first boss on him the tank takes only what HeldBossLetsTankTake lets him.
        if (heldBoss && !::ai::HeldBossLetsTankTake(ai, bot, heldBoss, attacker)) return;

        // #947 (liquid r3): a runner the reach action would stop at a damaging liquid's edge is no pick (ai::RunnerNotPicked): the tank
        // would attack, stop, drop and pick it again every tick, and build no threat on its other mobs meanwhile.
        if (::ai::RunnerNotPicked(ai, bot, attacker)) return;

        // The tank's pick skips a subject a ranged_only row holds above it (the adds are its fight until it lands).
        if (IsRangedOnlyHeld(ai, ai->GetBot(), attacker)) return;

        if (!PossibleAttackTargetsValue::IsValid(attacker, bot))
        {
            std::list<ObjectGuid> attackers = AI_VALUE(std::list<ObjectGuid>, "possible attack targets");
            if (std::find(attackers.begin(), attackers.end(), attacker->GetGUID()) == attackers.end())
                return;
        }

        if (!result || IsBetter(attacker, result))
            result = attacker;
    }

    bool IsBetter(Unit* newUnit, Unit* oldUnit)
    {
        Player* bot = ai->GetBot();
        // The third off-tank keeps the seek_aura source it drags: the source follows it to the spot, and a loose add
        // switching the tank off would leave the Son on the healer (M3).
        if (oldUnit && ::ai::IsSeekSourceForTankPickup(ai, bot, oldUnit))
            return false;
        // AiPlayerbot.DungeonRunTankPostKeepsUnit: a latched `tank_post` keeps its unit, even when the raid tank order
        // moved the post's row to another slot index (its record still names the unit it arrived on), and no other
        // loose add pulls the tank off it. Neither candidate latched: the ranking below is unchanged.
        std::uint64_t const oldGuid = oldUnit ? TortoiseBots::guid::Key(oldUnit->GetGUID()) : 0;
        // The record's lock is taken only with the key on: off, the pick is the pre-key comparison.
        std::uint64_t const postLatched =
            sPlayerbotAIConfig.dungeonRunTankPostKeepsUnit ? ::ai::TankPostLatchedUnit(bot) : 0;
        int const postPick = ::ai::TankPostUnitPick(sPlayerbotAIConfig.dungeonRunTankPostKeepsUnit, postLatched,
            TortoiseBots::guid::Key(newUnit->GetGUID()), oldGuid);
        if (postPick > 0)
            return true;
        if (postPick < 0)
            return false;
        // A loose add a tank_hold row lists, on a non-tank, outranks the explicit main tank's stickiness below (a ZG
        // Mad Voidwalker shocks the raid while a non-tank holds it): only when exactly one of the two candidates is
        // such a pickup, so a tank holding its pickup keeps it. Without the row or the strategy both are false and the
        // order below is the pre-row one (5ef9e9771).
        bool const newPickup = IsTankHoldPickup(ai, newUnit);
        bool const oldPickup = IsTankHoldPickup(ai, oldUnit);
        if (newPickup != oldPickup)
            return newPickup;

        // Explicit main tank with an off-tank beside it holds the skull-side
        // mob it has (donor TankTargetValue.cpp:76-83): current first, every
        // other candidate after, so loose adds never pull it off. Explicit-
        // only — without the raid Main Tank flag the tournament below runs
        // unchanged, and off-tanks always peel (OffTankPeelsToAdds).
        if (MainTankSticksToCurrent(IsExplicitMainTank(bot), GroupTankCount(ai, bot)))
        {
            Unit* current = ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
            if (oldUnit == current)
                return false;
            if (newUnit == current)
                return true;
        }

        float newThreat = sServerFacade.GetThreatManager(newUnit).GetThreat(bot);
        float oldThreat = sServerFacade.GetThreatManager(oldUnit).GetThreat(bot);
        if (GetIntervalLevel(newUnit) != GetIntervalLevel(oldUnit))
            return GetIntervalLevel(newUnit) > GetIntervalLevel(oldUnit);

        // Loose adds: a mob on a non-tank party member first (the healer's before a damage bot's), nearest within a
        // rank, so the tank picks up the add that is hurting the party before the next idle mob (a tank_hold pickup
        // was already decided above).
        if (GetIntervalLevel(newUnit) == 2)
        {
            return ai::TankLooseAddBetter(LooseAddVictimRank(ai, bot, newUnit), bot->GetDistance(newUnit),
                LooseAddVictimRank(ai, bot, oldUnit), bot->GetDistance(oldUnit));
        }

        // Among mobs the tank already holds, stay on the current one; lowest
        // threat only orders the others, so two held mobs never ping-pong.
        Unit* current = ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
        if (oldUnit == current)
            return false;
        if (newUnit == current)
            return true;

        return newThreat < oldThreat;
    }

    // 2 = the tank holds nothing here (loose add: a tank_hold caster on a non-tank first, then nearest).
    // 1 = held and in melee reach (finish it). 0 = held but out of reach.
    int GetIntervalLevel(Unit* unit)
    {
        if (!HasTankAggro(unit))
            return 2;

        if (ai->GetBot()->IsWithinMeleeRange(unit))
            return 1;

        return 0;
    }

    // "Has aggro" for an arbitrary candidate, mirroring HasAggroValue
    // (values/AttackerCountValues.cpp) minus the multi-tank plumbing: the
    // live victim decides, falling back to the threat manager's victim.
    bool HasTankAggro(Unit* unit)
    {
        Player* bot = ai->GetBot();
        if (!unit)
            return false;

        if (Unit* victim = unit->GetVictim())
        {
            if (victim == bot)
                return true;
            if (Player* victimPlayer = dynamic_cast<Player*>(victim))
                return ai->IsTank(victimPlayer);
            return false;
        }

        Unit* victim = unit->GetThreatManager().GetLastVictim();
        if (victim == bot)
            return true;
        if (Player* victimPlayer = dynamic_cast<Player*>(victim))
            return ai->IsTank(victimPlayer);
        return false;
    }

private:
    Unit* const heldBoss;
    Unit* const opening;
    std::vector<ObjectGuid> const* const refused;
    Unit* const blockedBoss;

public:
    // An enemy the tank leaves alone: a protected CC mark, or one crowd-controlled now.
    bool Waits(Unit* unit) { return IsCcTarget(unit) || IsCrowdControlled(ai, unit); }
};


Unit* ai::BoundKillFirstBoss(PlayerbotAI* ai, Player* bot)
{
    if (!ai->IsTank(bot))
        return nullptr;
    ObjectGuid const guid = TortoiseBots::BotCommands::RunKillFirstBoss(bot);
    if (guid.IsEmpty())
        return nullptr;
    Unit* const boss = ai->GetUnit(guid);
    // The same vetoes as the smart tournament's candidates below (tank_ignore and the immune units are not listed).
    if (!boss || !boss->IsAlive() || AttackersValue::CharmedAllyDamageBreakCharmed(boss, bot) ||
        IsRangedOnlyHeld(ai, bot, boss) || ::ai::RunnerNotPicked(ai, bot, boss))
        return nullptr;
    std::list<ObjectGuid> const attackers =
        ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible attack targets")->Get();
    if (std::find(attackers.begin(), attackers.end(), guid) == attackers.end())
        return nullptr;

    // A tank_hold row hands the tank an add of this fight: the fight is not bound.
    for (ObjectGuid const& other : attackers)
    {
        Unit* const add = ai->GetUnit(other);
        if (add && add != boss && add->IsAlive() && MarkHasTankHoldRow(add))
            return nullptr;
    }

    ObjectGuid const ordered = ai->GetAiObjectContext()->GetValue<ObjectGuid>("explicit attack target")->Get();
    Player* const victim = boss->GetVictim() ? boss->GetVictim()->ToPlayer() : nullptr;
    bool const orderedElsewhere = !ordered.IsEmpty() && ordered != guid && ai->GetUnit(ordered) &&
        ai->GetUnit(ordered)->IsAlive();
    bool const postLatched =
        sPlayerbotAIConfig.dungeonRunTankPostKeepsUnit && ::ai::TankPostLatchedUnit(bot) != 0;
    return TankBoundToKillFirstBoss(true, orderedElsewhere, victim == bot, GroupTankCount(ai, bot) > 1, postLatched)
        ? boss : nullptr;
}

bool ai::BoundTankLeavesTaunt(PlayerbotAI* ai, Player* bot, Unit* target, std::string const& spell, float range,
    std::uint32_t spellId)
{
    Unit* const boss = target ? BoundKillFirstBoss(ai, bot) : nullptr;
    if (!boss || target == boss)
        return false;
    Player* const victim = target->GetVictim() ? target->GetVictim()->ToPlayer() : nullptr;
    // Out of the taunt's reach the reach prerequisite would walk the tank off the boss.
    return !victim || !BoundTankMayTaunt(PlayerbotAI::IsHeal(victim), victim->GetHealthPct()) ||
        !SpellInCastReach(ai, bot, target, spell, range, sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE));
}

// The questions the tank's reach asks before it walks (ReachMeleeAction::Execute), and a combat "stay".
bool TankTargetValue::ReachWalkRefused(Unit* target)
{
    float const reachYd = sPlayerbotAIConfig.meleeDistance;
    ai::StandPullLeash leash;
    bool tankFighting = false;
    std::uint64_t tankTarget = 0;
    bool const standLeash = TortoiseBots::run::StandLeashOfMember(bot, leash, tankFighting, tankTarget);
    return ai->HasStrategy("stay", BotState::BOT_STATE_COMBAT) ||
        ai::StandPullLeashHoldsTarget(ai, bot, target, reachYd, standLeash, leash, tankFighting, tankTarget) ||
        ai::LedgeHoldBeyondFor(ai, bot, target) || ai::FightTetherHoldsTarget(ai, bot, target, reachYd) ||
        ai::PlayerChaseHeld(ai, bot, target) ||
        ai::IdleClearReachHeld(ai, bot, target, reachYd) ||
        ai::OwnStepShutDoorPathVetoed(ai, bot, target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(),
            "reach melee");
}

// What stays stronger than an enemy in reach: a player's order or mark, a kill_first or tank_hold row, a latched post.
bool TankTargetValue::ReachPickStronger(Unit* picked, std::list<ObjectGuid> const& targets)
{
    if (picked->IsPlayer() || ai::StandPullPlayerOrdered(ai, picked) || MarkHasTankHoldRow(picked) ||
        TortoiseBots::BotCommands::RunKillFirstBoss(bot) == picked->GetGUID())
        return true;
    if (sPlayerbotAIConfig.dungeonRunTankPostKeepsUnit &&
        ::ai::TankPostLatchedUnit(bot) == TortoiseBots::guid::Key(picked->GetGUID()))
        return true;

    if (Group* const group = bot->GetGroup())
    {
        bool player = false;
        for (Player* member : LiveGroupMembers(group))
            player = player || (member && !PlayerbotAIStorage::Instance().GetAI(member));
        for (uint8 icon = 0; player && icon < 8; ++icon)
            if (group->GetTargetIcon(icon) == picked->GetGUID() &&
                !TortoiseBots::bossplan::IsRunMark(group, picked->GetGUID()))
                return true;
    }

    auto const namesPicked = [&](Unit* unit) -> bool
    {
        std::vector<BossTacticRow> const* rows = unit ? GetBossTactics().Rows(unit->GetMapId(), unit->GetEntry()) : nullptr;
        if (!rows)
            return false;
        for (BossTacticRow const& row : *rows)
            if (row.kind == BossTacticKind::KillFirst && TacticSubjectEntry(row) == picked->GetEntry() &&
                RowGateOpen(row, sPlayerbotAIConfig.dungeonRunAuraTactics, int(unit->GetHealthPct()),
                    row.botAura && bot->HasAura(row.botAura)))
                return true;
        return false;
    };
    if (namesPicked(picked))
        return true;
    for (ObjectGuid const& guid : targets)
    {
        Unit* const unit = ai->GetUnit(guid);
        if (unit && unit->IsAlive() && namesPicked(unit))
            return true;
    }
    return false;
}

Unit* TankTargetValue::ReachStandIn(Unit* picked)
{
    // TortoiseBots.Run.TankTakesReachEnemy: asked first, so that off nothing here is read.
    // Bot-led runs outside raids (a raid's tank orders are its own; not looked at); every tank there is.
    Map* const map = bot ? bot->GetMap() : nullptr;
    if (!TortoiseBots::run::tuning::TankTakesReachEnemyOn() || !picked || !map || !map->IsNonRaidDungeon() ||
        !bot->IsInCombat() || !ai->IsTank(bot) || TortoiseBots::BotCommands::BotLedRunLead(bot).IsEmpty())
    {
        reach = TankReachState();
        return nullptr;
    }

    std::list<ObjectGuid> const targets =
        ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible attack targets")->Get();
    Unit* const heldBoss = HeldKillFirstBoss(ai, bot);
    FindTankTargetSmartStrategy probe(ai, heldBoss);
    std::vector<TankReachEnemy> enemies;
    std::vector<Unit*> units;
    bool inReach = false;
    for (ObjectGuid const& guid : targets)
    {
        Unit* const unit = ai->GetUnit(guid);
        if (!unit || !unit->IsAlive())
            continue;
        Unit* const victim = unit->GetVictim();
        Player* const owner = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        TankReachEnemy enemy;
        enemy.guid = TortoiseBots::guid::Key(unit->GetGUID());
        enemy.attacksParty = owner && (owner == bot || (bot->GetGroup() && owner->GetGroup() == bot->GetGroup()));
        enemy.inMelee = bot->IsWithinMeleeRange(unit);
        enemy.distance = bot->GetDistance(unit);
        enemy.rank = (IsTankHoldPickup(ai, unit) ? 10 : 0) + LooseAddVictimRank(ai, bot, unit);
        enemy.crowdControlled = probe.Waits(unit);
        enemy.allowed = bot->IsValidAttackTarget(unit) && !AttackersValue::CharmedAllyDamageBreakCharmed(unit, bot) &&
            !IsRangedOnlyHeld(ai, bot, unit) && !::ai::RunnerNotPicked(ai, bot, unit) &&
            !AttackersValue::IsKeepoutSetAside(unit, bot) && !PossibleAttackTargetsValue::LeftAsImmune(unit, bot) &&
            (!heldBoss || ::ai::HeldBossLetsTankTake(ai, bot, heldBoss, unit));
        inReach = inReach || (enemy.inMelee && TankReachEligible(enemy));
        enemies.push_back(enemy);
        units.push_back(unit);
    }

    TankReachFacts facts;
    facts.pick = TortoiseBots::guid::Key(picked->GetGUID());
    TortoiseBots::run::RunClockOfMember(bot, facts.fight);
    facts.pickInMelee = bot->IsWithinMeleeRange(picked);
    // The walk and the stronger rows are read only where they can change the answer.
    if (inReach || reach.standIn)
    {
        facts.pickStronger = ReachPickStronger(picked, targets);
        facts.walkRefused = !facts.pickStronger && !facts.pickInMelee && ReachWalkRefused(picked);
    }

    std::uint64_t const standIn = TankReachStandIn(reach, facts, enemies.data(), enemies.size(), WorldTimer::getMSTime());
    for (std::size_t i = 0; standIn && i < units.size(); ++i)
        if (enemies[i].guid == standIn)
            return units[i];
    return nullptr;
}

bool TankTargetValue::StandInIs(Unit* unit) const
{
    return unit && reach.standIn == TortoiseBots::guid::Key(unit->GetGUID());
}

Unit* TankTargetValue::FollowReachEnemy(Unit* focus)
{
    // The key first, as above; the same runs as the tank's rule. A player's order stays.
    Map* const map = bot ? bot->GetMap() : nullptr;
    Group* const group = bot ? bot->GetGroup() : nullptr;
    if (!TortoiseBots::run::tuning::TankTakesReachEnemyOn() || !focus || !map || !map->IsNonRaidDungeon() || !group ||
        !bot->IsInCombat() || TortoiseBots::BotCommands::BotLedRunLead(bot).IsEmpty() ||
        ai->IsTank(bot) || PlayerbotAI::IsHeal(bot) || ai->IsRanged(bot) || ai::StandPullPlayerOrdered(ai, focus))
    {
        follow = TankReachFollowState();
        return nullptr;
    }

    // The enemy any tank of the group is on instead of its own pick, if this dealer may fight it.
    Unit* enemy = nullptr;
    for (Player* member : LiveGroupMembers(group))
    {
        if (!member || member == bot || !member->IsAlive() || member->GetMap() != map || !ai->IsTank(member))
            continue;
        PlayerbotAI* const memberAi = PlayerbotAIStorage::Instance().GetAI(member);
        TankTargetValue* const value = memberAi && memberAi->GetAiObjectContext()
            ? dynamic_cast<TankTargetValue*>(memberAi->GetAiObjectContext()->GetValue<Unit*>("tank target")) : nullptr;
        Unit* const victim = member->GetVictim();
        if (!value || !value->StandInIs(victim))
            continue;
        ::ai::BeginDamageDealerPick();
        if (!::ai::DamageDealerRefusal(ai, bot, victim))
        {
            enemy = victim;
            break;
        }
    }

    TankReachFollowFacts facts;
    facts.focus = TortoiseBots::guid::Key(focus->GetGUID());
    facts.enemy = enemy ? TortoiseBots::guid::Key(enemy->GetGUID()) : 0;
    TortoiseBots::run::RunClockOfMember(bot, facts.fight);
    facts.meleeDealer = true;
    facts.focusInMelee = bot->IsWithinMeleeRange(focus);
    facts.walkRefused = !facts.focusInMelee && ReachWalkRefused(focus);
    return TankReachFollows(follow, facts, WorldTimer::getMSTime()) ? enemy : nullptr;
}

bool TankTargetValue::ReachSwitches(Unit* current, Unit* tankTarget)
{
    return TankReachSwitches(reach, current ? TortoiseBots::guid::Key(current->GetGUID()) : 0,
        tankTarget ? TortoiseBots::guid::Key(tankTarget->GetGUID()) : 0);
}

Unit* ai::TankPlayerRescueTarget(PlayerbotAI* ai)
{
    TankTargetValue* const value = TankRescueValue(ai);
    return value ? value->PlayerRescueTarget() : nullptr;
}

bool ai::TankPlayerRescueHandlesIntervene(PlayerbotAI* ai)
{
    TankTargetValue* const value = TankRescueValue(ai);
    return value && value->PlayerRescueHandlesIntervene();
}

bool ai::TankPlayerRescueKeepsBoss(PlayerbotAI* ai)
{
    TankTargetValue* const value = TankRescueValue(ai);
    return value && value->PlayerRescueKeepsBoss();
}

bool ai::TankPlayerRescueRefuses(PlayerbotAI* ai, Unit* unit, bool outsideScan)
{
    TankTargetValue* const value = TankRescueValue(ai);
    return value ? value->PlayerRescueRefuses(unit, outsideScan) : outsideScan;
}

bool TankTargetValue::PlayerRescueRefuses(Unit* unit, bool outsideScan)
{
    if (!rescueActive)
        return outsideScan;
    if (std::find(refusedRescues.begin(), refusedRescues.end(), unit->GetGUID()) != refusedRescues.end())
        return true;
    if (rescueBossLeader.IsEmpty())
        return outsideScan;

    Unit* const targetVictim = unit->GetVictim();
    Player* const victim = targetVictim ? targetVictim->ToPlayer() : nullptr;
    if (!victim || victim == bot || !bot->IsWithinLOSInMap(unit, LINEOFSIGHT_ALL_CHECKS))
        return true;
    bool const inMelee = bot->IsWithinMeleeRange(unit);
    if ((!inMelee || outsideScan) && victim->GetGUID() != rescueBossLeader && !PlayerbotAI::IsHeal(victim))
        return true;

    AiObjectContext* const context = ai->GetAiObjectContext();
    std::string spell;
    switch (bot->GetClass())
    {
        case CLASS_WARRIOR: spell = "taunt"; break;
        case CLASS_DRUID: spell = "growl"; break;
        case CLASS_PALADIN:
        {
            if (!ai->HasAura("seal of fury", bot))
                return true;
            uint32 const judgement = context->GetValue<uint32>("spell id", "judgement")->Get();
            spell = judgement && bot->GetSpellHistory()->HasCooldown(judgement) ? "swift judgement" : "judgement";
            break;
        }
        default: return outsideScan || !inMelee;
    }

    uint32 const id = context->GetValue<uint32>("spell id", spell)->Get();
    if (!id || !bot->HasSpell(id) || !sServerFacade.IsSpellReady(bot, id))
        return true;
    SpellInfo const* const info = sSpellMgr->GetSpellInfo(id, DIFFICULTY_NONE);
    float range;
    if (!info || !info->RangeEntry || bot->GetSpellHistory()->HasGlobalCooldown(info) ||
        !ai->GetSpellRange(spell, &range) || range <= 0.0f)
        return true;
    if ((!inMelee || outsideScan) && (range <= ATTACK_DISTANCE || info->RangeEntry->ID == SPELL_RANGE_IDX_COMBAT))
        return true;
    // A tank's reach prerequisite can start a walk inside cast range, until it reaches the stop distance.
    return !SpellInCastReach(ai, bot, unit, spell, range, info) ||
        (range > ATTACK_DISTANCE && !RangedApproachInPosition(bot->GetDistance(unit), range, true));
}

bool TankTargetValue::PlayerRescueHandlesIntervene()
{
    Get();
    return rescueActive;
}

bool TankTargetValue::PlayerRescueKeepsBoss()
{
    Get();
    return !rescueBossLeader.IsEmpty();
}

Unit* TankTargetValue::PlayerRescueTarget()
{
    Unit* target = Get();
    Unit* victim = target ? target->GetVictim() : nullptr;
    return !rescueVictim.IsEmpty() && target && target->IsAlive() && victim && victim->IsAlive() &&
        victim->GetGUID() == rescueVictim ? target : nullptr;
}

Unit* TankTargetValue::PickPlayerRescue(Player* leader, Unit* heldBoss, Unit* blockedBoss)
{
    FindTankTargetSmartStrategy probe(ai, heldBoss);
    Unit* best = nullptr;
    int bestRank = 2;
    float bestDistance = 0.0f;
    auto const targets = ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible attack targets")->Get();
    for (ObjectGuid const& guid : targets)
    {
        Unit* const unit = ai->GetUnit(guid);
        if (!unit || unit == blockedBoss || !unit->IsAlive() || !unit->IsCreature() || !unit->GetVictim())
            continue;
        Player* const victim = unit->GetVictim()->ToPlayer();
        if (!victim || victim == bot || !victim->IsAlive() || victim->GetGroup() != bot->GetGroup() || ai->IsTank(victim))
            continue;
        int const rank = TankPlayerRescueRank(true, heldBoss != nullptr, true, victim == leader,
            PlayerbotAI::IsHeal(victim, true), victim->GetHealthPct());
        float const distance = bot->GetDistance(unit);
        if (!TankLooseAddBetter(rank, distance, bestRank, bestDistance))
            continue;
        if (probe.Waits(unit) || unit->IsImmunedToDamage(SPELL_SCHOOL_MASK_ALL) ||
            AttackersValue::IsKeepoutSetAside(unit, bot) || IsRangedOnlyHeld(ai, bot, unit) ||
            ::ai::RunnerNotPicked(ai, bot, unit) || !HeldBossLetsTankTake(ai, bot, heldBoss, unit))
            continue;
        if (!TankPlayerRescueInRange(distance) || !bot->IsWithinLOSInMap(unit, LINEOFSIGHT_ALL_CHECKS) ||
            PlayerChaseHeld(ai, bot, unit))
            continue;
        if (!bot->IsWithinMeleeRange(unit))
        {
            WorldPosition const to(unit);
            auto const route = to.getPathStepFrom(WorldPosition(bot), bot);
            if (ReachWalkRefused(unit) || !to.isPathTo(route, bot->GetMeleeRange(unit)))
                continue;
            std::vector<G3D::Vector3> points;
            points.reserve(route.size());
            for (WorldPosition const& step : route)
                points.push_back(step.GetVector3());
            if (HealSightWalkWakes(ai, bot, to, &points))
            {
                refusedRescues.push_back(guid);
                continue;
            }
        }
        best = unit;
        bestRank = rank;
        bestDistance = distance;
    }
    return best;
}

Unit* TankTargetValue::Calculate()
{
    rescueActive = false;
    rescueBossLeader.Clear();
    rescueVictim.Clear();
    refusedRescues.clear();
    Unit* const opened = ai->PlayerPullTarget();
    // A boss seen during this opening keeps the usual priorities even if it dies before the opening expires.
    if (opened && !ai->PlayerPullBossFight())
    {
        auto const isBoss = [](Unit* enemy)
        {
            return enemy && enemy->IsAlive() && enemy->IsCreature() &&
                (enemy->ToCreature()->IsDungeonBoss() || IsBossUnit(enemy));
        };
        auto const bossAttacks = [&](Unit* victim)
        {
            return std::any_of(victim->getAttackers().begin(), victim->getAttackers().end(),
                [&](Unit* enemy) { return enemy && enemy->GetVictim() == victim && isBoss(enemy); });
        };
        if (isBoss(opened))
            ai->NotePlayerPullBossFight();
        else
            for (Player* member : LiveGroupMembers(bot->GetGroup()))
                if (Unit* const pet = member->GetPet(); member->IsAlive() && member->IsInMap(bot) &&
                    (bossAttacks(member) || (pet && pet->IsAlive() &&
                        bot->IsWithinDistInMap(pet, sPlayerbotAIConfig.sightDistance) && bossAttacks(pet))))
                {
                    ai->NotePlayerPullBossFight();
                    break;
                }
    }
    auto const pick = [&](Unit* unit, targetchange::TargetPick rule, bool keepOpening = false) -> Unit*
    {
        Unit* standIn = PlayerChaseStandIn(ai, bot, unit);
        if (!standIn)
            standIn = ReachStandIn(unit);
        if (standIn)
        {
            unit = standIn;
            rule = targetchange::TargetPick::TankPick;
        }
        if (opened && !ai->PlayerPullBossFight() && unit != opened && !keepOpening)
            ai->EndPlayerPull();
        if (unit)
            NoteTargetPick(ai, lastTargetPick, unit, rule);
        return unit;
    };
    auto const pickMark = [&](Unit* unit) -> Unit*
    {
        Group* const group = bot->GetGroup();
        bool const skull = group && group->GetTargetIcon(7) == unit->GetGUID();
        return pick(unit, skull ? targetchange::TargetPick::Skull : targetchange::TargetPick::Focus);
    };
    if (Unit* explicitTarget = GetExplicitAttackTarget())
        return pick(explicitTarget, targetchange::TargetPick::Explicit);

    if (tbhost::livekeys::Get().playerTankGuideRaid && tbhost::livekeys::Get().playerTankGuide)
    {
        bool raidGuide = false;
        if (Player* const guide = TortoiseBots::run::GuidePlayerOf(bot, &raidGuide); guide && raidGuide)
            return pick(ai::GuidePick(ai, bot, guide, true), targetchange::TargetPick::Guide);
    }

    // A possessed party member is still the party's job while nothing hurtable is on the tank (the invisible,
    // damage-immune boss of the Possess does not count; a real add, or the boss once touchable again, does).
    if (Unit* charmed = AttackersValue::CharmedAllyDamageBreakTarget(ai, bot))
    {
        bool hurtableCreature = false;
        for (Unit* attacker : bot->getAttackers())
        {
            if (attacker && attacker->IsAlive() && attacker->GetTypeId() == TYPEID_UNIT &&
                bot->IsValidAttackTarget(attacker) && !attacker->IsImmunedToDamage(SPELL_SCHOOL_MASK_ALL))
            {
                hurtableCreature = true;
                break;
            }
        }
        if (ai::CharmedAllyTankTakesMember(true, hurtableCreature))
            return charmed;
    }

    // Assigned Fankriss boss tanks keep threat during their off-tank turn
    // instead of joining the loose-add pick; a spare Fankriss tank takes the
    // raid's Spawns. Other attack and mark orders still win (both return
    // nothing while the tank is ordered elsewhere).
    if (Unit* boss = GetAssignedFankrissTankTarget(ai))
        return pick(boss, targetchange::TargetPick::TankFankriss);
    if (Unit* spawn = GetAssignedFankrissSpawnTankTarget(ai))
        return pick(spawn, targetchange::TargetPick::TankFankriss);
    // An assigned Patchwerk main or soaker stays on Patchwerk (nothing while
    // it is ordered elsewhere).
    if (Unit* patchwerk = GetAssignedPatchwerkTankTarget(ai))
        return pick(patchwerk, targetchange::TargetPick::TankPatchwerk);

    // A Four Horsemen mark carrier fights the horseman at its new corner:
    // the rotation outranks raid marks here, or the mark walks the tank
    // back into the mark it just left (DpsTargetValue keeps the same order).
    if (Unit* horseman = FourHorsemenRotationTarget(ai, bot))
        return pick(horseman, targetchange::TargetPick::Horsemen);

    // A living kill-first boss of the run's row stays the tank's target: the tournament below would leave it for a loose
    // add as soon as the skull is on the tank (Cannon Master Willey's riflemen).
    if (Unit* boss = BoundKillFirstBoss(ai, bot))
        return pick(boss, targetchange::TargetPick::TankBoss);

    // mod-playerbots conditional tank RTI (LD-5, TankTargetValue.cpp:110-131):
    // take the marked target only when its victim is a non-tank (peel for
    // them) or a tank bot with a different RTI setting (else it is the other
    // tank's mob — leave it for them). Otherwise fall through to the smart
    // tournament instead of peeling the main tank's skull.
    // (A tank never holds a creature aura set-aside; a non-tank on "tank
    // assist" does, and its set-aside mark falls through like a dps pick.)
    Unit* rti = RtiTargetValue::CalculateFocus();
    if (rti && (AttackersValue::IsKeepoutSetAside(rti, bot) || AttackersValue::IgnoresTrainingDummy(rti, bot) ||
            PossibleAttackTargetsValue::LeftAsImmune(rti, bot)))   // nor a marked dummy, or an immune unit, without an order
        rti = nullptr;
    // The held boss can keep the tank from leaving for a returning runner or a marked enemy.
    Unit* blockedBoss = nullptr;
    Unit* const heldBoss = HeldKillFirstBoss(ai, bot, &blockedBoss);
    if (opened && (heldBoss || blockedBoss))
        ai->NotePlayerPullBossFight();
    if (heldBoss && TortoiseBots::BotCommands::BotLedRunLead(bot).IsEmpty())
    {
        if (rti && PlayerChaseMarked(bot, rti) && !IsRangedOnlyHeld(ai, bot, rti) && !RunnerNotPicked(ai, bot, rti))
            return pickMark(rti);
        FindTankTargetSmartStrategy bossFight(ai, heldBoss, heldBoss);
        bossFight.CheckAttacker(AI_VALUE(Unit*, "current target"), nullptr);
        if (Unit* const helper = bossFight.GetResult())
            return pick(helper, targetchange::TargetPick::TankPick);
        if (Unit* const helper = FindTarget(&bossFight))
            return pick(helper, targetchange::TargetPick::TankPick);
        return pick(heldBoss, targetchange::TargetPick::TankBoss);
    }
    if (rti && rti == blockedBoss && !PlayerChaseMarked(bot, rti))
        rti = nullptr;
    bool const bossFight = ai->PlayerPullBossFight();
    if (opened && !bossFight && (!rti || rti == opened || !PlayerChaseMarked(bot, rti)))
    {
        // Movement retries pause the approach without spending the opening.
        Player* const leader = ai::PlayerDungeonRealPlayer(ai, bot, true);
        if (leader && leader->GetHealthPct() >= kTankPlayerRescueHealthPct && !WaitForAttackStrategy::ShouldWait(ai) &&
            bot->IsValidAttackTarget(opened) &&
            !opened->IsImmunedToDamage(SPELL_SCHOOL_MASK_ALL) && !AttackersValue::IsKeepoutSetAside(opened, bot) &&
            !CcGuard(ai).IsHeldCcMark(opened) && !FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, opened) &&
            !IsRangedOnlyHeld(ai, bot, opened) && !RunnerNotPicked(ai, bot, opened) &&
            !ai::PlayerDungeonEnemyBehindDoor(ai, bot, opened, true) &&
            (bot->IsWithinMeleeRange(opened) || !ReachWalkRefused(opened)))
        {
            FindTankTargetSmartStrategy healerTargets(ai, heldBoss, opened, &refusedRescues, blockedBoss);
            for (Player* member : LiveGroupMembers(bot->GetGroup()))
            {
                if (!member->IsAlive() || !member->IsInMap(bot) || !PlayerbotAI::IsHeal(member, true))
                    continue;
                for (Unit* enemy : member->getAttackers())
                {
                    if (!enemy || !enemy->IsAlive() || enemy->GetVictim() != member)
                        continue;
                    if (enemy == opened)
                        rescueVictim = member->GetGUID();
                    else
                        healerTargets.CheckAttacker(enemy, nullptr);
                }
            }

            if (Unit* const healerTarget = healerTargets.GetResult(); healerTarget && rescueVictim.IsEmpty())
            {
                rescueVictim = healerTarget->GetVictim()->GetGUID();
                return pick(healerTarget, targetchange::TargetPick::TankPick, true);
            }
            return pick(opened, targetchange::TargetPick::TankPick);
        }
    }
    if (opened && !bossFight)
        ai->EndPlayerPull();

    if (Unit* const runner = PlayerChaseReturnedRunner(ai, bot);
        runner && runner != blockedBoss && HeldBossLetsTankTake(ai, bot, heldBoss, runner))
        return pick(runner, targetchange::TargetPick::Runner);
    if (rti && !HeldBossLetsTankTake(ai, bot, heldBoss, rti))
        rti = nullptr;
    // A ranged_only subject is out of the melee tanks' reach: they take the adds and the boss's threat stays with the
    // ranged until it lands.
    if (rti && IsRangedOnlyHeld(ai, bot, rti))
        rti = nullptr;
    // Off-tanks take loose adds first: when another tank already holds the
    // mark, the mark drops out of this tank's pick and the tournament below
    // (loose bucket first) hands it a loose add instead of doubling up on
    // the skull. The explicit main tank itself keeps the LD-5 gate below.
    if (rti && OffTankPeelsToAdds(IsExplicitMainTank(bot), GroupTankCount(ai, bot)))
    {
        Unit* victim = rti->GetVictim();
        if (victim && victim != bot)
        {
            if (Player* victimPlayer = dynamic_cast<Player*>(victim))
            {
                if (ai->IsTank(victimPlayer))
                    rti = nullptr;
            }
        }
    }
    if (rti)
    {
        // The mark's own entry is a tank_hold caster on a non-tank: a loose add the row covers, nearer than the mark,
        // is the real pickup. The mark drops so the tournament's loose bucket (pickups first) takes it, instead of the
        // tank walking to the skull while the Voidwalker stands in the pile.
        if (MarkYieldsToNearerPickup(ai, bot, rti))
            rti = nullptr;
    }
    // #947 (liquid r3): a marked runner the reach action would stop at a damaging liquid's edge is no pick either (the same read as the
    // tournament below): the mark stays, the tank takes its next normal target. An explicit attack order is read above and is kept.
    if (rti && ::ai::RunnerNotPicked(ai, bot, rti))
        rti = nullptr;
    if (rti)
    {
        Unit* victim = rti->GetVictim();
        if (victim && victim != bot)
        {
            if (Player* victimPlayer = dynamic_cast<Player*>(victim))
            {
                if (!ai->IsTank(victimPlayer))
                    return pickMark(rti);
                PlayerbotAI* victimAi = PlayerbotAIStorage::Instance().GetAI(victimPlayer);
                // The mark this tank is on, which is Skull after the focus
                // fallback even when its own setting names another mark.
                std::string myRti = MarkOn(rti);
                if (!victimAi || victimAi->GetAiObjectContext()->GetValue<std::string>("rti")->Get() != myRti)
                    return pickMark(rti);
            }
            else
                return pickMark(rti);
        }
        else if (!victim)
            return pickMark(rti);
    }

    Group* const group = bot->GetGroup();
    Map* const map = bot->GetMap();
    if (group && !group->isRaidGroup() && group->GetMembersCount() <= 5 && map && map->IsNonRaidDungeon() &&
        ai->IsTank(bot) && !ai->HasStrategy("stay", ai->GetState()) && !ai->HasStrategy("passive", ai->GetState()) &&
        !WaitForAttackStrategy::ShouldWait(ai))
    {
        // The same player as the door rules: the tank's master here, else a real leader here.
        Player* const leader = ai::PlayerDungeonRealPlayer(ai, bot);
        if (leader && leader->IsAlive() && !leader->IsBeingTeleported())
        {
            unsigned attackers = 0;
            for (Unit* attacker : leader->getAttackers())
                if (attacker && attacker->IsCreature() && attacker->IsAlive() && attacker->GetVictim() == leader &&
                    ++attackers == 3)
                    break;
            if (TankPlayerRescueWanted(true, true, !TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot).IsEmpty(),
                    ai->IsTank(leader), leader->GetHealthPct(), attackers))
            {
                rescueActive = true;
                for (Unit* attacker : bot->getAttackers())
                    if (attacker && attacker->IsAlive() && attacker->GetVictim() == bot && IsBossUnit(attacker))
                    {
                        rescueBossLeader = leader->GetGUID();
                        return pick(attacker, targetchange::TargetPick::TankBoss);
                    }
                if (Unit* const rescue = PickPlayerRescue(leader, heldBoss, blockedBoss))
                {
                    rescueVictim = rescue->GetVictim()->GetGUID();
                    return pick(rescue, targetchange::TargetPick::TankPick);
                }
            }
        }
    }

    FindTankTargetSmartStrategy strategy(ai, heldBoss, nullptr, &refusedRescues, blockedBoss);
    if (bossFight && opened)
    {
        if (!opened->IsImmunedToDamage(SPELL_SCHOOL_MASK_ALL) && !AttackersValue::IsKeepoutSetAside(opened, bot) &&
            (bot->IsWithinMeleeRange(opened) || !ReachWalkRefused(opened)))
        {
            strategy.CheckAttacker(opened, &sServerFacade.GetThreatManager(opened));
            if (strategy.GetResult())
            {
                FindTankTargetSmartStrategy healerTargets(ai, heldBoss, opened, &refusedRescues, blockedBoss);
                if (Unit* const healerTarget = FindTarget(&healerTargets))
                    return pick(healerTarget, targetchange::TargetPick::TankPick);
                return pick(opened, targetchange::TargetPick::TankPick);
            }
        }
    }
    if (Unit* const charmer = AttackersValue::PlayerLedEnemyCharmer(ai, bot);
        charmer && charmer != blockedBoss && HeldBossLetsTankTake(ai, bot, heldBoss, charmer) &&
        !IsRangedOnlyHeld(ai, bot, charmer) && !RunnerNotPicked(ai, bot, charmer) &&
        (bot->IsWithinMeleeRange(charmer) || !ReachWalkRefused(charmer)))
        return pick(charmer, targetchange::TargetPick::TankPick);
    if (Unit* target = FindTarget(&strategy))
        return pick(target, targetchange::TargetPick::TankPick);
    // Only CC-marked mobs left: pick the last one up instead of idling.
    Unit* const lastCc = FindLastCcTarget();
    return pick(lastCc == blockedBoss ? nullptr : lastCc, targetchange::TargetPick::LastCc);
}
