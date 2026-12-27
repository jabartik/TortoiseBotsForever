
#include "playerbot/playerbot.h"
#include "AttackerOfNonTankTargetValue.h"
#include "playerbot/policy/combat/AttackerOfNonTankPolicy.h"
#include "TargetValue.h"
#include "TankTargetValue.h"
#include "CcMarkHoldPolicy.h"
#include "PossibleAttackTargetsValue.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/BossTacticsMgr.h"
#include "../../../../runtime/CommandedGroupQuery.h"
#include <utility>

using namespace ai;

Unit* AttackerOfNonTankTargetValue::Get()
{
    Unit* const target = UnitCalculatedValue::Get();
    if (!pickupTauntTarget.IsEmpty() && (!target || target->GetGUID() != pickupTauntTarget))
        return nullptr;
    return target;
}

bool AttackerOfNonTankTargetValue::TryTankLoosePickupTaunt(Unit* target, Event& event)
{
    // The spell action reads its target again during its checks and when it casts.
    struct RestoreTarget
    {
        ObjectGuid& slot;
        ObjectGuid previous;
        ~RestoreTarget() { slot = previous; }
    } const restore{pickupTauntTarget, std::exchange(pickupTauntTarget, target->GetGUID())};

    Reset();
    switch (bot->GetClass())
    {
        case CLASS_WARRIOR: return ai->DoSpecificAction("taunt on attacker", event, true);
        case CLASS_DRUID: return ai->DoSpecificAction("growl on attacker", event, true);
        case CLASS_PALADIN:
            return ai->DoSpecificAction("fury judgement on attacker", event, true) ||
                ai->DoSpecificAction("fury swift judgement on attacker", event, true);
        default: return false;
    }
}

Unit* AttackerOfNonTankTargetValue::Calculate()
{
    // A tank also sees the all-immune units the list left out: a taunt is no damage.
    std::list<ObjectGuid> attackers = ai->IsTank(bot) ? PossibleAttackTargetsValue::WithImmune(ai)
        : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible attack targets")->Get();
    CcGuard ccGuard(ai);
    // A held CC mark may be touched only by the tank's Taunt under the
    // held-mark exception; the IsTank walk and the scan radius never change
    // inside the loop, so hoist them out.
    bool const tankTaunt = ai->IsTank(bot);
    float const scanRadius = ai->GetRange("spell");
    Player* const master = ai->GetMaster();
    Unit* const rescue = tankTaunt ? TankPlayerRescueTarget(ai) : nullptr;
    bool const loosePickup = rescue && TankPlayerLoosePickup(ai);
    if (loosePickup)
        attackers = { rescue->GetGUID() };
    Unit* meleeRescue = nullptr;

    // A living kill-first boss binds the tank: an add is a pick only off a healer under half health.
    Unit* const boundBoss = BoundKillFirstBoss(ai, bot);

    std::vector<AttackerOfNonTankCandidate> candidates;
    std::vector<Unit*> units;
    // A kill-first boss on this tank: no taunt and no charge for an enemy that does not need him.
    Unit* const heldBoss = HeldKillFirstBoss(ai, bot);
    auto const consider = [&](Unit* unit, AttackerOfNonTankCandidate candidate)
    {
        for (Unit* have : units)
            if (have == unit)
                return;
        candidates.push_back(candidate);
        units.push_back(unit);
    };
    for (ObjectGuid guid : attackers)
    {
        Unit* unit = ai->GetUnit(guid);
        if (!unit || unit->IsPlayer())
            continue;
        // A needs_aura subject (the Shade of Jin'do) is no pick for either user, the tank's taunt or the warrior gap
        // closer's Charge, unless this bot has the aura (a cursed tank can hurt it): DungeonRunTauntGate, off = every
        // unit as before.
        std::uint32_t const requiredAura = GetBossTactics().RequiredAura(bot->GetMapId(), unit->GetEntry());
        if (AttackerOfNonTankSkipsUnit(sPlayerbotAIConfig.dungeonRunTauntGate, requiredAura,
                requiredAura != 0 && bot->HasAura(requiredAura)))
            continue;

        Unit* victim = unit->GetVictim();
        Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
        if (!victimPlayer)
            continue;

        AttackerOfNonTankCandidate candidate;
        candidate.victimIsGroupPlayer = victimPlayer == bot || victimPlayer == master ||
            (bot->GetGroup() && victimPlayer->GetGroup() == bot->GetGroup());
        if (!candidate.victimIsGroupPlayer)
            continue;

        if (!HeldBossLetsTankTake(ai, bot, heldBoss, unit))
            continue;

        candidate.victimIsTank = ai->IsTank(victimPlayer);
        candidate.victimIsHealer = PlayerbotAI::IsHeal(victimPlayer);
        candidate.distance = sServerFacade.GetDistance2d(bot, unit);
        bool const outsideScan = candidate.distance > scanRadius && !loosePickup;
        if (tankTaunt ? TankPlayerRescueRefuses(ai, unit, outsideScan) : outsideScan)
            continue;

        candidate.bossBound = boundBoss && unit != boundBoss;
        candidate.victimUnderHalf = victimPlayer->GetHealthPct() < 50.0f;
        candidate.heldCcMark = ccGuard.IsHeldCcMark(unit);
        if (candidate.heldCcMark)
            candidate.heldMarkTauntAllowed = CcHeldMarkTauntAllowed(tankTaunt,
                FindNonCcTargetStrategy::IsCrowdControlled(ai, unit),
                ccGuard.GroupCastsCcAt(unit), candidate.victimIsHealer);

        if (loosePickup)
            return AttackerOfNonTankUsable(candidate) ? unit : nullptr;

        // The tank assist owns the guarded approach until the rescue enemy is in melee reach.
        if (unit == rescue && bot->IsWithinMeleeRange(unit) && AttackerOfNonTankUsable(candidate))
            meleeRescue = unit;
        consider(unit, candidate);
    }
    if (loosePickup)
        return nullptr;

    // A unit on the running escort event's NPC: the event ends with him, so it outranks every party member's attacker
    // (the run's guard sends the party at it; the tank's taunt takes it off him). The value reads the NPC from the run
    // itself, because a unit only on the NPC threatens no group member and so is no possible attack target.
    ObjectGuid const escortNpcGuid = TortoiseBots::BotCommands::RunEscortNpc(bot);
    if (!escortNpcGuid.IsEmpty() && !bot->IsBeingTeleported())
        if (Unit* npc = ObjectAccessor::GetUnit(*bot, escortNpcGuid))
            if (npc->IsAlive())
                for (Unit* unit : npc->getAttackers())
                {
                    if (!unit || !unit->IsAlive() || unit->IsPlayer() || unit->GetVictim() != npc)
                        continue;
                    // The NPC's attacker set also holds a charmed party bot (Dominate Mind): a taunt on it does
                    // nothing and it is no mob on the escort.
                    if (!sServerFacade.IsHostileTo(unit, bot))
                        continue;
                    // The same needs_aura gate as the party-attacker candidates above: a unit this bot cannot hurt
                    // (the Shade of Jin'do without the curse) is no pick for the taunt or the Charge.
                    std::uint32_t const requiredAura = GetBossTactics().RequiredAura(bot->GetMapId(), unit->GetEntry());
                    if (AttackerOfNonTankSkipsUnit(sPlayerbotAIConfig.dungeonRunTauntGate, requiredAura,
                            requiredAura != 0 && bot->HasAura(requiredAura)))
                        continue;
                    AttackerOfNonTankCandidate candidate;
                    candidate.victimIsEscortNpc = true;
                    candidate.distance = sServerFacade.GetDistance2d(bot, unit);
                    if (candidate.distance > scanRadius)
                        continue;
                    candidate.heldCcMark = ccGuard.IsHeldCcMark(unit);
                    if (candidate.heldCcMark)
                        candidate.heldMarkTauntAllowed = CcHeldMarkTauntAllowed(tankTaunt,
                            FindNonCcTargetStrategy::IsCrowdControlled(ai, unit),
                            ccGuard.GroupCastsCcAt(unit), false);
                    consider(unit, candidate);
                }

    std::size_t const pick = AttackerOfNonTankPick(candidates);
    if (meleeRescue && (pick == units.size() || !candidates[pick].victimIsEscortNpc))
        return meleeRescue;
    return pick < units.size() ? units[pick] : NULL;
}
