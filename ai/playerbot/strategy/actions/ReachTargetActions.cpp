// Implemented inline by ReachTargetActions.h, except the stand-pull leash hook (#945).
#include "ReachTargetActions.h"
#include "playerbot/policy/combat/StandPullLeashPolicy.h"
#include "host/TbCoreGlue.h"
#include "host/TbGuidKey.h"
#include "MotionMaster.h"
#include "host/run/TbRunPlan.h"
#include <unordered_map>

namespace
{
constexpr uint32 kStandPullWalkBackMs = 3000;

// Whether a member standing at (x, y, z) sees the unit (eye height, the run's stand checks' own line).
bool StandPullPointSees(Player* bot, Unit* target, float x, float y, float z)
{
    float const h = 2.0f;
    return bot->GetMap() && IsInLineOfSightCompat(bot->GetMap(), x, y, z + h, target->GetPositionX(), target->GetPositionY(),
        target->GetPositionZ() + h);
}

// The tank's reach toward `target` under the leash (StandPullTankReach: a unit past the chase edge that is on nobody else, for
// the whole fight, is held; one on another member past kStandPullTankPickupYd too): true when held, and then a chase of THIS target
// under way ends (the tank stands where it is; a dodge, a follow or a run walk is left alone). `facts` already holds the leash's tank read.
bool StandPullTankHeld(Player* bot, Unit* target, ai::StandPullLeash const& leash, ai::StandPullReachFacts& facts)
{
    facts.tx = target->GetPositionX();
    facts.ty = target->GetPositionY();
    facts.tz = target->GetPositionZ();
    Unit* const victim = target->GetVictim();
    Player* const victimOwner = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
    // Another member of the party: a unit on the tank itself is where the tank stands.
    facts.targetHitsParty = victimOwner && victimOwner != bot && bot->IsInSameRaidWith(victimOwner);
    facts.fleeing = TortoiseBots::run::UnitIsFleeing(target); // a runner is the tank's to go after
    if (ai::StandPullTankReach(leash, facts) == ai::StandPullReach::Free)
        return false;
    MotionMaster& mm = *bot->GetMotionMaster();
    if (mm.GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE && sServerFacade.GetChaseTarget(bot) == target)
    {
        mm.Clear();
        mm.Clear(MOTION_SLOT_DEFAULT);
        mm.MoveIdle();
    }
    return true;
}
}

int ai::StandPullLeashVerdict(PlayerbotAI* ai, Player* bot, Unit* target, float reachYd, float& wx, float& wy, float& wz)
{
    if (!ai || !bot || !target || !target->IsInWorld() || target->GetMapId() != bot->GetMapId() ||
        sServerFacade.IsFriendlyTo(bot, target))
        return 0;
    bool const tank = PlayerbotAI::IsTank(bot, true);
    StandPullLeash leash;
    StandPullReachFacts facts;
    uint64_t tankTarget = 0;
    if (!TortoiseBots::run::StandLeashOfMember(bot, leash, facts.tankFighting, tankTarget))
        return 0;
    leash.on = true;
    if (tank)
        return StandPullTankHeld(bot, target, leash, facts) ? 1 : 0;
    facts.melee = !ai->IsRanged(bot) && !PlayerbotAI::IsHeal(bot, true);
    facts.bx = bot->GetPositionX();
    facts.by = bot->GetPositionY();
    facts.bz = bot->GetPositionZ();
    facts.tx = target->GetPositionX();
    facts.ty = target->GetPositionY();
    facts.tz = target->GetPositionZ();
    facts.reachYd = reachYd;
    facts.tanksTarget = tankTarget && tankTarget == TortoiseBots::guid::Key(target->GetGUID());
    Unit* const victim = target->GetVictim();
    Player* const victimOwner = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
    facts.targetHitsParty = victimOwner && (victimOwner == bot || bot->IsInSameRaidWith(victimOwner));
    StandPullReach verdict = StandPullLeashReach(leash, facts, wx, wy, wz);
    if (verdict == StandPullReach::Free)
        return 0;
    // A unit attacking the party is held only when the point the member would stand on sees it (its edge point, or the spot
    // it holds on it): else the reach goes for it as before (round-6 review).
    if (facts.targetHitsParty || (facts.melee && facts.tanksTarget))
    {
        bool const here = verdict == StandPullReach::Hold;
        if (!StandPullPointSees(bot, target, here ? facts.bx : wx, here ? facts.by : wy, here ? facts.bz : wz))
        {
            facts.pointSees = false;
            verdict = StandPullLeashReach(leash, facts, wx, wy, wz);
            if (verdict == StandPullReach::Free)
                return 0;
        }
    }
    // Held, walked to the edge or walked back: a chase of THIS target under way ends first (the core's chase follows a
    // fleeing or evading unit past the edge). Only that chase: a dodge, a follow or a run walk is left alone.
    MotionMaster& mm = *bot->GetMotionMaster();
    if (mm.GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE && sServerFacade.GetChaseTarget(bot) == target)
    {
        mm.Clear();
        mm.Clear(MOTION_SLOT_DEFAULT);
        mm.MoveIdle();
    }
    if (verdict == StandPullReach::Hold)
        return 1;
    // A point move (to the edge toward the target, or back to it): one per member per kStandPullWalkBackMs (the map's
    // own thread owns its bots: one table per thread), held in between.
    thread_local std::unordered_map<uint64, uint32> lastMove;
    uint32 const now = WorldTimer::getMSTime();
    uint64 const key = TortoiseBots::guid::Key(bot->GetGUID());
    auto const last = lastMove.find(key);
    if (last != lastMove.end() && now - last->second < kStandPullWalkBackMs)
        return 1;
    if (lastMove.size() > 4096)
        lastMove.clear();
    lastMove[key] = now;
    return 2;
}

bool ai::StandPullLeashSupervise(PlayerbotAI* ai, Player* bot, float& wx, float& wy, float& wz)
{
    if (!ai || !bot || !bot->IsAlive() || !bot->IsInWorld() || !bot->IsInCombat())
        return false;
    if (PlayerbotAI::IsTank(bot, true))
    {
        // The tank is never walked back, but a chase it already runs (a unit inside the chase edge that then moved off, the
        // tank staying in melee reach so its reach never asks again) ends once the unit stands past the edge (#949 review).
        MotionMaster& mm = *bot->GetMotionMaster();
        Unit* const chased = mm.GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE ? sServerFacade.GetChaseTarget(bot) : nullptr;
        if (chased && chased->IsInWorld() && chased->GetMapId() == bot->GetMapId() && !sServerFacade.IsFriendlyTo(bot, chased))
        {
            StandPullLeash tankLeash;
            StandPullReachFacts tankFacts;
            uint64_t tankTank = 0;
            if (TortoiseBots::run::StandLeashOfMember(bot, tankLeash, tankFacts.tankFighting, tankTank))
            {
                tankLeash.on = true;
                StandPullTankHeld(bot, chased, tankLeash, tankFacts);
            }
        }
        return false;
    }
    StandPullLeash leash;
    StandPullSuperviseFacts facts;
    uint64_t tankTarget = 0;
    if (!TortoiseBots::run::StandLeashOfMember(bot, leash, facts.reach.tankFighting, tankTarget))
        return false;
    leash.on = true;
    StandPullReachFacts& reach = facts.reach;
    reach.melee = !ai->IsRanged(bot) && !PlayerbotAI::IsHeal(bot, true);
    reach.bx = bot->GetPositionX();
    reach.by = bot->GetPositionY();
    reach.bz = bot->GetPositionZ();
    facts.underAttack = !bot->getAttackers().empty();
    Unit* const target = ai->GetAiObjectContext() ? ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() : nullptr;
    if (target && target->IsInWorld() && target->GetMapId() == bot->GetMapId() && !sServerFacade.IsFriendlyTo(bot, target))
    {
        facts.hasTarget = true;
        reach.tx = target->GetPositionX();
        reach.ty = target->GetPositionY();
        reach.tz = target->GetPositionZ();
        reach.reachYd = reach.melee ? sPlayerbotAIConfig.meleeDistance : ai->GetRange("spell");
        reach.tanksTarget = tankTarget && tankTarget == TortoiseBots::guid::Key(target->GetGUID());
        Unit* const victim = target->GetVictim();
        Player* const victimOwner = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        reach.targetHitsParty = victimOwner && (victimOwner == bot || bot->IsInSameRaidWith(victimOwner));
    }
    if (!StandPullLeashWalkBack(leash, facts, wx, wy, wz))
        return false;
    // One walk back per member per kStandPullWalkBackMs (the map's own thread owns its bots: one table per thread). The slot
    // is taken before the sight check below, so a member whose walk-back point is blind casts one ray per slot, not one per
    // engine tick (#949 r6 L1).
    thread_local std::unordered_map<uint64, uint32> lastWalk;
    uint32 const now = WorldTimer::getMSTime();
    uint64 const key = TortoiseBots::guid::Key(bot->GetGUID());
    auto const last = lastWalk.find(key);
    if (last != lastWalk.end() && now - last->second < kStandPullWalkBackMs)
        return false;
    if (lastWalk.size() > 4096)
        lastWalk.clear();
    lastWalk[key] = now;
    // The walk-back point must see the member's target (a caster is not walked out of sight of what it is casting at).
    if (facts.hasTarget && !StandPullPointSees(bot, target, wx, wy, wz))
    {
        facts.pointSees = false;
        if (!StandPullLeashWalkBack(leash, facts, wx, wy, wz))
            return false;
    }
    return true;
}
