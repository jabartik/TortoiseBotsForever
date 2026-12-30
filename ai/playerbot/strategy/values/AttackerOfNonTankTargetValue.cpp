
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
#include "playerbot/BotActionLog.h"
#include "playerbot/GroupMembers.h"
#include "host/TbGuidKey.h"
#include <mutex>
#include <unordered_map>

using namespace ai;

namespace
{
    // ForeverCore local (AiPlayerbot.LogAggroLoss, off by default): the tank's action log gets one AGGRO line each time a
    // mob in the party's fight turns from a tank to another party member (who, their role, melee or ranged, both threats,
    // how many mobs, whether the mob had been on a tank before), and one when it is back on a tank, or dead, with the time
    // it took. Called every AI update (PlayerbotAI::UpdateAIInternal) and written to the
    // tank's own per-tick log (AiPlayerbot.EnableActionLog), so it says why tanks lose mobs: healing threat, a damage
    // dealer, the opener.
    struct AggroWatch
    {
        ObjectGuid victim;          // last victim seen
        bool onTank = false;        // last seen on a tank
        bool everOnTank = false;    // had been on a tank since first seen
        uint32 lostMs = 0;          // when it left the tank (0 = not lost)
        std::string lostTo;         // who took it
        ObjectGuid lostGuid;
        uint32 seenMs = 0;          // last scan that saw it
        std::string name;
    };

    char const* AggroRole(PlayerbotAI* ai, Player* who)
    {
        if (ai->IsRealPlayer(who))
            return "player";
        if (PlayerbotAI::IsTank(who))
            return "tank";
        return PlayerbotAI::IsHeal(who) ? "healer" : "dps";
    }

}

void ai::WatchAggroLoss(PlayerbotAI* ai)
{
    {
        Player* const bot = ai ? ai->GetBot() : nullptr;
        if (!bot || !bot->IsInWorld() || !bot->IsAlive() || !PlayerbotAI::IsTank(bot))
            return;
        // Bots update on the map worker threads: one lock for the table (only while the key is on).
        static std::mutex lock;
        static std::unordered_map<std::uint64_t, std::unordered_map<std::uint64_t, AggroWatch>> byTank;
        std::lock_guard<std::mutex> const guard(lock);
        auto& watch = byTank[TortoiseBots::guid::Key(bot->GetGUID())];
        uint32 const now = WorldTimer::getMSTime();
        Group* const group = bot->GetGroup();

        // Every creature attacking a party member on the tank's map (each member's own attacker set), with its victim.
        std::vector<Player*> members{ bot };
        if (group)
            for (Player* member : LiveGroupMembers(group))
                if (member && member != bot && member->IsInWorld() && member->GetMap() == bot->GetMap())
                    members.push_back(member);
        std::vector<std::pair<Unit*, Player*>> fighting;
        for (Player* member : members)
            for (Unit* unit : member->getAttackers())
            {
                if (!unit || unit->IsPlayer() || !unit->IsAlive())
                    continue;
                Player* victim = unit->GetVictim() ? unit->GetVictim()->ToPlayer() : nullptr;
                if (victim != member)
                    continue;
                fighting.emplace_back(unit, victim);
            }

        for (auto const& [unit, victim] : fighting)
        {
            AggroWatch& w = watch[TortoiseBots::guid::Key(unit->GetGUID())];
            bool const seenBefore = w.seenMs != 0;
            w.seenMs = now;
            w.name = unit->GetName();
            bool const onTank = victim == bot || PlayerbotAI::IsTank(victim);
            if (seenBefore && w.victim == victim->GetGUID())
                continue;
            if (!onTank && (!seenBefore || w.onTank || w.lostMs == 0))
            {
                ThreatManager& threat = sServerFacade.GetThreatManager(unit);
                float const victimThreat = threat.GetThreat(victim);
                float const tankThreat = threat.GetThreat(bot);
                Unit* const tankTarget = bot->GetVictim();
                ai::botdiag::BotActionLog::Write(ai, "AGGRO",
                    "lost mob=%s(%u) victim=%s role=%s range=%s dist=%.1f victimThreat=%.0f tankThreat=%.0f ratio=%s "
                    "mobs=%u kind=%s tankOn=%s",
                    unit->GetName().c_str(), unit->GetEntry(), victim->GetName().c_str(), AggroRole(ai, victim),
                    victim->IsWithinMeleeRange(unit) ? "melee" : "ranged", victim->GetDistance(unit), victimThreat,
                    tankThreat, tankThreat > 0.0f ? std::to_string(int(victimThreat * 100.0f / tankThreat)).append("%").c_str() : "none",
                    uint32(fighting.size()), w.everOnTank ? "peel" : (seenBefore ? "swap" : "opener"),
                    tankTarget ? (tankTarget == unit ? "this" : tankTarget->GetName().c_str()) : "nothing");
                w.lostMs = now;
                w.lostTo = victim->GetName();
                w.lostGuid = victim->GetGUID();
            }
            else if (onTank && w.lostMs)
            {
                ThreatManager& threat = sServerFacade.GetThreatManager(unit);
                Player* const from = ObjectAccessor::FindPlayer(w.lostGuid);
                ai::botdiag::BotActionLog::Write(ai, "AGGRO", "back mob=%s(%u) from=%s to=%s after=%ums fromThreat=%.0f tankThreat=%.0f",
                    unit->GetName().c_str(), unit->GetEntry(), w.lostTo.c_str(), victim->GetName().c_str(),
                    WorldTimer::getMSTimeDiff(w.lostMs, now), from ? threat.GetThreat(from) : 0.0f, threat.GetThreat(victim));
                w.lostMs = 0;
            }
            else if (!onTank)
            {
                w.lostTo = victim->GetName();
                w.lostGuid = victim->GetGUID();
            }
            w.victim = victim->GetGUID();
            w.onTank = onTank;
            w.everOnTank = w.everOnTank || onTank;
        }

        for (auto it = watch.begin(); it != watch.end();)
        {
            if (WorldTimer::getMSTimeDiff(it->second.seenMs, now) < 3000)
            {
                ++it;
                continue;
            }
            if (it->second.lostMs)
                ai::botdiag::BotActionLog::Write(ai, "AGGRO", "gone mob=%s still on=%s after=%ums (dead, out of the fight or out of sight)",
                    it->second.name.c_str(), it->second.lostTo.c_str(), WorldTimer::getMSTimeDiff(it->second.lostMs, it->second.seenMs));
            it = watch.erase(it);
        }
    }
}

Unit* AttackerOfNonTankTargetValue::Calculate()
{
    // A tank also sees the all-immune units the list left out: a taunt is no damage.
    std::list<ObjectGuid> const attackers = ai->IsTank(bot) ? PossibleAttackTargetsValue::WithImmune(ai)
        : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible attack targets")->Get();
    CcGuard ccGuard(ai);
    // A held CC mark may be touched only by the tank's Taunt under the
    // held-mark exception; the IsTank walk and the scan radius never change
    // inside the loop, so hoist them out.
    bool const tankTaunt = ai->IsTank(bot);
    float const scanRadius = ai->GetRange("spell");
    Player* const master = ai->GetMaster();
    Unit* const rescue = tankTaunt ? TankPlayerRescueTarget(ai) : nullptr;
    Unit* meleeRescue = nullptr;

    // A living kill-first boss binds the tank: an add is a pick only off a healer under half health.
    Unit* const boundBoss = BoundKillFirstBoss(ai, bot);

    std::vector<AttackerOfNonTankCandidate> candidates;
    std::vector<Unit*> units;
    // A kill-first boss on this tank: no taunt and no charge for an enemy that does not need him.
    Unit* blockedBoss = nullptr;
    Unit* const heldBoss = HeldKillFirstBoss(ai, bot, &blockedBoss);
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
        if (!unit || unit == blockedBoss || unit->IsPlayer())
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
        bool const outsideScan = candidate.distance > scanRadius;
        if (tankTaunt ? TankPlayerRescueRefuses(ai, unit, outsideScan) : outsideScan)
            continue;

        candidate.bossBound = boundBoss && unit != boundBoss;
        candidate.victimUnderHalf = victimPlayer->GetHealthPct() < 50.0f;
        candidate.heldCcMark = ccGuard.IsHeldCcMark(unit);
        if (candidate.heldCcMark)
            candidate.heldMarkTauntAllowed = CcHeldMarkTauntAllowed(tankTaunt,
                FindNonCcTargetStrategy::IsCrowdControlled(ai, unit),
                ccGuard.GroupCastsCcAt(unit), candidate.victimIsHealer);

        // The tank assist owns the guarded approach until the rescue enemy is in melee reach.
        if (unit == rescue && bot->IsWithinMeleeRange(unit) && AttackerOfNonTankUsable(candidate))
            meleeRescue = unit;
        consider(unit, candidate);
    }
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
