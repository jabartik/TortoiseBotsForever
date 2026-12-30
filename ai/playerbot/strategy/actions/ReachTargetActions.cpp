// Implemented inline by ReachTargetActions.h, except the stand-pull leash hook (#945).
#include "ReachTargetActions.h"
#include "playerbot/strategy/values/TargetValue.h"
#include "playerbot/strategy/values/PartyMemberToHeal.h"
#include "playerbot/strategy/values/TankTargetValue.h"
#include "playerbot/strategy/Engine.h"
#include "playerbot/policy/combat/StandPullLeashPolicy.h"
#include "playerbot/HunterSwitchPolicy.h"
#include "playerbot/policy/combat/MoveOutCollisionPolicy.h"
#include "playerbot/policy/combat/PackSafeKillPolicy.h"
#include "host/TbAoeKeepLanding.h"
#include "playerbot/policy/combat/RunnerGuardPolicy.h"
#include "playerbot/policy/combat/WaitStepPolicy.h"
#include "playerbot/policy/combat/FightTetherPolicy.h"
#include "playerbot/policy/combat/RangedApproachPolicy.h"   // ApproachPoint: the lead bot's trail
#include "playerbot/policy/combat/LedgeHoldPolicy.h"
#include "playerbot/policy/combat/BlinkIdleGuardPolicy.h"
#include "playerbot/policy/combat/BlinkLandingPolicy.h"
#include "playerbot/strategy/values/PossibleTargetsValue.h"   // #1088 r3: the keep-out ring read of a leash point
#include "playerbot/FightTetherGlue.h"
#include "playerbot/DungeonPlanMgr.h"
#include "playerbot/FormationStationPolicy.h"
#include "playerbot/strategy/values/Formations.h"
#include "playerbot/strategy/values/LastMovementValue.h"
#include "playerbot/SideRoomGlue.h"
#include "playerbot/policy/combat/SideRoomPolicy.h"
#include "playerbot/strategy/triggers/GenericTriggers.h"
#include "playerbot/FollowShutDoorGlue.h"
#include "playerbot/LeadWayGlue.h"
#include "playerbot/BossTacticsMgr.h"
#include "runtime/BossPlanQuery.h"
#include "runtime/PlayerbotAIStorage.h"
#include "ObjectAccessor.h"
#include "CombatManager.h"
#include "GameTime.h"
#include "TemporarySummon.h"
#include "playerbot/StandLeashSummonGlue.h"
#include "GameObjectModel.h"
#include "ModelIgnoreFlags.h"
#include "ClosedDoorShape.h"
#include "runtime/OwnStepDoorVetoPolicy.h"

#include <string_view>
#include "runtime/DungeonRunPolicy.h"
#include "TbBotMgr.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "CellImpl.h"
#include "Creature.h"
#include "CreatureGroups.h"
#include "Group.h"
#include "Log.h"
#include "playerbot/AvoidAoePolicy.h"
#include "playerbot/PullAggroEstimatePolicy.h"   // AggroWakeRangeYd: the idle pack's waking range against the member
#include "host/TbLiveKeys.h"
#include "host/TbCoreGlue.h"
#include "host/TbGuidKey.h"
#include "host/TbGroundFollowWalk.h"
#include "host/TbPerfGuard.h"
#include "MotionMaster.h"
#include "Pet.h"
#include "MoveSpline.h"
#include "MoveSplineInit.h"
#include "PathGenerator.h"
#include "PointMovementGenerator.h"
#include "host/run/TbRunHooks.h"       // BotInLiveRun
#include "host/run/TbRunDoorWatch.h"
#include "playerbot/policy/death/PartyRaisePolicy.h"
#include "playerbot/policy/travel/TravelRoutePolicy.h"
#include "host/run/TbRunPlan.h"
#include "host/run/TbRunTuning.h"     // RangedWalkForSightOn
#include "../../../../runtime/CommandedGroupQuery.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <list>
#include <memory>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{
constexpr uint32 kStandPullWalkBackMs = 3000;

// The map's floor at (x, y), looked for from just above probeZ: a walk's end (ai::WalkEndFloor).
static bool WalkEndFloorAt(Player* bot, float x, float y, float probeZ, float& z)
{
    WorldPosition const point(bot->GetMapId(), x, y, probeZ);
    if (!bot->GetMap() || !point.isValid() || !point.isMmapLoaded(bot->GetInstanceId()))
        return false;
    z = GetHeightCompat(bot->GetMap(), x, y, probeZ);
    return z > INVALID_HEIGHT;
}

// Whether a walk's end is a swimmer's spot. Read from 2 yd above, as the floor is: an end under a ramp is judged by the water
// over that ramp.
static bool WalkEndSwims(Player* bot, float x, float y, float z)
{
    if (!bot->GetMap())
        return false;
    LiquidData liquid{};
    ZLiquidStatus const status = bot->GetMap()->GetLiquidStatus(bot->GetPhaseShift(), x, y, z + 2.0f, {}, &liquid);
    return ai::FightTetherSwimEnd(status != LIQUID_MAP_NO_WATER, z, liquid.level, liquid.depth_level);
}

// A stand leash walk's end, at a height between the stand's and the member's or its target's: put on its own floor. False: no
// floor near: no walk.
static bool StandPullWalkFloored(Player* bot, float standZ, float ownZ, float wx, float wy, float& wz)
{
    auto floorAt = [&](float probeZ, float& z) { return WalkEndFloorAt(bot, wx, wy, probeZ, z); };
    return ai::WalkEndFloor(wz, standZ, ownZ, WalkEndSwims(bot, wx, wy, wz), floorAt, wz);
}

// StandPullLeashReach with the walk it orders ending on its own floor before anything is asked about that point.
static ai::StandPullReach StandPullReachOnFloor(Player* bot, ai::StandPullLeash const& leash, ai::StandPullReachFacts const& r,
    float& wx, float& wy, float& wz)
{
    ai::StandPullReach const v = ai::StandPullLeashReach(leash, r, wx, wy, wz);
    if (v != ai::StandPullReach::EdgeMove && v != ai::StandPullReach::WalkBack)
        return v;
    if (!StandPullWalkFloored(bot, leash.z, r.bz, wx, wy, wz))
        return ai::StandPullLeashNoFloor(leash, r);
    // The point on the floor may be where the member already stands.
    if (v == ai::StandPullReach::EdgeMove &&
        ai::StandPullLeashDistance(r.bx, r.by, r.bz, wx, wy, wz) <= ai::kStandPullEdgeMarginYd)
        return ai::StandPullReach::Hold;
    return v;
}

// Whether a member standing at (x, y, z) sees the unit (eye height, the run's stand checks' own line).
bool StandPullPointSees(Player* bot, Unit* target, float x, float y, float z)
{
    float const h = 2.0f;
    return bot->GetMap() && IsInLineOfSightCompat(bot->GetMap(), x, y, z + h, target->GetPositionX(), target->GetPositionY(),
        target->GetPositionZ() + h);
}

// Whether a member standing at (x, y, z) sees the point (px, py, pz) (eye height at both ends).
bool PointSeesPoint(Player* bot, float x, float y, float z, float px, float py, float pz)
{
    float const h = 2.0f;
    return bot->GetMap() && IsInLineOfSightCompat(bot->GetMap(), x, y, z + h, px, py, pz + h);
}

// dmn-r9c: one idle unit of the support walk's read: a live hostile nobody has pulled (no victim), with the range it wakes on the
// member; 0 when the unit is not one. Same read as the path walk's own idle-pack step-back (possible targets no los: around a
// corner the next pack has no sight line to the member yet).
static float StandPullIdlePackRadius(PlayerbotAI* ai, Player* bot, ObjectGuid const& guid, bool knownBlocker = false)
{
    Unit* const unit = ai->GetUnit(guid);
    // Only a creature that can start this fight by proximity has a waking range for the member: it must be hostile to it (the
    // core's _IsTargetAcceptable), aggressive (CreatureAI::MoveInLineOfSight starts nobody else), and never neutral to all
    // (Creature::CanStartAttack): a defensive guard, a critter beside the road or a faction neutral to this member is no pack.
    if (!unit || !unit->IsInWorld() || !sServerFacade.IsAlive(unit) || !sServerFacade.IsHostileTo(unit, bot))
        return 0.0f;
    Creature* const creature = unit->ToCreature();
    if (!creature)
        return 0.0f;
    if (!creature->HasReactState(REACT_AGGRESSIVE) || creature->IsNeutralToAll())
        return 0.0f;
    // dmn-r11 (Opus F1): idle is no victim, not in combat, not crowd-controlled by us (the pull's sheep / sap beside the stand), not
    // evading. The cheap reads come first; the aura lookups of the crowd-control read only for a unit that passed them.
    bool const idle = knownBlocker ? !creature->IsInEvadeMode() :
        ai::StandLeashUnitIsIdle(unit->GetVictim() != nullptr, unit->IsInCombat(), false, creature->IsInEvadeMode());
    if (!idle ||
        !ai::StandLeashUnitIsIdle(false, false, ai::FindNonCcTargetStrategy::IsCrowdControlled(ai, unit), false))
        return 0.0f;
    // What a fighting enemy summoned is part of this fight, not a pack that a walk would wake.
    if (ai::StandLeashSummonInFight(bot, creature))
        return 0.0f;
    // The core's own waking range against this member, never GetAttackDistance alone: CanStartAttack measures edge to edge
    // (PullAggroEstimatePolicy.h AggroWakeRangeYd), so a guard that stops at the attack distance approves a walk the pack wakes on.
    return ai::AggroWakeRangeYd(creature->GetAttackDistance(bot), creature->m_CombatDistance, creature->GetCombatReach(),
        bot->GetCombatReach());
}

// TortoiseBots.Run.IdlePackFloor: 0 off (the plain 3D distance), else the height gap across which the core's CanStartAttack
// lets this non-flying creature wake (CREATURE_Z_ATTACK_RANGE + its combat distance + both combat reaches) plus the route margin.
// Read at config load with the other live keys. A flyer has no floor: 0 (any height).
// Only a member of a bot-led run outside raids (StandPullIdlePackFloorAllowed): everyone else keeps the plain distance.
static bool StandPullIdlePackFloorOn(Player* bot)
{
    return bot && bot->IsInWorld() && ai::StandPullIdlePackFloorAllowed(true,
        TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed, bot->GetMap()->IsRaid()) &&
        TortoiseBots::run::tuning::IdlePackFloorOn();
}

static float StandPullIdlePackFloorYd(Player* bot, Unit* unit, bool floorOn)
{
    if (!floorOn || !bot || !unit || !unit->IsInWorld())
        return 0.0f;
    Creature* const creature = unit->ToCreature();
    if (!creature || creature->CanFly())
        return 0.0f;
    return CREATURE_Z_ATTACK_RANGE + creature->m_CombatDistance + creature->GetCombatReach() + bot->GetCombatReach() +
        ai::kStandPullIdlePackRouteMarginYd;
}

// Whether `target` stands inside an idle unit's waking range plus the member's reach (StandPullTargetNearIdlePack): a walk
// toward it wakes the pack beside it. The read is the support walk's own (possible targets no los), every idle unit of it but the
// target itself, asked one by one until one covers it: no fixed number of units is read (the dangerous one need not come first).
bool StandPullTargetNearIdlePackRead(PlayerbotAI* ai, Player* bot, Unit* target, float reachYd,
    ObjectGuid* packGuid = nullptr)
{
    if (packGuid)
        *packGuid = ObjectGuid();
    if (!ai || !ai->GetAiObjectContext() || !target || !target->IsInWorld())
        return false;
    bool const floorOn = StandPullIdlePackFloorOn(bot);
    float const tx = target->GetPositionX(), ty = target->GetPositionY(), tz = target->GetPositionZ();
    for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible targets no los")->Get())
    {
        if (guid == target->GetGUID())
            continue;
        float const radius = StandPullIdlePackRadius(ai, bot, guid);
        if (radius <= 0.0f)
            continue;
        Unit* const unit = ai->GetUnit(guid);
        if (!unit)
            continue;
        ai::StandPullIdlePack pack{unit->GetPositionX(), unit->GetPositionY(), radius, unit->GetPositionZ()};
        pack.floorYd = StandPullIdlePackFloorYd(bot, unit, floorOn);
        if (ai::StandPullTargetNearIdlePack(tx, ty, tz, &pack, 1, reachYd))
        {
            if (packGuid)
                *packGuid = guid; // the run's tick reads this unit again: a patrol that walks off is no blocker
            return true;
        }
    }
    return false;
}

// Whether the bot's OWN way to its hit spot (the side of `target` that lies toward him, its own reach short of it) enters an
// idle unit's waking range plus kStandPullIdlePackRouteMarginYd: the whole navmesh route (the straight segment where none is
// found), every idle unit of the read asked. This is the safer rule instead of the target's spot alone and instead of the old
// bounded hold: a bot already inside the range may walk out, never closer (StandPullSupportWalkPassesIdlePack).
bool StandPullWalkEntersIdlePackRead(PlayerbotAI* ai, Player* bot, Unit* target, float reachYd, bool* targetNear = nullptr,
    ObjectGuid* packGuid = nullptr)
{
    if (targetNear)
        *targetNear = false;
    if (packGuid)
        *packGuid = ObjectGuid();
    if (!ai || !ai->GetAiObjectContext() || !bot || !target || !target->IsInWorld() || !bot->GetMap())
        return false;
    bool const floorOn = StandPullIdlePackFloorOn(bot);
    std::vector<ai::StandPullIdlePack> packs;
    std::vector<ObjectGuid> guids;
    for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible targets no los")->Get())
    {
        if (guid == target->GetGUID())
            continue;
        float const radius = StandPullIdlePackRadius(ai, bot, guid);
        if (radius <= 0.0f)
            continue;
        Unit* const unit = ai->GetUnit(guid);
        if (!unit || !unit->IsInWorld())
            continue;
        ai::StandPullIdlePack pack{unit->GetPositionX(), unit->GetPositionY(), radius, unit->GetPositionZ()};
        pack.floorYd = StandPullIdlePackFloorYd(bot, unit, floorOn);
        packs.push_back(pack);
        guids.push_back(guid);
    }
    if (packs.empty())
        return false;
    if (targetNear)
        *targetNear = ai::StandPullTargetNearIdlePack(target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(),
            packs.data(), packs.size(), reachYd);
    ai::StandPullWalkPoint const hit = ai::StandPullMeleeHitSpot(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
        target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(), reachYd);
    if (ai::StandPullLeashDistance(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), hit.x, hit.y, hit.z) <= 0.01f)
        return false; // already at its hit spot: no walk to judge
    // The route the walk really takes: the navmesh path to the hit spot, with the hit spot its last point (a path that stops
    // short still has its end judged); the straight segment where the mesh gives none.
    WorldPosition const from(bot);
    WorldPosition const to(bot->GetMapId(), hit.x, hit.y, hit.z);
    std::vector<WorldPosition> const route = from.GetPathTo(to, bot);
    std::vector<ai::StandPullWalkPoint> points;
    if (route.size() >= 2)
    {
        points.reserve(route.size() + 1);
        for (WorldPosition const& step : route)
            points.push_back(ai::StandPullWalkPoint{step.getX(), step.getY(), step.getZ()});
        ai::StandPullWalkPoint const& end = points.back();
        if (ai::StandPullLeashDistance(end.x, end.y, end.z, hit.x, hit.y, hit.z) > 0.01f)
            points.push_back(hit);
    }
    else
    {
        points.push_back(ai::StandPullWalkPoint{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()});
        points.push_back(hit);
    }
    for (std::size_t p = 0; p < packs.size(); ++p)
        if (ai::StandPullSupportWalkPassesIdlePack(points.data(), points.size(), packs[p],
                ai::kStandPullIdlePackRouteMarginYd))
        {
            if (packGuid)
                *packGuid = guids[p];
            return true;
        }
    return false;
}

// TortoiseBots.Run.HoldClearOfIdle: a crowd-controlled enemy is no attacker of the party and no tank target for the leash.
static bool StandPullUnitWaits(PlayerbotAI* ai, Player* bot, Unit* unit)
{
    return ai::ClearOfIdleStepsOn(bot) && ai::FindNonCcTargetStrategy::IsCrowdControlled(ai, unit);
}

// The tank's reach toward `target` under the leash (StandPullTankReach: a unit past the chase edge that is on nobody else, for
// the whole fight, is held; one on another member past kStandPullTankPickupYd too, and one standing inside an idle pack's waking
// range whatever else): true when held, and then a chase of THIS target under way ends (the tank stands where it is; a dodge, a
// follow or a run walk is left alone). `facts` already holds the leash's tank read. A hold the give-up cannot free
// (StandPullHoldStallsPull) is reported to the run, which pauses: the party is shot at from past an idle pack and nothing will
// move it by itself.
ai::StandPullReach StandPullTankHeld(PlayerbotAI* ai, Player* bot, Unit* target, ai::StandPullLeash const& leash,
    ai::StandPullReachFacts& facts, float& wx, float& wy, float& wz, ObjectGuid* routePack = nullptr)
{
    wx = 0.0f;
    wy = 0.0f;
    wz = 0.0f;
    if (routePack)
        *routePack = ObjectGuid();
    facts.tx = target->GetPositionX();
    facts.ty = target->GetPositionY();
    facts.tz = target->GetPositionZ();
    Unit* const victim = target->GetVictim();
    Player* const victimOwner = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
    // Another member of the party: a unit on the tank itself is where the tank stands.
    facts.targetHitsParty = victimOwner && victimOwner != bot && bot->IsInSameRaidWith(victimOwner) && !StandPullUnitWaits(ai, bot, target);
    facts.fleeing = TortoiseBots::run::UnitIsFleeing(target); // a runner is the tank's to go after
    // The tank's walk ends at the core's walk spacing (AiPlayerbot.MeleeDistance, 1.5 yd), the hit spot its move stops at; the
    // core's melee range counts both bodies' reaches (never below 5 yd) and is kept for tankReaches and the stall report only.
    facts.bx = bot->GetPositionX();
    facts.by = bot->GetPositionY();
    facts.bz = bot->GetPositionZ();
    float const meleeRange = bot->GetMeleeRange(target);
    facts.reachYd = sPlayerbotAIConfig.meleeDistance;
    facts.tankReaches = bot->IsWithinMeleeRange(target);
    // Every distance: a target inside the chase edge is no safe approach by itself (an idle unit just outside the edge wakes on the
    // few yards to such a target, and the give-up frees the hold only away from the pack), so the read is asked whenever a leash holds
    // the tank. The hold comes before the give-up and the edge in StandPullTankReach.
    ObjectGuid blocker;
    if (leash.on)
    {
        ObjectGuid routeBlocker;
        facts.targetNearIdlePack = StandPullTargetNearIdlePackRead(ai, bot, target, meleeRange, &blocker);
        facts.idlePackWalkEnters = StandPullWalkEntersIdlePackRead(ai, bot, target, sPlayerbotAIConfig.meleeDistance, nullptr,
            &routeBlocker);
        if (routePack)
            *routePack = facts.idlePackWalkEnters ? routeBlocker : ObjectGuid();
        if (facts.idlePackWalkEnters || !facts.targetNearIdlePack)
            blocker = routeBlocker; // a route hold names the unit the walk enters
    }
    ai::StandPullReach const verdict = ai::StandPullTankReach(leash, facts, wx, wy, wz);
    if (verdict == ai::StandPullReach::Free)
        return verdict;
    // The report names this unit and the idle unit that held the walk; the run reads both on its own tick, after refreshing the leash's
    // clocks, and pauses only while the hold still stands there (a unit that came or was hurt since is no stall, and neither is a
    // patrol that walked off the unit's spot).
    float stalledYd = 0.0f;
    if (verdict == ai::StandPullReach::Hold && ai::StandPullHoldStallsPull(leash, facts, stalledYd))
        TortoiseBots::run::NoteStandPullHold(bot, target, blocker);
    // #1265: a tank with no floor within a few yards below it (on the link over the pit) finishes its walk: a stop ends it over the pit.
    if (ai::LedgeHoldKeepsWalk(bot))
        return ai::StandPullReach::Hold;
    MotionMaster& mm = *bot->GetMotionMaster();
    if (mm.GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE && sServerFacade.GetChaseTarget(bot) == target)
    {
        mm.Clear();
        mm.Clear(MOTION_SLOT_DEFAULT);
        mm.MoveIdle();
    }
    return verdict;
}

// gnome-full-1517: the stand chase veto (DungeonRun::StandChaseVetoedUnit). The tank past its stand's 40 yd edge and within 50 yd of one of the row's next
// pull/boss rows is no reach, whatever the leash says: in the Gnomeregan step-170 wipe the leash was already gone when it chased the
// next packs. The row's own creatures are never vetoed, whatever their distance (the host read resolves their spawns, their formations and
// the fight record's survivors): the tank must reach its own pack. Ends a chase of THIS target only, exactly like StandPullTankHeld (nothing
// else is stopped, no move is issued), and writes one log line per bot per 5 s.
bool StandChaseVetoHeld(Player* bot, Unit* target)
{
    ai::StandChaseVeto veto;
    if (!TortoiseBots::run::StandChaseVetoOfMember(bot, target, veto) || !veto.on)
        return false;
    MotionMaster& mm = *bot->GetMotionMaster();
    if (mm.GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE && sServerFacade.GetChaseTarget(bot) == target)
    {
        mm.Clear();
        mm.Clear(MOTION_SLOT_DEFAULT);
        mm.MoveIdle();
    }
    thread_local std::unordered_map<uint64, uint32> lastLog;
    uint32 const now = WorldTimer::getMSTime();
    uint64 const key = TortoiseBots::guid::Key(bot->GetGUID());
    auto const last = lastLog.find(key);
    if (last == lastLog.end() || now - last->second >= 5000)
    {
        if (lastLog.size() > 4096)
            lastLog.clear();
        lastLog[key] = now;
        float const away = ai::StandPullLeashDistance(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), veto.x, veto.y,
            veto.z);
        sLog.outBasic("[BOT] stand-chase-veto %s target=%u guid=%llu stand=%.1f", (bot->GetName()).c_str(), target->GetEntry(),
            (unsigned long long)key, away);
    }
    return true;
}

// fu-holdleash: the tank's reach toward `target` under a sweeping hold's fight leash (DungeonRun::HoldTankLeashFor, ai::HoldTankReach).
// zf-stairs-2010: the tank's chase followed a Sandfury down the ramp to the stairs' base, 50 yd off the hold spot, in between the run's
// 4 s move orders (HoldLeashTick); zf-full2-1733: 29.7 yd off on wave 2, then the wipe. The tank stands and fights what comes to the
// spot; inside a crew-guard hold's crew bound (radius + 10 yd) every unit is free, so one the sweep picks at 14-18 yd is not
// held and the sweep does not stall; past the bound the tank stands and fights what comes to it. True when held, and then a
// chase of THIS target under way ends (taunt, ranged shot and target switch still run; nothing else is stopped).
bool HoldTankHeld(Player* bot, Unit* target)
{
    if (!PlayerbotAI::IsTank(bot, true))
        return false;
    ai::HoldTankLeash leash;
    if (!TortoiseBots::run::HoldLeashOfTank(bot, leash))
        return false;
    if (ai::HoldTankReach(leash, target->GetPositionX(), target->GetPositionY(), target->GetPositionZ())
            == ai::StandPullReach::Free)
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

ai::DeadZoneBlocker ai::DeadZoneStepBlocker(PlayerbotAI* ai, Player* bot, Unit* target, float x, float y, bool runOrder)
{
    static std::vector<std::uint32_t> const empty;
    auto const& own = runOrder ? TortoiseBots::run::DeadZonePullRowSpawns(bot) : empty;
    Creature const* const pulled = target->ToCreature();
    bool const pullingOwn = pulled && std::find(own.begin(), own.end(), pulled->GetSpawnId()) != own.end();
    for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible targets no los")->Get())
    {
        float const radius = StandPullIdlePackRadius(ai, bot, guid);
        if (radius <= 0.0f)
            continue;
        Unit* const unit = ai->GetUnit(guid);
        if (!unit || unit == target)
            continue;
        bool const samePack = own.empty() ? unit->GetDistance(target) <= kDeadZonePackMateYd :
            pullingOwn && std::find(own.begin(), own.end(), unit->ToCreature()->GetSpawnId()) != own.end();
        if (samePack)
            continue;
        ApproachIdlePack pack;
        pack.x = unit->GetPositionX();
        pack.y = unit->GetPositionY();
        pack.radius = radius + kDeadZonePackMarginYd;
        if (!ApproachPointClearOfPack(x, y, bot->GetPositionX(), bot->GetPositionY(), pack))
            return {unit, std::hypot(x - pack.x, y - pack.y), pack.radius};
    }
    return {};
}

bool ai::StandLeashSummonInFight(Player* member, Creature const* creature)
{
    if (!member || !creature)
        return false;
    TempSummon const* const summon = creature->ToTempSummon();
    ObjectGuid const summonerGuid = summon ? summon->GetSummonerGUID() : ObjectGuid();
    ObjectGuid const creatorGuid = creature->GetCreatorGUID();
    if (summonerGuid.IsEmpty() && creatorGuid.IsEmpty())
        return false;
    Unit* const summoner = summonerGuid.IsEmpty() ? nullptr : ObjectAccessor::GetUnit(*creature, summonerGuid);
    Unit* const creator = creatorGuid.IsEmpty() || creatorGuid == summonerGuid ? nullptr :
        ObjectAccessor::GetUnit(*creature, creatorGuid);
    // By the maker's combat references, not its victim: a caster stunned or hidden by its own summon spell has none. A
    // member's pet or totem counts for the member.
    return ai::StandLeashMakerInFight<Unit>({summoner, creator}, [creature](Unit* maker)
    {
        return ai::StandPullLeashDistance(creature->GetPositionX(), creature->GetPositionY(), creature->GetPositionZ(),
            maker->GetPositionX(), maker->GetPositionY(), maker->GetPositionZ());
    }, [member](Unit* maker)
    {
        for (auto const& [guid, ref] : maker->GetCombatManager().GetPvECombatRefs())
        {
            Unit* const other = ref->GetOther(maker);
            Player* const player = other ? other->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
            if (player && (player == member || player->IsInSameRaidWith(member)))
                return true;
        }
        return false;
    });
}

// Whether this bot's explicit attack target is the unit and the order was no run's own: a player's or GM's command always executes
// (the leash is the party's automation, player control comes first). The run marks its own orders as the automated target, and every
// command commit clears that mark (AttackAction::CommitExplicitAttackTarget).
bool ai::StandPullPlayerOrdered(PlayerbotAI* ai, Unit* target)
{
    return target && ai::StandPullPlayerOrdered(ai, target->GetGUID());
}

bool ai::StandPullPlayerOrdered(PlayerbotAI* ai, ObjectGuid const& target)
{
    if (!ai || !ai->GetAiObjectContext() || target.IsEmpty())
        return false;
    ObjectGuid const explicitTarget = ai->GetAiObjectContext()->GetValue<ObjectGuid>("explicit attack target")->Get();
    ObjectGuid const automatedTarget = ai->GetAiObjectContext()->GetValue<ObjectGuid>("automated attack target")->Get();
    if (ai::StandPullPlayerOrder(TortoiseBots::guid::Key(explicitTarget), TortoiseBots::guid::Key(automatedTarget),
            TortoiseBots::guid::Key(target)))
        return true;
    // A player's own pull request (not the run's or an automatic pull) is no automation's to hold while it is the active pull.
    PullStrategy const* const pull = PullStrategy::Get(ai);
    if (!pull || !pull->IsPullPlayerOrdered())
        return false;
    Unit* const pullTarget = pull->GetTarget();
    return ai::StandPullPlayerPullOrder(TortoiseBots::guid::Key(pullTarget ? pullTarget->GetGUID() : ObjectGuid()),
        pull->IsPullPlayerOrdered(), TortoiseBots::guid::Key(target));
}

// Whether the run holds this member for a stand pull the enemy has not reached yet (the leash's window phase).
static bool HealSightPullNotArrived(Player* bot)
{
    // A sight pull that moves or holds the party out of the shooters' view: he stays behind the corner with it.
    if (TortoiseBots::run::SightPullOfMember(bot))
        return true;
    ai::StandPullLeash leash;
    bool tankFighting = false;
    uint64_t tankTarget = 0;
    if (!TortoiseBots::run::StandLeashOfMember(bot, leash, tankFighting, tankTarget))
        return false;
    leash.on = true;
    return ai::StandLeashPhaseOf(leash, tankFighting) == ai::StandLeashPhase::Window;
}

bool ai::PlayerDungeonHealer(PlayerbotAI* ai, Player* bot)
{
    Map const* const map = bot->FindMap();
    return sPlayerbotAIConfig.healerSightWalk && map && map->IsNonRaidDungeon() && bot->GetGroup() &&
        !bot->GetGroup()->isRaidGroup() && PlayerbotAI::IsHeal(bot, true) && GroundDropLeader(ai, bot);
}

static bool HealSightFighting(Unit* member)
{
    auto const active = [member](auto const& refs) {
        for (auto const& [guid, ref] : refs)
            if (Unit const* enemy = ref && !ref->IsSuppressedFor(member) ? ref->GetOther(member) : nullptr;
                enemy && enemy->IsAlive() && member->IsHostileTo(enemy))
                return true;
        return false;
    };
    auto const& combat = member->GetCombatManager();
    return member->IsInCombat() && (member->GetVictim() || !member->getAttackers().empty() ||
        active(combat.GetPvECombatRefs()) || active(combat.GetPvPCombatRefs()));
}

Unit* ai::HealSightTarget(PlayerbotAI* ai, Player* bot, bool urgentOnly, Unit* walkingTo)
{
    uint32 const mana = bot->GetPower(POWER_MANA);
    auto* const heal = static_cast<PartyMemberToHeal*>(ai->GetAiObjectContext()->GetUntypedValue("party member to heal"));
    if (!mana || bot->GetHealthPct() < 50.0f || !PlayerDungeonHealer(ai, bot) || InWaterForApproach(bot))
        return urgentOnly || walkingTo ? nullptr : heal->Get();
    Unit* const ordinary = heal->Get();
    auto const clearOfClouds = [&](float x, float y, float z) {
        std::vector<AoeHazardCircle> rings;
        CollectDamagingDynObjHazardsAt(ai, bot, x, y, z, rings, true);
        return std::none_of(rings.begin(), rings.end(), [=](auto const& ring) { return InsideAoeEffect(ring, x, y, z); });
    };
    Player* best = nullptr;
    for (Player* member : heal->GetPartyMembers())
        if ((!walkingTo || member == walkingTo) && HealSightUrgentPatient(true, mana, member->GetHealthPct(),
                HealSightFighting(member), ordinary && ordinary != member ? ordinary->GetHealthPct() : 100.0f,
                best ? best->GetHealthPct() : 100.0f) && heal->Check(member) && member->InSamePhase(bot) &&
            !InWaterForApproach(member) && !AnotherHealerCoversAlly(ai, member, HealReachLimit(ai)) &&
            (walkingTo || (!GroundReachHeld(ai, member) && !bot->IsWithinLOSInMap(member, LINEOFSIGHT_ALL_CHECKS) &&
                !SideRoomWalkRefused(ai, bot, member->GetPositionX(), member->GetPositionY(), member->GetPositionZ()) &&
                clearOfClouds(member->GetPositionX(), member->GetPositionY(), member->GetPositionZ()))))
            best = member;
    return best || urgentOnly || walkingTo ? best : ordinary;
}

ai::HealSightFacts ai::HealSightFactsOf(PlayerbotAI* ai, Player* bot, Unit* target, float range)
{
    HealSightFacts f;
    f.keyOn = sPlayerbotAIConfig.healerSightWalk;
    if (!f.keyOn || !target || target == bot || !target->IsInWorld() || target->GetMapId() != bot->GetMapId() ||
        !sServerFacade.IsFriendlyTo(bot, target))
        return f;
    f.inRun = TortoiseBots::run::BotInLiveRun(bot);
    f.healer = PlayerbotAI::IsHeal(bot, true);
    f.friendNeeds = !target->IsAlive() || target->GetHealthPct() < sPlayerbotAIConfig.almostFullHealth;
    f.inRange = bot->GetDistance(target) <= range;
    if (!f.inRun || !f.healer)
        return f;
    f.sightPull = TortoiseBots::run::SightPullOfMember(bot);
    f.pullNotArrived = HealSightPullNotArrived(bot);
    if (!f.sightPull && (!f.friendNeeds || !f.inRange))
        return f;
    f.inSight = bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
    return f;
}

// Whether the stand pull's walk to (x, y, z) would take a healer out of sight of the friend he has to heal.
static bool HealSightBlindSpot(PlayerbotAI* ai, Player* bot, float x, float y, float z)
{
    if (!sPlayerbotAIConfig.healerSightWalk || !PlayerbotAI::IsHeal(bot, true) || !ai->GetAiObjectContext())
        return false;
    Unit* const patient = ai->GetAiObjectContext()->GetValue<Unit*>("party member to heal")->Get();
    if (!patient)
        return false;
    return ai::HealSightKeepsOffLeash(ai::HealSightFactsOf(ai, bot, patient, ai->GetRange("heal")),
        StandPullPointSees(bot, patient, x, y, z));
}

// #1080: whether the walk the leash is about to send a member on goes into the ring of a live hostile proximity mine (Gnomeregan's
// Dark Iron Land Mine, AvoidAoePolicy.h): it ends in one, or it starts outside and crosses one on the way (PathEntersAoeHazard on the
// path the walk takes; the straight line from the member is the fallback when the navmesh finds no path, and a walk out of a ring is no
// refusal). #1116: the leash sends a MOVE_PATHFINDING point move, so its own PathGenerator path is judged, not only the line, and a
// mine on a detour is found. The pack that comes to the stand drops them at its own feet, and the avoid-aoe step-out moves the
// members out of their rings; a walk back or an edge move into one would undo it (walk out, walk back, blown up). One scan of the
// mine's entry over the walk's reach, only when the map lists a mine and only for a walk the leash is about to make.
// #1088 r4: exported (ReachTargetActions.h) for the host's one walk-allowed point (TbOrders.cpp PartyWalkAllowed): both party walks ask
// it there too, so a point the leash's own sight fallback picked after its check is still checked before the move.
static bool StandPullWalkPathEntersMineRing(Player* bot, std::vector<std::array<float, 3>> const& walkPath, float farYd)
{
    for (ai::ProximityMine const& mine : ai::kProximityMines)
    {
        if (mine.mapId != bot->GetMapId())
            continue;
        // Every mine the walked path can touch: its last point stands up to
        // `farYd` from the bot, and the ring is the mine's own reach (the grid
        // query adds both combat reaches to its radius itself).
        float const scan = ai::ProximityMineScanYd(mine, farYd);
        std::list<Creature*> found;
        bot->GetCreatureListWithEntryInGrid(found, mine.entry, scan);
        for (Creature* const unit : found)
        {
            if (!unit || !unit->IsInWorld() || !unit->IsAlive() || !sServerFacade.IsHostileTo(unit, bot))
                continue;
            if (ai::PathEntersAoeHazard(ai::ProximityMineCircle(mine, unit->GetPositionX(), unit->GetPositionY(),
                    unit->GetPositionZ(), unit->GetCombatReach(), bot->GetCombatReach()), walkPath))
                return true;
        }
    }
    return false;
}

bool ai::StandPullWalkEntersMineRing(Player* bot, float x, float y, float z)
{
    if (!sPlayerbotAIConfig.avoidCreatureAuras || !bot->GetMap() || !ai::ProximityMineMapListed(bot->GetMapId()))
        return false;
    // The leash walks with MOVE_PATHFINDING: one PathGenerator::CalculatePath(dest,
    // false), which its point generator travels as a straight line when the
    // navmesh finds no path. The path is built once here, as the walk builds it.
    float const bx = bot->GetPositionX(), by = bot->GetPositionY(), bz = bot->GetPositionZ();
    std::vector<std::array<float, 3>> walkPath;
    float farYd = 0.0f;
    PathGenerator path(bot);
    TortoiseBots::perfguard::PathSearchClock const searchClock;
    bool const calculated = path.CalculatePath(x, y, z, false);
    searchClock.Done(path, bot->GetMapId());
    if (calculated && !(static_cast<uint32>(path.GetPathType()) & PATHFIND_NOPATH))
    {
        for (G3D::Vector3 const& point : path.GetPath())
        {
            walkPath.push_back({ point.x, point.y, point.z });
            float const dx = point.x - bx, dy = point.y - by;
            float const dist = std::sqrt(dx * dx + dy * dy);
            if (dist > farYd)
                farYd = dist;
        }
    }
    if (walkPath.size() < 2)
    {
        walkPath = { { bx, by, bz }, { x, y, z } };
        float const dx = x - bx, dy = y - by;
        farYd = std::sqrt(dx * dx + dy * dy);
    }
    return StandPullWalkPathEntersMineRing(bot, walkPath, farYd);
}

bool ai::StandPullWalkRouteEntersMineRing(Player* bot, std::vector<WorldPosition> const& route)
{
    if (!sPlayerbotAIConfig.avoidCreatureAuras || !bot || !bot->GetMap() || !ai::ProximityMineMapListed(bot->GetMapId()) ||
        route.size() < 2)
        return false;
    float const bx = bot->GetPositionX(), by = bot->GetPositionY();
    std::vector<std::array<float, 3>> walkPath;
    walkPath.reserve(route.size());
    float farYd = 0.0f;
    for (WorldPosition const& point : route)
    {
        walkPath.push_back({ point.getX(), point.getY(), point.getZ() });
        float const dx = point.getX() - bx, dy = point.getY() - by;
        float const dist = std::sqrt(dx * dx + dy * dy);
        if (dist > farYd)
            farYd = dist;
    }
    return StandPullWalkPathEntersMineRing(bot, walkPath, farYd);
}

int ai::StandPullLeashVerdict(PlayerbotAI* ai, Player* bot, Unit* target, float reachYd, float& wx, float& wy, float& wz)
{
    if (!ai || !bot || !target || !target->IsInWorld() || target->GetMapId() != bot->GetMapId() ||
        sServerFacade.IsFriendlyTo(bot, target))
        return 0;
    // Player control first: a player's or GM's explicit attack order walks and chases as it would without the leash. The party's own
    // reaches keep the leash; only this order's unit is exempt, and only while it is the ordered one.
    if (StandPullPlayerOrdered(ai, target))
        return 0;
    StandPullReachFacts facts;
    LastMovement& lastMovement = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    auto const noteHeld = [&](ObjectGuid const& packGuid)
    {
        lastMovement.heldReason = facts.idlePackWalkEnters ? MOVE_FAIL_HELD_IDLE_PACK : MOVE_FAIL_HELD_STAND;
        lastMovement.heldEntry = 0;
        if (facts.idlePackWalkEnters && !packGuid.IsEmpty())
        {
            Unit* const pack = ai->GetUnit(packGuid);
            if (pack)
                lastMovement.heldEntry = pack->GetEntry();
        }
    };
    bool const tank = PlayerbotAI::IsTank(bot, true);
    ObjectGuid packGuid;
    // gnome-full-1517: the tank's step-long outer bound sits before the leash read: in the evidence the leash was gone, and this must hold then.
    if (tank && StandChaseVetoHeld(bot, target))
    {
        noteHeld(ObjectGuid());
        return 1;
    }
    StandPullLeash leash;
    uint64_t tankTarget = 0;
    if (!TortoiseBots::run::StandLeashOfMember(bot, leash, facts.tankFighting, tankTarget)) // fu-holdleash: a sweeping hold's leash, no stand pull to read
    {
        if (tank && HoldTankHeld(bot, target))
        {
            noteHeld(ObjectGuid());
            return 1;
        }
        return 0;
    }
    leash.on = true;
    if (tank)
    {
        ObjectGuid tankPack;
        ai::StandPullReach const tankVerdict = StandPullTankHeld(ai, bot, target, leash, facts, wx, wy, wz, &tankPack);
        if (tankVerdict == ai::StandPullReach::Free)
        {
            if (HoldTankHeld(bot, target))
            {
                noteHeld(ObjectGuid());
                return 1;
            }
            return 0;
        }
        if (tankVerdict == ai::StandPullReach::Hold)
        {
            noteHeld(tankPack);
            return 1;
        }
        // EdgeMove: the hit-spot point move shares the members' throttle and safety checks below.
    }
    else
    {
    facts.melee = !ai->IsRanged(bot) && !PlayerbotAI::IsHeal(bot, true);
    facts.bx = bot->GetPositionX();
    facts.by = bot->GetPositionY();
    facts.bz = bot->GetPositionZ();
    facts.tx = target->GetPositionX();
    facts.ty = target->GetPositionY();
    facts.tz = target->GetPositionZ();
    // Only a melee member walks to the unit (a ranged one shoots it from the edge, pack or no pack); the policy reads the fact for
    // that half alone, at any distance: a target inside the chase edge can stand by an idle unit too, and the walk's own route to
    // its hit spot is asked, whole and with a margin, not the target's spot. During a give-up release the same fact keeps the
    // member with a tank the pack still holds.
    if (facts.melee)
        facts.idlePackWalkEnters = StandPullWalkEntersIdlePackRead(ai, bot, target, reachYd, &facts.targetNearIdlePack, &packGuid);
    facts.reachYd = reachYd;
    facts.tanksTarget = tankTarget && tankTarget == TortoiseBots::guid::Key(target->GetGUID()) && !StandPullUnitWaits(ai, bot, target);
    Unit* const victim = target->GetVictim();
    Player* const victimOwner = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
    facts.targetHitsParty = victimOwner && (victimOwner == bot || bot->IsInSameRaidWith(victimOwner)) && !StandPullUnitWaits(ai, bot, target);
    StandPullReach verdict = StandPullReachOnFloor(bot, leash, facts, wx, wy, wz);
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
            verdict = StandPullReachOnFloor(bot, leash, facts, wx, wy, wz);
            if (verdict == StandPullReach::Free)
                return 0;
        }
    }
    // #1088 r3 (Maraudon orange step 285): the creature keep-out ring wins over the leash. A ringed hold point (where the member
    // stands) or ringed walk-to point is no place to hold it or send it: the member is released (Free), so its own reach and the
    // keep-out step decide, and a refused walk is asked again on the reach's normal tick (no clock of its own).
    if (verdict != StandPullReach::Free && sPlayerbotAIConfig.avoidCreatureAuras)
    {
        bool const here = verdict == StandPullReach::Hold;
        bool const endRinged = ai::StandLeashEndRinged(ai, here ? facts.bx : wx, here ? facts.by : wy, here ? facts.bz : wz);
        verdict = StandPullRingVerdict(verdict, sPlayerbotAIConfig.avoidCreatureAuras, endRinged);
        if (verdict == StandPullReach::Free)
            return 0;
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
    {
        noteHeld(packGuid);
        return 1;
    }
    }
    // A point move (to the edge toward the target, or back to it): one per member per kStandPullWalkBackMs (the map's
    // own thread owns its bots: one table per thread), held in between.
    thread_local std::unordered_map<uint64, uint32> lastMove;
    uint32 const now = WorldTimer::getMSTime();
    uint64 const key = TortoiseBots::guid::Key(bot->GetGUID());
    auto const last = lastMove.find(key);
    if (last != lastMove.end() && now - last->second < kStandPullWalkBackMs)
    {
        noteHeld(packGuid);
        return 1;
    }
    if (lastMove.size() > 4096)
        lastMove.clear();
    lastMove[key] = now;
    // The walk goes into a live mine's ring (#1080): the member stays where it is for this window, no walk into the blast.
    // A healer stays too where the walk would take him out of sight of a friend he has to heal (HealSightWalkPolicy.h).
    if (StandPullWalkEntersMineRing(bot, wx, wy, wz) || HealSightBlindSpot(ai, bot, wx, wy, wz))
    {
        noteHeld(packGuid);
        return 1;
    }
    return 2;
}

bool ai::StandPullLeashHoldsTarget(PlayerbotAI* ai, Player* bot, Unit* target, float reachYd, bool standLeash,
    StandPullLeash const& leashIn, bool tankFighting, uint64_t tankTarget)
{
    if (!ai || !bot || !target || !target->IsInWorld() || target->GetMapId() != bot->GetMapId() ||
        sServerFacade.IsFriendlyTo(bot, target))
        return false;
    bool const tank = PlayerbotAI::IsTank(bot, true);
    if (tank)
    {
        ai::StandChaseVeto veto;
        if (TortoiseBots::run::StandChaseVetoOfMember(bot, target, veto) && veto.on)
            return true;
    }
    if (!standLeash)
    {
        if (!tank)
            return false;
        ai::HoldTankLeash hold;
        if (!TortoiseBots::run::HoldLeashOfTank(bot, hold))
            return false;
        return ai::HoldTankReach(hold, target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()) !=
            ai::StandPullReach::Free;
    }
    StandPullLeash leash = leashIn;
    leash.on = true;
    StandPullReachFacts facts;
    facts.tankFighting = tankFighting;
    if (tank)
    {
        facts.tx = target->GetPositionX();
        facts.ty = target->GetPositionY();
        facts.tz = target->GetPositionZ();
        facts.bx = bot->GetPositionX();
        facts.by = bot->GetPositionY();
        facts.bz = bot->GetPositionZ();
        facts.reachYd = sPlayerbotAIConfig.meleeDistance;
        Unit* const victim = target->GetVictim();
        Player* const victimOwner = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        facts.targetHitsParty = victimOwner && victimOwner != bot && bot->IsInSameRaidWith(victimOwner) && !StandPullUnitWaits(ai, bot, target);
        facts.fleeing = TortoiseBots::run::UnitIsFleeing(target);
        facts.idlePackWalkEnters = StandPullWalkEntersIdlePackRead(ai, bot, target, sPlayerbotAIConfig.meleeDistance,
            &facts.targetNearIdlePack);
        ai::StandPullReach const tankVerdict = StandPullTankReach(leash, facts);
        if (tankVerdict == StandPullReach::Hold)
            return true;
        if (tankVerdict == StandPullReach::EdgeMove)
            return false;
        ai::HoldTankLeash hold;
        if (!TortoiseBots::run::HoldLeashOfTank(bot, hold))
            return false;
        return ai::HoldTankReach(hold, facts.tx, facts.ty, facts.tz) != StandPullReach::Free;
    }
    facts.melee = !ai->IsRanged(bot) && !PlayerbotAI::IsHeal(bot, true);
    facts.bx = bot->GetPositionX();
    facts.by = bot->GetPositionY();
    facts.bz = bot->GetPositionZ();
    facts.tx = target->GetPositionX();
    facts.ty = target->GetPositionY();
    facts.tz = target->GetPositionZ();
    facts.reachYd = reachYd;
    facts.tanksTarget = tankTarget && tankTarget == TortoiseBots::guid::Key(target->GetGUID()) && !StandPullUnitWaits(ai, bot, target);
    Unit* const victim = target->GetVictim();
    Player* const victimOwner = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
    facts.targetHitsParty = victimOwner && (victimOwner == bot || bot->IsInSameRaidWith(victimOwner)) && !StandPullUnitWaits(ai, bot, target);
    if (facts.melee)
        facts.idlePackWalkEnters = StandPullWalkEntersIdlePackRead(ai, bot, target, reachYd, &facts.targetNearIdlePack);
    float wx = 0.0f, wy = 0.0f, wz = 0.0f;
    StandPullReach verdict = StandPullReachOnFloor(bot, leash, facts, wx, wy, wz);
    if (verdict == StandPullReach::Free)
        return false;
    if (facts.targetHitsParty || (facts.melee && facts.tanksTarget))
    {
        bool const here = verdict == StandPullReach::Hold;
        if (!StandPullPointSees(bot, target, here ? facts.bx : wx, here ? facts.by : wy, here ? facts.bz : wz))
        {
            facts.pointSees = false;
            verdict = StandPullReachOnFloor(bot, leash, facts, wx, wy, wz);
            if (verdict == StandPullReach::Free)
                return false;
        }
    }
    if (verdict != StandPullReach::Free && sPlayerbotAIConfig.avoidCreatureAuras)
    {
        bool const here = verdict == StandPullReach::Hold;
        bool const endRinged = StandLeashEndRinged(ai, here ? facts.bx : wx, here ? facts.by : wy, here ? facts.bz : wz);
        verdict = StandPullRingVerdict(verdict, sPlayerbotAIConfig.avoidCreatureAuras, endRinged);
        if (verdict == StandPullReach::Free)
            return false;
    }
    return verdict == StandPullReach::Hold;
}

bool ai::StandPullLeashSupervise(PlayerbotAI* ai, Player* bot, float& wx, float& wy, float& wz)
{
    if (!ai || !bot || !bot->IsAlive() || !bot->IsInWorld())
        return false;
    if (PlayerbotAI::IsTank(bot, true))
    {
        if (!bot->IsInCombat())
            return false;
        // The tank is never walked back, but a chase it already runs (a unit inside the chase edge that then moved off, the
        // tank staying in melee reach so its reach never asks again) ends once the unit stands past the edge (#949 review).
        MotionMaster& mm = *bot->GetMotionMaster();
        Unit* const chased = mm.GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE ? sServerFacade.GetChaseTarget(bot) : nullptr;
        if (chased && chased->IsInWorld() && chased->GetMapId() == bot->GetMapId() && !sServerFacade.IsFriendlyTo(bot, chased))
        {
            // An explicit player/GM order's chase is the player's: the leash does not end it (the same exemption the reach read makes).
            if (StandPullPlayerOrdered(ai, chased))
                return false;
            // gnome-full-1517: the chase the core already runs (an attack order) ends here too, before the leash's own tank read.
            if (StandChaseVetoHeld(bot, chased))
                return false;
            StandPullLeash tankLeash;
            StandPullReachFacts tankFacts;
            uint64_t tankTank = 0;
            if (TortoiseBots::run::StandLeashOfMember(bot, tankLeash, tankFacts.tankFighting, tankTank))
            {
                tankLeash.on = true;
                float mx = 0.0f, my = 0.0f, mz = 0.0f;
                StandPullTankHeld(ai, bot, chased, tankLeash, tankFacts, mx, my, mz);
            }
            HoldTankHeld(bot, chased); // fu-holdleash: a chase that started inside the hold's edge ends once the unit is past it
        }
        return false;
    }
    StandPullLeash leash;
    StandPullSuperviseFacts facts;
    uint64_t tankTarget = 0;
    if (!TortoiseBots::run::StandLeashOfMember(bot, leash, facts.reach.tankFighting, tankTarget))
        return false;
    // #1265: a member not in combat himself is read too while the party's pull is under way, unless he eats, drinks or loots.
    bool const busy = ai->HasSeatedMeal(true) || ai->HasSeatedMeal(false) || bot->HasUnitFlag(UNIT_FLAG_LOOTING) ||
        !bot->GetLootGUID().IsEmpty();
    if (!StandPullSupervisesMember(bot->IsInCombat(), facts.reach.tankFighting, busy))
        return false;
    leash.on = true;
    StandPullReachFacts& reach = facts.reach;
    reach.melee = !ai->IsRanged(bot) && !PlayerbotAI::IsHeal(bot, true);
    reach.bx = bot->GetPositionX();
    reach.by = bot->GetPositionY();
    reach.bz = bot->GetPositionZ();
    facts.underAttack = !bot->getAttackers().empty();
    Unit* const target = ai->GetAiObjectContext() ? ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() : nullptr;
    // The member's explicit order walks and chases as it would without the leash: no walk-back, no chase end.
    if (target && StandPullPlayerOrdered(ai, target))
        return false;
    if (target && target->IsInWorld() && target->GetMapId() == bot->GetMapId() && !sServerFacade.IsFriendlyTo(bot, target))
    {
        facts.hasTarget = true;
        reach.tx = target->GetPositionX();
        reach.ty = target->GetPositionY();
        reach.tz = target->GetPositionZ();
        reach.reachYd = reach.melee ? sPlayerbotAIConfig.meleeDistance : ai->GetRange("spell");
        reach.tanksTarget = tankTarget && tankTarget == TortoiseBots::guid::Key(target->GetGUID()) && !StandPullUnitWaits(ai, bot, target);
        Unit* const victim = target->GetVictim();
        Player* const victimOwner = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        reach.targetHitsParty = victimOwner && (victimOwner == bot || bot->IsInSameRaidWith(victimOwner)) && !StandPullUnitWaits(ai, bot, target);
    }
    // A chase under way is the same walk a new reach would hold: during a release a melee member whose chased unit stands inside
    // an idle pack's waking range ends that chase here. Its reach is not asked again once it stands in the unit's range, so the
    // suspension alone would let it follow the pack in. Every other suspension (the lead bot's roam, a sight pull) frees it.
    if (leash.membersSuspended && leash.suspendedByRelease && reach.melee)
    {
        MotionMaster& mm = *bot->GetMotionMaster();
        Unit* const chased = mm.GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE ? sServerFacade.GetChaseTarget(bot) : nullptr;
        if (chased && chased->IsInWorld() && chased->GetMapId() == bot->GetMapId() && !sServerFacade.IsFriendlyTo(bot, chased) &&
            !StandPullPlayerOrdered(ai, chased) &&
            ai::StandPullReleaseChaseHeld(leash, reach.tankFighting, reach.melee,
                StandPullWalkEntersIdlePackRead(ai, bot, chased, sPlayerbotAIConfig.meleeDistance)))
        {
            mm.Clear();
            mm.Clear(MOTION_SLOT_DEFAULT);
            mm.MoveIdle();
            return false;
        }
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
    // The walk's end gets its own floor before anything is asked about it.
    if (!StandPullWalkFloored(bot, leash.z, reach.bz, wx, wy, wz))
        return false;
    // A walk back into a live mine's ring would undo the avoid-aoe step-out and walk the member into the blast (#1080).
    if (StandPullWalkEntersMineRing(bot, wx, wy, wz))
        return false;
    // The walk-back point must see the member's target (a caster is not walked out of sight of what it is casting at).
    if (facts.hasTarget && !StandPullPointSees(bot, target, wx, wy, wz))
    {
        facts.pointSees = false;
        if (!StandPullLeashWalkBack(leash, facts, wx, wy, wz))
            return false;
    }
    // Nor out of sight of a friend the healer has to heal (HealSightWalkPolicy.h).
    if (HealSightBlindSpot(ai, bot, wx, wy, wz))
        return false;
    return true;
}

// dmn-r9c: the leash's hold over the party's pull window (StandPullLeashPolicy.h StandPullLeashHoldsPullWindow), read live.
static bool StandPullPullWindowLeash(Player* bot, ai::StandPullLeash& leash, bool& tankFighting)
{
    if (!bot || !bot->IsAlive() || !bot->IsInWorld())
        return false;
    uint64_t tankTarget = 0;
    tankFighting = false;
    return TortoiseBots::run::StandLeashOfMember(bot, leash, tankFighting, tankTarget);
}

bool ai::StandPullSafeDistanceWalkOffFor(PlayerbotAI* ai, Player* bot)
{
    StandPullLeash leash;
    bool tankFighting = false;
    // ShouldWait is asked for every candidate action (WaitForAttackMultiplier): the run read is skipped unless a pull window runs.
    if (!ai || !ai->HasPullWindow() || !StandPullPullWindowLeash(bot, leash, tankFighting))
        return false;
    return StandPullSafeDistanceWalkOff(leash, tankFighting, TortoiseBots::run::StandLeashLeadOfMember(bot));
}

bool ai::StandPullHealerPassesWaitFor(PlayerbotAI* ai, Player* bot)
{
    StandPullLeash leash;
    bool tankFighting = false;
    // Same gate: asked for a heal or support candidate action, the run read is skipped unless a pull window runs.
    if (!ai || !ai->HasPullWindow() || !StandPullPullWindowLeash(bot, leash, tankFighting))
        return false;
    return StandPullHealerPassesWait(leash, tankFighting, PlayerbotAI::IsHeal(bot, true),
        StandPullHealerAct::Support);
}

// ---- dmn-r10: the ONE stand-leash movement policy's glue (StandPullLeashPolicy.h StandLeashJudgeMove) ----------------------------------
// Every movement source asks here: MovementAction::MoveTo2 (destination, every point move, flee, follow, support walk), the dispatch and
// the swim hand-off (route), the follow action, the pet attack command, the mage's Blink, the reach's friendly chase, and the per-tick
// supervision of the one guarded route object. This reads the world; the policy decides.
namespace
{
bool StandLeashRead(PlayerbotAI* ai, Player* bot, ai::StandPullLeash& leash, bool& tankFighting, bool& isLead)
{
    if (!ai || !bot || !bot->IsAlive() || !bot->IsInWorld())
        return false;
    uint64_t tankTarget = 0;
    tankFighting = false;
    bool const awayLead = TortoiseBots::run::StandPullAwayPullLead(bot);
    if (!TortoiseBots::run::StandLeashOfMember(bot, leash, tankFighting, tankTarget))
    {
        if (!awayLead)
            return false;
        leash = ai::StandPullLeash();
        leash.awayPull = true;
        tankFighting = true;
        isLead = true;
        return true;
    }
    if (awayLead)
    {
        leash.awayPull = true;
        isLead = true;
    }
    else
        isLead = TortoiseBots::run::StandLeashLeadOfMember(bot);
    return true;
}

// The member's facts for a source and the leash read; false when no leash holds the member (no run, the lead bot, phase Off).
bool StandLeashFacts(PlayerbotAI* ai, Player* bot, ai::StandLeashSource source, ai::StandPullLeash& leash,
    ai::StandLeashMoveFacts& f, ObjectGuid const& servedTarget = ObjectGuid())
{
    bool tankFighting = false, isLead = false;
    if (!StandLeashRead(ai, bot, leash, tankFighting, isLead))
        return false;
    bool const offLapPull = isLead && leash.awayPull;
    if ((isLead && !offLapPull) || (!offLapPull && ai::StandLeashPhaseOf(leash, tankFighting) == ai::StandLeashPhase::Off))
        return false;
    f = ai::StandLeashMoveFacts();
    f.source = source;
    f.isLead = isLead;
    f.offLapPull = offLapPull;
    f.playerOrdered = !servedTarget.IsEmpty() && ai::StandPullPlayerOrdered(ai, servedTarget);
    f.tankFighting = tankFighting;
    f.melee = !ai->IsRanged(bot) && !PlayerbotAI::IsHeal(bot, true);
    f.bx = bot->GetPositionX();
    f.by = bot->GetPositionY();
    f.bz = bot->GetPositionZ();
    return true;
}

// One scan of the idle units in the member's read: whether any stands there at all, and whether the route passes one's aggro radius.
// Every unit is asked, never a fixed first few (the creature standing on the route need not come first in the read).
void StandLeashScanIdlePacks(PlayerbotAI* ai, Player* bot, std::vector<WorldPosition> const* route, bool& anyIdle, bool& crosses,
    float slackYd = 0.0f, bool offLapPull = false, std::vector<ObjectGuid>* crossers = nullptr)
{
    anyIdle = false;
    crosses = false;
    bool const floorOn = StandPullIdlePackFloorOn(bot);
    std::vector<ai::StandPullWalkPoint> points;
    if (route && route->size() >= 2)
    {
        points.reserve(route->size());
        for (WorldPosition const& point : *route)
            points.push_back(ai::StandPullWalkPoint{point.getX(), point.getY(), point.getZ()});
    }
    for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible targets no los")->Get())
    {
        float const radius = StandPullIdlePackRadius(ai, bot, guid);
        if (radius <= 0.0f)
            continue;
        // The off-lap pull's own formation is not an idle pack to its lead: the target is idle and out of combat by
        // definition, and the way to it ends inside its own waking radius (the host's AwayRoute leaves it out too).
        if (offLapPull)
        {
            Unit* const own = ai->GetUnit(guid);
            if (!own || TortoiseBots::run::StandPullAwayOwnUnit(bot, own))
                continue;
        }
        anyIdle = true;
        if (points.size() < 2)
            continue;
        Unit* const unit = ai->GetUnit(guid);
        ai::StandPullIdlePack pack{unit->GetPositionX(), unit->GetPositionY(), radius + slackYd, unit->GetPositionZ()};
        pack.floorYd = StandPullIdlePackFloorYd(bot, unit, floorOn);
        if (ai::StandPullSupportWalkPassesIdlePack(points.data(), points.size(), pack))
        {
            if (crossers) // the raise walk asks for every unit that blocks
            {
                crosses = true;
                crossers->push_back(guid);
                continue;
            }
            crosses = true;
            return;
        }
    }
}

// A creature that blocked a raise walk, read wherever it stands now (the bot may be out of its own read of it): idle with
// `route` through its waking range, or in a fight or a crowd control and so not gone yet.
bool RaisePackStillOnWay(PlayerbotAI* ai, Player* bot, ObjectGuid const& guid, std::vector<WorldPosition> const& route)
{
    Unit* const unit = ai->GetUnit(guid);
    if (!unit || !unit->IsInWorld() || !sServerFacade.IsAlive(unit))
        return false;
    float const radius = StandPullIdlePackRadius(ai, bot, guid);
    if (radius <= 0.0f)
        return unit->IsInCombat();
    std::vector<ai::StandPullWalkPoint> points;
    for (WorldPosition const& point : route)
        points.push_back(ai::StandPullWalkPoint{point.getX(), point.getY(), point.getZ()});
    ai::StandPullIdlePack pack{unit->GetPositionX(), unit->GetPositionY(), radius, unit->GetPositionZ()};
    pack.floorYd = StandPullIdlePackFloorYd(bot, unit, StandPullIdlePackFloorOn(bot));
    return points.size() >= 2 && ai::StandPullSupportWalkPassesIdlePack(points.data(), points.size(), pack);
}

// The guarded route object: the id of the spline a guarded move launched (one per member, the map's own thread owns its bots).
struct StandLeashRouteRecord
{
    uint32 splineId = 0;
    ai::StandLeashSource source = ai::StandLeashSource::PointMove;
    uint32 checkedMs = 0; // dmn-r11: the last time the whole remaining route was read against the live idle packs
};

std::unordered_map<uint64, StandLeashRouteRecord>& StandLeashRoutes()
{
    static thread_local std::unordered_map<uint64, StandLeashRouteRecord> routes;
    return routes;
}

// Point moves launched outside the guard (a player's ordered walk, a hazard step-out): the live-path read skips them even with
// no route record. A point move's generator owns it through initialization and re-paths (each launches a new spline); a raw
// spline with no point generator is owned only while that spline stands.
struct StandLeashExemptMove
{
    uint32 splineId = 0;
    MovementGenerator const* generator = nullptr;
};

std::unordered_map<uint64, StandLeashExemptMove>& StandLeashExemptMoves()
{
    static thread_local std::unordered_map<uint64, StandLeashExemptMove> exempt;
    return exempt;
}

struct StandLeashChaseRead
{
    uint64 target = 0;
    float endX = 0.0f, endY = 0.0f, endZ = 0.0f;
    uint32 readMs = 0;
    std::vector<WorldPosition> route; // navmesh route read for this end; empty when no idle pack stood in the read
};

std::unordered_map<uint64, StandLeashChaseRead>& StandLeashChaseReads()
{
    static thread_local std::unordered_map<uint64, StandLeashChaseRead> reads;
    return reads;
}
}

bool ai::StandLeashChasePathCacheOn()
{
    return tbhost::livekeys::Get().chasePathCache;
}

bool ai::StandLeashHoldsMember(PlayerbotAI* ai, Player* bot)
{
    StandPullLeash leash;
    StandLeashMoveFacts f;
    return StandLeashFacts(ai, bot, StandLeashSource::PointMove, leash, f);
}

// The listed keep-out creatures of the bot's cached "possible triggers" list (the 15 yd read the ring checks use), with their rows.
static void StandLeashRingUnitsOf(PlayerbotAI* ai, std::vector<ai::StandLeashRingUnit>& out)
{
    if (!sPlayerbotAIConfig.avoidCreatureAuras || !ai || !ai->GetAiObjectContext())
        return;
    // Codex r18: the creature the player ordered this bot to attack is no ring of its (the existing explicit-target exemption of every
    // keep-out check): a member that attacks its own ordered target is neither refused its walk nor stepped out of melee range.
    ObjectGuid const explicitTarget = ai->GetAiObjectContext()->GetValue<ObjectGuid>("explicit attack target")->Get();
    for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible triggers")->Get())
    {
        Unit* const unit = ai->GetUnit(guid);
        ai::CreatureAuraKeepout const* const row = PossibleTriggersValue::KeepoutFor(unit);
        if (!row || unit->GetGUID() == explicitTarget)
            continue;
        ai::StandLeashRingUnit ru;
        ru.x = unit->GetPositionX();
        ru.y = unit->GetPositionY();
        ru.z = unit->GetPositionZ();
        ru.keepout = row->keepoutRadius;
        out.push_back(ru);
    }
}

bool ai::StandLeashEndRinged(PlayerbotAI* ai, float x, float y, float z)
{
    return StandLeashEndRinged(ai, x, y, z, nullptr);
}

bool ai::StandLeashEndRinged(PlayerbotAI* ai, float x, float y, float z, std::vector<StandLeashRingUnit>* rings)
{
    if (!sPlayerbotAIConfig.avoidCreatureAuras || !ai)
        return false;
    // The rings this read can place come with the answer: a walk's end point inside one is clamped to its edge, never freed.
    std::vector<StandLeashRingUnit> units;
    StandLeashRingUnitsOf(ai, units);
    if (rings)
        *rings = units;
    if (PossibleTriggersValue::EndPointRinged(ai, x, y, z, nullptr, false))
        return true;
    return StandLeashInRing(x, y, units);
}

// The living hostiles nobody has pulled in the member's read, with their aggro radius and their spot (the idle-pack read the path
// walks ask, kept whole here: the ring step-out refuses a point nearer to any of them). False when the read cannot be made: the
// step-out is then not taken at all (the member keeps its place).
static bool StandLeashIdlePacksOf(PlayerbotAI* ai, Player* bot, std::vector<ai::StandPullIdlePack>& out)
{
    if (!ai || !bot || !ai->GetAiObjectContext())
        return false;
    bool const floorOn = StandPullIdlePackFloorOn(bot);
    for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible targets no los")->Get())
    {
        float const radius = StandPullIdlePackRadius(ai, bot, guid);
        if (radius <= 0.0f)
            continue;
        Unit* const unit = ai->GetUnit(guid);
        if (!unit || !unit->IsInWorld())
            continue;
        ai::StandPullIdlePack pack{unit->GetPositionX(), unit->GetPositionY(), radius, unit->GetPositionZ(),
            TortoiseBots::guid::Key(guid)};
        pack.floorYd = StandPullIdlePackFloorYd(bot, unit, floorOn);
        out.push_back(pack);
    }
    return true;
}

// BuffWalkPolicy.h: the buff's walk in a dungeon run, against the leash's read of the sleepers. A walk in sight with no sleeper
// read asks no path; a path is read once a target in kBuffWalkReadMs.
bool ai::BuffWalkRefused(PlayerbotAI* ai, Player* bot, Unit* target)
{
    if (!bot || !target || !bot->IsInWorld() || !bot->GetMap()->IsDungeon())
        return false;
    if (ai->InPlayerLedDungeon() && ai->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT))
        if (Player* const leader = ai->GetLiveMaster(); leader && leader->IsAlive() && leader->FindMap() == bot->FindMap() &&
            target->FindMap() == bot->FindMap() && bot->GetExactDist(leader) > 10.0f &&
            leader->GetExactDist(target) > leader->GetExactDist(bot))
            return true;
    if (TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::None)
        return false;
    std::vector<ai::StandPullIdlePack> packs;
    StandLeashIdlePacksOf(ai, bot, packs);
    bool const inSight = bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
    if (inSight && packs.empty())
        return false;
    std::uint32_t const now = WorldTimer::getMSTime();
    auto& notes = ai->GetAiObjectContext()->GetValue<std::map<ObjectGuid, ai::BuffWalkNote>&>("buff walk notes")->Get();
    ObjectGuid const targetGuid = target->GetGUID();
    auto const cached = notes.find(targetGuid);
    if (cached != notes.end() && !ai::BuffWalkReadDue(cached->second, now))
        return cached->second.held;
    for (auto it = notes.begin(); it != notes.end();)
    {
        if (ai::BuffWalkReadDue(it->second, now) && !ai::BuffWalkPassedOver(it->second, now))
            it = notes.erase(it);
        else
            ++it;
    }
    WorldPosition const from(bot);
    WorldPosition const to(target);
    std::vector<WorldPosition> const route = from.GetPathTo(to, bot);
    bool const reaches = route.size() >= 2 && to.IsPathTo(route);
    std::vector<ai::StandPullWalkPoint> points;
    points.reserve(route.size());
    for (WorldPosition const& point : route)
        points.push_back(ai::StandPullWalkPoint{point.getX(), point.getY(), point.getZ()});
    ai::BuffWalkNote& note = notes[targetGuid];
    ai::NoteBuffWalkRead(note, ai::BuffWalkHeld(inSight, reaches, points.data(), points.size(), packs.data(), packs.size()), now);
    return note.held;
}

// A member refused a moment ago is not picked for a buff again, unless the cast is possible from here.
bool ai::BuffTargetPassedOver(PlayerbotAI* ai, Unit* unit)
{
    if (!ai || !unit || !ai->GetAiObjectContext())
        return false;
    auto& notes = ai->GetAiObjectContext()->GetValue<std::map<ObjectGuid, ai::BuffWalkNote>&>("buff walk notes")->Get();
    auto const it = notes.find(unit->GetGUID());
    if (it == notes.end() || !ai::BuffWalkPassedOver(it->second, WorldTimer::getMSTime()))
        return false;
    Player* const bot = ai->GetBot();
    return !(bot->IsWithinLOSInMap(unit, LINEOFSIGHT_ALL_CHECKS) && bot->GetDistance(unit) <= ai->GetRange("spell"));
}

// #1265: a real player leading this bot's party in a dungeon, raid or open world outside a bot-led run and outside a fight.
static bool FormationPlayerLedScope(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot || !bot->IsInWorld() || !bot->IsAlive() || !bot->GetMap() || !ai->GetAiObjectContext())
        return false;
    if (TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed)
        return false; // a bot-led run keeps its own rule
    Map* const map = bot->GetMap();
    Group* const group = bot->GetGroup();
    Player* const master = ai->GetLiveMaster();
    bool const masterInGroup = master && master != bot && master->IsInWorld() && master->GetMap() == map && group &&
        master->GetGroup() == group;
    bool const raid = map->IsRaid() || (group && group->isRaidGroup());
    bool const botFighting = bot->IsInCombat() || ai->IsStateActive(BotState::BOT_STATE_COMBAT);
    return ai::FormationStationPlayerLedApplies(ai->HasRealPlayerMaster(), masterInGroup, map->IsDungeon(), raid,
        bot->InBattleground(), false, bot->HasStealthAura(), botFighting, // not in a bot-led run: asked above
        master && master->IsInCombat());
}

bool ai::FormationPlayerLedApplies(PlayerbotAI* ai, Player* bot)
{
    return FormationPlayerLedScope(ai, bot);
}

// The real player who leads the member: the one it follows, else its master (a line formation follows the bot before it).
static Player* FormationPlayerLead(PlayerbotAI* ai, Player* bot, Unit* leader)
{
    Player* player = leader && ai->IsRealPlayer(leader) ? leader->ToPlayer() : nullptr;
    if (!player && ai->HasRealPlayerMaster())
        player = ai->GetLiveMaster();
    return player && player != bot && player->IsInWorld() && player->FindMap() == bot->FindMap() ? player : nullptr;
}

// Clocks the stand of the real player who leads the member; true on the tick it comes due: a settled member is looked at again.
bool ai::FormationPlayerStandDue(PlayerbotAI* ai, Player* bot, Unit* leader)
{
    if (!ai || !bot || !bot->IsInWorld() || !ai->GetAiObjectContext())
        return false;
    auto& move = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    auto& stand = move.formationStand;
    Player* const player = TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed
        ? nullptr : FormationPlayerLead(ai, bot, leader);
    if (!player)
    {
        stand = ai::FormationPlayerStand();
        return false;
    }
    auto const* group = bot->GetGroup();
    bool const dungeon = bot->GetMap()->IsNonRaidDungeon() && group && !group->isRaidGroup() &&
        group->GetMembersCount() <= 5 && group->IsLeader(player->GetGUID());
    if (dungeon && stand.stands && move.playerOrderMs && static_cast<int32>(move.playerOrderMs - stand.sinceMs) > 0)
        stand = {};
    return ai::FormationPlayerStandTick(stand, player->GetPositionX(), player->GetPositionY(),
        !dungeon && sServerFacade.isMoving(player),
        WorldTimer::getMSTime(), dungeon ? 1.5f : ai::kFormationPlayerStillYd);
}

// #1265: the idle enemies a formation slot is read against (FormationStationSafeSlot): the same units and waking ranges as
// the leash's read, in a server-led dungeon run and for a real player's party (FormationStationPlayerLedApplies). Elsewhere
// nothing is read and every slot stands. A player's party keeps the read for kFormationPackReadMs: the nearest
// kFormationPackLookCap packs within kFormationPackReadYd, once the player has stood still for kFormationPlayerStillMs.
void ai::FormationIdlePacksRead(PlayerbotAI* ai, Player* bot, Unit* leader, std::vector<ai::StandPullIdlePack>& out)
{
    if (!ai || !bot || !bot->IsInWorld() || !ai->GetAiObjectContext())
        return;
    Map* const map = bot->GetMap();
    bool const botLed = TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed;
    ai::FormationPackRead& read = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().formationPacks;
    if (botLed)
    {
        read = ai::FormationPackRead(); // a bot-led run keeps the old read, every tick
        if (map->IsDungeon() && !map->IsRaid())
            StandLeashIdlePacksOf(ai, bot, out);
        return;
    }
    Player* const player = FormationPlayerLead(ai, bot, leader);
    bool const playerLed = player && TortoiseBots::run::RunRoleOf(bot) != ai::OwnerRunRole::BotLed &&
        FormationPlayerLedScope(ai, bot);
    if (!playerLed)
    {
        read = ai::FormationPackRead(); // no player's party: the follow keeps its own way with a refused place
        return;
    }
    if (!ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().formationStand.stands)
    {
        read = ai::FormationPackRead(); // he walks: his party follows him as ever
        return;
    }
    bool const world = !map->IsDungeon();
    std::uint32_t const nowMs = WorldTimer::getMSTime();
    if (ai::FormationPackReadDue(read, nowMs, bot->GetMapId(), bot->GetInstanceId()))
    {
        read = ai::FormationPackRead{true, nowMs, bot->GetMapId(), bot->GetInstanceId(), {}};
        // Distance first, then the cap: the list is in no order, and the nearest pack may be listed last.
        std::vector<std::pair<float, ObjectGuid>> nearest;
        for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible targets no los")->Get())
            if (Unit* const unit = ai->GetUnit(guid))
                if (unit->IsInWorld())
                    nearest.emplace_back(ai::StandPullLeashDistance(player->GetPositionX(), player->GetPositionY(),
                        player->GetPositionZ(), unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ()), guid);
        ai::FormationPackNearest(nearest);
        for (std::pair<float, ObjectGuid> const& entry : nearest)
        {
            ObjectGuid const& guid = entry.second;
            float const radius = StandPullIdlePackRadius(ai, bot, guid);
            if (radius <= 0.0f)
                continue;
            Unit* const unit = ai->GetUnit(guid);
            if (!unit || !unit->IsInWorld())
                continue;
            ai::StandPullIdlePack pack{unit->GetPositionX(), unit->GetPositionY(), radius, unit->GetPositionZ(),
                TortoiseBots::guid::Key(guid)};
            if (ai::FormationPlayerPack(world, unit->GetLevel(), bot->GetLevel(), player->GetPositionX(),
                    player->GetPositionY(), player->GetPositionZ(), pack))
                read.packs.push_back(pack);
        }
    }
    out.insert(out.end(), read.packs.begin(), read.packs.end());
}

// MoveOutCollisionPolicy.h: the idle enemies a crowd sidestep is refused toward, read once for the whole search (the leash's
// own read, no run-role filter: dungeons and raids, bot-led and player-led).
void ai::CollisionIdlePacksRead(PlayerbotAI* ai, Player* bot, std::vector<StandPullIdlePack>& out)
{
    out.clear();
    StandLeashIdlePacksOf(ai, bot, out);
}

// TortoiseBots.Run.HoldClearOfIdle: whether a bot-led dungeon run (never a raid) holds its side steps, pet orders and
// stand-leash facts clear of sleeping packs. The key is asked first: off, no map or run is read.
bool ai::ClearOfIdleStepsOn(Player* bot)
{
    if (!TortoiseBots::run::tuning::HoldClearOfIdleOn())
        return false;
    if (!bot || !bot->IsInWorld() || !bot->GetMap())
        return false;
    Map* const map = bot->GetMap();
    return map->IsDungeon() && !map->IsRaid() && TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed;
}

bool ai::GapCloserWakesIdlePack(PlayerbotAI* ai, Player* bot, Unit* target, bool behind)
{
    if (!target->IsInMap(bot) || StandPullPlayerOrdered(ai, target) ||
        !TortoiseBots::aoe::PlayerLedDungeon(bot))
        return false;
    std::vector<StandPullIdlePack> packs;
    CollisionIdlePacksRead(ai, bot, packs);
    if (packs.empty())
        return false;
    float x, y, z;
    target->GetNearPoint(bot, x, y, z, 0.0f, behind ? target->ToAbsoluteAngle(float(M_PI)) : target->GetAbsoluteAngle(bot));
    return WalkWakesIdlePack(bot, WorldPosition(bot), WorldPosition(bot->GetMapId(), x, y, z), packs);
}

bool ai::PlayerLeashPositioningApplies(PlayerbotAI* ai, Player* bot, Unit* target)
{
    return tbhost::livekeys::Get().playerKeepClearOfIdle && ai->InPlayerLedDungeon() &&
        (ai->IsRanged(bot) || ai->IsHeal(bot)) && !StandPullPlayerOrdered(ai, target);
}

void ai::TellPlayerLeashHeld(PlayerbotAI* ai, Player* bot)
{
    auto& notice = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().playerLeashHoldNotice;
    if (notice.ShouldTell(bot->GetInstanceId(), {bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()}))
        ai->TellPlayerNoFacing(ai->GetMaster(), "I cannot find a clear way. I will stay here.",
            PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, true, false);
}

// Whether the walk from `from` to `to` (the navmesh route, straight where none is found) enters an idle pack's waking range
// plus kMoveOutCollisionWakeMarginYd. No pack: no wake.
bool ai::WalkWakesIdlePack(Player* bot, WorldPosition const& from, WorldPosition const& to,
    std::vector<StandPullIdlePack> const& allPacks)
{
    if (!bot || allPacks.empty())
        return false;
    std::vector<WorldPosition> const path = from.GetPathTo(to, bot);
    std::vector<StandPullWalkPoint> route;
    route.reserve(path.size() + 2);
    route.push_back(StandPullWalkPoint{from.getX(), from.getY(), from.getZ()});
    for (WorldPosition const& point : path)
        route.push_back(StandPullWalkPoint{point.getX(), point.getY(), point.getZ()});
    route.push_back(StandPullWalkPoint{to.getX(), to.getY(), to.getZ()});
    return WalkWakesIdlePack(bot, route, allPacks);
}

bool ai::WalkWakesIdlePack(Player* bot, std::vector<StandPullWalkPoint> const& route,
    std::vector<StandPullIdlePack> const& packs)
{
    // Only a pack that can see the walk (somewhere on its route) can wake; a wall hides it.
    for (StandPullIdlePack const& pack : packs)
    {
        bool const seen = std::any_of(route.begin(), route.end(), [&](StandPullWalkPoint const& point)
        {
            return ai::FormationPackSeen(bot, point.x, point.y, point.z, pack);
        });
        if (seen && !ai::HunterStepOutPackAllowed(true, 0.0f, 0.0f, route, pack))
            return true;
    }
    return false;
}

// The hold-clear-of-idle refusal line: one per bot per 5 s.
void ai::IdleStepRefusedLog(Player* bot, char const* action)
{
    if (!bot)
        return;
    thread_local std::unordered_map<uint64, uint32> lastLog;
    uint32 const now = WorldTimer::getMSTime();
    uint64 const key = TortoiseBots::guid::Key(bot->GetGUID());
    auto const last = lastLog.find(key);
    if (last != lastLog.end() && now - last->second < 5000)
        return;
    if (lastLog.size() > 4096)
        lastLog.clear();
    lastLog[key] = now;
    sLog.outString("TortoiseBots: hold-clear-of-idle: %s keeps its place (%s)", (bot->GetName()).c_str(), action);
}

// TortoiseBots.Run.HoldClearOfIdle: in a fight of a bot-led dungeon run, walks to a formation place ask the sleeping
// packs first, as the side steps do. The fight is the party's: a caster without a target of its own yet walks to its place
// while the tank fights already.
bool ai::FormationWalkGuardOn(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot || !ai::ClearOfIdleStepsOn(bot))
        return false;
    if (bot->IsInCombat() || ai->IsStateActive(BotState::BOT_STATE_COMBAT))
        return true;
    if (Group* const group = bot->GetGroup())
        for (Player* member : LiveGroupMembers(group))
            if (member && member != bot && member->IsInWorld() && member->IsAlive() && member->GetMap() == bot->GetMap() &&
                member->IsInCombat())
                return true;
    return false;
}

Player* ai::DungeonFollowGuardLeader(PlayerbotAI* ai, Player* bot, Unit* target)
{
    Player* const leader = ai::DungeonFormationLeader(ai, bot, target);
    if (!leader || bot->IsInCombat() || leader->IsInCombat() ||
        ai->IsStateActive(BotState::BOT_STATE_COMBAT) ||
        !ai::FormationStationSameFloor(leader->GetPositionZ(), bot->GetPositionZ()))
        return nullptr;
    for (Player* member : LiveGroupMembers(bot->GetGroup()))
        if (member->FindMap() == bot->FindMap() && member->IsInCombat())
            return nullptr;
    ai::FormationPlayerStandDue(ai, bot, leader);
    return leader;
}

bool ai::HoldRefusedDungeonFormation(PlayerbotAI* ai, Player* bot, Unit* target)
{
    Player* const leader = target ? ai::DungeonFollowGuardLeader(ai, bot, target) : nullptr;
    if (!leader || bot->GetExactDist(leader) > 10.0f)
        return false;
    auto& move = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    if (move.formationStation.trackRefused || !move.formationStand.stands ||
        (!move.formationStand.placed && !bot->IsWithinLOSInMap(leader, LINEOFSIGHT_ALL_CHECKS)))
        return false;
    ai::LeaderFloorPoint const feet{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
    // The slot can use this tick's floor probe before the bot's feet are checked.
    if (!move.formationStand.placed && !move.formationStation.floorChecks.Reaches(feet, feet, WorldTimer::getMSTime(), [&] {
        return ai::DungeonFollowFloorReaches(ai, bot, {feet.x, feet.y, feet.z}, leader, true, true);
    }, true).value_or(true))
        return false;
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
        ai->StopMoving();
    return true;
}

static bool IdlePackLegWakes(Player* bot, ai::StandPullWalkPoint const& start, ai::StandPullWalkPoint const& end,
    ai::StandPullIdlePack const& pack)
{
    ai::StandPullWalkPoint from, to;
    if (!ai::StandPullLegOnFloor(start, end, pack.z, pack.floorYd, from, to))
        return false;
    float x, y, z;
    float const distance = ai::PackSafeSegmentClosest(from.x, from.y, from.z, to.x, to.y, to.z,
        pack.x, pack.y, pack.z, x, y, z);
    if (distance > pack.radius)
        return false;
    if (ai::FormationPackSeen(bot, x, y, z, pack))
        return true;

    // A wall can hide the closest point while a doorway exposes another point in the same notice range.
    float const length = ai::StandPullLeashDistance(from.x, from.y, from.z, to.x, to.y, to.z);
    int const steps = static_cast<int>(std::ceil(length / ai::kPackSafeSampleYd));
    for (int i = 1; i < steps; ++i)
    {
        float const t = static_cast<float>(i) / steps;
        x = from.x + (to.x - from.x) * t;
        y = from.y + (to.y - from.y) * t;
        z = from.z + (to.z - from.z) * t;
        if (ai::StandPullLeashDistance(x, y, z, pack.x, pack.y, pack.z) <= pack.radius &&
            ai::FormationPackSeen(bot, x, y, z, pack))
            return true;
    }
    return false;
}

bool ai::WalkWakesPlayerDungeonIdlePack(Player* bot, std::vector<StandPullWalkPoint> const& route,
    std::vector<StandPullIdlePack> const& packs)
{
    return std::any_of(packs.begin(), packs.end(), [&](auto const& pack) {
        if (!StandPullSupportWalkPassesIdlePack(route.data(), route.size(), pack))
            return false;
        if (std::any_of(route.begin(), route.end(), [&](auto const& point) {
            return IdlePackLegWakes(bot, point, point, pack);
        }))
            return true;
        return std::adjacent_find(route.begin(), route.end(), [&](auto const& from, auto const& to) {
            return IdlePackLegWakes(bot, from, to, pack);
        }) != route.end();
    });
}

bool ai::DungeonFollowPointRefused(Player* leader, WorldPosition const& point, bool standing,
    std::vector<StandPullIdlePack> const& packs)
{
    StandPullWalkPoint const spot{point.x, point.y, point.z};
    return (standing && leader->GetExactDist(point.x, point.y, point.z) > 5.0f) ||
        std::any_of(packs.begin(), packs.end(), [&](auto const& pack) {
            float const gap = leader->GetExactDist(pack.x, pack.y, pack.z);
            return gap <= 30.0f && ai::StandPullLeashDistance(point.x, point.y, point.z, pack.x, pack.y, pack.z) < gap &&
                IdlePackLegWakes(leader, spot, spot, pack);
        });
}

// Whether the walk to (x, y, z) is refused because its place or way wakes an idle pack: the bot stays where it stands
// and asks again after the side steps' 2 s retry.
bool ai::FormationWalkRefused(PlayerbotAI* ai, Player* bot, float x, float y, float z)
{
    Player* const leader = ai && bot ? ai::DungeonFollowGuardLeader(ai, bot) : nullptr;
    if ((!ai::FormationWalkGuardOn(ai, bot) && !leader) || !ai->GetAiObjectContext() || !bot->GetMap())
        return false;
    LastMovement& move = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    ai::FormationStationMemory& memory = move.formationStation;
    std::uint32_t const nowMs = WorldTimer::getMSTime();
    if (!leader && !ai::MoveOutCollisionSearchDue(memory.wakeRetrySet, memory.wakeRetryMs, nowMs))
        return true;
    std::vector<ai::StandPullIdlePack> packs;
    ai::CollisionIdlePacksRead(ai, bot, packs);
    if (leader)
        return ai::DungeonFollowPointRefused(leader, WorldPosition(bot->GetMapId(), x, y, z),
            move.formationStand.stands, packs);
    if (packs.empty() || !ai::WalkWakesIdlePack(bot, WorldPosition(bot), WorldPosition(bot->GetMapId(), x, y, z), packs))
    {
        memory.wakeRetrySet = false;
        return false;
    }
    memory.wakeRetrySet = true;
    memory.wakeRetryMs = nowMs;
    ai::IdleStepRefusedLog(bot, "formation station");
    return true;
}

// Whether the point (x, y, z) has sight of the enemy: one behind a wall does not wake there.
bool ai::FormationPackSeen(Player* bot, float x, float y, float z, ai::StandPullIdlePack const& pack)
{
    return PointSeesPoint(bot, x, y, z, pack.x, pack.y, pack.z);
}

// The spots that replaced the refused slots of the other members on this map (the same map thread ticks them).
void ai::FormationTakenSpotsRead(Player* bot, std::vector<ai::FormationStationSpot>& out)
{
    Group* const group = bot ? bot->GetGroup() : nullptr;
    if (!group)
        return;
    for (Player* member : LiveGroupMembers(group))
    {
        if (!member || member == bot || !member->IsInWorld() || !member->IsAlive() || member->GetMap() != bot->GetMap())
            continue;
        PlayerbotAI* const memberAi = PlayerbotAIStorage::Instance().GetAI(member);
        if (!memberAi || !memberAi->GetAiObjectContext())
            continue;
        FormationStationMemory const& station =
            memberAi->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().formationStation;
        if (station.slotRead == FormationSlotRead::Replaced)
            out.push_back(ai::FormationStationSpot{station.slotX, station.slotY});
    }
}

// The slot was just taken away (FormationStationDropsSlot): a follow started toward it, or the station's own walk to it, ends.
// The follow action then takes the bot by the leader himself.
void ai::FormationEndSlotMove(Player* bot, Unit* leader, ai::FormationStationMemory const& station)
{
    if (!bot || !bot->IsInWorld())
        return;
    PlayerbotAI* const botAi = PlayerbotAIStorage::Instance().GetAI(bot);
    if (botAi && ai::UnderwaterClimbHolds(botAi, bot))
        return;
    MotionMaster& mm = *bot->GetMotionMaster();
    bool const follows = mm.GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE && sServerFacade.GetChaseTarget(bot) == leader;
    bool walks = false;
    if (bot->movespline && !bot->movespline->Finalized())
    {
        G3D::Vector3 const end = bot->movespline->FinalDestination();
        walks = FormationWalkInFlight(station, true, end.x, end.y);
    }
    if (!follows && !walks)
        return;
    if (botAi)
        StopPlayerGroundWalk(botAi);
    else
        bot->StopMoving();
    mm.Clear();
    mm.Clear(MOTION_SLOT_DEFAULT);
    mm.MoveIdle();
}

// The party-wait walk's read (WaitStepPolicy.h): the same idle units, each with the height gap the core's aggro check allows
// (CanStartAttack: GetDistanceZ, which subtracts both combat reaches; a flyer has no floor).
namespace ai
{
void WaitStepIdlePacksRead(PlayerbotAI* ai, Player* bot, std::vector<WaitStepPack>& out)
{
    if (!ai || !bot || !ai->GetAiObjectContext())
        return;
    for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible targets no los")->Get())
    {
        float const radius = StandPullIdlePackRadius(ai, bot, guid);
        if (radius <= 0.0f)
            continue;
        Unit* const unit = ai->GetUnit(guid);
        Creature* const creature = unit && unit->IsInWorld() ? unit->ToCreature() : nullptr;
        if (!creature)
            continue;
        float const floorYd = creature->CanFly() ? radius
            : CREATURE_Z_ATTACK_RANGE + creature->m_CombatDistance + creature->GetCombatReach() + bot->GetCombatReach();
        out.push_back(WaitStepPack{
            StandPullIdlePack{creature->GetPositionX(), creature->GetPositionY(), radius, creature->GetPositionZ()},
            floorYd});
    }
}
}

// The plain keep-out check (no clear radius): the walks of a member no stand pull holds (the fight tether, any party walk outside a
// pull) keep the row's own radius; the wider clear radius is the stand pull's, where the pack's auras overlap the stand.
bool ai::StandLeashEndKeepout(PlayerbotAI* ai, float x, float y, float z)
{
    if (!sPlayerbotAIConfig.avoidCreatureAuras || !ai)
        return false;
    return PossibleTriggersValue::EndPointRinged(ai, x, y, z, nullptr, false);
}

bool ai::StandLeashRingStepOut(PlayerbotAI* ai, Player* bot, float& wx, float& wy, float& wz)
{
    if (!sPlayerbotAIConfig.avoidCreatureAuras || !ai || !bot || !bot->IsAlive() || !bot->IsInWorld() || !bot->IsInCombat() ||
        PlayerbotAI::IsTank(bot, true))
        return false;
    StandPullLeash leash;
    StandLeashMoveFacts facts;
    if (!StandLeashFacts(ai, bot, ai::StandLeashSource::PointMove, leash, facts))
        return false;
    std::vector<StandLeashRingUnit> units;
    StandLeashRingUnitsOf(ai, units);
    if (units.empty())
        return false;
    // The step clock is read and stamped before the idle-pack read and the search: the read walks the whole idle-pack list,
    // the search takes up to 16 headings x 40 steps of mmap height and line of sight, and a member with no walkable landing
    // would otherwise repeat both every tick. One attempt per kStandPullWalkBackMs, found or not; a found landing is walked
    // at that pace.
    thread_local std::unordered_map<uint64, uint32> lastStep;
    uint32 const now = WorldTimer::getMSTime();
    uint64 const key = TortoiseBots::guid::Key(bot->GetGUID());
    auto const last = lastStep.find(key);
    if (last != lastStep.end() && now - last->second < kStandPullWalkBackMs)
        return false;
    if (lastStep.size() > 4096)
        lastStep.clear();
    lastStep[key] = now;
    std::vector<ai::StandPullIdlePack> idle;
    if (!StandLeashIdlePacksOf(ai, bot, idle))
        return false;
    float ox = 0.0f, oy = 0.0f;
    // The pushes place the point in 2D; the member walks to it, so every candidate the search would take needs the walkable mesh
    // under it (a tile the map holds), a floor within step-out reach of its own height, and its own sight of it. The search asks
    // this of each heading, so a point that fails is passed over and the next one is tried, not left in the aura.
    auto walkable = [bot](float x, float y, float& z) -> bool
    {
        WorldPosition const point(bot->GetMapId(), x, y, bot->GetPositionZ());
        if (!bot->GetMap() || !point.isValid() || !point.isMmapLoaded(bot->GetInstanceId()))
            return false;
        float const groundZ = point.GetHeight();
        if (groundZ <= INVALID_HEIGHT || std::fabs(groundZ - bot->GetPositionZ()) > kStandLeashStepOutDropYd)
            return false;
        float const h = 2.0f;   // eye height, the stand checks' own line
        if (!IsInLineOfSightCompat(bot->GetMap(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ() + h, x, y, groundZ + h))
            return false;
        z = groundZ;
        return true;
    };
    float outZ = 0.0f;
    if (!StandLeashRingStepOutPoint(bot->GetPositionX(), bot->GetPositionY(), leash.x, leash.y, units, idle, walkable, ox, oy, outZ))
        return false;
    wx = ox;
    wy = oy;
    wz = outZ;
    return true;
}

bool ai::StandLeashCoreChaseHeld(PlayerbotAI* ai, Player* bot, ObjectGuid const& target, float endX, float endY, float endZ)
{
    // The core chase / follow cannot state its route: it is held when an idle pack's aggro radius (widened by kStandLeashChaseSlackYd)
    // meets the navmesh path from the member to the point the generator will pathfind to (the straight line where the mesh gives none;
    // Codex r12: a switchback leaves the straight corridor), not for an idle unit anywhere in the read.
    // Codex r19: the end point is the follow slot / the chase offset, never the target's own position: a follow to a formation slot
    // beyond a bend, a chase to an offset, walks a route the target's position does not show.
    StandPullLeash leash;
    StandLeashMoveFacts f;
    if (!StandLeashFacts(ai, bot, StandLeashSource::HostileReach, leash, f))
        return false;
    bool const cacheOn = StandLeashChasePathCacheOn();
    uint64 const botKey = TortoiseBots::guid::Key(bot->GetGUID());
    uint64 const targetKey = TortoiseBots::guid::Key(target);
    uint32 const nowMs = WorldTimer::getMSTime();
    auto& cache = StandLeashChaseReads();
    auto const cached = cache.find(botKey);
    bool cacheHit = cached != cache.end() &&
        ai::StandLeashChasePathCacheHit(cacheOn, targetKey, cached->second.target, endX, endY, endZ,
            cached->second.endX, cached->second.endY, cached->second.endZ, nowMs, cached->second.readMs);
    if (cacheHit && !cached->second.route.empty())
    {
        auto const& route = cached->second.route;
        std::vector<WorldPosition> remaining;
        remaining.reserve(route.size());
        bool const tail = ai::StandLeashChasePathCacheRemainingTail(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
            endX, endY, endZ,
            route.size(), [&route](std::size_t i) {
                return ai::StandPullWalkPoint{route[i].getX(), route[i].getY(), route[i].getZ()};
            }, [&remaining, bot](float x, float y, float z) {
                remaining.emplace_back(bot->GetMapId(), x, y, z);
            });
        if (tail)
        {
            // The route geometry is reusable from the member's current spot; the idle-pack list is live, so read it again: a pack
            // that woke or lost crowd control since the cached read holds the chase now, and one that left no longer does.
            StandLeashScanIdlePacks(ai, bot, &remaining, f.idlePackInRead, f.routeCrossesIdlePack, kStandLeashChaseSlackYd, f.offLapPull);
            f.routeStated = true;
            return StandLeashRouteHeld(leash, f);
        }
    }
    bool crosses = false;
    StandLeashScanIdlePacks(ai, bot, nullptr, f.idlePackInRead, crosses, 0.0f, f.offLapPull); // one cheap read: no idle unit, no path to compute
    if (!f.idlePackInRead)
    {
        if (cacheOn)
        {
            if (cache.size() > 4096)
                cache.clear();
            cache[botKey] = StandLeashChaseRead{targetKey, endX, endY, endZ, nowMs, {}};
        }
        return false;
    }
    WorldPosition const from(bot);
    WorldPosition const to(bot->GetMapId(), endX, endY, endZ);
    std::vector<WorldPosition> route = from.GetPathTo(to, bot);
    if (route.size() < 2)
    {
        route.clear();
        route.push_back(from);
        route.push_back(to);
    }
    StandLeashScanIdlePacks(ai, bot, &route, f.idlePackInRead, f.routeCrossesIdlePack, kStandLeashChaseSlackYd, f.offLapPull);
    f.routeStated = true;
    if (cacheOn)
    {
        if (cache.size() > 4096)
            cache.clear();
        cache[botKey] = StandLeashChaseRead{targetKey, endX, endY, endZ, nowMs, route};
    }
    return StandLeashRouteHeld(leash, f);
}

// TortoiseBots.Run.ChasePathCache: the off-mesh chase fallback's landing point is a leash walk like every other:
// the leashed keep-out rings and live mine rings (PartyWalkAllowed's checks), the fight tether's bound, and the
// stand bound (a defence target the edge point cannot reach or see keeps the reach's Free exemption).
bool ai::StandLeashFallbackLandingAllowed(PlayerbotAI* ai, Player* bot, WorldObject* target, float x, float y, float z, float reachYd)
{
    if (!ai || !bot || !bot->IsAlive() || !bot->IsInWorld())
        return false;
    Unit* const unit = dynamic_cast<Unit*>(target);
    if (StandLeashEndRinged(ai, x, y, z) || StandPullWalkEntersMineRing(bot, x, y, z))
        return false;
    if (!FightTetherAllowsPointForTarget(ai, bot, unit, x, y, z))
        return false;
    StandPullLeash leash;
    bool tankFighting = false;
    uint64_t tankTarget = 0;
    if (!TortoiseBots::run::StandLeashOfMember(bot, leash, tankFighting, tankTarget))
        return true;
    bool const isLead = TortoiseBots::run::StandLeashLeadOfMember(bot);
    if (isLead || StandLeashPhaseOf(leash, tankFighting) == StandLeashPhase::Off)
        return true;
    bool const melee = !ai->IsRanged(bot) && !PlayerbotAI::IsHeal(bot, true);
    if (!unit || !unit->IsInWorld() || unit->GetMapId() != bot->GetMapId())
    {
        float const limit = StandPullLeashLimitYd(leash, melee);
        return StandPullLeashDistance(x, y, z, leash.x, leash.y, leash.z) <= limit;
    }
    StandPullReachFacts rf;
    rf.melee = melee;
    rf.bx = bot->GetPositionX();
    rf.by = bot->GetPositionY();
    rf.bz = bot->GetPositionZ();
    rf.tx = unit->GetPositionX();
    rf.ty = unit->GetPositionY();
    rf.tz = unit->GetPositionZ();
    rf.reachYd = StandLeashFallbackReachYd(reachYd, melee, sPlayerbotAIConfig.meleeDistance, ai->GetRange("spell"));
    rf.tankFighting = tankFighting;
    rf.tanksTarget = tankTarget && tankTarget == TortoiseBots::guid::Key(unit->GetGUID()) && !StandPullUnitWaits(ai, bot, unit);
    Unit* const victim = unit->GetVictim();
    Player* const victimOwner = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
    rf.targetHitsParty = victimOwner && (victimOwner == bot || bot->IsInSameRaidWith(victimOwner)) && !StandPullUnitWaits(ai, bot, unit);
    bool const defence = rf.targetHitsParty || (rf.melee && rf.tanksTarget);
    float const targetDist = StandPullLeashDistance(rf.tx, rf.ty, rf.tz, leash.x, leash.y, leash.z);
    float const limit = defence && rf.melee ? kStandPullChaseYd : StandPullLeashLimitYd(leash, rf.melee);
    // The reach verdict's own pointer read: the edge point toward the target, or the walk-back point from past the edge.
    if (defence && targetDist > limit && StandPullReachableFromEdge(limit, rf.reachYd, targetDist))
    {
        float const botDist = StandPullLeashDistance(rf.bx, rf.by, rf.bz, leash.x, leash.y, leash.z);
        float px = leash.x, py = leash.y, pz = leash.z;
        if (botDist > limit + kStandPullEdgeMarginYd)
        {
            float const k = (limit - kStandPullEdgeMarginYd) / botDist;
            px = leash.x + (rf.bx - leash.x) * k;
            py = leash.y + (rf.by - leash.y) * k;
            pz = leash.z + (rf.bz - leash.z) * k;
        }
        else
        {
            float const k = (limit - kStandPullEdgeMarginYd) / targetDist;
            px = leash.x + (rf.tx - leash.x) * k;
            py = leash.y + (rf.ty - leash.y) * k;
            pz = leash.z + (rf.tz - leash.z) * k;
        }
        bool const back = botDist > limit + kStandPullEdgeMarginYd;
        StandPullWalkFloored(bot, leash.z, back ? rf.bz : rf.tz, px, py, pz);
        rf.pointSees = StandPullPointSees(bot, unit, px, py, pz);
    }
    return StandPullReachPointAllowed(leash, rf, x, y, z);
}

// Codex r15 high: the host's walk-backs (the stand leash's, the fight tether's) go through the same idle-pack route guard as every other
// walk of a member under the leash: the navmesh route to the point must not pass an idle pack's aggro radius, or the walk is not made
// (the member holds where it stands). False with no leash holding the member.
bool ai::StandLeashWalkBackVetoed(PlayerbotAI* ai, Player* bot, float x, float y, float z)
{
    if (!StandLeashHoldsMember(ai, bot))
        return false;
    WorldPosition const from(bot);
    WorldPosition const to(bot->GetMapId(), x, y, z);
    std::vector<WorldPosition> const route = from.GetPathTo(to, bot);
    if (route.size() < 2)
        return StandLeashRouteUnstated(ai, bot, StandLeashSource::LeashWalk);
    return StandLeashRouteVetoed(ai, bot, StandLeashSource::LeashWalk, route);
}

// The point a running generator will walk to: the last vertex of its launched spline. A follow's formation slot is the generator's own
// (its requested angle and offset are private); the spline it walks is the public statement of where that slot is. False: no spline to
// read (a finished or paused move).
static bool StandLeashSplineEnd(Player* bot, float& x, float& y, float& z)
{
    if (!bot || bot->movespline->Finalized())
        return false;
    auto const& spline = bot->movespline->_Spline();
    int32 last = -1;
    for (int32 i = 0; i <= spline.last() && i < spline.getPointCount(); ++i)
        last = i;
    if (last < 0)
        return false;
    G3D::Vector3 const& p = spline.getPoint(last);
    x = p.x;
    y = p.y;
    z = p.z;
    return true;
}

// ... and the point move it starts is recorded like a guarded launch: the supervision judges the spline the core's point generator launches
// (and the one it launches again after a root or a cast), against the live idle packs.
// Codex r18 (high): the route the core's point generator launched is read BEFORE it is trusted. A walk back is previewed on a separate
// path query, and the generator may plan another route; the launched spline's remaining vertices are read against the live idle packs
// here, at once, and a spline that fails it is stopped on the spot (the member holds in place). The recheck clock starts only after it passed.
static bool StandLeashLaunchedSplineHeld(PlayerbotAI* ai, Player* bot, StandLeashSource source)
{
    std::vector<WorldPosition> route;
    route.emplace_back(bot);
    auto const& spline = bot->movespline->_Spline();
    for (int32 i = std::max(0, bot->movespline->_currentSplineIdx()) + 1; i <= spline.last() && i < spline.getPointCount(); ++i)
    {
        G3D::Vector3 const& p = spline.getPoint(i);
        route.emplace_back(bot->GetMapId(), p.x, p.y, p.z);
    }
    return route.size() >= 2 && StandLeashRouteVetoed(ai, bot, source, route);
}

bool ai::StandLeashWalkBackRemember(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot)
        return false;
    StandLeashRouteRemember(bot, StandLeashSource::LeashWalk);
    if (bot->movespline->Finalized() || !StandLeashLaunchedSplineHeld(ai, bot, StandLeashSource::LeashWalk))
    {
        // Not yet inspected unless it passed: the record's clock starts now only for a spline that did.
        auto& routes = StandLeashRoutes();
        auto const it = routes.find(TortoiseBots::guid::Key(bot->GetGUID()));
        if (it != routes.end() && !bot->movespline->Finalized())
            it->second.checkedMs = WorldTimer::getMSTime();
        return true;
    }
    MotionMaster& mm = *bot->GetMotionMaster();
    mm.Clear();
    mm.Clear(MOTION_SLOT_DEFAULT);
    mm.MoveIdle();
    bot->StopMoving();
    StandLeashRoutes().erase(TortoiseBots::guid::Key(bot->GetGUID()));
    sLog.outString("TortoiseBots: the route the core launched for %s's walk back crosses an idle pack during the stand pull: the walk is stopped",
        bot->GetName().c_str());
    return false;
}

bool ai::StandLeashRouteGuardOn(PlayerbotAI* ai, Player* bot, StandLeashSource source)
{
    return source != StandLeashSource::Hazard && StandLeashHoldsMember(ai, bot);
}

ai::StandLeashMoveVerdict ai::StandLeashJudgeDestination(PlayerbotAI* ai, Player* bot, StandLeashSource source, float x, float y, float z,
    ObjectGuid const& servedTarget)
{
    StandPullLeash leash;
    StandLeashMoveFacts f;
    if (!StandLeashFacts(ai, bot, source, leash, f, servedTarget))
        return StandLeashMoveVerdict();
    f.dx = x;
    f.dy = y;
    f.dz = z;
    // Codex r19: a ringed end point no longer frees the walk from the leash (that let a member walk INTO the ring past the edge). The
    // policy clamps it to the ring's edge and still bounds it by the stand; the read's rings come along for that clamp. r20: the rings
    // are read for every destination (a clear end point can project the stand's edge point into a ring) and the judge takes the vector
    // itself, so no pointer into it outlives the vector.
    std::vector<StandLeashRingUnit> rings;
    if (source != StandLeashSource::Hazard && sPlayerbotAIConfig.avoidCreatureAuras)
    {
        if (ai::StandLeashEndRinged(ai, x, y, z, &rings))
            f.endPointRinged = true;
    }
    StandLeashMoveVerdict v = StandLeashJudgeMove(leash, f, rings);
    // The substituted point's height is on the stand's line, or the destination's own beside it: its own floor before anything
    // is asked about it; none near: held.
    // The judge's "already there" was asked at the height before the floor: asked again.
    if (v.move == StandLeashMove::ToEdge && (!StandPullWalkFloored(bot, leash.z, f.bz, v.x, v.y, v.z) ||
            ai::StandPullLeashDistance(f.bx, f.by, f.bz, v.x, v.y, v.z) <= ai::kStandPullEdgeMarginYd))
        v.move = StandLeashMove::Hold;
    // r21: the policy's clamp knows only the rings this read can place; the end point's own verdict came from the snapshot-aware check
    // too, so the point substituted for the walk is asked the same full check before it goes out. One the snapshot knows and the nearby
    // list does not is otherwise walked into.
    if (v.move == StandLeashMove::ToEdge && ai::StandLeashEndRinged(ai, v.x, v.y, v.z))
    {
        StandLeashMoveVerdict held;
        held.move = StandLeashMove::Hold;
        return held;
    }
    return v;
}

// A move that cannot state its route (a core chase, a lone point) with an idle unit in the read is no walk.
bool ai::StandLeashRouteUnstated(PlayerbotAI* ai, Player* bot, StandLeashSource source)
{
    StandPullLeash leash;
    StandLeashMoveFacts f;
    if (!StandLeashFacts(ai, bot, source, leash, f))
        return false;
    bool crosses = false;
    StandLeashScanIdlePacks(ai, bot, nullptr, f.idlePackInRead, crosses, 0.0f, f.offLapPull);
    f.routeStated = false;
    return StandLeashRouteHeld(leash, f);
}

static TortoiseBots::partyraise::WayPoint RaiseWayPoint(WorldPosition const& point)
{
    return { point.getX(), point.getY(), point.getZ() };
}

static std::vector<WorldPosition> RaiseWorldPath(std::uint32_t mapId,
    std::vector<TortoiseBots::partyraise::WayPoint> const& points)
{
    std::vector<WorldPosition> path;
    path.reserve(points.size());
    for (auto const& point : points)
        path.emplace_back(mapId, point.x, point.y, point.z);
    return path;
}

// The path from the bot to a party goal, one search a second for each goal (PartyWayPolicy.h, also `dry` and `keep`).
static std::vector<WorldPosition> PartyWayPath(PlayerbotAI* ai, Player* bot, std::uint64_t goal, WorldPosition const& to,
    bool* dry = nullptr, std::size_t keep = 0, std::uint32_t* type = nullptr)
{
    using TortoiseBots::partyraise::WayRoute;
    WorldPosition const from(bot);
    WayRoute const kept = ai->PartyWays().Path(goal, bot->GetMapId(), RaiseWayPoint(to), RaiseWayPoint(from),
        WorldTimer::getMSTime(), [&]
        {
            WayRoute found;
            WorldPosition::LastPathStepType() = 0;
            // The dead player of a dungeon he leads, or the living player the group walks back to in it, may be past
            // the travel limit: the longer query is for that goal alone. It is told by the goal here, so every caller
            // that shares the kept answer gets the same path.
            Player* const dead = bot->IsAlive() ? ai->PartyRaiseCompanyPlayer() : nullptr;
            bool const toDead = dead && dead->GetGUID().GetCounter() == goal;
            Player* const owner = bot->IsAlive() && ai->InPlayerLedDungeon() ? ai->GetLiveMaster() : nullptr;
            bool const toOwner = owner && owner->IsAlive() && owner->GetGUID().GetCounter() == goal;
            for (WorldPosition const& point : (toDead || toOwner) ? from.GetRaisePathTo(to, bot) : from.GetPathTo(to, bot))
                found.path.push_back(RaiseWayPoint(point));
            found.type = WorldPosition::LastPathStepType();
            return found;
        }, dry, keep);
    if (type)
        *type = kept.type;
    return RaiseWorldPath(bot->GetMapId(), kept.path);
}

// HealSightWalkPolicy.h: whether a healer's walk into sight to `spot` passes a sleeper or ends by one, asked with or without a
// stand leash, by the leash's own scan. `launched`: the vertices the core is about to walk, else the path to the spot is read
// (only with a sleeper in the read).
bool ai::HealSightWalkWakes(PlayerbotAI* ai, Player* bot, WorldPosition const& spot,
    std::vector<G3D::Vector3> const* launched, bool followWalk)
{
    bool const checkSight = followWalk && TortoiseBots::aoe::PlayerLedDungeon(bot);
    std::vector<StandPullIdlePack> packs;
    bool anyIdle = false, crosses = false;
    if (checkSight)
        CollisionIdlePacksRead(ai, bot, packs);
    else
        StandLeashScanIdlePacks(ai, bot, nullptr, anyIdle, crosses);
    if (!anyIdle && packs.empty())
        return false;
    WorldPosition const from(bot);
    std::vector<WorldPosition> route;
    if (launched)
    {
        route.push_back(from); // Launch puts the mover's own spot in place of the first vertex
        for (std::size_t i = 1; i < launched->size(); ++i)
            route.emplace_back(bot->GetMapId(), (*launched)[i].x, (*launched)[i].y, (*launched)[i].z);
    }
    else
    {
        route = from.GetPathTo(spot, bot);
        if (route.empty())
            route.push_back(from);
        route.push_back(spot); // a path that stops short still has its end judged
    }
    if (checkSight)
    {
        std::vector<StandPullWalkPoint> points{{from.x, from.y, from.z}};
        points.reserve(route.size() + 1);
        for (auto const& point : route)
            points.push_back({point.x, point.y, point.z});
        return WalkWakesPlayerDungeonIdlePack(bot, points, packs);
    }
    StandLeashScanIdlePacks(ai, bot, &route, anyIdle, crosses);
    return crosses;
}

enum class HealerPackCheck { Route, Nearby, Retreat };

static std::vector<ObjectGuid> RaiseRoutePacks(PlayerbotAI* ai, Player* bot, std::vector<WorldPosition> const& route,
    std::vector<ObjectGuid> const* known, bool wholeDrop, bool healerReturn = false,
    HealerPackCheck check = HealerPackCheck::Route);

static void TrimRaisePath(std::vector<WorldPosition>& route, float length);

// HealSightWalkWakes toward a party member on the kept path: the packs are read now, the path may be a second old.
bool ai::PartyWayWakes(PlayerbotAI* ai, Player* bot, Unit* goal)
{
    // Only the walk to the master goes leg by leg; behind another member (queue formation) the whole way counts.
    bool const returning = goal->IsAlive() && goal == ai->GetLiveMaster() && ai->PartyReturnMarkActive() &&
        ai->GetAiObjectContext()->GetValue<Unit*>("follow target")->Get() == goal;
    bool anyIdle = false, crosses = false;
    if (!returning)
        StandLeashScanIdlePacks(ai, bot, nullptr, anyIdle, crosses);
    if (!returning && !anyIdle)
        return false;
    WorldPosition const spot(goal);
    std::vector<WorldPosition> route = PartyWayPath(ai, bot, goal->GetGUID().GetCounter(), spot);
    if (returning && route.size() >= 2)
    {
        route.front() = WorldPosition(bot);
        TrimRaisePath(route, TortoiseBots::partyraise::RaiseWalkLegYd(sPlayerbotAIConfig.sightDistance));
    }
    if (goal->IsAlive() && ai->InPlayerLedDungeon())
        return !RaiseRoutePacks(ai, bot, route, nullptr, false, returning && ai->HealerReturnActive()).empty();
    if (route.empty())
        route.emplace_back(bot);
    route.push_back(spot);
    StandLeashScanIdlePacks(ai, bot, &route, anyIdle, crosses);
    return crosses;
}

namespace
{
// Sight of the body from `spot`, at the bot's and the body's own heights (as the core's IsWithinLOSInMap).
bool RaiseSees(Player* bot, WorldObject* body, WorldPosition const& spot)
{
    Unit* const unit = body->ToUnit();
    float const bodyHeight = unit ? unit->GetCollisionHeight() : 0.0f;
    return bot->GetMap()->isInLineOfSight(bot->GetPhaseShift(), spot.getX(), spot.getY(), spot.getZ() + bot->GetCollisionHeight(),
        body->GetPositionX(), body->GetPositionY(), body->GetPositionZ() + bodyHeight, LINEOFSIGHT_ALL_CHECKS,
        VMAP::ModelIgnoreFlags::Nothing);
}

// The next place to stand when the way to the body does not reach it: the nearest spot around it that sees it and has a
// path that arrives there. A few path searches a call, the rest of the spots on the next one.
std::pair<TortoiseBots::partyraise::StandAnswer, TortoiseBots::partyraise::StandSearch const&> RaiseStand(
    PlayerbotAI* ai, Player* bot, Unit* target, WorldObject* body, WorldPosition& stand,
    std::vector<WorldPosition>& route, bool& dry, std::size_t keep)
{
    using namespace TortoiseBots::partyraise;
    std::uint64_t const goal = target->GetGUID().GetCounter();
    WorldPosition const from(bot), to(body);
    bool const playerWay = body != target || target == ai->PartyRaiseCompanyPlayer();
    std::optional<WayPoint> const origin = playerWay ? std::optional<WayPoint>(RaiseWayPoint(from)) : std::nullopt;
    float const foundBodyMovedYd = ai->InPlayerLedDungeon() ? kRaiseStandBodyMovedYd : kWayGoalMovedYd;
    StandSearch& search = ai->PartyWays().Stands(goal, bot->GetMapId(), RaiseWayPoint(to), origin, foundBodyMovedYd,
        [&](StandSearch& read)
        {
            std::vector<WorldPosition> spots;
            for (float const radius : { 4.0f, 9.0f })
                for (int i = 0; i < 8; ++i)
                {
                    float const angle = float(i) * float(M_PI) / 4.0f;
                    float const x = body->GetPositionX() + radius * std::cos(angle);
                    float const y = body->GetPositionY() + radius * std::sin(angle);
                    float z = 0.0f;
                    if (WorldPosition::ResolveSameLevelFloorHeight(bot->GetMap(), x, y, body->GetPositionZ(), z, 3.0f))
                        spots.emplace_back(bot->GetMapId(), x, y, z);
                    else
                        ++read.noFloor;
                }
            std::sort(spots.begin(), spots.end(), [&from](WorldPosition const& a, WorldPosition const& b)
                { return from.distance(a) < from.distance(b); });
            for (WorldPosition const& spot : spots)
                if (RaiseSees(bot, body, spot))
                    read.spots.push_back(RaiseWayPoint(spot));
                else
                    ++read.noSight;
        });
    if (!search.tried && !search.refused)
    {
        search.noPath = search.shortPath = search.shutDoor = 0;
        search.best = {};
    }
    StandAnswer const answer = StepStandSearch(search, [&](WayPoint const& at, std::size_t index)
        {
            WorldPosition const spot(bot->GetMapId(), at.x, at.y, at.z);
            std::uint32_t type = 0;
            std::vector<WorldPosition> path =
                PartyWayPath(ai, bot, goal | (std::uint64_t(index + 1) << 48), spot, &dry, keep, &type);
            if (!spot.isPathTo(path, 1.5f))
            {
                if (dry || !playerWay)
                    return false;
                if (path.size() < 2)
                    ++search.noPath;
                else
                    ++search.shortPath;
                if (path.size() >= 2 && (search.best.path.empty() ||
                    to.distance(path.back()) < WayDistance(RaiseWayPoint(to), search.best.path.back())))
                {
                    search.best.path.clear();
                    for (auto const& point : path)
                        search.best.path.push_back(RaiseWayPoint(point));
                    search.best.type = type;
                }
                return false;
            }
            // A player's dungeon group: no stand on the far side of a shut door.
            if (ai::PlayerDungeonShutDoorOnWay(ai, bot, path))
            {
                ++search.shutDoor;
                return false;
            }
            stand = spot;
            route.swap(path);
            return true;
        }, &dry);
    return { answer, search };
}
}

// A movement hazard can be outside the bot's attack leash, even on the route it is about to walk.
static std::vector<ObjectGuid> RaiseRoutePacks(PlayerbotAI* ai, Player* bot, std::vector<WorldPosition> const& route,
    std::vector<ObjectGuid> const* known, bool wholeDrop, bool healerReturn, HealerPackCheck check)
{
    using namespace TortoiseBots;
    if (route.empty() || (route.size() < 2 && check != HealerPackCheck::Nearby))
        return {};
    std::vector<ai::StandPullWalkPoint> points;
    for (WorldPosition const& point : route)
        points.push_back({point.getX(), point.getY(), point.getZ()});
    std::vector<ObjectGuid> found;
    auto read = [&](ObjectGuid const& guid, bool knownBlocker)
    {
        Unit* const unit = ai->GetUnit(guid);
        if (!unit || unit->FindMap() != bot->FindMap() || !unit->InSamePhase(bot))
            return;
        float const radius = StandPullIdlePackRadius(ai, bot, guid, knownBlocker || check == HealerPackCheck::Retreat);
        if (radius <= 0.0f)
            return;
        ai::StandPullIdlePack const pack{unit->GetPositionX(), unit->GetPositionY(), radius, unit->GetPositionZ(),
            0, StandPullIdlePackFloorYd(bot, unit, true)};
        auto const sees = [&](ai::StandPullWalkPoint const& from, ai::StandPullWalkPoint const& at)
        {
            return bot->GetMap()->isInLineOfSight(bot->GetPhaseShift(), from.x, from.y,
                from.z + unit->GetCollisionHeight(), at.x, at.y, at.z + bot->GetCollisionHeight(),
                LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing);
        };
        if (healerReturn)
        {
            Creature* const creature = unit->ToCreature();
            auto const patrols = [](Creature* member)
            {
                if (member->GetMotionMaster()->GetCurrentMovementGeneratorType() == WAYPOINT_MOTION_TYPE ||
                    (member->GetDefaultMovementType() == WAYPOINT_MOTION_TYPE && member->GetWaypointPathId()))
                    return true;
                float wanderYd = 0.0f;
                if (member->GetDefaultMovementType() == RANDOM_MOTION_TYPE)
                    member->GetRespawnPosition(&wanderYd);
                return wanderYd > 0.0f;
            };
            bool moving = creature->isMoving() || !creature->movespline->Finalized() || patrols(creature);
            if (!moving)
                if (CreatureGroup* const group = creature->GetFormation())
                {
                    Creature* const leader = group->GetLeader();
                    FormationInfo const* const formation = sFormationMgr->GetFormationInfo(creature->GetSpawnId());
                    moving = leader && leader != creature && leader->IsAlive() && formation &&
                        (formation->GroupAI & FLAG_IDLE_IN_FORMATION) && patrols(leader);
                }
            if (check == HealerPackCheck::Nearby)
            {
                if (partyreturn::HealerPatrolNear(points.front(), pack, moving, sees))
                    found.push_back(guid);
                return;
            }
            std::optional<ai::StandPullWalkPoint> stealthSpawn;
            if (creature->HasAuraType(SPELL_AURA_MOD_STEALTH))
            {
                Position const spawn = creature->GetRespawnPosition(nullptr);
                stealthSpawn = ai::StandPullWalkPoint{spawn.GetPositionX(), spawn.GetPositionY(), spawn.GetPositionZ()};
            }
            if (check == HealerPackCheck::Retreat ? partyreturn::HealerRetreatWakes(points, pack, moving, stealthSpawn, sees)
                : partyreturn::HealerRouteWakes(points, pack, moving, stealthSpawn, sees))
                found.push_back(guid);
        }
        else if (partyraise::RaiseRouteWakes(points, pack,
            [&](auto const& at) { return sees({pack.x, pack.y, pack.z}, at); }))
            found.push_back(guid);
    };
    std::string qualifier = "raise route";
    if (wholeDrop)
    {
        // A drop must reach its landing before the next pack scan can shorten the walk.
        float const reach = WorldPosition(bot).distance(route.back()) + TortoiseBots::partyraise::kMaxWakeYd;
        if (reach > sPlayerbotAIConfig.sightDistance)
            qualifier += ":" + std::to_string(static_cast<int>(std::ceil(reach / 10.0f)) * 10);
    }
    if (healerReturn)
    {
        // Keep the same leg length on a clear route and widen the local read for the reserve.
        float farthest = 0.0f;
        for (WorldPosition const& point : route)
            farthest = std::max(farthest, route.front().distance(point));
        float const legYd = partyraise::RaiseWalkLegYd(sPlayerbotAIConfig.sightDistance);
        float const reach = (wholeDrop ? farthest : std::min(farthest, legYd)) +
            partyraise::kMaxWakeYd + partyreturn::kHealerWakeReserveYd;
        qualifier = "raise route:" + std::to_string(static_cast<int>(std::ceil(reach / 10.0f)) * 10);
    }
    auto const candidates = ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>(
        "possible targets no los", qualifier)->Get();
    for (ObjectGuid const& guid : candidates)
        read(guid, false);
    if (known)
        for (ObjectGuid const& guid : *known)
            if (std::find(found.begin(), found.end(), guid) == found.end())
                read(guid, true);
    return found;
}

bool ai::DropWakesPack(PlayerbotAI* ai, Player* bot, WorldPosition const& from, WorldPosition const& landing)
{
    return !RaiseRoutePacks(ai, bot, {from, landing}, nullptr, true).empty();
}

bool ai::PartyReturnSplineWakes(PlayerbotAI* ai, Player* bot, bool retreat)
{
    std::vector<WorldPosition> route{WorldPosition(bot)};
    auto const& spline = bot->movespline->_Spline();
    int32 const next = std::max(0, bot->movespline->_currentSplineIdx()) + 1;
    for (int32 i = next; i <= spline.last() && i < spline.getPointCount(); ++i)
    {
        G3D::Vector3 const& p = spline.getPoint(i);
        route.emplace_back(bot->GetMapId(), p.x, p.y, p.z);
    }
    return !RaiseRoutePacks(ai, bot, route, nullptr, false, true,
        retreat ? HealerPackCheck::Retreat : HealerPackCheck::Route).empty();
}

// Shorten a path to a given length along the actual route, including its last partial segment.
static void TrimRaisePath(std::vector<WorldPosition>& route, float length)
{
    for (std::size_t i = 1; i < route.size(); ++i)
    {
        WorldPosition const& from = route[i - 1];
        WorldPosition const& to = route[i];
        float const segment = from.distance(to);
        if (segment > length)
        {
            float const t = length / segment;
            route[i] = WorldPosition(from.GetMapId(), from.getX() + (to.getX() - from.getX()) * t,
                from.getY() + (to.getY() - from.getY()) * t, from.getZ() + (to.getZ() - from.getZ()) * t);
            route.resize(i + 1);
            return;
        }
        length -= segment;
    }
}

bool ai::PartyReturnPatrolNear(PlayerbotAI* ai, Player* bot)
{
    return !RaiseRoutePacks(ai, bot, {WorldPosition(bot)}, nullptr, false, true, HealerPackCheck::Nearby).empty();
}

bool ai::PartyReturnRouteBlocked(PlayerbotAI* ai, Player* bot, std::vector<WorldPosition> const& route)
{
    return route.empty() || route.front().distance(WorldPosition(bot)) > 0.5f ||
        PlayerDungeonShutDoorOnWay(ai, bot, route) ||
        !RaiseRoutePacks(ai, bot, route, nullptr, false, true).empty();
}

std::vector<WorldPosition> ai::PartyReturnRetreatLeg(PlayerbotAI* ai, Player* bot, WorldPosition const& entrance)
{
    WorldPosition const from(bot);
    if (from.distance(entrance) <= 1.5f)
        return {};
    auto route = from.CanSearchPathTo(entrance) ? entrance.GetPathStepFrom(from, bot, true) :
        from.GetRaisePathTo(entrance, bot);
    if (route.size() < 2 || WorldPosition::LastPathStepType() != PATHFIND_NORMAL || !entrance.isPathTo(route, 1.5f))
        return {};
    route.front() = from;
    TrimRaisePath(route, TortoiseBots::partyreturn::kHealerRetreatYd);
    if (PlayerDungeonShutDoorOnWay(ai, bot, route) || PlayerGroundRouteBlocked(ai, bot, from.toPointsArray(route)) ||
        !RaiseRoutePacks(ai, bot, route, nullptr, false, true, HealerPackCheck::Retreat).empty())
        return {};
    return route;
}

std::vector<WorldPosition> ai::RaiseCompanyLegFor(PlayerbotAI* ai, Player* bot, Player* healer)
{
    WorldPosition const from(bot), to(healer);
    bool dry = false;
    auto route = PartyWayPath(ai, bot, healer->GetGUID().GetCounter(), to, &dry);
    if (route.size() < 2 || !to.isPathTo(route, 1.5f))
        return {};
    route.front() = from;
    using namespace TortoiseBots;
    float const followYd = from.getPathLength(route) - partyreturn::kRaiseCompanyStopYd;
    if (followYd < 0.5f)
        return {};
    TrimRaisePath(route, followYd);
    bool const healerReturn = ai->HealerReturnActive();
    if (!RaiseRoutePacks(ai, bot, route, nullptr, false, healerReturn).empty())
    {
        if (healerReturn)
            ai->NoteHealerReturnBlocked();
        return {};
    }
    TrimRaisePath(route, partyraise::RaiseWalkLegYd(sPlayerbotAIConfig.sightDistance));
    return route;
}

bool MovementAction::WalkPartyRaiseLeg(std::vector<WorldPosition> const& route, std::vector<ObjectGuid>* blockers,
    bool raiseMove, bool retreat)
{
    if (route.size() < 2)
        return false;
    bool const healerReturn = ai->HealerReturnActive();
    if (healerReturn && !retreat && ai->HealerReturnHoldsAdvance(route))
        return false;
    bool blockedByPack = false;
    launchGuard = [&](std::vector<G3D::Vector3> const& points)
    {
        if (retreat && (points.size() != route.size() ||
            !std::equal(points.begin() + 1, points.end(), route.begin() + 1,
                [](G3D::Vector3 const& a, WorldPosition const& b) { return a.x == b.x && a.y == b.y; })))
            return false;
        std::vector<WorldPosition> walked{WorldPosition(bot)};
        for (std::size_t i = 1; i < points.size(); ++i)
            walked.emplace_back(bot->GetMapId(), points[i].x, points[i].y, points[i].z);
        float const legYd = TortoiseBots::partyraise::RaiseWalkLegYd(sPlayerbotAIConfig.sightDistance);
        bool const wholeDrop = walked.size() == 2 && walked.front().distance(walked.back()) > legYd &&
            ai::GroundDropLeader(ai, bot);
        auto packs = RaiseRoutePacks(ai, bot, walked, nullptr, wholeDrop, healerReturn,
            retreat ? HealerPackCheck::Retreat : HealerPackCheck::Route);
        blockedByPack = !packs.empty();
        if (blockers)
            *blockers = std::move(packs);
        return walked.size() > 1 && !blockedByPack && CloudWalkVerdict(raiseMove ? nullptr : CloudsForWalk(),
            walked.back().x, walked.back().y, walked.back().z) == ai::CloudWalk::Allow;
    };
    uint32 const before = bot->movespline->GetId();
    bool const moved = MoveTo2(route.back(), false, false, false, false, nullptr, "move_raise", &route,
        false, false, nullptr, true, false, retreat);
    launchGuard = {};
    if (raiseMove && moved && bot->movespline->GetId() != before)
        ai->NotePartyRaiseMove(bot->movespline->GetId());
    if (healerReturn && !retreat && moved && bot->movespline->GetId() != before)
        ai->NoteHealerReturnSpline(bot->movespline->GetId());
    if (!moved && blockedByPack)
    {
        if (raiseMove)
            ai->StopPartyRaiseMove();
        if (healerReturn && !blockers)
            ai->NoteHealerReturnBlocked();
    }
    return moved;
}

static std::vector<WorldPosition> ContinueRaisePart(TortoiseBots::partyraise::RaiseWayRead& read,
    WorldPosition const& from, std::uint32_t now)
{
    using namespace TortoiseBots::partyraise;
    if (!TrimWay(read.part, RaiseWayPoint(from)))
        return {};
    auto route = RaiseWorldPath(from.GetMapId(), read.part);
    if (from.distance(route.back()) <= 1.5f)
        return {};
    if (!AskRaisePart(read, from.getPathLength(route), now, sPlayerbotAIConfig.maxWaitForMove))
        return {};
    return route;
}

static void NoteRaiseSearchPending(PlayerbotAI* ai, Unit* target, TortoiseBots::partyraise::RaiseWayRead* read,
    std::uint32_t now)
{
    if (!read || read->searchingSaid)
        return;
    if (!read->searchStartedMs)
        read->searchStartedMs = now;
    if (now - *read->searchStartedMs <= TortoiseBots::partyraise::kRaiseSearchingMs)
        return;
    read->searchingSaid = true;
    ai->TellPlayer(target->ToPlayer(), "I am still looking for a way to reach you.",
        PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
}

static void LogRaiseNoWay(TortoiseBots::partyraise::RaiseWayRead& read, WorldPosition const& from, WorldPosition const& to,
    WorldPosition const& end, std::uint32_t type, TortoiseBots::partyraise::StandSearch const& stands)
{
    if (read.noWayLogged)
        return;
    read.noWayLogged = true;
    sLog.outString("Raise route unavailable on map %u. From (%g, %g, %g) to (%g, %g, %g). "
        "Best path ended at (%g, %g, %g), %.1f yd from the body, with last step path flags %u. "
        "Stands tried %zu. Refusals: no same-level floor %zu, no sight of the body %zu, no path %zu, path ended short %zu.",
        from.GetMapId(), from.getX(), from.getY(), from.getZ(), to.getX(), to.getY(), to.getZ(),
        end.getX(), end.getY(), end.getZ(), end.distance(to), type, stands.spots.size(),
        stands.noFloor, stands.noSight, stands.noPath, stands.shortPath);
}

// A raise checks the full available route. A released follower checks only the leg it can walk next.
ai::RaiseWalkLeg ai::RaiseWalkLegFor(PlayerbotAI* ai, Player* bot, Unit* target, float stopYd, std::vector<ObjectGuid>* packs,
    std::size_t keepSearches, bool completeFollow)
{
    using namespace TortoiseBots::partyraise;
    RaiseWalkLeg out;
    if (!ai || !bot || !target || !ai->GetAiObjectContext())
        return out;
    WorldObject* const body = ai->PartyRaiseBody(target);
    if (!body)
        return out;
    WorldPosition const from(bot);
    WorldPosition to(body);
    auto& ways = ai->PartyWays();
    std::uint64_t const goal = target->GetGUID().GetCounter();
    std::uint32_t const now = WorldTimer::getMSTime();
    bool const checkedWay = ai->UsesPartyRaiseRoute(target);
    bool const liveOwner = completeFollow || (target->IsPlayer() && target->IsAlive() && ai->InPlayerLedDungeon());
    bool const returning = liveOwner && target == ai->GetLiveMaster() && ai->PartyReturnMarkActive();
    RaiseWayRead* read = nullptr;
    std::vector<WorldPosition> route;
    if (body != target || target == ai->PartyRaiseCompanyPlayer())
    {
        read = &ways.RaiseRead(ai->PartyRaiseDeathKey(target), bot->GetMapId(), RaiseWayPoint(to));
        read->progress.Observe(from.distance(to));
        if (!read->part.empty())
        {
            route = ContinueRaisePart(*read, from, now);
            // A door that shut on this part drops it too: the way is read again.
            if (route.empty() || ai::PlayerDungeonShutDoorOnWay(ai, bot, route))
            {
                route.clear();
                read->part.clear();
                ways.ForgetPath(goal);
            }
        }
    }
    if (returning)
    {
        route = PartyWayPath(ai, bot, goal, to, &out.pending, keepSearches);
        if (route.size() < 2)
            return out;
        route.front() = from;
        TrimRaisePath(route, RaiseWalkLegYd(sPlayerbotAIConfig.sightDistance));
    }
    bool partial = returning || !route.empty();
    bool drop = false;
    if (!partial)
    {
        bool dry = false;
        std::uint32_t type = 0;
        route = PartyWayPath(ai, bot, goal, to, &dry, keepSearches, read || checkedWay || completeFollow ? &type : nullptr);
        if (dry)
        {
            NoteRaiseSearchPending(ai, target, read, now);
            out.pending = out.deferred = true;
            return out;
        }
        if (completeFollow && (type != PATHFIND_NORMAL || route.size() < 2 || !to.isPathTo(route, 1.5f) ||
                (std::fabs(from.z - to.z) <= kGroundWalkCheckDz &&
                    from.getPathLength(route) - from.distance(to) <= kFollowDetourExtraYd)))
            return out;
        bool reaches = !route.empty() && to.isPathTo(route, std::max(5.0f, stopYd + 2.0f));
        bool const doorOnWay = ai::PlayerDungeonShutDoorOnWay(ai, bot, route);
        // A shut door on the way to a body she does not see: a stand is tried, as where the way does not reach.
        bool const doorAhead = doorOnWay && !bot->IsWithinLOSInMap(body, LINEOFSIGHT_ALL_CHECKS);
        reaches = reaches && !doorAhead;
        if (checkedWay && route.size() >= 2 && !doorOnWay && ai::GroundDropLeader(ai, bot) &&
            ai::GroundDropPathReaches(type, route.back().distance(to)) &&
            ai::GroundWalkBlockedAt(bot, nullptr, 1, route.size(), [&](int32 i) { return route[i].getVector3(); }) !=
                int32(route.size()))
        {
            auto line = from.toPointsArray(route);
            if ((drop = ai::GroundDropRoute(bot, body, line, true)))
            {
                route = from.fromPointsArray(line);
                stopYd = 0.0f;
                reaches = true;
            }
        }
        if (reaches && !drop && !completeFollow)
        {
            bool const seen = bot->IsWithinLOSInMap(body, LINEOFSIGHT_ALL_CHECKS);
            bool const arrives = to.isPathTo(route, 1.5f);
            bool const endSees = !arrives && RaiseSees(bot, body, route.back());
            float const wayYd = from.distance(route.front()) + to.getPathLength(route);
            float const blindWayYd = checkedWay && type == PATHFIND_NORMAL ? kPlayerPartyDetourYd : kBlindWayYd;
            reaches = RaiseWayReaches(seen, arrives, endSees, from.distance(to), wayYd, blindWayYd);
            if (checkedWay && !arrives)
                reaches = reaches && endSees && route.back().distance(to) <= stopYd;
        }
        // Part of a long way, walked before the next search.
        auto const startPart = [&]
        {
            partial = true;
            read->progress.Start();
            for (auto const& point : route)
                read->part.push_back(RaiseWayPoint(point));
            read->partLeft = from.getPathLength(route);
            read->partProgressMs = now;
            read->partAskedMs = now;
        };
        // A partial way that ends nearer to the living owner is walked in legs (a single navmesh query can stop short
        // of a long dungeon walk); packs and shut doors still hold it before it starts.
        bool const nearerPartial = liveOwner && route.size() >= 2 &&
            route.back().distance(to) + 1.5f < from.distance(to) && !doorOnWay;
        // Farther by way than a search for a place to cast from goes: she walks toward the body first.
        if (!reaches && nearerPartial)
        {
            partial = true;
            stopYd = 0.0f;
        }
        else if (!reaches && liveOwner)
        {
            out.blocked = out.shutDoor = doorOnWay || doorAhead;
            out.unreachable = !out.blocked;
            return out;
        }
        else if (!reaches && read && route.size() >= 2 &&
            from.getPathLength(route) + route.back().distance(to) > ai::kMaxTravelPathSearchYd &&
            read->progress.CanStart(from.distance(to), route.back().distance(to)) &&
            !ai::PlayerDungeonShutDoorOnWay(ai, bot, route))
            startPart();
        else if (!reaches)
        {
            auto const [stand, stands] = RaiseStand(ai, bot, target, body, to, route, dry, keepSearches);
            if (stand == StandAnswer::Pending)
            {
                NoteRaiseSearchPending(ai, target, read, now);
                out.pending = true;
                out.deferred = dry;
                return out;
            }
            if (stand == StandAnswer::None)
            {
                bool const shutDoor = doorAhead || stands.shutDoor;
                out.unreachable = true;
                if (!read)
                {
                    // No stand on this side of the door: held as with an enemy in the way.
                    out.unreachable = !shutDoor;
                    out.blocked = out.shutDoor = shutDoor;
                    return out;
                }
                WorldPosition end = route.empty() ? from : route.back();
                if (!stands.best.path.empty() && (route.size() < 2 ||
                    WayDistance(stands.best.path.back(), RaiseWayPoint(to)) < end.distance(to)))
                {
                    route = RaiseWorldPath(bot->GetMapId(), stands.best.path);
                    end = route.back();
                    type = stands.best.type;
                }
                read->searchStartedMs.reset();
                // No part of a way is walked through a shut door.
                bool const partShut = ai::PlayerDungeonShutDoorOnWay(ai, bot, route);
                if (partShut || route.size() < 2 || !read->progress.CanStart(from.distance(to), end.distance(to)))
                {
                    if (partShut || shutDoor)
                    {
                        out.unreachable = false;
                        out.blocked = out.shutDoor = true;
                        return out;
                    }
                    LogRaiseNoWay(*read, from, to, end, type, stands);
                    return out;
                }
                out.unreachable = false;
                startPart();
            }
            stopYd = 0.0f;
        }
    }
    if (read)
        read->searchStartedMs.reset();
    if (partial)
        stopYd = 0.0f;
    if (route.front().distance(from) > 2.0f)
        route.insert(route.begin(), from);
    if (!partial && (checkedWay || completeFollow))
        stopYd = std::max(0.0f, stopYd - route.back().distance(to));
    else if (!partial && route.back().distance(to) > 0.5f)
        route.push_back(to);

    // Cut the path stopYd before the target: the reach walks no closer than that.
    std::vector<WorldPosition> prefix;
    WorldPosition stopPoint = route.back();
    int cut = int(route.size()) - 1;
    float remain = stopYd > 0.0f ? stopYd : 0.0f;
    if (remain > 0.0f)
    {
        for (int i = int(route.size()) - 2; i >= 0; --i)
        {
            float const seg = route[i].distance(route[i + 1]);
            if (seg <= 0.001f)
            {
                cut = i;
                stopPoint = route[i];
                continue;
            }
            if (seg >= remain)
            {
                float const t = remain / seg;
                stopPoint = WorldPosition(route[i].GetMapId(),
                    route[i + 1].getX() + (route[i].getX() - route[i + 1].getX()) * t,
                    route[i + 1].getY() + (route[i].getY() - route[i + 1].getY()) * t,
                    route[i + 1].getZ() + (route[i].getZ() - route[i + 1].getZ()) * t);
                cut = i;
                break;
            }
            remain -= seg;
            cut = i;
            stopPoint = route[i];
        }
    }
    for (int i = 0; i <= cut && i < int(route.size()); ++i)
        prefix.push_back(route[i]);
    if (prefix.empty())
        prefix.push_back(from);
    if (prefix.back().distance(stopPoint) > 0.5f)
        prefix.push_back(stopPoint);

    // A body in sight through a gate: the walk up to casting range does not go through it either.
    if (ai::PlayerDungeonShutDoorOnWay(ai, bot, prefix))
    {
        out.blocked = out.shutDoor = true;
        return out;
    }

    bool anyIdle = false, crosses = false;
    std::vector<ObjectGuid> found;
    // A living owner's leg is checked like a raise route: packs along the route and only on its floor, not the plain
    // stand-leash scan a player-led group keeps in 3D (an enemy on another floor must not hold it).
    bool const healerReturn = ai->HealerReturnActive();
    if (drop || checkedWay || liveOwner)
        found = RaiseRoutePacks(ai, bot, prefix, packs, drop, healerReturn);
    else
    {
        StandLeashScanIdlePacks(ai, bot, &prefix, anyIdle, crosses, 0.0f, false, &found);
        if (packs)
            for (ObjectGuid const& guid : *packs)
                if (std::find(found.begin(), found.end(), guid) == found.end() && RaisePackStillOnWay(ai, bot, guid, prefix))
                    found.push_back(guid);
    }
    if (packs)
        *packs = found;
    if (!found.empty())
    {
        if (partial && read)
            read->partProgressMs = now;
        out.blocked = true;
        return out;
    }

    // One leg at most kRaiseWalkLegYd long; a shorter way is walked whole.
    float const legYd = drop ? from.distance(prefix.back()) :
        TortoiseBots::partyraise::RaiseWalkLegYd(sPlayerbotAIConfig.sightDistance);
    std::vector<WorldPosition> legRoute;
    legRoute.push_back(prefix[0]);
    WorldPosition legEnd = prefix[0];
    float acc = 0.0f;
    bool gotLeg = false;
    for (size_t i = 1; i < prefix.size(); ++i)
    {
        float const seg = prefix[i - 1].distance(prefix[i]);
        if (seg <= 0.001f)
            continue;
        if (acc + seg >= legYd)
        {
            float const t = (legYd - acc) / seg;
            legEnd = WorldPosition(prefix[i - 1].GetMapId(),
                prefix[i - 1].getX() + (prefix[i].getX() - prefix[i - 1].getX()) * t,
                prefix[i - 1].getY() + (prefix[i].getY() - prefix[i - 1].getY()) * t,
                prefix[i - 1].getZ() + (prefix[i].getZ() - prefix[i - 1].getZ()) * t);
            legRoute.push_back(legEnd);
            gotLeg = true;
            break;
        }
        acc += seg;
        legEnd = prefix[i];
        legRoute.push_back(prefix[i]);
    }
    if (!gotLeg)
        legRoute = prefix;
    if (legEnd.distance(prefix[0]) < 0.5f)
        return out;
    if (healerReturn && ai->HealerReturnHoldsAdvance(legRoute))
    {
        out.pending = true;
        return out;
    }

    out.hasLeg = true;
    out.partial = partial;
    out.wayYd = from.distance(prefix.front()) + from.getPathLength(prefix);
    for (WorldPosition const& point : route)
        out.way.push_back({ point.getX(), point.getY(), point.getZ() });
    out.x = legEnd.getX();
    out.y = legEnd.getY();
    out.z = legEnd.getZ();
    out.route = std::move(legRoute);
    return out;
}

// Every segment of the route the move would take is checked, not only its end point: around a wall or a ramp the straight line to the
// destination misses the idle pack the navmesh route passes through (dmn-r9c).
bool ai::StandLeashRouteVetoed(PlayerbotAI* ai, Player* bot, StandLeashSource source, std::vector<WorldPosition> const& route,
    ObjectGuid const& servedTarget)
{
    StandPullLeash leash;
    StandLeashMoveFacts f;
    if (!StandLeashFacts(ai, bot, source, leash, f, servedTarget))
        return false;
    f.routeStated = route.size() >= 2;
    StandLeashScanIdlePacks(ai, bot, &route, f.idlePackInRead, f.routeCrossesIdlePack, 0.0f, f.offLapPull);
    return StandLeashRouteHeld(leash, f);
}

namespace
{
namespace DoorWatch = TortoiseBots::DoorWatch;
namespace DoorVeto = TortoiseBots::DoorVeto;

bool OwnStepDoorHitAt(GameObject* door, PhaseShift const& phaseShift, WorldPosition const& from,
    WorldPosition const& to, float heightYd)
{
    if (!door || !door->m_model)
        return false;
    float const ax = from.getX(), ay = from.getY(), az = from.getZ() + heightYd;
    float const bx = to.getX(), by = to.getY(), bz = to.getZ() + heightYd;
    float const dx = bx - ax, dy = by - ay, dz = bz - az;
    float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (length < 0.01f)
        return false;
    G3D::Ray const ray(G3D::Vector3(ax, ay, az), G3D::Vector3(dx / length, dy / length, dz / length));
    float dist = length;
    return door->m_model->IntersectRay(ray, dist, true, phaseShift, VMAP::ModelIgnoreFlags::Nothing) && dist <= length;
}

bool OwnStepDoorCrossed(GameObject* door, PhaseShift const& phaseShift, WorldPosition const& from,
    WorldPosition const& to)
{
    return DoorVeto::SightCrossesShutDoor(DoorVeto::Sighting{true,
        OwnStepDoorHitAt(door, phaseShift, from, to, DoorWatch::kLowHeightYd),
        OwnStepDoorHitAt(door, phaseShift, from, to, DoorWatch::kHighHeightYd)});
}

bool OwnStepDoorGate(bool steps, bool raid)
{
    return DoorVeto::GateOpen({steps, true, raid, raid && TortoiseBots::run::tuning::OwnStepsShutDoorsRaidOn()});
}

void NoteOwnStepDoorVeto(Player* bot, LastMovement& movement, std::uint32_t door, std::string const& action,
    float yd, std::uint32_t nowMs)
{
    if (DoorVeto::LogDue(movement.ownStepDoorLog, door, nowMs))
        sLog.outString("TortoiseBots: %s's own step %s refused at shut door %u (%.1f yd)",
            bot->GetName().c_str(), action.c_str(), door, yd);
    TortoiseBots::BotCommands::NoteDoorVeto(bot, door, action, yd);
}
}

bool ai::RunWalkDoorGate(PlayerbotAI* ai, Player* bot)
{
    return ai && bot && bot->IsInWorld() && bot->IsAlive() && !bot->IsBeingTeleported() && !bot->GetTransport() &&
        bot->GetMap() && (bot->GetMap()->IsDungeon() || bot->GetMap()->IsRaid()) &&
        OwnStepDoorGate(TortoiseBots::run::tuning::OwnStepsShutDoorsOn(), bot->GetMap()->IsRaid()) &&
        !ai->IsRealPlayer() && PlayerbotAIStorage::Instance().GetAI(bot) == ai &&
        TortoiseBots::run::BotInRunningRun(bot) &&
        TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed;
}

bool ai::RunWalkDoorGate(PlayerbotAI* ai, Player* bot, char const* action)
{
    if (RunWalkDoorGate(ai, bot))
        return true;
    if (!ai || !bot || !action)
        return false;
    std::string_view const step(action);
    bool const runWalk = step == "return to stay position" ? ai->RunHoldActive() :
        (step == "follow" || step == "reach leader" || step == "formation station") &&
            !ai->HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT);
    return runWalk && bot->IsInWorld() && bot->IsAlive() && !bot->IsBeingTeleported() && !bot->GetTransport() &&
        bot->GetMap() && (bot->GetMap()->IsDungeon() || bot->GetMap()->IsRaid()) &&
        OwnStepDoorGate(TortoiseBots::run::tuning::OwnStepsShutDoorsOn(), bot->GetMap()->IsRaid()) &&
        !TortoiseBots::run::BotInRunningRun(bot) && TortoiseBots::run::BotRunNearGates(bot, true);
}

namespace
{
GameObject* FollowDoorObject(Player* bot, DoorWatch::NearDoor const& spot);
bool FollowDoorShut(GameObject* go);

bool HasNearbyShutDoor(Player* bot, std::vector<DoorWatch::NearDoor> const* gates)
{
    float const x = bot->GetPositionX(), y = bot->GetPositionY(), z = bot->GetPositionZ();
    return gates && std::any_of(gates->begin(), gates->end(), [&](auto const& spot)
    {
        auto* const door = DoorVeto::WithinPathQueryRange(x, y, z, spot) ? FollowDoorObject(bot, spot) : nullptr;
        return FollowDoorShut(door) && !ai::IgnoreBrdFakeDoor(bot, door);
    });
}

bool HasNearbyShutDoor(Player* bot)
{
    return HasNearbyShutDoor(bot, TortoiseBots::run::BotRunNearGates(bot, true));
}

bool WalkCrossesShutDoor(GameObject* door, PhaseShift const& phase, std::vector<WorldPosition> const& route,
    WorldPosition const* to = nullptr)
{
    if (!FollowDoorShut(door) || route.empty())
        return false;
    G3D::AABox const& box = door->m_model->getBounds();
    auto const crosses = [&](WorldPosition const& a, WorldPosition const& b)
    {
        // Reject segments outside the world-space box before casting either ray.
        return std::min(a.getX(), b.getX()) <= box.high().x && std::max(a.getX(), b.getX()) >= box.low().x &&
            std::min(a.getY(), b.getY()) <= box.high().y && std::max(a.getY(), b.getY()) >= box.low().y &&
            std::min(a.getZ(), b.getZ()) + DoorWatch::kHighHeightYd <= box.high().z &&
            std::max(a.getZ(), b.getZ()) + DoorWatch::kLowHeightYd >= box.low().z &&
            OwnStepDoorCrossed(door, phase, a, b);
    };
    for (std::size_t i = 1; i < route.size(); ++i)
        if (crosses(route[i - 1], route[i]))
            return true;
    return to && crosses(route.back(), *to);
}

void NoteRunWalkWait(PlayerbotAI* ai, Player* bot, DoorWatch::NearDoor const& spot, char const* action, uint32 nowMs);

DoorWatch::NearDoor const* FirstShutDoorOnRoute(Player* bot, std::vector<DoorWatch::NearDoor> const* gates,
    std::vector<WorldPosition> const& route, WorldPosition const* to = nullptr, ObjectGuid except = ObjectGuid(),
    bool openWalk = false)
{
    if (gates)
    {
        ObjectGuid const openGate = openWalk ? TortoiseBots::run::BotRunOpenGateTarget(bot) : ObjectGuid();
        for (DoorWatch::NearDoor const& spot : *gates)
        {
            bool const exempt = TortoiseBots::DoorVeto::OpenGateExempt(!openGate.IsEmpty(),
                openGate.GetRawValue(1), openGate.GetRawValue(0), spot.guidHi, spot.guidLo);
            GameObject* const door = FollowDoorObject(bot, spot);
            if (exempt && door)
            {
                DoorWatch::Spot botSpot;
                botSpot.x = bot->GetPositionX();
                botSpot.y = bot->GetPositionY();
                botSpot.z = bot->GetPositionZ();
                std::vector<DoorWatch::Spot> way;
                way.reserve(route.size() + (to ? 1 : 0));
                for (WorldPosition const& point : route)
                {
                    DoorWatch::Spot at;
                    at.x = point.getX();
                    at.y = point.getY();
                    at.z = point.getZ();
                    way.push_back(at);
                }
                if (to)
                {
                    DoorWatch::Spot at;
                    at.x = to->getX();
                    at.y = to->getY();
                    at.z = to->getZ();
                    way.push_back(at);
                }
                if (TortoiseBots::DoorVeto::OpenGateWayOnBotSide(TortoiseBots::run::ReadBossDoorBox(*door),
                        botSpot, way))
                    continue;
            }
            if (door && (except.IsEmpty() || door->GetGUID() != except) &&
                WalkCrossesShutDoor(door, bot->GetPhaseShift(), route, to) && !ai::IgnoreBrdFakeDoor(bot, door))
                return &spot;
        }
    }
    return nullptr;
}

DoorWatch::NearDoor const* FirstShutDoorOnRoute(Player* bot, std::vector<WorldPosition> const& route)
{
    return FirstShutDoorOnRoute(bot, TortoiseBots::BotCommands::RunNearGates(bot), route);
}

bool LeadDoorWalkPrefix(Player* bot, DoorWatch::NearDoor const& door, std::vector<WorldPosition> const& route,
    std::vector<G3D::Vector3>& approach)
{
    float const range = TortoiseBots::run::BotRunDoorOpeningYd(bot, door.entry);
    if (bot->GetExactDist(door.x, door.y, door.z) <= range ||
        bot->GetGUID() != TortoiseBots::run::BotLedRunLeadOfParty(bot))
        return false;
    auto const spot = [](WorldPosition const& p)
    {
        DoorWatch::Spot out;
        out.x = p.getX();
        out.y = p.getY();
        out.z = p.getZ();
        return out;
    };
    DoorWatch::Spot const start = spot(route.front());
    for (std::size_t i = 1; i < route.size(); ++i)
    {
        DoorWatch::Spot point;
        if (!DoorWatch::LeadDoorApproachPoint(door.box, start, spot(route[i - 1]), spot(route[i]), range, point))
            continue;
        std::vector<WorldPosition> way(route.begin(), route.begin() + i);
        way.emplace_back(bot->GetMapId(), point.x, point.y, point.z);
        if (FirstShutDoorOnRoute(bot, way))
            return false;
        std::vector<ai::ApproachPoint> prefix;
        prefix.reserve(way.size());
        for (WorldPosition const& p : way)
            prefix.push_back({p.getX(), p.getY(), p.getZ()});
        if (!TortoiseBots::run::BotRunDoorApproachClear(bot, FollowDoorObject(bot, door), prefix))
            return false;
        for (WorldPosition const& p : way)
            approach.push_back(p.getVector3());
        return true;
    }
    return false;
}

void NoteRunRouteDoorVeto(PlayerbotAI* ai, Player* bot, DoorWatch::NearDoor const& spot, char const* action, bool recover)
{
    action = action && *action ? action : "move";
    LastMovement& movement = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    uint32 const nowMs = WorldTimer::getMSTime();
    float const yd = TortoiseBots::FollowDoorWait::DistanceToDoor(
        {bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()}, spot);
    NoteOwnStepDoorVeto(bot, movement, spot.entry, action, yd, nowMs);
    if (recover)
    {
        std::string_view const walk(action);
        bool const routeWalk = ai->RunHoldActive() && (walk == "return to stay position" || walk == "come");
        TortoiseBots::run::NoteClickGateVeto(bot, spot, routeWalk);
        NoteRunWalkWait(ai, bot, spot, action, nowMs);
    }
}
}

bool ai::FollowFindClosedDoorOnSegment(Player* bot, G3D::Vector3 const& from, G3D::Vector3 const& to, G3D::Vector3& hit)
{
    Map* const map = bot->GetMap();
    auto const& phase = bot->GetPhaseShift();
    if (!map->FindClosedDoorOnSegment(phase, from, to, hit))
        return false;
    auto* const fake = map->GetId() == 230 ? map->GetGameObjectBySpawnId(30015640) : nullptr;
    WorldPosition const a(map->GetId(), from.x, from.y, from.z), b(map->GetId(), to.x, to.y, to.z);
    if (!FollowDoorShut(fake) || !fake->m_model->getBounds().contains(hit) ||
        !IgnoreBrdFakeDoor(bot, fake) || !OwnStepDoorHitAt(fake, phase, a, b, 0.0f))
        return true;
    std::list<GameObject*> nearby;
    bot->GetGameObjectListWithOptionsInGrid(nearby, std::max(a.distance(WorldPosition(bot)),
        b.distance(WorldPosition(bot))) + DoorWatch::kNearYd, FindGameObjectOptions{});
    return std::any_of(nearby.begin(), nearby.end(), [&](GameObject* door) {
        return door != fake && FollowDoorShut(door) && OwnStepDoorHitAt(door, phase, a, b, 0.0f);
    });
}

static bool RunRouteDoorVetoed(PlayerbotAI* ai, Player* bot, std::vector<WorldPosition> const& route,
    char const* action, bool recover, std::vector<G3D::Vector3>* approach = nullptr, ObjectGuid except = ObjectGuid(),
    bool openWalk = false)
{
    if (route.size() < 2 || !ai::RunWalkDoorGate(ai, bot, action))
        return false;
    bool const running = TortoiseBots::run::BotInRunningRun(bot);
    auto const* const gates = running ? TortoiseBots::BotCommands::RunNearGates(bot) :
        TortoiseBots::run::BotRunNearGates(bot, true);
    auto const* spot = FirstShutDoorOnRoute(bot, gates, route, nullptr, except, openWalk);
    if (!spot)
        return false;
    if (approach && LeadDoorWalkPrefix(bot, *spot, route, *approach))
    {
        NoteRunRouteDoorVeto(ai, bot, *spot, action, false);
        return false;
    }
    NoteRunRouteDoorVeto(ai, bot, *spot, action, recover && running);
    return true;
}

bool ai::OwnStepShutDoorVetoed(PlayerbotAI* ai, Player* bot, std::vector<WorldPosition> const& route,
    char const* action, bool recover)
{
    return RunRouteDoorVetoed(ai, bot, route, action, recover);
}

bool ai::RunWalkDoorVetoed(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& points,
    char const* action, bool recover, std::vector<G3D::Vector3>* approach)
{
    if (points.size() < 2)
        return false;
    if (!RunWalkDoorGate(ai, bot, action))
    {
        // A new point walk can replace a run follow. A route probe does not replace the live walk.
        if (recover && ai && bot && !TortoiseBots::run::BotInRunningRun(bot) &&
            TortoiseBots::run::BotRunNearGates(bot, true))
            ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().runDoorAction.clear();
        return false;
    }
    // Launch replaces the first vertex with the bot's position.
    std::vector<WorldPosition> route{WorldPosition(bot)};
    route.reserve(points.size());
    for (std::size_t i = 1; i < points.size(); ++i)
        route.emplace_back(bot->GetMapId(), points[i].x, points[i].y, points[i].z);
    bool const openWalk = action && std::string_view(action) == "return to stay position";
    if (RunRouteDoorVetoed(ai, bot, route, action, recover, approach, ObjectGuid(), openWalk))
        return true;
    if (recover)
    {
        LastMovement& movement = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
        movement.runDoorAction = action && *action ? action : "move";
    }
    return false;
}

bool ai::RunFollowTrailCrossesShutDoor(Player* bot, std::vector<WorldPosition> const& route)
{
    return FirstShutDoorOnRoute(bot, route) ||
        FirstShutDoorOnRoute(bot, TortoiseBots::run::BotRunNearShutDoors(bot), route);
}

bool ai::RunTargetWalkCrossesShutDoor(PlayerbotAI* ai, Player* bot, float x, float y, float z, char const* action)
{
    if (!HasNearbyShutDoor(bot))
        return false;
    PathGenerator path(bot);
    return path.CalculatePath(x, y, z) && !(path.GetPathType() & PATHFIND_NOPATH) &&
        RunWalkDoorVetoed(ai, bot, path.GetPath(), action, false);
}

bool ai::OwnStepShutDoorPathVetoed(PlayerbotAI* ai, Player* bot, float x, float y, float z,
    char const* action, bool recover)
{
    if (!RunWalkDoorGate(ai, bot, action) || !HasNearbyShutDoor(bot))
        return false;
    std::string const actionName = action && *action ? action : "move";
    uint32 const nowMs = WorldTimer::getMSTime();
    uint32 const mapId = bot->GetMapId();
    LastMovement& movement = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    DoorVeto::Ask& ask = movement.ownStepDoorAsk;
    if (DoorVeto::RefusedBefore(ask, mapId, x, y, z, actionName, nowMs))
        return true;

    WorldPosition const from(bot);
    WorldPosition const to(mapId, x, y, z);
    std::vector<WorldPosition> route = from.GetPathTo(to, bot);
    if (route.size() < 2)
        route = {from, to};
    bool const vetoed = RunRouteDoorVetoed(ai, bot, route, actionName.c_str(), recover);
    if (vetoed)
        DoorVeto::NoteRefused(ask, mapId, x, y, z, actionName, nowMs);
    return vetoed;
}

namespace
{
namespace FollowDoorWait = TortoiseBots::FollowDoorWait;
namespace DoorWatch = TortoiseBots::DoorWatch;

// The key's gate for this bot: a positive wait, a bot-led run, a five-man party in a dungeon, never the lead bot.
FollowDoorWait::Gate FollowDoorGateOf(Player* bot, std::int32_t sec)
{
    FollowDoorWait::Gate gate;
    if (sec <= 0 || !bot || !bot->IsInWorld() || !bot->GetMap() || bot->IsBeingTeleported() || bot->IsFlying() ||
        bot->IsInFlight() || bot->GetTransport())
        return gate;
    if (TortoiseBots::run::RunRoleOf(bot) != ai::OwnerRunRole::BotLed)
        return gate;
    if (!bot->GetMap()->IsDungeon() || bot->GetMap()->IsRaid())
        return gate;
    ObjectGuid const lead = TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot); // a player may lead the party
    if (lead.IsEmpty() || lead == bot->GetGUID())
        return gate; // the lead bot never asks
    if (Group* const group = bot->GetGroup(); group && group->isRaidGroup())
        return gate;
    gate.keyOn = true;
    gate.botLed = true;
    gate.fiveMan = true;
    gate.lead = false;
    gate.waitMs = std::uint32_t(sec) * 1000u;
    return gate;
}

bool FollowDoorShut(GameObject* go)
{
    return go && go->isSpawned() && DoorWatch::DoorTypeCounts(std::uint32_t(go->GetGoType())) &&
        go->GetGoState() == GO_STATE_READY && go->m_model && go->m_model->IsCollisionEnabled();
}

GameObject* FollowDoorObject(Player* bot, DoorWatch::NearDoor const& spot)
{
    Map* const map = bot ? bot->GetMap() : nullptr;
    if (!map || map->GetId() != spot.map || bot->GetInstanceId() != spot.instance)
        return nullptr;
    ObjectGuid guid;
    guid.SetRawValue(spot.guidHi, spot.guidLo);
    return map->GetGameObject(guid);
}

bool FollowDoorInFight(Player* bot)
{
    return bot->IsInCombat() || !bot->getAttackers().empty();
}

bool FollowDoorFightAllowsRound(PlayerbotAI* ai, Player* bot, DoorWatch::NearDoor const& spot)
{
    GameObject* const door = FollowDoorObject(bot, spot);
    WorldPosition const from(bot);
    auto const present = [bot](Unit* unit)
    {
        return unit && unit != bot && unit->IsAlive() && unit->IsInWorld() && unit->GetMap() == bot->GetMap();
    };
    auto const behindDoor = [&](Unit* unit)
    {
        return present(unit) && OwnStepDoorCrossed(door, bot->GetPhaseShift(), from, WorldPosition(unit));
    };
    auto const enemyInReach = [&](Unit* unit)
    {
        return present(unit) && !sServerFacade.IsFriendlyTo(bot, unit) &&
            bot->IsWithinMeleeRange(unit) && !behindDoor(unit);
    };
    auto* const context = ai->GetAiObjectContext();
    Unit* const target = context->GetValue<Unit*>("current target")->Get();
    Unit* const victim = bot->GetVictim();
    if (enemyInReach(target) || enemyInReach(victim))
        return false;
    for (auto const& [guid, ref] : bot->GetCombatManager().GetPvECombatRefs())
        if (ref && enemyInReach(ref->GetOther(bot)))
            return false;
    for (Unit* attacker : bot->getAttackers())
        if (present(attacker) && !behindDoor(attacker))
            return false;
    return behindDoor(target ? target : victim) || (PlayerbotAI::IsHeal(bot, true) &&
        behindDoor(context->GetValue<Unit*>("party member to heal")->Get()));
}

// The policy's reads of the game (FollowShutDoorWaitPolicy.h, the follow side).
struct FollowDoorWorld
{
    Player* bot;
    LastMovement const& memory;
    Unit* target;                        // where he follows when no point is named (may be null)
    FollowDoorWait::Point const* dest;   // the follow or station point asked for (may be null)
    bool requireWalkableLead = false;

    FollowDoorWait::Point Self() const
    {
        return FollowDoorWait::Point{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
    }
    bool Shut(DoorWatch::NearDoor const& spot) const { return FollowDoorShut(FollowDoorObject(bot, spot)); }
    std::vector<DoorWatch::NearDoor> Doors() const
    {
        std::vector<DoorWatch::NearDoor> out;
        // Open doors too (the list is up to a second old): the policy asks Shut() of each near one.
        std::vector<DoorWatch::NearDoor> const* const gates = TortoiseBots::BotCommands::RunNearGates(bot);
        if (!gates)
            return out;
        for (DoorWatch::NearDoor const& spot : *gates)
            if (spot.map == bot->GetMapId() && spot.instance == bot->GetInstanceId())
                out.push_back(spot);
        return out;
    }
    bool Crosses(DoorWatch::NearDoor const& spot, FollowDoorWait::Point const& a, FollowDoorWait::Point const& b) const
    {
        return OwnStepDoorCrossed(FollowDoorObject(bot, spot), bot->GetPhaseShift(),
            WorldPosition(bot->GetMapId(), a.x, a.y, a.z), WorldPosition(bot->GetMapId(), b.x, b.y, b.z));
    }
    std::vector<FollowDoorWait::Point> Way() const { return dest ? PathTo(*dest) : WayToLead(); }
    std::vector<FollowDoorWait::Point> WayToLead() const
    {
        if (!target || !target->IsInWorld() || target->GetMapId() != bot->GetMapId())
            return {}; // unread: a started wait stands, its seconds bound it
        FollowDoorWait::Point const lead{target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()};
        return requireWalkableLead ? RoundPathTo(lead) : PathTo(lead);
    }
    std::vector<FollowDoorWait::Point> PathTo(FollowDoorWait::Point const& end) const
    {
        std::vector<FollowDoorWait::Point> way;
        WorldPosition const from(bot);
        for (WorldPosition const& p : from.GetPathTo(WorldPosition(bot->GetMapId(), end.x, end.y, end.z), bot))
            way.push_back(FollowDoorWait::Point{p.getX(), p.getY(), p.getZ()});
        if (way.size() < 2)
            way = {Self(), end};
        return way;
    }
    std::vector<FollowDoorWait::Point> RoundPathTo(FollowDoorWait::Point const& end) const
    {
        PathGenerator path(bot);
        if (!PathCalculateCompat(path, end.x, end.y, end.z, false))
            return {};
        uint32 const type = PathTypeCompat(path);
        if (!(type & PATHFIND_NORMAL) || (type & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE | PATHFIND_SHORTCUT |
                PATHFIND_NOT_USING_PATH | PATHFIND_FARFROMPOLY_END)))
            return {};
        G3D::Vector3 const actual = PathActualEndCompat(path);
        auto const& points = PathPointsCompat(path);
        if (points.size() < 2 || FollowDoorWait::Yd({actual.x, actual.y, actual.z}, end) > 1.5f)
            return {};
        std::vector<FollowDoorWait::Point> way{Self()};
        for (G3D::Vector3 const& p : points)
            way.push_back({p.x, p.y, p.z});
        return way;
    }
    // The lead bot's recorded way (the run's gate trail) with his position now; empty: none, or a stand-pull leash holds
    // this member (the walk on the lead's way would leave it).
    std::vector<FollowDoorWait::Point> LeadTrack() const
    {
        std::vector<FollowDoorWait::Point> track;
        std::vector<ai::ApproachPoint> const* const trail = TortoiseBots::BotCommands::RunLeadTrail(bot);
        Player* const lead = ObjectAccessor::FindPlayer(TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot));
        // The lead bot himself has no track to walk.
        if (!trail || !lead || lead == bot || !lead->IsInWorld() || lead->GetMap() != bot->GetMap() ||
            ai::StandLeashHoldsMember(PlayerbotAIStorage::Instance().GetAI(bot), bot))
            return track;
        for (ai::ApproachPoint const& p : *trail)
            track.push_back(FollowDoorWait::Point{p.x, p.y, p.z});
        track.push_back(FollowDoorWait::Point{lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ()});
        return track;
    }
    // A straight leg (to a track point, or a Charge between two): its ends see each other, floor all along. No path query.
    bool Walkable(FollowDoorWait::Point const& a, FollowDoorWait::Point const& b) const
    {
        float const h = bot->GetCollisionHeight();
        if (!IsInLineOfSightCompat(bot->GetMap(), a.x, a.y, a.z + h, b.x, b.y, b.z + h))
            return false;
        float const length = FollowDoorWait::Yd(a, b);
        for (float at = 1.5f; at < length; at += 1.5f)
        {
            FollowDoorWait::Point const p = FollowDoorWait::Between(a, b, at / length);
            float const floorZ = GetHeightCompat(bot->GetMap(), p.x, p.y, p.z + 2.0f);
            if (!(floorZ > INVALID_HEIGHT) || std::fabs(floorZ - p.z) > 2.5f)
                return false;
        }
        return true;
    }
    // The farthest corner of the object's own box (the model bounds the ray test reads) from its origin, in the plane;
    // read once per object.
    float BoxYd(DoorWatch::NearDoor const& spot) const
    {
        static thread_local std::map<std::pair<std::uint64_t, std::uint64_t>, float> cache;
        std::pair<std::uint64_t, std::uint64_t> const key{spot.guidHi, spot.guidLo};
        auto const known = cache.find(key);
        if (known != cache.end())
            return known->second;
        GameObject* const go = FollowDoorObject(bot, spot);
        if (!go || !go->m_model)
            return 0.0f;
        G3D::AABox const& box = go->m_model->getBounds();
        float const yd = std::hypot(std::max(std::fabs(box.low().x - spot.x), std::fabs(box.high().x - spot.x)),
            std::max(std::fabs(box.low().y - spot.y), std::fabs(box.high().y - spot.y)));
        if (cache.size() > 4096)
            cache.clear();
        cache[key] = yd;
        return yd;
    }
    // The leading points of a walk round that wake no sleeping group (judged as WalkWakesIdlePack judges a walk) and, in
    // a side room fight, enter no side room. No path query.
    std::size_t SafePoints(std::vector<FollowDoorWait::Point> const& route) const
    {
        PlayerbotAI* const botAi = PlayerbotAIStorage::Instance().GetAI(bot);
        std::vector<ai::StandPullIdlePack> packs;
        if (botAi && ai::ClearOfIdleStepsOn(bot))
            ai::CollisionIdlePacksRead(botAi, bot, packs);
        std::vector<ai::StandPullWalkPoint> walk;
        std::vector<G3D::Vector3> path; // the walk without his own place
        for (std::size_t i = 0; i < route.size(); ++i)
        {
            FollowDoorWait::Point const& p = route[i];
            walk.push_back(ai::StandPullWalkPoint{p.x, p.y, p.z});
            if (i == 0)
                continue;
            path.push_back(G3D::Vector3(p.x, p.y, p.z));
            for (ai::StandPullIdlePack const& pack : packs)
                if (!ai::HunterStepOutPackAllowed(true, 0.0f, 0.0f, walk, pack))
                    for (ai::StandPullWalkPoint const& at : walk)
                        if (ai::FormationPackSeen(bot, at.x, at.y, at.z, pack)) // a wall hides it
                            return i;
            if (botAi && ai::SideRoomRouteRefused(botAi, bot, path))
                return i;
        }
        return route.size();
    }
    // Remaining vertices, optionally limited to the follow wait policy's own movement.
    std::vector<FollowDoorWait::Point> Running(bool all = false) const
    {
        std::vector<FollowDoorWait::Point> way;
        MotionMaster* const mm = bot->GetMotionMaster();
        if (!mm || (!all && bot->HasUnitState(UNIT_STATE_CHARGING)) || !bot->movespline ||
            !bot->movespline->Initialized() ||
            bot->movespline->Finalized() || bot->movespline->isFalling())
            return way;
        std::uint32_t const type = mm->GetCurrentMovementGeneratorType();
        FollowDoorWait::Memory const& door = memory.followShutDoor;
        G3D::Vector3 const end = bot->movespline->FinalDestination();
        bool const shortWalk = door.shortWalk &&
            FollowDoorWait::Yd(door.stop, FollowDoorWait::Point{end.x, end.y, end.z}) <= 1.5f;
        // The walk round on the lead's track is a bare spline: known by its id.
        bool const roundWalk = door.roundOn && door.roundSplineId != 0 && bot->movespline->GetId() == door.roundSplineId;
        bool const followMotion = roundWalk || type == FOLLOW_MOTION_TYPE || (type == POINT_MOTION_TYPE &&
            (shortWalk || (door.pointSplineId != 0 && bot->movespline->GetId() == door.pointSplineId)));
        if (!all && !followMotion)
            return way;
        way.push_back(Self());
        auto const& spline = bot->movespline->_Spline();
        int32_t const start = std::max(0, bot->movespline->_currentSplineIdx());
        for (int32_t i = start + 1; i <= spline.last() && i < int32_t(spline.getPointCount()); ++i)
        {
            G3D::Vector3 const& p = spline.getPoint(i);
            way.push_back(FollowDoorWait::Point{p.x, p.y, p.z});
        }
        return way;
    }
};

void FollowDoorStop(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot || !bot->GetMotionMaster())
        return;
    ai::StopPlayerGroundWalk(ai);
    MotionMaster& mm = *bot->GetMotionMaster();
    mm.Clear();
    mm.Clear(MOTION_SLOT_DEFAULT);
    mm.MoveIdle();
    ai->StopMoving();
}

void FollowDoorStopIfFollowContext(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot || !bot->GetMotionMaster())
        return;
    uint32_t const type = bot->GetMotionMaster()->GetCurrentMovementGeneratorType();
    if (type == FOLLOW_MOTION_TYPE || type == POINT_MOTION_TYPE)
        FollowDoorStop(ai, bot);
}

bool FollowDoorRoundRunning(Player* bot, FollowDoorWait::Memory const& door)
{
    return door.roundSplineId && bot->movespline && bot->movespline->Initialized() &&
        !bot->movespline->Finalized() && bot->movespline->GetId() == door.roundSplineId;
}

std::string FollowDoorRoundNote(Player* bot, FollowDoorWait::Memory const& door, char const* why,
    std::uint32_t replacedBy = 0)
{
    return "gate " + std::to_string(door.roundSpot.entry) + " " + bot->GetName() + " round " +
        std::to_string(door.roundSplineId) + " started at " + std::to_string(door.roundStartedMs) + " ms (" +
        std::to_string(door.roundStart.x) + ", " + std::to_string(door.roundStart.y) + ", " +
        std::to_string(door.roundStart.z) + "): " + why + (replacedBy ? " " + std::to_string(replacedBy) : "");
}

void FollowDoorCancelRound(Player* bot, FollowDoorWait::Memory& door, std::uint32_t nowMs, std::uint32_t waitMs,
    char const* why)
{
    if (door.roundSplineId)
        TortoiseBots::run::NoteGateWait(bot, FollowDoorRoundNote(bot, door, why));
    FollowDoorWait::ForgetRound(door, bot->GetName(), nowMs, waitMs);
}

void FollowDoorLaunchRound(PlayerbotAI* ai, Player* bot, FollowDoorWait::Memory& door, std::uint32_t nowMs,
    std::uint32_t waitMs)
{
    door.roundLaunch = false;
    door.roundStopMs.reset();
    FollowDoorWait::RoundClock(door, bot->GetName(), nowMs, waitMs, FollowDoorInFight(bot));
    if (bot->IsSitState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);
    std::vector<G3D::Vector3> points;
    for (FollowDoorWait::Point const& p : door.round)
        points.push_back(G3D::Vector3(p.x, p.y, p.z));
    if (ai::PlayerGroundRouteBlocked(ai, bot, points) || ai::RunWalkDoorVetoed(ai, bot, points, "walk around gate"))
        return;
    Movement::MoveSplineInit init(bot);
    init.MovebyPath(points);
    init.SetWalk(false);
    init.Launch();
    if (!bot->movespline->Initialized() || bot->movespline->Finalized())
        return;
    FollowDoorWait::RoundLaunched(door, bot->movespline->GetId(), nowMs);
}

void FollowDoorWalkRound(PlayerbotAI* ai, Player* bot, FollowDoorWait::Memory& door, std::uint32_t waitMs)
{
    door.roundSend = false;
    if (FollowDoorRoundRunning(bot, door) || !bot->GetMotionMaster() || !bot->movespline)
        return;
    if (door.roundLaunch)
        return;
    bool const fighting = FollowDoorInFight(bot);
    if (door.round.empty())
    {
        FollowDoorWait::RoundClock(door, bot->GetName(), WorldTimer::getMSTime(), waitMs, fighting);
        if (!fighting)
            FollowDoorStopIfFollowContext(ai, bot);
        return;
    }
    door.roundLaunch = true;
    door.roundTeleportGeneration = ai->GetTransitionGeneration();
    FollowDoorWait::RoundClock(door, bot->GetName(), WorldTimer::getMSTime(), waitMs, fighting);
    if (!fighting && (!bot->movespline->Finalized() ||
        bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != IDLE_MOTION_TYPE))
    {
        FollowDoorStop(ai, bot);
        door.roundStopMs = GameTime::GetGameTimeMS();
    }
}

void FollowDoorNotes(Player* bot, std::vector<FollowDoorWait::Ending> const& ended)
{
    for (FollowDoorWait::Ending const& e : ended)
        TortoiseBots::run::NoteDoorWait(bot, e.door, e.waitedMs, FollowDoorWait::WhyText(e.why));
}

LastMovement* FollowDoorMemoryOf(PlayerbotAI* ai)
{
    if (!ai || !ai->GetAiObjectContext())
        return nullptr;
    return &ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
}

void FollowDoorUpdateRound(PlayerbotAI* ai, Player* bot, FollowDoorWait::Memory& door, std::uint32_t nowMs,
    std::uint32_t waitMs)
{
    if (!door.roundLaunch && !door.roundSplineId && !door.roundSend)
        return;
    if (door.roundTeleportGeneration != ai->GetTransitionGeneration() ||
        bot->GetMapId() != door.roundSpot.map || bot->GetInstanceId() != door.roundSpot.instance)
    {
        FollowDoorCancelRound(bot, door, nowMs, waitMs, "teleport");
        return;
    }
    FollowDoorWait::Point const self{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
    bool const started = door.roundSplineId != 0;
    bool const running = FollowDoorRoundRunning(bot, door);
    if (door.roundStayReturn &&
        (!FollowDoorMemoryOf(ai)->stayWalk.doorRound || !TortoiseBots::run::tuning::OwnStepsShutDoorsOn()))
    {
        FollowDoorCancelRound(bot, door, nowMs, waitMs, "stay changed");
        if (running)
            FollowDoorStop(ai, bot);
        return;
    }
    bool const fighting = FollowDoorInFight(bot);
    if (started && !running)
    {
        std::uint32_t const spline = bot->movespline && bot->movespline->Initialized() ? bot->movespline->GetId() : 0;
        if (spline && spline != door.roundSplineId)
            TortoiseBots::run::NoteGateWait(bot, FollowDoorRoundNote(bot, door, "replaced by movement", spline));
        else
            TortoiseBots::run::NoteGateWait(bot, FollowDoorRoundNote(bot, door,
                FollowDoorWait::Yd(self, door.roundEnd) <= FollowDoorWait::kRoundStartYd ? "arrived" :
                fighting ? "stopped in fight" : "stopped"));
    }
    FollowDoorWait::TrackRound(door, bot->GetName(), self, running, fighting, nowMs, waitMs);
    if (started && door.roundLaunch)
        door.roundStopMs = GameTime::GetGameTimeMS();
    bool const free = FollowDoorWait::Free(door.state, bot->GetName(), door.roundSpot.entry);
    bool const shut = FollowDoorShut(FollowDoorObject(bot, door.roundSpot));
    if (!door.roundOn || free || (!shut && !door.roundForRefusedPath))
    {
        FollowDoorCancelRound(bot, door, nowMs, waitMs, !shut ? "door open" : free ? "time is up" : "stopped");
        if (running)
            FollowDoorStop(ai, bot);
    }
}

void NoteRunWalkWait(PlayerbotAI* ai, Player* bot, DoorWatch::NearDoor const& spot, char const* action, uint32 nowMs)
{
    std::string_view const walk(action);
    if (walk == "walk around gate")
        return;
    LastMovement& memory = *FollowDoorMemoryOf(ai);
    FollowDoorWait::Memory& wait = memory.followShutDoor;
    int const sec = TortoiseBots::run::tuning::FollowShutDoorWaitSec();
    FollowDoorWait::Gate const gate = FollowDoorGateOf(bot, sec);
    FollowDoorWorld world{bot, memory, nullptr, nullptr};
    std::vector<FollowDoorWait::Ending> ended;
    bool const fighting = FollowDoorInFight(bot);
    if (FollowDoorWait::Eligible(gate) && (!fighting || FollowDoorFightAllowsRound(ai, bot, spot)) &&
        FollowDoorWait::WalkRoundAt(wait, bot->GetName(), spot, gate.waitMs, nowMs, world, ended, false, true))
    {
        wait.roundSend = true;
        wait.roundTeleportGeneration = ai->GetTransitionGeneration();
    }
    else
    {
        float const yd = FollowDoorWait::DistanceToDoor(world.Self(), spot);
        bool const reportExpiry = bot->GetMap()->IsRaid() ||
            bot->GetGUID() != TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot);
        bool const waiting = FollowDoorWait::VetoHolds(wait, bot->GetName(), spot,
            FollowDoorWait::VetoWaitMs(sec), nowMs, ended, yd, reportExpiry);
        if (waiting && !fighting && FollowDoorWait::Eligible(gate))
        {
            auto const track = world.LeadTrack();
            if (!track.empty() && FollowDoorWait::Yd(world.Self(), track.back()) <= FollowDoorWait::kRoundMaxYd)
            {
                if (walk == "follow" || walk == "reach leader" || walk == "return to stay position" ||
                    walk == "formation station" || walk == "move_follow")
                    FollowDoorWait::WaitForRefusedReturn(wait, gate, bot->GetName(), spot, nowMs);
                else
                    FollowDoorWait::MeetShut(wait.state, gate, bot->GetName(), spot, nowMs);
            }
        }
    }
    FollowDoorNotes(bot, ended);
}
}

static std::vector<WorldPosition> RunLeadTrackWalk(PlayerbotAI* ai, Player* bot)
{
    LastMovement& memory = *FollowDoorMemoryOf(ai);
    FollowDoorWorld world{bot, memory, nullptr, nullptr};
    auto const track = world.LeadTrack();
    if (track.size() < 2 || FollowDoorWait::Yd(world.Self(), track.back()) <= 0.0f)
        return {};
    auto const way = FollowDoorWait::WayRound(memory.followShutDoor, bot->GetName(), world,
        WorldTimer::getMSTime(), nullptr, false, true, {bot->GetMapId(), bot->GetInstanceId()});
    if (!way || way->points.size() < 2 || world.SafePoints(way->points) != way->points.size())
        return {};
    std::vector<WorldPosition> route;
    for (auto const& point : way->points)
        route.emplace_back(bot->GetMapId(), point.x, point.y, point.z);
    return route;
}

bool ai::RunFormationStationApplies(Player* bot, Unit* leader)
{
    Map* const map = bot->GetMap();
    return leader && leader != bot && leader->IsInWorld() && map && leader->GetMap() == map &&
        map->IsDungeon() && !map->IsRaid() &&
        !bot->GetTransport() && !leader->GetTransport() && !bot->IsInWater() && !leader->IsInWater() &&
        TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed && TortoiseBots::run::BotInRunningRun(bot);
}

ai::FormationStationShutDoors ai::RunFormationStationShutDoors(Player* bot)
{
    auto const* gates = TortoiseBots::BotCommands::RunNearGates(bot);
    if (!gates)
        gates = TortoiseBots::BotCommands::RunNearShutDoors(bot);
    FormationStationShutDoors shut;
    if (gates)
        for (auto const& spot : *gates)
            if (FollowDoorShut(FollowDoorObject(bot, spot)))
                shut.emplace_back(spot.guidHi, spot.guidLo);
    std::sort(shut.begin(), shut.end());
    shut.erase(std::unique(shut.begin(), shut.end()), shut.end());
    return shut;
}

bool ai::RunFormationStationRouteClear(Player* bot, LastMovement const& memory, float leaderZ, float x, float y, float z,
    unsigned int& searchesLeft)
{
    if (!FormationStationSameFloor(leaderZ, z) || ExitRefusesSpot(bot, bot->GetMap(), x, y, z))
        return false;
    FollowDoorWorld world{bot, memory, nullptr, nullptr};
    float const directYd = FollowDoorWait::Yd(world.Self(), {x, y, z});
    if (directYd < 0.1f)
        return true;
    --searchesLeft;
    auto const way = world.RoundPathTo({x, y, z});
    if (way.empty() || !FormationStationSameFloor(leaderZ, way.back().z))
        return false;
    std::vector<WorldPosition> route;
    route.reserve(way.size());
    for (auto const& point : way)
        route.emplace_back(bot->GetMapId(), point.x, point.y, point.z);
    WorldPosition const goal(bot->GetMapId(), x, y, z);
    float const length = route.front().GetPathLength(route) + route.back().distance(goal);
    return FormationStationRouteShort(directYd, length) && !RouteCrossesShutDoor(bot, route, goal);
}

Player* ai::DungeonFormationLeader(PlayerbotAI* ai, Player* bot, Unit* followed, bool ledge)
{
    auto const* group = bot->GetGroup();
    auto const* map = bot->FindMap();
    if (!group || group->isRaidGroup() || group->GetMembersCount() > 5 || !map || !map->IsNonRaidDungeon())
        return nullptr;
    Player* const leader = GroundFollowLeader(ai, bot, followed, ledge);
    return leader && group->IsLeader(leader->GetGUID()) && !leader->IsFalling() &&
        (GroundFollowOnFoot(leader) || (ledge && FollowLedgeWading(leader))) ? leader : nullptr;
}

ai::FormationSlotRead ai::PlayerDungeonFormationSpot(PlayerbotAI* ai, Player* bot, Unit* followed, WorldPosition& goal,
    bool atLanding)
{
    auto* leader = followed && goal.GetMapId() == bot->GetMapId() ? DungeonFormationLeader(ai, bot, followed) : nullptr;
    if (!leader)
        return FormationSlotRead::Clear;
    WorldPosition const player(leader);
    if (goal.distance(player) <= 0.1f)
        return FormationSlotRead::Clear;
    if (!FormationSpotRiseAllowed(ai, bot, leader, goal.x, goal.y, goal.z))
    {
        goal = player;
        return FormationSlotRead::Replaced;
    }

    auto& movement = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    auto& read = atLanding ? movement.followLandingReturn : movement.followReturn;
    uint32 const now = WorldTimer::getMSTime();
    uint32 doorRevision = 0;
    PlayerDungeonHasShutDoor(ai, bot, &doorRevision, leader);
    LeaderFloorPoint const point{goal.x, goal.y, goal.z};
    read.Refresh({player.x, player.y, player.z, bot->GetMapId(), bot->GetInstanceId(), leader->GetGUID().GetCounter(),
        doorRevision, RunFormationStationShutDoors(bot), ai->GetTransitionGeneration()}, point);
    auto const reaches = read.Reaches(point, point, now, [&] {
        return DungeonFollowFloorReaches(ai, bot, goal.getVector3(), leader, true);
    });
    if (reaches == false)
        goal = player;
    return reaches ? (*reaches ? FormationSlotRead::Clear : FormationSlotRead::Replaced) : FormationSlotRead::Waiting;
}

DoorVeto::FollowWalk ai::RunFollowDoorWalk(PlayerbotAI* ai, Player* bot, std::vector<WorldPosition> path,
    char const* action, std::vector<WorldPosition>& track)
{
    WorldPosition const self(bot);
    auto const* spot = DoorVeto::FindFollowWalkDoor(std::move(path), self,
        [&](auto const& route) { return FirstShutDoorOnRoute(bot, route); });
    if (spot)
        track = RunLeadTrackWalk(ai, bot);
    auto const choice = DoorVeto::ChooseFollowWalk(spot != nullptr, track.size());
    if (spot)
        NoteRunRouteDoorVeto(ai, bot, *spot, action, choice == DoorVeto::FollowWalk::Refuse);
    return choice;
}

bool ai::RouteCrossesShutDoor(Player* bot, std::vector<WorldPosition> const& route, WorldPosition const& to)
{
    auto const* gates = TortoiseBots::BotCommands::RunNearGates(bot);
    if (!gates)
        gates = TortoiseBots::BotCommands::RunNearShutDoors(bot);
    // The navmesh can end a short distance from the requested point.
    return FirstShutDoorOnRoute(bot, gates, route, &to) != nullptr;
}

Player* ai::PlayerDungeonRealPlayer(PlayerbotAI* ai, Player* bot, bool leaderOnly)
{
    Group* const group = bot->GetGroup();
    if (!group || group->isRaidGroup())
        return nullptr;
    auto const here = [&](Player* player) {
        return player && player != bot && player->IsInWorld() && player->GetMap() == bot->GetMap() &&
            player->GetGroup() == group && ai->IsRealPlayer(player);
    };
    Player* const master = leaderOnly ? nullptr : ai->GetLiveMaster();
    if (here(master))
        return master;
    Player* const leader = ObjectAccessor::FindPlayer(group->GetLeaderGUID());
    return here(leader) ? leader : nullptr;
}

Player* ai::PlayerChaseLeader(PlayerbotAI* ai, Player* bot, bool leaderOnly)
{
    if (!tbhost::livekeys::Get().playerKeepClearOfIdle || !bot->IsInWorld() || !bot->GetMap()->IsNonRaidDungeon() ||
        !TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot).IsEmpty())
        return nullptr;
    if (!bot->GetGroup() || bot->GetGroup()->GetMembersCount() > 5)
        return nullptr;
    Player* const leader = PlayerDungeonRealPlayer(ai, bot, leaderOnly);
    return leader && leader->IsAlive() ? leader : nullptr;
}

bool ai::PlayerChaseCandidate(Unit* target)
{
    return target && target->IsCreature() && !target->GetCharmerOrOwnerPlayerOrPlayerItself();
}

static bool StandingRangedAttacker(PlayerbotAI* ai, Player* bot, Player* leader, Unit* target)
{
    Unit* const victim = target->GetVictim();
    return victim && target->IsStopped() && !target->IsWithinMeleeRange(victim) &&
        (target->IsNonMeleeSpellCast(false) || ai->RecentPlayerChaseVictim(target)) &&
        bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS) && leader->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
}

bool ai::OpeningHoldFor(PlayerbotAI* ai, Player* bot, Unit* target, bool playerOrder) {
    auto& [startedMs, ended] = ai->openingFight;
    if (playerOrder || !startedMs || ended || !PlayerChaseCandidate(target) || target->FindMap() != bot->FindMap() ||
        !target->IsInCombat() || PlayerbotAI::IsHeal(bot) || (ai->IsRanged(bot) && !PlayerbotAI::IsTank(bot)))
        return false;
    uint32 const now = WorldTimer::getMSTime();
    uint32 const age = now - *startedMs;
    ended = age >= kOpeningHoldMs;
    if (ended) return false;
    Player* const leader = PlayerChaseLeader(ai, bot, true);
    if (!leader || !bot->IsValidAttackTarget(target) || StandPullPlayerOrdered(ai, target)) return false;
    if (StandingRangedAttacker(ai, bot, leader, target)) return false;
    float tankYd = -1.f;
    for (Player* member : LiveGroupMembers(bot->GetGroup())) {
        if (!member->IsAlive() || member->FindMap() != bot->FindMap()) continue;
        if (member == target->GetVictim() && member->GetHealthPct() < 60.f) return false;
        if (PlayerbotAI::IsTank(member)) tankYd = target->GetExactDist(member);
    }
    float const playerYd = target->GetExactDist(leader);
    ended = (tankYd >= 0.f && tankYd <= 8.f) || playerYd <= 8.f;
    if (ended || tankYd < 0.f) return false;
    auto& [readMs, packs, held] = ai->openingRead;
    if (!readMs || now - *readMs >= 250) ai->openingRead = {now, ai->PlayerChaseIdlePacks(), {}};
    if (auto answer = held.find(target->GetGUID()); answer != held.end())
        return answer->second;
    for (auto const& pack : packs)
        if (pack.id != tbhost::GuidKey(target->GetGUID()) &&
            OpeningHold(tankYd, playerYd, target->GetExactDist(pack.x, pack.y, pack.z), pack.radius, false, age))
            return held[target->GetGUID()] = true;
    return held[target->GetGUID()] = false;
}
bool ai::PlayerChaseMarked(Player* bot, Unit* target)
{
    Group* const group = bot->GetGroup();
    if (!group)
        return false;
    for (uint8 icon = 0; icon < 8; ++icon)
        if (group->GetTargetIcon(icon) == target->GetGUID())
            return !TortoiseBots::bossplan::IsRunMark(group, target->GetGUID());
    return false;
}

Unit* ai::BossBeforeRangedAdd(PlayerbotAI* ai, Player* bot, Unit* target)
{
    if (!PlayerChaseCandidate(target) || !target->IsAlive() || !target->IsInCombat() || !bot->IsValidAttackTarget(target))
        return nullptr;
    Unit* const victim = target->GetVictim();
    bool const tank = PlayerbotAI::IsTank(bot);
    if (!victim || target->IsWithinMeleeRange(victim) || bot->IsWithinMeleeRange(target) ||
        !IdleClearHolds(tank, ai->IsRanged(bot), PlayerbotAI::IsHeal(bot)) ||
        !PlayerChaseLeader(ai, bot) || StandPullPlayerOrdered(ai, target) || PlayerChaseMarked(bot, target) ||
        target->ToCreature()->IsDungeonBoss() || IsBossUnit(target))
        return nullptr;
    Player* const victimPlayer = victim->ToPlayer();
    if (tank && victimPlayer && victimPlayer->GetGroup() == bot->GetGroup() && victimPlayer->GetHealthPct() < 35.0f &&
        PlayerbotAI::IsHeal(victimPlayer, true))
        return nullptr;
    auto const canAttack = [&](Unit* boss) {
        return boss && bot->IsValidAttackTarget(boss) && !boss->IsImmunedToDamage(SPELL_SCHOOL_MASK_ALL);
    };
    if (Unit* const boss = PlayerKillFirstBoss(ai, bot); canAttack(boss))
        return boss;
    for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers")->GetRef())
        if (Unit* const boss = ai->GetUnit(guid); canAttack(boss) &&
            boss->IsAlive() && boss->IsInCombat() && IsBossUnit(boss))
            return boss;
    return nullptr;
}

std::vector<ai::StandPullIdlePack> const& PlayerbotAI::PlayerChaseIdlePacks()
{
    if (playerChasePackTick == UpdateTick())
        return playerChasePacks;
    playerChasePacks.clear();
    for (ObjectGuid const& guid : ai::AttackersValue::NearbyTargets(this, true))
    {
        float const radius = StandPullIdlePackRadius(this, bot, guid);
        if (radius <= 0.0f)
            continue;
        Unit* const unit = GetUnit(guid);
        playerChasePacks.push_back({unit->GetPositionX(), unit->GetPositionY(), radius, unit->GetPositionZ(),
            TortoiseBots::guid::Key(guid), StandPullIdlePackFloorYd(bot, unit, true)});
    }
    playerChasePackTick = UpdateTick();
    return playerChasePacks;
}

namespace
{
constexpr float kPlayerChaseHelpYd = 8.0f;
constexpr uint32 kPlayerChaseRetryMs = 2000;

enum class PlayerChaseContact { None, InReach, AtRange };

std::vector<WorldPosition> FightTetherRemainingRoute(Player* bot);

ai::StandPullWalkPoint ChasePoint(WorldObject const* unit)
{
    return {unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ()};
}

PlayerChaseContact PlayerChasePartyHit(PlayerbotAI* ai, Player* leader, Unit* target, bool fleeing)
{
    // A runner can keep its old victim while it flees.
    if (fleeing)
        return PlayerChaseContact::None;
    auto const contact = [&](Player* member)
    {
        if (!member || !member->IsInWorld() || !member->IsAlive() || member->FindMap() != leader->FindMap() ||
            member->GetGroup() != leader->GetGroup())
            return PlayerChaseContact::None;
        return target->GetExactDist(member) <= kPlayerChaseHelpYd
            ? PlayerChaseContact::InReach : PlayerChaseContact::AtRange;
    };
    PlayerChaseContact current = PlayerChaseContact::None;
    if (Unit* const victim = target->GetVictim(); victim &&
        (target->IsWithinMeleeRange(victim) || target->IsNonMeleeSpellCast(false)))
        current = contact(victim->GetCharmerOrOwnerPlayerOrPlayerItself());
    if (current == PlayerChaseContact::InReach)
        return current;
    PlayerChaseContact const recent = contact(ai->RecentPlayerChaseVictim(target));
    return recent == PlayerChaseContact::None ? current : recent;
}

bool PlayerChaseLegWakes(Player* bot, ai::StandPullWalkPoint const& start, ai::StandPullWalkPoint const& end,
    ai::StandPullIdlePack const& pack)
{
    if (ai::StandPullTargetNearIdlePack(end.x, end.y, end.z, &pack, 1, 0.0f) &&
        ai::FormationPackSeen(bot, end.x, end.y, end.z, pack))
        return true;

    return IdlePackLegWakes(bot, start, end, pack);
}

bool PlayerChaseWalkWakes(PlayerbotAI* ai, Player* bot, Unit* target, ai::StandPullWalkPoint const& start,
    ai::StandPullWalkPoint const& end, std::vector<WorldPosition> const* route)
{
    for (ai::StandPullIdlePack const& pack : ai->PlayerChaseIdlePacks())
    {
        if (pack.id == TortoiseBots::guid::Key(target->GetGUID()))
            continue;
        if (!route || route->size() < 2)
        {
            if (PlayerChaseLegWakes(bot, start, end, pack))
                return true;
            continue;
        }
        auto from = start;
        for (WorldPosition const& step : *route)
        {
            ai::StandPullWalkPoint const to{step.getX(), step.getY(), step.getZ()};
            if (PlayerChaseLegWakes(bot, from, to, pack))
                return true;
            from = to;
        }
    }
    return false;
}
}

bool ai::PlayerChaseHeld(PlayerbotAI* ai, Player* bot, Unit* target, float stopYd,
    std::vector<WorldPosition> const* route, bool checkPath)
{
    if (!tbhost::livekeys::Get().playerKeepClearOfIdle || !PlayerChaseCandidate(target) || !target->IsInWorld() ||
        !target->IsAlive() || target->FindMap() != bot->FindMap() || !bot->IsValidAttackTarget(target))
        return false;
    Player* const leader = PlayerChaseLeader(ai, bot);
    if (!leader || StandPullPlayerOrdered(ai, target) || PlayerChaseMarked(bot, target) ||
        target->ToCreature()->IsDungeonBoss() || IsBossUnit(target))
        return false;
    if (BossBeforeRangedAdd(ai, bot, target))
        return true;
    bool const fleeing = TortoiseBots::run::UnitIsFleeing(target);
    PlayerChaseContact const partyHit = PlayerChasePartyHit(ai, leader, target, fleeing);
    bool const standingRanged = !fleeing && StandingRangedAttacker(ai, bot, leader, target);
    if (partyHit == PlayerChaseContact::InReach && !standingRanged)
        return false;
    bool const rangedHit = !standingRanged && partyHit == PlayerChaseContact::AtRange;
    if (SideRoomPlayerGuardian(ai, bot, target))
        return false;

    auto const start = ChasePoint(bot);
    auto const goal = ChasePoint(target);
    auto const end = route && route->size() > 1
        ? StandPullWalkPoint{route->back().getX(), route->back().getY(), route->back().getZ()}
        : IdleClearWalkEnd(start, goal, stopYd >= 0.0f ? stopYd : bot->GetMeleeRange(target));
    float const endYd = leader->GetExactDist(end.x, end.y, end.z);
    float const targetYd = leader->GetExactDist(target);
    if (!rangedHit && !standingRanged && ai->HoldPlayerRunner(target->GetGUID(), fleeing, targetYd, endYd))
        return true;
    if (!IdleClearHolds(PlayerbotAI::IsTank(bot), ai->IsRanged(bot), PlayerbotAI::IsHeal(bot)))
        return false;
    if (rangedHit && endYd > kPlayerChaseLimitYd)
        return true;
    auto const& wait = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().playerChaseWait;
    if (!rangedHit && !route && targetYd > kPlayerChaseLimitYd && wait.refused == target->GetGUID() &&
        WorldTimer::getMSTime() - wait.refusedMs < kPlayerChaseRetryMs)
        return true;
    if (!(standingRanged || rangedHit || PlayerChaseChecksPacks(leader->GetExactDist(bot), endYd)))
        return false;
    if (standingRanged && checkPath && !ai->PlayerChaseIdlePacks().empty())
    {
        WorldPosition const to(target);
        auto const path = to.getPathStepFrom(WorldPosition(bot), bot, true);
        return !to.isPathTo(path, bot->GetMeleeRange(target)) || PlayerChaseWalkWakes(ai, bot, target, start, end, &path);
    }
    return PlayerChaseWalkWakes(ai, bot, target, start, end, route);
}

void ai::PlayerChaseSupervise(PlayerbotAI* ai, Player* bot)
{
    if (!tbhost::livekeys::Get().playerKeepClearOfIdle || !bot->IsInWorld() || !bot->GetMap()->IsNonRaidDungeon())
        return;
    LastMovement& movement = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    auto& wait = movement.playerChaseWait;
    Unit* target = nullptr;
    bool const chasing = bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE;
    if (chasing)
        target = sServerFacade.GetChaseTarget(bot);
    else if (!bot->movespline->Finalized() && wait.reachSplineId && wait.reachSplineId == bot->movespline->GetId())
        target = ai->GetUnit(wait.reachTarget);
    if (target && (chasing ? wait.chaseTarget == target->GetGUID() : !wait.reachPlayerOrdered) &&
        !bot->IsFalling() && !ai->IsJumping() && OpeningHoldFor(ai, bot, target))
    {
        if (chasing)
            wait.chaseTarget.Clear();
        else
            wait.reachSplineId = 0;
        return ai->StopMoving(false);
    }
    if (!target || bot->movespline->Finalized()) return;
    auto const route = FightTetherRemainingRoute(bot);
    if (!PlayerChaseHeld(ai, bot, target, -1.0f, &route))
        return;
    wait.refused = target->GetGUID();
    wait.refusedMs = WorldTimer::getMSTime();
    ai->StopMoving();
    ai::NoteGroundReachRefused(ai, target);
    ai->ClearActionClock();
}

Unit* ai::PlayerChaseStandIn(PlayerbotAI* ai, Player* bot, Unit* target, bool checkPath)
{
    if (!checkPath && !PlayerChaseHeld(ai, bot, target))
        return nullptr;

    Player* const leader = PlayerChaseLeader(ai, bot);
    if (!leader)
        return nullptr;
    Unit* standIn = nullptr;
    float nearest = 0.0f;
    bool const ranged = !PlayerbotAI::IsTank(bot) && ai->IsRanged(bot);
    if (ranged && bot->GetDistance(target) <= ai->GetRange("spell") &&
        bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS))
        return nullptr;
    Unit* const boss = BossBeforeRangedAdd(ai, bot, target);
    CcGuard cc(ai);
    auto const targets = ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers")->Get();
    for (ObjectGuid const& guid : targets)
    {
        Unit* const other = ai->GetUnit(guid);
        if (!other || other == target || !other->IsAlive() || !other->IsInCombat() || !bot->IsValidAttackTarget(other) ||
            AttackersValue::IsKeepoutSetAside(other, bot) || PossibleAttackTargetsValue::LeftAsImmune(other, bot) ||
            cc.IsHeldCcMark(other) || FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, other) ||
            TortoiseBots::run::AvoidHeldTarget(bot, other) || (!checkPath && PlayerChaseHeld(ai, bot, other)))
            continue;
        if (checkPath && !(bot->IsWithinMeleeRange(other) && bot->IsWithinLOSInMap(other, LINEOFSIGHT_ALL_CHECKS)))
        {
            WorldPosition const to(other);
            auto const path = to.getPathStepFrom(WorldPosition(bot), bot, true);
            if (GroundReachHeld(ai, other) || !to.isPathTo(path, bot->GetMeleeRange(other)) ||
                PlayerChaseHeld(ai, bot, other, -1.0f, &path) ||
                PlayerChaseWalkWakes(ai, bot, other, ChasePoint(bot), ChasePoint(other), &path))
                continue;
        }
        if (other == boss)
            return other;
        float const distance = leader->GetExactDist(other);
        if (!standIn || distance < nearest)
        {
            standIn = other;
            nearest = distance;
        }
    }
    return standIn;
}

Unit* ai::PlayerChaseReturnedRunner(PlayerbotAI* ai, Player* bot)
{
    Player* const leader = PlayerChaseLeader(ai, bot);
    if (!leader || !IdleClearHolds(PlayerbotAI::IsTank(bot), ai->IsRanged(bot), PlayerbotAI::IsHeal(bot)))
        return nullptr;
    CcGuard cc(ai);
    for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers")->Get())
    {
        if (!ai->WasPlayerRunnerHeld(guid))
            continue;
        Unit* const target = ai->GetUnit(guid);
        if (target && target->IsAlive() && target->IsInCombat() && bot->IsValidAttackTarget(target) &&
            leader->GetExactDist(target) <= kPlayerRunnerReturnYd && !cc.IsHeldCcMark(target) &&
            !FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, target) &&
            !AttackersValue::IsKeepoutSetAside(target, bot) && !PossibleAttackTargetsValue::LeftAsImmune(target, bot) &&
            !TortoiseBots::run::AvoidHeldTarget(bot, target))
            return target;
    }
    return nullptr;
}

bool ai::ReachTargetAction::RecoverRefusedMelee(Unit* target)
{
    Player* const leader = getName() == "reach melee" ? PlayerChaseLeader(ai, bot) : nullptr;
    if (!leader || playerOrder || !PlayerChaseCandidate(target) || !target->IsAlive() ||
        !target->IsInCombat() || ai->HasStrategy("stay", ai->GetState()) ||
        StandPullPlayerOrdered(ai, target) || PlayerChaseMarked(bot, target) ||
        IsBossUnit(target) || target->ToCreature()->IsDungeonBoss() || !GroundReachHeld(ai, target))
        return false;
    auto const& retry = AI_VALUE(LastMovement&, "last movement").groundReach.refusals.at(target->GetGUID());
    if (GameTime::GetGameTimeMS() - retry.firstRefusedMs >= 10000)
    {
        if (Unit* const other = PlayerChaseStandIn(ai, bot, target, true))
            return AttackGroundFightTarget(leader, other);
        return WaitNearPlayer(target);
    }
    return false;
}

bool ai::ReachTargetAction::WaitNearPlayer(Unit* target)
{
    Player* const leader = PlayerChaseLeader(ai, bot);
    LastMovement& movement = AI_VALUE(LastMovement&, "last movement");
    auto& wait = movement.playerChaseWait;
    bool const waitingWalk = wait.splineId && wait.splineId == bot->movespline->GetId() && !bot->movespline->Finalized();
    if (sServerFacade.GetChaseTarget(bot) == target ||
        (wait.reachTarget == target->GetGUID() && wait.reachSplineId == bot->movespline->GetId() &&
            !bot->movespline->Finalized()))
        ai->StopMoving();
    if (!leader || !IdleClearHolds(PlayerbotAI::IsTank(bot), ai->IsRanged(bot), PlayerbotAI::IsHeal(bot)) || waitingWalk ||
        bot->IsNonMeleeSpellCast(false, false, true) || AI_VALUE(Unit*, "current target") != target)
        return NoteReachHeld(ai, MOVE_FAIL_HELD_CLEAR_IDLE);

    uint32 const now = WorldTimer::getMSTime();
    if (wait.target == target->GetGUID() && now - wait.ms < kPlayerChaseRetryMs)
        return NoteReachHeld(ai, MOVE_FAIL_HELD_CLEAR_IDLE);
    wait.target = target->GetGUID();
    wait.ms = now;

    bool const fleeing = TortoiseBots::run::UnitIsFleeing(target);
    bool lastEnemy = !fleeing && PlayerbotAI::IsTank(bot);
    if (lastEnemy)
        for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "attackers"))
            if (Unit* const other = ai->GetUnit(guid); other && other != target && other->IsAlive() && other->IsInCombat())
            {
                lastEnemy = false;
                break;
            }

    bool const lastCaster = lastEnemy && (target->GetMaxPower(POWER_MANA) > 0 || target->IsNonMeleeSpellCast(false));
    bool const seesTarget = bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
    bool const canShoot = (lastEnemy || fleeing) && seesTarget && !CcGuard(ai).IsHeldCcMark(target) &&
        !FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, target) &&
        !AttackersValue::IsKeepoutSetAside(target, bot);
    if (fleeing && wait.shot != target->GetGUID() && canShoot)
    {
        auto const cast = [&](char const* spell)
        {
            return std::strcmp(spell, "frost nova") != 0 && ai->CanCastSpell(spell, target) &&
                ai->CastSpell(spell, target);
        };
        if (cast("concussion blow") || PickRunnerSlow(cast))
        {
            wait.shot = target->GetGUID();
            SetDuration(ai->GetAIInternalUpdateDelay());
            return true;
        }
    }
    auto const shoot = [&]
    {
        PullStrategy const* const pull = PullStrategy::Get(ai);
        if (!canShoot || !pull || bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL))
            return false;
        std::string const spell = pull->GetSpellName();
        if (spell.empty() || !ai->CanCastSpell(spell, target) || !ai->CastSpell(spell, target))
            return false;
        wait.shot = target->GetGUID();
        SetDuration(ai->GetAIInternalUpdateDelay());
        return true;
    };
    if (wait.shot != target->GetGUID() && shoot())
        return true;
    if (!ai->CanMove() || ai->HasStrategy("stay", ai->GetState()))
        return NoteReachHeld(ai, MOVE_FAIL_HELD_CLEAR_IDLE);

    auto const& packs = ai->PlayerChaseIdlePacks();
    auto const walk = [&](float x, float y, float z, bool cover)
    {
        launchGuard = [&](std::vector<G3D::Vector3> const& path)
        {
            if (path.size() < 2)
                return false;
            auto const& end = path.back();
            if (cover && StandPullPointSees(bot, target, end.x, end.y, end.z))
                return false;
            std::vector<StandPullWalkPoint> route;
            for (auto const& vertex : path)
                route.push_back({vertex.x, vertex.y, vertex.z});
            return !WalkWakesIdlePack(bot, route, packs);
        };
        bool const moved = MoveTo(bot->GetMapId(), x, y, z, false, false, false, false, "wait near player");
        launchGuard = nullptr;
        if (moved)
            wait.splineId = bot->movespline->GetId();
        return moved;
    };

    float const x = leader->GetPositionX(), y = leader->GetPositionY(), z = leader->GetPositionZ();
    if (lastCaster && seesTarget)
        for (unsigned i = 0; i < 8; ++i)
        {
            unsigned const slot = (wait.coverSlot + i) % 8;
            float const angle = slot * (std::acos(-1.0f) / 4.0f);
            float const cx = x + 5.0f * std::cos(angle), cy = y + 5.0f * std::sin(angle);
            float cz;
            if (WalkEndFloorAt(bot, cx, cy, z + 2.0f, cz) && std::fabs(cz - z) < 2.0f &&
                !StandPullPointSees(bot, target, cx, cy, cz))
            {
                wait.coverSlot = (slot + 1) % 8;
                return walk(cx, cy, cz, true) || NoteReachHeld(ai, MOVE_FAIL_HELD_CLEAR_IDLE);
            }
        }
    if ((!lastCaster || seesTarget || !StandPullPointSees(bot, target, x, y, z)) &&
        bot->GetExactDist(leader) > 4.0f && walk(x, y, z, false))
        return true;
    return shoot() || NoteReachHeld(ai, MOVE_FAIL_HELD_CLEAR_IDLE);
}

namespace
{
constexpr uint32 kPlayerDungeonDoorRetryMs = 1000;

// The player every door check of a five-man group keeps the side of (ai::PlayerDungeonRealPlayer).
Player* PlayerDungeonFollowLeader(PlayerbotAI* ai, Player* bot, Unit* followed = nullptr)
{
    if (!bot->IsInWorld() || !bot->IsAlive() || bot->IsBeingTeleported() || bot->GetTransport() ||
        !bot->GetMap()->IsNonRaidDungeon() || bot->InBattleground() || ai->IsRealPlayer())
        return nullptr;
    Player* leader = nullptr;
    if (followed && followed != bot && followed->IsInWorld() && followed->GetMap() == bot->GetMap() &&
        ai->IsRealPlayer(followed) && bot->GetGroup() && followed->ToPlayer()->GetGroup() == bot->GetGroup())
        leader = followed->ToPlayer();
    else
        leader = ai::PlayerDungeonRealPlayer(ai, bot);
    if (leader && TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed &&
        (!TortoiseBots::run::tuning::OwnStepsShutDoorsOn() || TortoiseBots::run::BotInRunningRun(bot) ||
            !TortoiseBots::run::BotRunNearGates(bot, true)))
        return nullptr;
    return leader;
}

std::vector<DoorWatch::NearDoor> const* PlayerDungeonGates(PlayerbotAI* ai, Player* bot, Player* leader,
    LastMovement::PlayerDungeonDoors& doors, uint32 nowMs, bool readState = false)
{
    if (doors.leader != leader->GetGUID() || doors.map != bot->GetMapId() || doors.instance != bot->GetInstanceId() ||
        doors.transition != ai->GetTransitionGeneration())
    {
        uint32 const splineId = doors.splineId;
        uint32 const revision = doors.revision;
        doors = {};
        doors.leader = leader->GetGUID();
        doors.map = bot->GetMapId();
        doors.instance = bot->GetInstanceId();
        doors.transition = ai->GetTransitionGeneration();
        doors.splineId = splineId;
        doors.revision = revision;
    }
    bool const scan = !doors.scannedMs || nowMs - doors.scannedMs >= kPlayerDungeonDoorRetryMs;
    std::vector<ObjectGuid> shut;
    if (scan)
    {
        doors.scannedMs = nowMs;
        std::list<GameObject*> nearby;
        FindGameObjectOptions options;
        options.GameObjectType = GAMEOBJECT_TYPE_DOOR;
        options.IsSpawned = true;
        bot->GetGameObjectListWithOptionsInGrid(nearby, DoorWatch::kNearYd, options);
        doors.nearby.clear();
        for (GameObject* door : nearby)
            if (door->m_model)
            {
                ObjectGuid const guid = door->GetGUID();
                doors.nearby.push_back({door->GetEntry(), guid.GetRawValue(1), guid.GetRawValue(0), doors.map,
                    doors.instance, door->GetPositionX(), door->GetPositionY(), door->GetPositionZ(), {}});
                if (FollowDoorShut(door) && !ai::IgnoreBrdFakeDoor(bot, door))
                {
                    shut.push_back(guid);
                    if (TortoiseBots::run::PlainClickGate(door))
                        TortoiseBots::run::NotePlayerGateShut(leader->GetGUID(), doors.nearby.back());
                }
            }
    }
    else if (readState)
        for (auto const& spot : doors.nearby)
            if (auto* const door = FollowDoorObject(bot, spot); FollowDoorShut(door) && !ai::IgnoreBrdFakeDoor(bot, door))
                shut.push_back(door->GetGUID());
    if (scan || readState)
    {
        std::sort(shut.begin(), shut.end());
        if (shut != doors.shut)
        {
            doors.shut = std::move(shut);
            ++doors.revision;
            doors.station.reset();
            doors.follow.reset();
            doors.walkMs.reset();
            doors.enemies.clear();
        }
    }
    if (auto* const door = doors.announced.IsEmpty() ? nullptr : bot->GetMap()->GetGameObject(doors.announced);
        !FollowDoorShut(door) || ai::IgnoreBrdFakeDoor(bot, door))
        doors.announced.Clear();
    return &doors.nearby;
}

bool ClickGateWalkRunning(Player* bot, LastMovement const& memory)
{
    return memory.clickGateSplineId && bot->movespline && !bot->movespline->Finalized() &&
        bot->movespline->GetId() == memory.clickGateSplineId;
}

bool StopClosedClickGateWalk(PlayerbotAI* ai, Player* bot, LastMovement const& memory)
{
    if (!ClickGateWalkRunning(bot, memory) || !memory.clickGateCrossing)
        return false;
    GameObject* const door = bot->GetMap()->GetGameObject(memory.clickGateGuid);
    if (!FollowDoorShut(door))
        return false;
    auto const box = TortoiseBots::run::ReadBossDoorBox(*door);
    G3D::Vector3 const end = bot->movespline->FinalDestination();
    DoorWatch::Spot at;
    at.x = bot->GetPositionX();
    at.y = bot->GetPositionY();
    at.z = bot->GetPositionZ();
    if (DoorWatch::DoorPlaneOffset(box, at.x, at.y, at.z) * DoorWatch::DoorPlaneOffset(box, end.x, end.y, end.z) > 0 &&
        !DoorWatch::InDoorLeaf(box, at))
        return false;
    FollowDoorStop(ai, bot);
    return true;
}

void PlayerDungeonFollowDoorNet(PlayerbotAI* ai, Player* bot, LastMovement& movement)
{
    if (!bot->movespline || bot->movespline->Finalized() || !bot->GetMotionMaster())
        return;
    auto const type = bot->GetMotionMaster()->GetCurrentMovementGeneratorType();
    // A chase of an enemy is checked too: the core plans its way again as the enemy moves.
    bool const chase = type == CHASE_MOTION_TYPE;
    if (!chase && type != FOLLOW_MOTION_TYPE && movement.playerDungeonDoors.splineId != bot->movespline->GetId())
        return;
    if (StopClosedClickGateWalk(ai, bot, movement))
        return;
    ObjectGuid const except = ClickGateWalkRunning(bot, movement) && !movement.clickGateCrossing ?
        movement.clickGateGuid : ObjectGuid{};
    Unit* const followed = ai->GetOwnerShoreTrail().spline == bot->movespline->GetId() ?
        ai->GetAiObjectContext()->GetValue<Unit*>("follow target")->Get() : nullptr;
    Player* const leader = PlayerDungeonFollowLeader(ai, bot, followed);
    if (!leader)
        return;
    auto const* gates = PlayerDungeonGates(ai, bot, leader, movement.playerDungeonDoors, WorldTimer::getMSTime());
    if (!HasNearbyShutDoor(bot, gates))
        return;
    FollowDoorWorld const world{bot, movement, nullptr, nullptr};
    auto const remaining = world.Running(true);
    std::vector<WorldPosition> route;
    route.reserve(remaining.size());
    for (auto const& point : remaining)
        route.emplace_back(bot->GetMapId(), point.x, point.y, point.z);
    if (auto const* blocked = FirstShutDoorOnRoute(bot, gates, route, nullptr, except))
    {
        TortoiseBots::run::NoteClickGateVeto(bot, *blocked);
        Unit* const enemy = chase ? sServerFacade.GetChaseTarget(bot) : nullptr;
        if (enemy && !sServerFacade.IsFriendlyTo(bot, enemy))
            movement.playerDungeonDoors.enemies[enemy->GetGUID()] = {WorldTimer::getMSTime(), bot->GetPositionX(),
                bot->GetPositionY(), bot->GetPositionZ(), enemy->GetPositionX(), enemy->GetPositionY(),
                enemy->GetPositionZ(), true, 0.0f, true};
        FollowDoorStop(ai, bot);
    }
}

// The part of a way from the bot to the first point within `within` yards of the enemy with sight to it: the path's
// points, steps of 3 yd between two far ones, and the exact point where the way comes into range (the walk ends there, a
// step goes past it). False without such a point, or after 12 sight tests.
bool WayToFiringPoint(Player* bot, Unit* enemy, std::vector<WorldPosition> const& way, float within,
    std::vector<WorldPosition>& part)
{
    WorldPosition const spot(enemy);
    int sights = 0;
    part.clear();
    auto const sees = [&](WorldPosition const& point) {
        return enemy->IsWithinLOS(point.x, point.y, point.z + bot->GetCollisionHeight(), LINEOFSIGHT_ALL_CHECKS);
    };
    for (WorldPosition const& end : way)
    {
        WorldPosition const start = part.empty() ? end : part.back();
        int const steps = std::max(1, static_cast<int>(std::ceil(start.distance(end) / 3.0f)));
        for (int step = 1; step <= steps; ++step)
        {
            float const t = static_cast<float>(step) / steps;
            WorldPosition const point(bot->GetMapId(), start.x + t * (end.x - start.x),
                start.y + t * (end.y - start.y), start.z + t * (end.z - start.z));
            if (point.distance(spot) < within && !part.empty() && part.back().distance(spot) > within)
            {
                // Halve the step until the point where the way comes into range.
                WorldPosition out = part.back(), in = point;
                for (int half = 0; half < 8; ++half)
                {
                    WorldPosition const mid(bot->GetMapId(), (out.x + in.x) / 2.0f, (out.y + in.y) / 2.0f,
                        (out.z + in.z) / 2.0f);
                    (mid.distance(spot) > within ? out : in) = mid;
                }
                part.push_back(in);
                if (++sights > 12)
                    return false;
                if (sees(in))
                    return true;
            }
            part.push_back(point);
            if (point.distance(spot) > within)
                continue;
            if (++sights > 12)
                return false;
            if (sees(point))
                return true;
        }
    }
    return false;
}
}

bool ai::PlayerDungeonHasShutDoor(PlayerbotAI* ai, Player* bot, uint32* revision, Unit* followed)
{
    Player* const leader = PlayerDungeonFollowLeader(ai, bot, followed);
    if (!leader)
        return false;
    auto& doors = FollowDoorMemoryOf(ai)->playerDungeonDoors;
    if (HasNearbyShutDoor(bot, PlayerDungeonGates(ai, bot, leader, doors, WorldTimer::getMSTime(), revision && followed)))
    {
        if (revision)
            *revision = doors.revision;
        return true;
    }
    doors.station.reset();
    doors.follow.reset();
    doors.walkMs.reset();
    doors.enemies.clear();
    return false;
}

ai::FormationSlotRead ai::PlayerDungeonFollowSpot(PlayerbotAI* ai, Player* bot, WorldPosition& goal, bool station)
{
    Player* const leader = PlayerDungeonFollowLeader(ai, bot);
    if (!leader || goal.GetMapId() != bot->GetMapId())
        return FormationSlotRead::Clear;
    auto& movement = *FollowDoorMemoryOf(ai);
    auto& doors = movement.playerDungeonDoors;
    uint32 const nowMs = WorldTimer::getMSTime();
    auto const* gates = PlayerDungeonGates(ai, bot, leader, doors, nowMs);
    auto& read = station ? doors.station : doors.follow;
    if (!HasNearbyShutDoor(bot, gates))
    {
        read.reset();
        return FormationSlotRead::Clear;
    }

    WorldPosition const self(bot), playerSpot(leader);
    if (read)
    {
        bool const moved = goal.distance(read->asked) > 1.0f || playerSpot.distance(read->player) > 1.0f;
        auto const cached = PlayerDungeonCachedDoorRead(nowMs - read->ms, (station ? 2u : 1u) * kPlayerDungeonDoorRetryMs,
            read->read, moved, [&] {
                auto const& point = !moved && read->read == FormationSlotRead::Replaced ? read->result : goal;
                return FirstShutDoorOnRoute(bot, gates, {playerSpot}, &point) != nullptr;
            }, [&] { return FirstShutDoorOnRoute(bot, gates, {self}, &goal) != nullptr; });
        if (cached)
        {
            if (*cached == FormationSlotRead::Replaced)
                goal = read->result;
            return *cached;
        }
    }
    WorldPosition const asked = goal;
    FollowDoorWorld const world{bot, movement, nullptr, nullptr};
    DoorWatch::NearDoor const* blocked = nullptr;
    auto const clear = [&](WorldPosition const& point) {
        if (FirstShutDoorOnRoute(bot, gates, {playerSpot}, &point))
            return false;
        if (self.distance(point) < 0.1f)
            return true;
        auto const way = world.RoundPathTo({point.x, point.y, point.z});
        std::vector<WorldPosition> route{self};
        for (auto const& p : way)
            route.emplace_back(bot->GetMapId(), p.x, p.y, p.z);
        blocked = FirstShutDoorOnRoute(bot, gates, route, &point);
        return !blocked;
    };
    auto const save = [&](FormationSlotRead result) {
        read = LastMovement::PlayerDungeonDoors::SpotRead{nowMs, asked, playerSpot, goal, result};
        return result;
    };
    if (clear(goal))
        return save(FormationSlotRead::Clear);

    // Check the closest point on the player's side before using the player's own position.
    float const length = asked.distance(playerSpot);
    auto const interpolate = [&](float t) {
        return WorldPosition(bot->GetMapId(), asked.x + t * (playerSpot.x - asked.x),
            asked.y + t * (playerSpot.y - asked.y), asked.z + t * (playerSpot.z - asked.z));
    };
    unsigned int alternatives = 0;
    for (float yards = kFormationStationSafeStepYd; yards < length && alternatives < 2; yards += kFormationStationSafeStepYd)
    {
        WorldPosition point = interpolate(yards / length);
        if (FirstShutDoorOnRoute(bot, gates, {playerSpot}, &point))
            continue;
        ++alternatives;
        if (FinalizeFollowSpot(bot, bot->GetMap(), playerSpot.x, playerSpot.y, playerSpot.z, point.x, point.y, point.z) &&
            !ExitRefusesSpot(bot, bot->GetMap(), point.x, point.y, point.z) && clear(point))
        {
            goal = point;
            return save(FormationSlotRead::Replaced);
        }
    }
    if (length > 0.0f && clear(playerSpot))
    {
        goal = playerSpot;
        return save(FormationSlotRead::Replaced);
    }
    if (blocked)
    {
        TortoiseBots::run::NoteClickGateVeto(bot, *blocked);
        ObjectGuid guid;
        guid.SetRawValue(blocked->guidHi, blocked->guidLo);
        if (doors.announced != guid)
        {
            doors.announced = guid;
            ai->TellPlayerNoFacing(leader, "I am waiting for the door to open.",
                PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, true, false);
        }
    }
    return save(FormationSlotRead::NoSpot);
}

bool ai::PlayerDungeonFollowRouteBlocked(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& points,
    WorldPosition const& goal)
{
    if (!PlayerDungeonHasShutDoor(ai, bot))
        return false;
    std::vector<WorldPosition> route{WorldPosition(bot)};
    for (std::size_t i = 1; i < points.size(); ++i)
        route.emplace_back(bot->GetMapId(), points[i].x, points[i].y, points[i].z);
    auto const* blocked = FirstShutDoorOnRoute(bot, &FollowDoorMemoryOf(ai)->playerDungeonDoors.nearby, route, &goal);
    if (blocked)
        TortoiseBots::run::NoteClickGateVeto(bot, *blocked);
    return blocked != nullptr;
}

bool ai::PlayerDungeonShutDoorOnWay(PlayerbotAI* ai, Player* bot, std::vector<WorldPosition> const& route, Unit* followed)
{
    return PlayerDungeonHasShutDoor(ai, bot, nullptr, followed) &&
        FirstShutDoorOnRoute(bot, &FollowDoorMemoryOf(ai)->playerDungeonDoors.nearby, route) != nullptr;
}

bool ai::PlayerDungeonLeapShut(PlayerbotAI* ai, Player* bot, Unit* target)
{
    return ai && bot && target && target->IsInWorld() && target->GetMapId() == bot->GetMapId() &&
        PlayerDungeonShutDoorOnWay(ai, bot, {WorldPosition(bot), WorldPosition(target)});
}

bool ai::PlayerDungeonEnemyBehindDoor(PlayerbotAI* ai, Player* bot, Unit* enemy, bool notedOnly, float reach)
{
    if (!ai || !bot || !enemy || !enemy->IsInWorld() || enemy->GetMapId() != bot->GetMapId())
        return false;
    LastMovement* const memory = FollowDoorMemoryOf(ai);
    if (!memory)
        return false;
    auto& doors = memory->playerDungeonDoors;
    ObjectGuid const guid = enemy->GetGUID();
    if (notedOnly)
    {
        auto const noted = doors.enemies.find(guid);
        if (noted == doors.enemies.end() || !noted->second.shut)
            return false;
    }
    if (!PlayerDungeonHasShutDoor(ai, bot))
        return false;
    // What the bot can hit or cast on from where it stands needs no walk, so it stays a target.
    if (notedOnly && bot->IsWithinLOSInMap(enemy, LINEOFSIGHT_ALL_CHECKS) &&
        (bot->IsWithinMeleeRange(enemy) || (ai->IsRanged(bot) && bot->GetDistance(enemy) <= ai->GetRange("spell"))))
        return false;
    // A bot that fights from range does not walk all the way. The target list has no walk: it asks with the spell range.
    if (notedOnly)
        reach = ai->GetRange("spell");
    if (reach <= ATTACK_DISTANCE || !ai->IsRanged(bot))
        reach = 0.0f;
    DoorVeto::EnemyWay const now{WorldTimer::getMSTime(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
        enemy->GetPositionX(), enemy->GetPositionY(), enemy->GetPositionZ(), false, std::round(reach)};
    return DoorVeto::EnemyWayShut(doors.enemies, guid, now, [&] {
        WorldPosition const from(bot);
        WorldPosition const to(bot->GetMapId(), enemy->GetPositionX(), enemy->GetPositionY(), enemy->GetPositionZ());
        std::vector<WorldPosition> route = from.GetPathTo(to, bot);
        if (route.size() < 2)
            route = {from, to};
        // The walk goes on to its stop distance, not only into range: a door before that would refuse it at launch.
        std::vector<WorldPosition> part;
        float const stop = RangedApproachStopDistance(reach) - sPlayerbotAIConfig.contactDistance;
        if (reach > 0.0f && WayToFiringPoint(bot, enemy, route, stop, part))
            return FirstShutDoorOnRoute(bot, &doors.nearby, part) != nullptr;
        return FirstShutDoorOnRoute(bot, &doors.nearby, route, &to) != nullptr;
    });
}

bool ai::FollowShutDoorHoldsPositionReturn(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& vertices,
    std::string const& action, std::int32_t /*waitSec*/)
{
    LastMovement& memory = *FollowDoorMemoryOf(ai);
    auto& wait = memory.followShutDoor;
    bool const hadRound = wait.roundLaunch || wait.roundSend || wait.roundSplineId;
    if (!RunWalkDoorVetoed(ai, bot, vertices, action.c_str()))
        return false;
    if (!hadRound && wait.roundSend)
    {
        wait.roundStayReturn = true;
        memory.stayWalk.doorRound = true;
    }
    return true;
}

bool ai::WalkHeldGate(Player* bot, DoorWatch::Spot const& point, DoorWatch::DoorBox const& box, ObjectGuid gate,
    bool crossing)
{
    PlayerbotAI* const ai = PlayerbotAIStorage::Instance().GetAI(bot);
    LastMovement* const memory = FollowDoorMemoryOf(ai);
    if (!memory || !bot->movespline || !ai->CanMove() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        ai->IsJumping() || !bot->getAttackers().empty() || bot->IsNonMeleeSpellCast(false, false, true))
        return false;
    if (ClickGateWalkRunning(bot, *memory))
    {
        G3D::Vector3 const end = bot->movespline->FinalDestination();
        if (memory->clickGateGuid == gate && memory->clickGateCrossing == crossing &&
            DoorWatch::Distance3d(end.x, end.y, end.z, point.x, point.y, point.z) < 0.1f)
            return true;
    }
    DoorWatch::Spot from;
    from.x = bot->GetPositionX();
    from.y = bot->GetPositionY();
    from.z = bot->GetPositionZ();
    float const endSide = DoorWatch::DoorPlaneOffset(box, point.x, point.y, point.z);
    if (DoorWatch::Distance3d(from.x, from.y, from.z, point.x, point.y, point.z) < 0.1f)
        return false;
    int touch = endSide > 0.0f ? -1 : 1;
    if (crossing && (DoorWatch::GatePlaneDistance(box, from) > 3.0f ||
        !DoorWatch::PlaneCrossed(box, from, point, touch)))
        return false;
    // A navmesh path from inside the shut leaf can fail even though stepping back out is safe.
    FollowDoorWorld const world{bot, *memory, nullptr, nullptr};
    auto const way = crossing || DoorWatch::InDoorLeaf(box, from) ?
        std::vector<FollowDoorWait::Point>{{from.x, from.y, from.z}, {point.x, point.y, point.z}} :
        world.RoundPathTo({point.x, point.y, point.z});
    if (way.size() < 2)
        return false;

    std::vector<WorldPosition> route;
    std::vector<G3D::Vector3> points;
    for (auto const& p : way)
    {
        if (!crossing && endSide * DoorWatch::DoorPlaneOffset(box, p.x, p.y, p.z) < 0.0f)
            return false;
        route.emplace_back(bot->GetMapId(), p.x, p.y, p.z);
        points.emplace_back(p.x, p.y, p.z);
    }
    ObjectGuid const except = crossing ? ObjectGuid{} : gate;
    if (FirstShutDoorOnRoute(bot, TortoiseBots::BotCommands::RunNearGates(bot), route, nullptr, except) ||
        FirstShutDoorOnRoute(bot, &memory->playerDungeonDoors.nearby, route, nullptr, except))
        return false;
    if (PlayerGroundRouteBlocked(ai, bot, points))
        return false;
    if (bot->IsSitState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);
    Movement::MoveSplineInit init(bot);
    init.MovebyPath(points);
    init.SetWalk(false);
    init.Launch();
    memory->clickGateGuid = gate;
    memory->clickGateCrossing = crossing;
    memory->clickGateSplineId = bot->movespline->GetId();
    memory->playerDungeonDoors.splineId = memory->clickGateSplineId;
    return ClickGateWalkRunning(bot, *memory);
}

bool ai::FollowShutDoorRoundHasPriority(PlayerbotAI* ai, Player* bot)
{
    LastMovement const* const memory = FollowDoorMemoryOf(ai);
    if (!memory || !bot || !bot->IsAlive())
        return false;
    if (ClickGateWalkRunning(bot, *memory) && bot->getAttackers().empty())
        return true;
    FollowDoorWait::Memory const& door = memory->followShutDoor;
    if (!door.roundOn || (!FollowDoorWait::RoundPending(door) && !door.roundSplineId) ||
        door.roundTeleportGeneration != ai->GetTransitionGeneration() ||
        (door.roundStayReturn && (!memory->stayWalk.doorRound || !TortoiseBots::run::tuning::OwnStepsShutDoorsOn())))
        return false;
    int const sec = TortoiseBots::run::tuning::FollowShutDoorWaitSec();
    return FollowDoorWait::Eligible(FollowDoorGateOf(bot, sec)) && TortoiseBots::run::BotInRunningRun(bot) &&
        (door.roundForRefusedPath || FollowDoorShut(FollowDoorObject(bot, door.roundSpot))) &&
        !FollowDoorWait::Free(door.state, bot->GetName(), door.roundSpot.entry) &&
        (!FollowDoorInFight(bot) || FollowDoorFightAllowsRound(ai, bot, door.roundSpot));
}

bool ai::FollowShutDoorKeepsFacing(Player* bot)
{
    if (!bot || FollowDoorInFight(bot) || !bot->movespline || bot->movespline->Finalized())
        return false;
    LastMovement* const memory = FollowDoorMemoryOf(PlayerbotAIStorage::Instance().GetAI(bot));
    if (!memory)
        return false;
    FollowDoorWait::Memory const& door = memory->followShutDoor;
    return door.roundOn && FollowDoorRoundRunning(bot, door) &&
        FollowDoorWait::Eligible(FollowDoorGateOf(bot, TortoiseBots::run::tuning::FollowShutDoorWaitSec()));
}

bool ai::FollowShutDoorWaitBeforeFollow(PlayerbotAI* ai, Player* bot, float x, float y, float z)
{
    std::int32_t const sec = TortoiseBots::run::tuning::FollowShutDoorWaitSec();
    if (sec <= 0 || RunWalkDoorGate(ai, bot))
        return false;
    LastMovement* const memory = FollowDoorMemoryOf(ai);
    if (!memory || !bot || !bot->IsInWorld() || !bot->IsAlive())
        return false;
    FollowDoorWait::Point const dest{x, y, z};
    Unit* const target = ai->GetAiObjectContext()->GetValue<Unit*>("follow target")->Get();
    std::optional<FollowDoorWait::Point> goal;
    if (!target || x != target->GetPositionX() || y != target->GetPositionY() || z != target->GetPositionZ())
        goal = dest;
    FollowDoorWorld world{bot, *memory, target, &dest};
    std::vector<FollowDoorWait::Ending> ended;
    std::uint32_t const nowMs = WorldTimer::getMSTime();
    FollowDoorWait::Gate const gate = FollowDoorGateOf(bot, sec);
    FollowDoorWait::Memory& door = memory->followShutDoor;
    FollowDoorUpdateRound(ai, bot, door, nowMs, gate.waitMs);
    FollowDoorWait::Action const action = FollowDoorWait::BeforeFollow(door, gate,
        bot->GetName(), FollowDoorInFight(bot), nowMs, world, ended, goal);
    FollowDoorNotes(bot, ended);
    if ((door.roundLaunch || door.roundSplineId || door.roundSend) &&
        FollowDoorWait::Free(door.state, bot->GetName(), door.roundSpot.entry))
        FollowDoorUpdateRound(ai, bot, door, nowMs, gate.waitMs);
    if (action == FollowDoorWait::Action::Follow)
        return false;
    if (action == FollowDoorWait::Action::Wait)
    {
        FollowDoorStopIfFollowContext(ai, bot);
        return true;
    }
    if (action == FollowDoorWait::Action::WalkRound)
    {
        FollowDoorWalkRound(ai, bot, door, gate.waitMs);
        return true;
    }
    // Short of the door: walk there, not farther; a walk already going to that point is left alone.
    FollowDoorWait::Point const stop = memory->followShutDoor.stop;
    if (!bot->GetMotionMaster() || !bot->movespline)
        return true;
    if (!bot->movespline->Finalized() && bot->movespline->Initialized())
    {
        G3D::Vector3 const end = bot->movespline->FinalDestination();
        if (FollowDoorWait::Yd(stop, FollowDoorWait::Point{end.x, end.y, end.z}) <= 1.5f)
            return true;
    }
    if (!ai->CanMove() || bot->IsNonMeleeSpellCast(false, false, true))
        return true;
    if (bot->IsSitState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);
    FollowDoorStop(ai, bot);
    RunDoorPoint(ai, bot, 0, stop.x, stop.y, stop.z, true, "follow to gate");
    return true;
}

void ai::RunWalkDoorNet(Player* bot)
{
    PlayerbotAI* const ai = PlayerbotAIStorage::Instance().GetAI(bot);
    LastMovement* const movement = FollowDoorMemoryOf(ai);
    if (!movement || !TortoiseBots::run::BotRunNearGates(bot, true))
        return;
    LastMovement& memory = *movement;
    if (StopClosedClickGateWalk(ai, bot, memory))
        return;
    if (!RunWalkDoorGate(ai, bot, memory.runDoorAction.c_str()))
        return;
    if (!TortoiseBots::run::BotInRunningRun(bot))
    {
        if (!bot->GetMotionMaster() || !bot->movespline)
            return;
        auto const motion = bot->GetMotionMaster()->GetCurrentMovementGeneratorType();
        if (motion == CHASE_MOTION_TYPE ||
            (motion != FOLLOW_MOTION_TYPE && memory.splineId != bot->movespline->GetId()))
            return;
    }
    ObjectGuid const except = ClickGateWalkRunning(bot, memory) && !memory.clickGateCrossing ?
        memory.clickGateGuid : ObjectGuid{};
    FollowDoorWorld world{bot, memory, nullptr, nullptr};
    auto const way = world.Running(true);
    std::vector<WorldPosition> route;
    route.reserve(way.size());
    for (auto const& p : way)
        route.emplace_back(bot->GetMapId(), p.x, p.y, p.z);
    if (RunRouteDoorVetoed(ai, bot, route, memory.runDoorAction.c_str(), true, nullptr, except))
    {
        FollowDoorStop(ai, bot);
        if (memory.runDoorAction == "fight tether walk back")
            ai::FightTetherWalkHeld(bot);
    }
}

void ai::FollowShutDoorWaitNet(PlayerbotAI* ai, Player* bot)
{
    std::int32_t const sec = TortoiseBots::run::tuning::FollowShutDoorWaitSec();
    bool const steps = TortoiseBots::run::tuning::OwnStepsShutDoorsOn();
    bool const disabled = sec <= 0 && !steps;
    LastMovement* const memory = FollowDoorMemoryOf(ai);
    if (!memory || !bot || !bot->IsInWorld())
        return;
    PlayerDungeonFollowDoorNet(ai, bot, *memory);
    if (ClickGateWalkRunning(bot, *memory))
        return;
    FollowDoorWait::Memory& door = memory->followShutDoor;
    if (disabled && door.state.entries.empty() && !door.roundSplineId && !door.pointSplineId &&
        !door.netMs && !door.routeMs && !memory->ownStepDoorAsk.has && memory->ownStepDoorLog.empty() &&
        memory->runDoorAction == "move")
        return;
    std::uint32_t const nowMs = WorldTimer::getMSTime();
    FollowDoorWait::Gate const gate = FollowDoorGateOf(bot, sec);
    std::vector<FollowDoorWait::Ending> ended;
    if (!bot->IsAlive() || !FollowDoorWait::Eligible(gate))
    {
        // The lead bot and raid members can have veto clocks even when they are ineligible for follow waits.
        bool const keep = bot->IsAlive() && !bot->IsBeingTeleported() && bot->GetMap() &&
            (bot->GetMap()->IsDungeon() || bot->GetMap()->IsRaid()) && OwnStepDoorGate(steps, bot->GetMap()->IsRaid()) &&
            TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed;
        if (!keep)
        {
            memory->runDoorAction = "move";
            memory->ownStepDoorAsk = {};
            memory->ownStepDoorLog.clear();
        }
        FollowDoorWorld world{bot, *memory, nullptr, nullptr};
        if (door.roundSplineId)
            TortoiseBots::run::NoteGateWait(bot, FollowDoorRoundNote(bot, door,
                !bot->IsAlive() ? "dead" : bot->IsBeingTeleported() ? "teleport" : "cancelled"));
        FollowDoorWait::StandDown(door, bot->GetName(), bot->IsAlive(), keep, nowMs, world, ended,
            disabled ? FollowDoorWait::Why::Disabled : FollowDoorWait::Why::RunEnded);
        FollowDoorNotes(bot, ended);
        return;
    }
    FollowDoorWorld world{bot, *memory, ai->GetAiObjectContext()->GetValue<Unit*>("follow target")->Get(), nullptr,
        RunWalkDoorGate(ai, bot)};
    bool const fighting = FollowDoorInFight(bot);
    FollowDoorUpdateRound(ai, bot, door, nowMs, gate.waitMs);
    FollowDoorWait::Action action = FollowDoorWait::Net(door, gate, bot->GetName(), fighting, nowMs, world, ended);
    FollowDoorNotes(bot, ended);
    if ((door.roundLaunch || door.roundSplineId || door.roundSend) &&
        FollowDoorWait::Free(door.state, bot->GetName(), door.roundSpot.entry))
        FollowDoorUpdateRound(ai, bot, door, nowMs, gate.waitMs);
    if (action == FollowDoorWait::Action::StopRound)
    {
        TortoiseBots::run::NoteGateWait(bot, FollowDoorRoundNote(bot, door, "unsafe way"));
        door.roundSplineId = 0;
        door.roundLaunch = true;
        FollowDoorWait::RoundClock(door, bot->GetName(), nowMs, gate.waitMs, fighting);
        FollowDoorStop(ai, bot);
        door.roundStopMs = GameTime::GetGameTimeMS();
        return;
    }
    if (door.roundSend || action == FollowDoorWait::Action::WalkRound)
        FollowDoorWalkRound(ai, bot, door, gate.waitMs);
    else if (action == FollowDoorWait::Action::Wait)
        FollowDoorStop(ai, bot);
}

void ai::FollowShutDoorRetryRound(PlayerbotAI* ai, Player* bot)
{
    LastMovement* const memory = FollowDoorMemoryOf(ai);
    if (!bot || !memory || (!memory->followShutDoor.roundLaunch && !memory->followShutDoor.roundSplineId))
        return;
    FollowDoorWait::Memory& door = memory->followShutDoor;
    std::uint32_t const nowMs = WorldTimer::getMSTime();
    FollowDoorWait::Gate const gate = FollowDoorGateOf(bot, TortoiseBots::run::tuning::FollowShutDoorWaitSec());
    if (!FollowDoorWait::Eligible(gate) || !bot->IsAlive() || !bot->GetMotionMaster() || !bot->movespline)
    {
        FollowDoorCancelRound(bot, door, nowMs, gate.waitMs,
            !bot->IsAlive() ? "dead" : bot->IsBeingTeleported() ? "teleport" : "cancelled");
        return;
    }
    FollowDoorUpdateRound(ai, bot, door, nowMs, gate.waitMs);
    if (!door.roundLaunch)
        return;
    bool const fighting = FollowDoorInFight(bot);
    FollowDoorWait::RoundRetryFacts facts;
    facts.nowMs = GameTime::GetGameTimeMS();
    facts.idle = bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == IDLE_MOTION_TYPE;
    facts.moving = !bot->IsStopped() || (bot->movespline->Initialized() && !bot->movespline->Finalized());
    facts.canMove = ai->CanMove() &&
        !bot->HasUnitState(UNIT_STATE_ROOT | UNIT_STATE_STUNNED | UNIT_STATE_FLEEING | UNIT_STATE_CONFUSED);
    facts.casting = bot->IsNonMeleeSpellCast(false, false, true);
    facts.sameMap = bot->GetMapId() == door.roundSpot.map && bot->GetInstanceId() == door.roundSpot.instance;
    facts.sameTeleport = ai->GetTransitionGeneration() == door.roundTeleportGeneration;
    FollowDoorWait::RoundRetry const retry = FollowDoorWait::DecideRoundRetry(door, facts);
    bool const stop = retry == FollowDoorWait::RoundRetry::Wait && !facts.idle && !facts.moving &&
        facts.canMove && !facts.casting;
    if ((stop || retry == FollowDoorWait::RoundRetry::Launch) && fighting &&
        !FollowDoorFightAllowsRound(ai, bot, door.roundSpot))
        return;
    if (retry == FollowDoorWait::RoundRetry::Wait)
    {
        if (stop)
        {
            FollowDoorStop(ai, bot);
            door.roundStopMs = facts.nowMs;
        }
        return;
    }
    Player* const lead = ObjectAccessor::FindPlayer(TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot));
    FollowDoorWorld world{bot, *memory, lead, nullptr};
    if (retry == FollowDoorWait::RoundRetry::Discard ||
        (!door.roundViaPath && !door.roundForRefusedPath && !FollowDoorWait::RoundStillNeeded(door.roundSpot, world)))
    {
        FollowDoorWait::ForgetRound(door, bot->GetName(), nowMs, gate.waitMs);
        return;
    }
    if (!FollowDoorWait::RejoinRound(door, bot->GetName(), world, nowMs, gate.waitMs))
    {
        FollowDoorWait::ForgetRound(door, bot->GetName(), nowMs, gate.waitMs);
        if (!fighting)
            FollowDoorWait::MeetShut(door.state, gate, bot->GetName(), door.roundSpot, nowMs);
        return;
    }
    FollowDoorLaunchRound(ai, bot, door, nowMs, gate.waitMs);
}

bool ai::FollowShutDoorLeadBack(Player* bot, TortoiseBots::DoorWatch::NearDoor const& spot, float maxYd, float& x,
    float& y, float& z)
{
    if (!bot || !bot->IsInWorld())
        return false;
    LastMovement* const memory = FollowDoorMemoryOf(PlayerbotAIStorage::Instance().GetAI(bot));
    if (!memory)
        return false;
    FollowDoorWorld world{bot, *memory, nullptr, nullptr};
    FollowDoorWait::Point point;
    if (!FollowDoorWait::LeadBackPoint(world, spot, maxYd, point))
        return false;
    x = point.x;
    y = point.y;
    z = point.z;
    return true;
}

static void StopLeadWayWalk(PlayerbotAI* ai)
{
    ai::StopPlayerGroundWalk(ai);
    ai->StopMoving();
}
bool ai::LeadWayWaitBeforeWalk(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !ai->GetAiObjectContext() || !bot || !bot->IsInWorld() || !bot->GetMap() || !bot->IsAlive())
        return false;
    LastMovement& memory = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    LeadWayRefusal& wait = memory.leadWay;
    auto const clear = [&] { wait = {}; return false; };
    bool const botLed = bot->GetMap()->IsDungeon() && !bot->GetMap()->IsRaid() &&
        TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed && TortoiseBots::run::BotInRunningRun(bot) &&
        !ai->IsRealPlayer() && !PlayerbotAI::IsTank(bot, true) && !bot->IsInCombat() && bot->getAttackers().empty() &&
        !bot->IsBeingTeleported() && !bot->GetTransport();
    ObjectGuid const leadGuid = botLed ? TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot) : ObjectGuid();
    Player* const lead = leadGuid.IsEmpty() ? nullptr : ObjectAccessor::FindPlayer(leadGuid);
    if (!lead || lead == bot || !lead->IsAlive() || !lead->IsInWorld() || lead->GetMap() != bot->GetMap() ||
        lead->GetInstanceId() != bot->GetInstanceId())
        return clear();
    LeadRoutePoint const self{ bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ() };
    LeadRoutePoint const tank{ lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ() };
    float const straightYd = LeadRouteYd(self, tank);
    if (straightYd >= kLeadWayNearYd)
        return clear();
    uint32 const nowMs = WorldTimer::getMSTime();
    LeadWayStep const step = LeadWayBefore(wait, bot->GetMapId(), tank, self, straightYd, nowMs);
    if (step == LeadWayStep::Walk)
    {
        if (wait.set)
            LeadWayGiveUp(wait, bot->GetMapId(), tank);
        return false;
    }
    if (step == LeadWayStep::Stand)
    {
        StopLeadWayWalk(ai);
        return true;
    }
    PathGenerator path(bot);
    auto const& points = PathPointsCompat(path);
    if (!PathCalculateCompat(path, tank.x, tank.y, tank.z, false) || (PathTypeCompat(path) & PATHFIND_NOPATH) ||
        points.empty())
        return clear();
    float const wayYd = PathLengthCompat(path);
    std::vector<WorldPosition> route = WorldPosition(bot).fromPointsArray(points);
    route.insert(route.begin(), WorldPosition(bot));
    if (FirstShutDoorOnRoute(bot, route) || !LeadWayWaitWanted(true, false, false, true, straightYd, wayYd))
        return clear();
    LeadWayRefuse(wait, bot->GetMapId(), tank, self, nowMs);
    StopLeadWayWalk(ai);
    return true;
}

bool ai::FollowShutDoorWaitOf(Player* bot, TortoiseBots::DoorWatch::NearDoor* spot)
{
    if (TortoiseBots::run::tuning::FollowShutDoorWaitSec() <= 0)
        return false;
    if (!bot || !bot->IsInWorld())
        return false;
    PlayerbotAI* const ai = PlayerbotAIStorage::Instance().GetAI(bot);
    LastMovement* const memory = FollowDoorMemoryOf(ai);
    return memory && !FollowDoorWait::RoundPending(memory->followShutDoor) &&
        FollowDoorWait::Waiting(memory->followShutDoor.state, bot->GetName(), nullptr, spot);
}

bool ai::FollowShutDoorShutOutOf(Player* bot, TortoiseBots::DoorWatch::NearDoor* spot)
{
    std::int32_t const sec = TortoiseBots::run::tuning::FollowShutDoorWaitSec();
    if (sec <= 0)
        return false;
    if (!bot || !bot->IsInWorld())
        return false;
    LastMovement* const memory = FollowDoorMemoryOf(PlayerbotAIStorage::Instance().GetAI(bot));
    if (!memory)
        return false;
    Player* const lead = ObjectAccessor::FindPlayer(TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot));
    FollowDoorWorld world{bot, *memory, lead, nullptr};
    return FollowDoorWait::ShutOutOfGate(memory->followShutDoor, FollowDoorGateOf(bot, sec), bot->GetName(),
        TortoiseBots::run::tuning::OwnStepsShutDoorsOn(), WorldTimer::getMSTime(), world, spot);
}

bool ai::FollowShutDoorReadsOpen(Player* bot, std::uint32_t entry, float x, float y, float z)
{
    if (!bot || !bot->IsInWorld())
        return false;
    std::vector<DoorWatch::NearDoor> const* const gates = TortoiseBots::BotCommands::RunNearGates(bot);
    if (!gates)
        return false;
    for (DoorWatch::NearDoor const& spot : *gates)
    {
        // The same object: its entry at its own place (several doors of a map may share an entry).
        if (spot.entry != entry || spot.map != bot->GetMapId() || spot.instance != bot->GetInstanceId() ||
            FollowDoorWait::Yd({x, y, z}, {spot.x, spot.y, spot.z}) > 1.0f)
            continue;
        GameObject* const go = FollowDoorObject(bot, spot);
        return go && !FollowDoorShut(go);
    }
    return false;
}

ai::FollowShutDoorWalkScope::FollowShutDoorWalkScope(PlayerbotAI* ai, Player* bot) : ai(ai), bot(bot)
{
    on = ai && bot && bot->movespline && TortoiseBots::run::tuning::FollowShutDoorWaitSec() > 0;
    before = on && bot->movespline->Initialized() ? bot->movespline->GetId() : 0;
}

ai::FollowShutDoorWalkScope::~FollowShutDoorWalkScope()
{
    if (!on || !bot->movespline || !bot->movespline->Initialized() || bot->movespline->GetId() == before ||
        !bot->GetMotionMaster() || bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != POINT_MOTION_TYPE)
        return;
    if (LastMovement* const memory = FollowDoorMemoryOf(ai))
        memory->followShutDoor.pointSplineId = bot->movespline->GetId();
}

std::vector<std::string> ai::FollowShutDoorEndRun(Player* bot)
{
    std::vector<std::string> out;
    if (!bot)
        return out;
    LastMovement* const memory = FollowDoorMemoryOf(PlayerbotAIStorage::Instance().GetAI(bot));
    if (!memory)
        return out;
    memory->runDoorAction = "move";
    memory->ownStepDoorAsk = {};
    memory->ownStepDoorLog.clear();
    if (!bot->IsInWorld())
    {
        memory->followShutDoor = {};
        return out;
    }
    if (memory->followShutDoor.roundSplineId)
        out.push_back(FollowDoorRoundNote(bot, memory->followShutDoor, "run ended"));
    std::vector<FollowDoorWait::Ending> ended;
    FollowDoorWait::EndAll(memory->followShutDoor, bot->GetName(), FollowDoorWait::Why::RunEnded,
        WorldTimer::getMSTime(), ended);
    for (FollowDoorWait::Ending const& e : ended)
        out.push_back(FollowDoorWait::EventText(bot->GetName(), e.door, e.waitedMs, e.why));
    return out;
}

ai::StandLeashChase ai::StandLeashFriendlyChase(PlayerbotAI* ai, Player* bot, Unit* target, float& x, float& y, float& z)
{
    if (!target || !StandLeashHoldsMember(ai, bot))
        return StandLeashChase::Free;
    StandLeashMoveVerdict const v = StandLeashJudgeDestination(ai, bot, StandLeashSource::SupportWalk, target->GetPositionX(),
        target->GetPositionY(), target->GetPositionZ());
    if (v.move == StandLeashMove::Hold)
        return StandLeashChase::Held;
    // A chase generator follows its patient wherever the patient goes: under the leash the support walk is a point move to where the
    // patient is (or to the edge toward it), judged and routed like every other.
    x = v.move == StandLeashMove::ToEdge ? v.x : target->GetPositionX();
    y = v.move == StandLeashMove::ToEdge ? v.y : target->GetPositionY();
    z = v.move == StandLeashMove::ToEdge ? v.z : target->GetPositionZ();
    return StandLeashChase::Point;
}

// The party's pull window is not released by its own clock while the leash's window phase runs (the pack is still on its way).
bool ai::StandLeashKeepsJoinDelayFor(PlayerbotAI* ai, Player* bot)
{
    StandPullLeash leash;
    bool tankFighting = false, isLead = false;
    if (!ai || !ai->HasPullWindow() || !StandLeashRead(ai, bot, leash, tankFighting, isLead))
        return false;
    return StandLeashKeepsJoinDelay(leash, tankFighting, isLead);
}

// A pet command: the unit the pet would walk to (or the target of its attack command).
bool ai::StandLeashPetHeld(PlayerbotAI* ai, Player* bot, Unit* target)
{
    if (!target)
        return false;
    StandPullLeash leash;
    StandLeashMoveFacts f;
    if (!StandLeashFacts(ai, bot, StandLeashSource::PetCommand, leash, f, target->GetGUID()))
        return false;
    f.dx = target->GetPositionX();
    f.dy = target->GetPositionY();
    f.dz = target->GetPositionZ();
    return StandLeashJudgeMove(leash, f).move == StandLeashMove::Hold;
}

// The mage's Blink: a fixed jump of `jumpYd` along `heading`; not cast where it lands past the stand's edge.
bool ai::StandLeashBlinkHeld(PlayerbotAI* ai, Player* bot, float heading, float jumpYd)
{
    StandPullLeash leash;
    StandLeashMoveFacts f;
    if (!StandLeashFacts(ai, bot, StandLeashSource::Blink, leash, f))
        return false;
    f.dx = f.bx + std::cos(heading) * jumpYd;
    f.dy = f.by + std::sin(heading) * jumpYd;
    f.dz = f.bz;
    return StandLeashJudgeMove(leash, f).move == StandLeashMove::Hold;
}

// The mage's Blink in a dungeon run: not cast where its ground-height landing lies inside an idle pack's waking range. The key is
// read on use so a conf reload counts, and only a bot in a run is checked at all.
bool ai::BlinkIdleGuardHeld(PlayerbotAI* ai, Player* bot, float heading, float jumpYd)
{
    if (!ai || !bot || !bot->IsInWorld() || !bot->GetMap())
        return false;
    if (!tbhost::livekeys::Get().blinkIdleGuard)
        return false;
    if (!TortoiseBots::BotCommands::IsInRunningDungeonRun(bot))
        return false;
    std::vector<ai::StandPullIdlePack> packs;
    if (!StandLeashIdlePacksOf(ai, bot, packs))
        return false;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    ai::BlinkIdleLandingPoint(bot->GetPositionX(), bot->GetPositionY(), heading, jumpYd, bot->GetPositionZ(), x, y, z);
    WorldPosition const landing(bot->GetMapId(), x, y, bot->GetPositionZ());
    float const groundZ = landing.isValid() ? landing.GetHeight() : INVALID_HEIGHT;
    if (groundZ <= INVALID_HEIGHT)
        return true; // no floor to judge the landing by: stay on the ground
    z = groundZ;
    return !ai::BlinkIdleLandingClear(x, y, z, packs.empty() ? nullptr : packs.data(), packs.size());
}

// TortoiseBots.Run.BlinkMindsLanding (BlinkLandingPolicy.h): a bot-led dungeon run that is no raid, the key (read at config
// load), and a mage that is no real player's bot.
bool ai::BlinkLandingRuleOn(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot || !bot->IsInWorld() || !bot->GetMap())
        return false;
    bool const botLed = TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed;
    if (!botLed || !TortoiseBots::run::tuning::BlinkMindsLandingOn())
        return false;
    Map* const map = bot->GetMap();
    return ai::BlinkLandingRuleApplies(true, map->IsDungeon(), map->IsRaid(), botLed, ai->HasRealPlayerMaster());
}

// Where the Blink would put the mage for each heading, judged by what her walks are refused for: the ledge row's line, the
// idle packs of the walk's read, the shut doors, and a floor near her own height. The landing is the core's own
// (Spell::SelectImplicitCasterDestTargets): the spell's radius, stopped by walls.
bool ai::BlinkLandingPickHeading(PlayerbotAI* ai, Player* bot, uint32 spellId, float facing, char const* action, float& heading)
{
    SpellInfo const* const info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    float radius = 0.0f;
    if (info)
        for (SpellEffectInfo const& effect : info->GetEffects())
            if (effect.Effect == SPELL_EFFECT_LEAP)
            {
                SpellTargetIndex const index = effect.TargetB.GetTarget() == TARGET_DEST_CASTER_FRONT_LEAP
                    ? SpellTargetIndex::TargetB : SpellTargetIndex::TargetA;
                radius = effect.CalcRadius(bot, index).Max;
                break;
            }
    if (radius <= 0.0f)
        radius = ai::kBlinkIdleJumpYd;

    std::vector<ai::StandPullIdlePack> packs;
    ai::CollisionIdlePacksRead(ai, bot, packs);
    ai::LedgeHold ledge;
    bool const onLedgeRow = TortoiseBots::run::LedgeHoldRowOfMember(bot, ledge) &&
        !ai::LedgeHoldMemberInPit(ledge, bot->GetPositionZ());
    bool const desperate = ai::BlinkLandingDesperate(
        bot->HasAuraType(SPELL_AURA_MOD_ROOT) || bot->HasAuraType(SPELL_AURA_MOD_STUN), bot->GetHealthPct());

    auto allowed = [&](float candidate) -> bool
    {
        if (StandLeashBlinkHeld(ai, bot, candidate, radius))
            return false;
        Position land = bot->GetPosition();
        float const turn = candidate - bot->GetOrientation();
        if (info && info->HasAttribute(SPELL_ATTR9_FORCE_DEST_LOCATION))
            bot->MovePosition(land, radius, turn);
        else
            bot->MovePositionToFirstCollision(land, radius, turn);
        float const x = land.GetPositionX(), y = land.GetPositionY(), z = land.GetPositionZ();
        ai::BlinkLandingFacts facts;
        facts.beyondLedge = onLedgeRow && ai::LedgeHoldBeyond(ledge, x, y);
        facts.wakesPack = ai::BlinkLandingWakesPack(x, y, z, packs.data(), packs.size());
        if (!desperate && !facts.beyondLedge && !facts.wakesPack)
        {
            float const floorZ = GetHeightCompat(bot->GetMap(), x, y, z);
            facts.noFloor = ai::BlinkLandingNoFloor(floorZ > INVALID_HEIGHT, bot->GetPositionZ(), floorZ);
            std::vector<WorldPosition> const way{ WorldPosition(bot), WorldPosition(bot->GetMapId(), x, y, z) };
            facts.behindDoor = ai::OwnStepShutDoorVetoed(ai, bot, way, action, false) ||
                ai::SideRoomRouteRefused(ai, bot, { G3D::Vector3(x, y, z) });
        }
        return ai::BlinkLandingAllowed(facts, desperate);
    };
    // A stunned mage cannot turn: only the way she stands is asked.
    return ai::BlinkLandingPick(facing, !bot->HasUnitState(UNIT_STATE_STUNNED), allowed, heading);
}

// The guarded route object: the spline a guarded move launched is the route that was checked, and it is dispatched unchanged. Its id is
// remembered here (MovementAction's dispatch and the swim hand-off, after their launch).
void ai::StandLeashRouteRemember(Player* bot, StandLeashSource source)
{
    if (!bot)
        return;
    uint64 const key = TortoiseBots::guid::Key(bot->GetGUID());
    StandLeashExemptMoves().erase(key); // a guarded record replaces any exempt movement it follows
    auto& routes = StandLeashRoutes();
    if (routes.size() > 4096)
        routes.clear(); // the leash tables' own rule: a table grown by bots that left is dropped whole
    StandLeashRouteRecord& record = routes[key];
    record.splineId = bot->movespline->GetId();
    record.source = source;
    // Codex r18: remembering a launch is not inspecting it. The exact-route callers (MovementActions: dispatched unchanged after their own
    // check) are covered by that check; the host walk-backs inspect the launched spline in StandLeashWalkBackRemember before the clock
    // starts. A record nobody inspected is due at once.
    record.checkedMs = WorldTimer::getMSTime() - kStandLeashRouteRecheckMs;
}

void ai::StandLeashRouteExempt(Player* bot)
{
    if (!bot)
        return;
    uint64 const key = TortoiseBots::guid::Key(bot->GetGUID());
    // Exempting a movement (a player's order, a hazard step-out) supersedes the guarded record of the movement it replaces, so the
    // record branch cannot judge the escape as an ordinary replacement.
    StandLeashRoutes().erase(key);
    auto& exempt = StandLeashExemptMoves();
    if (exempt.size() > 4096)
        exempt.clear();
    StandLeashExemptMove move;
    if (MovementGenerator* const generator = bot->GetMotionMaster() ? bot->GetMotionMaster()->GetCurrentMovementGenerator() : nullptr)
    {
        if (generator->GetMovementGeneratorType() == POINT_MOTION_TYPE && !bot->HasUnitState(UNIT_STATE_CHARGING))
            move.generator = generator;
    }
    if (bot->movespline && !bot->movespline->Finalized())
        move.splineId = bot->movespline->GetId();
    if (move.generator || move.splineId)
        exempt[key] = move;
    else
        exempt.erase(key);
}

void ai::StandLeashRouteExemptEnd(Player* bot)
{
    if (bot)
        StandLeashExemptMoves().erase(TortoiseBots::guid::Key(bot->GetGUID()));
}

void ai::StandLeashRouteForget(Player* bot)
{
    if (!bot)
        return;
    StandLeashRoutes().erase(TortoiseBots::guid::Key(bot->GetGUID()));
    StandLeashRouteExempt(bot);
}

bool ai::SightCastSees(Player* bot, Unit* target)
{
    return bot && target && bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS) &&
        target->IsWithinLOSInMap(bot, LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::M2);
}

bool ai::RunHealerReachHeld(PlayerbotAI* ai, Player* bot, Unit* target)
{
    bool const hostile = target && !sServerFacade.IsFriendlyTo(bot, target);
    Map const* const map = bot->GetMap();
    bool const runHealer = hostile && map && (map->IsDungeon() || map->IsRaid()) &&
        !TortoiseBots::BotCommands::BotLedRunLead(bot).IsEmpty() && PlayerbotAI::IsHeal(bot) &&
        TortoiseBots::BotCommands::BoundRunPlanMap(bot) == bot->GetMapId();
    bool const separated = runHealer && (NoGroupMemberNear(bot) || SideRoomCutOff(ai, bot));
    return TortoiseBots::DungeonRun::HealerReachHeld(runHealer, hostile, separated);
}

ai::SightWalkFence ai::SightWalkFenceOf(PlayerbotAI* ai, Player* bot, bool ledgeWalk)
{
    SightWalkFence fence;
    LedgeHold ledge;
    // Ordinary sight walks stay at stand pulls that fight behind a corner.
    fence.closed = ai->HasStrategy("stay", BotState::BOT_STATE_COMBAT) || TortoiseBots::run::SightPullOfMember(bot) ||
        (!ledgeWalk && (TortoiseBots::run::LedgeHoldRowOfMember(bot, ledge) ||
            (TortoiseBots::run::RowFlagsOfMember(bot) & kPlanFlagStandPull) != 0));
    if (!fence.closed)
        fence.point = TortoiseBots::run::TankFightAnchorOfMember(bot, fence.pointX, fence.pointY, fence.pointZ);
    return fence;
}

bool ai::LedgeSightWalkWanted(PlayerbotAI* ai, Player* bot, Unit* target, LedgeHold& ledge)
{
    if (!TortoiseBots::run::tuning::LedgeHoldOn() || !target || !target->IsAlive() || !bot->IsAlive() ||
        !bot->IsInCombat() || !target->IsInCombat() || bot->IsNonMeleeSpellCast(false, true, true) ||
        !LedgeHoldReachBlocked(ai, bot, target, nullptr, &ledge) || !bot->IsValidAttackTarget(target) ||
        PlayerbotAI::IsTank(bot) || (!PlayerbotAI::IsHeal(bot) && !ai->IsRanged(bot)))
        return false;
    float maxRange = ai->GetRange("spell"), minRange = 0.0f;
    if (bot->GetClass() == CLASS_HUNTER)
    {
        if (!ai->HasStrategy("ranged", BotState::BOT_STATE_COMBAT) || !ai->GetSpellRange("auto shot", &maxRange, &minRange))
            return false;
    }
    float const distance = tbhost::Distance(bot, target,
        ai->IsRanged(bot) ? SizeFactor::CombatReach : SizeFactor::CombatReachWithMelee);
    return !RangedSightInRange(distance, minRange, maxRange) || !SightCastSees(bot, target);
}

// Called every engine tick (TbOrders.cpp). TortoiseBots.Run.RangedWalkForSight: in a bot-led dungeon run a ranged damage
// dealer whose target is in range but out of sight for more than two seconds walks until he sees it ("reach spell" is
// useless then: the target is in range).
void ai::RangedSightSupervise(PlayerbotAI* ai, Player* bot)
{
    if (!TortoiseBots::run::tuning::LedgeHoldOn() && !TortoiseBots::run::tuning::RangedWalkForSightOn())
        return;
    Map* const map = bot->GetMap();
    if (!map || !map->IsDungeon())
        return;

    LastMovement& lm = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    if (!bot->IsAlive() || TortoiseBots::BotCommands::BotLedRunLead(bot).IsEmpty())
    {
        lm.ledgeSightClock = {};
        return;
    }
    Unit* const target = ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    uint32 const nowMs = WorldTimer::getMSTime();
    uint64 const key = target ? GuidKeyCompat(target->GetGUID()) : 0;
    LedgeHold ledge;
    bool const ledgeWalk = LedgeSightWalkWanted(ai, bot, target, ledge) &&
        !ai->HasStrategy("stay", BotState::BOT_STATE_COMBAT) && !TortoiseBots::run::SightPullOfMember(bot);
    if (RangedSightDue(lm.ledgeSightClock, key, ledgeWalk, nowMs, kLedgeSightWaitMs))
    {
        if (Engine* const engine = ai->GetEngineByState(BotState::BOT_STATE_COMBAT))
            engine->QueueAction("ranged sight walk", ACTION_MOVE + 1.0f, Event("ledge sight", std::to_string(key)));
    }
    if (!TortoiseBots::run::tuning::RangedWalkForSightOn())
        return;

    RangedSightFacts f;
    f.botLedRun = true;
    f.rangedDps = !PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot, true) && ai->IsRanged(bot) &&
        (bot->GetClass() != CLASS_HUNTER || ai->HasStrategy("ranged", BotState::BOT_STATE_COMBAT));
    if (!f.rangedDps)
        return;

    f.fighting = target && target->IsAlive() && bot->IsInCombat() && target->IsInCombat() &&
        sServerFacade.IsHostileTo(bot, target);
    if (f.fighting)
    {
        f.inRange = bot->GetDistance(target) <= RangedSightRange(ai, bot);
        f.inSight = !f.inRange || SightCastSees(bot, target);
    }
    if (f.fighting && f.inRange && !f.inSight)
        f.heldByPull = SightWalkFenceOf(ai, bot).closed;

    if (!RangedSightDue(lm.sightClock, key, RangedSightWanted(f), nowMs))
        return;
    // Queued, not run here: the engine's multipliers still hold it (a freeze, a listed cast's blast). Bound to this
    // target's guid: when it runs it is checked against the target it was queued for, the key and the wait time again.
    if (Engine* const engine = ai->GetEngineByState(BotState::BOT_STATE_COMBAT))
        engine->QueueAction("ranged sight walk", ACTION_MOVE + 1.0f, Event("ranged sight", std::to_string(key)));
}

// Called every engine tick (TbOrders.cpp). The reach trigger goes quiet once the target is in sight and range, a cast
// bar is refused while walking and the engine sleeps through the walk, so the bot would walk on to the booked end: with
// the chase fallback, to the target itself. The stop rule is the reach's own isUseful one, so no new walk follows it.
void ai::RangedReachWalkSupervise(PlayerbotAI* ai, Player* bot)
{
    LastMovement& lm = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    if (!lm.reachWalkSplineId)
        return;
    Unit* const target = ai->GetUnit(lm.reachWalkTarget);
    bool const hostile = lm.reachWalkHostile;
    bool const urgent = lm.reachWalkSight && !hostile && lm.reachWalkHealPick == LastMovement::HealPick::Urgent;
    // A healer's walk into sight may be to a dead friend (resurrect); it ends on sight, in a run too.
    if ((!target && !urgent) || (!lm.reachWalkSight && !target->IsAlive()) || bot->movespline->Finalized() ||
        bot->movespline->GetId() != lm.reachWalkSplineId)
    {
        lm.reachWalkSplineId = 0;
        return;
    }
    if (lm.reachWalkSight)
    {
        float const left = bot->GetExactDist(lm.reachWalkEndX, lm.reachWalkEndY, lm.reachWalkEndZ);
        Unit* const pick = hostile ? ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() :
            lm.reachWalkHealPick == LastMovement::HealPick::Triage ?
                ai->GetAiObjectContext()->GetValue<Unit*>("party member to heal")->Get() : target;
        bool const needs = urgent ? target && HealSightTarget(ai, bot, true, target) :
            hostile ? target->IsAlive() : !target->IsAlive() || target->GetHealthPct() < sPlayerbotAIConfig.almostFullHealth;
        // The sight ray only with more than the last step left.
        bool const inView = target && !(hostile && lm.reachWalkLedge) && HealSightWalkStops(true, left) &&
            bot->GetDistance(target) <= lm.reachWalkRange &&
            (hostile ? SightCastSees(bot, target) : bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS));
        if (HealSightWalkEnds(!urgent && pick != target, needs, inView, left))
        {
            lm.reachWalkSplineId = 0;
            ai->StopMoving();
            ai->ClearActionClock();
        }
        return;
    }
    float shotMax = 0.0f, shotMin = 0.0f;
    if (bot->GetClass() == CLASS_HUNTER)
        ai->GetSpellRange("auto shot", &shotMax, &shotMin);
    float const dist = bot->GetDistance(target);
    if (lm.reachWalkOwnSide)
    {
        bool const belowMinRange = bot->IsHostileTo(target) && dist < shotMin;
        bool const inBand = !belowMinRange && RangedApproachInPosition(dist, lm.reachWalkRange, true);
        bool const inRange = inBand && ReachTargetInRange(ai, bot, target, lm.reachWalkSpell, lm.reachWalkRange);
        bool const inSight = inRange && bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
        if (OwnSideReachStepFor(true, inSight, inRange, belowMinRange) != OwnSideReachStep::Stop ||
            ExitLatchBlocks(ai, bot) || TortoiseBots::bg::BgObjectiveWalkHolds(bot))
            return;
    }
    else
    {
        bool const inRun = TortoiseBots::run::BotInLiveRun(bot);
        // The sight ray only once everything else says stop.
        bool const inReach = RangedReachWalkStops(dist, lm.reachWalkRange, shotMin, true, inRun);
        if (!RangedReachWalkStops(dist, lm.reachWalkRange, shotMin,
                inReach && bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS), inRun))
            return;
    }
    lm.reachWalkSplineId = 0;
    ai->StopMoving();
    ai->ClearActionClock();
}

// Called every engine tick for every member (TbOrders.cpp). A different spline under a guarded one (the point generator's re-path after a
// speed change or a root, a later move that did not ask) is read like the route it replaced: the idle-pack guard over what it will walk;
// a spline that fails it is stopped (#1116 f2 is the same idea for the keep-out rings). A finished spline, or a leash that no longer
// holds the member, ends the record.
void ai::StandLeashRouteSupervise(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot)
        return;
    // The core chase and follow re-plan their own route after they start, so no start-time check covers them: while the leash holds the
    // member (an idle pack near the line to the target; a follow also when its target would take it past the stand's edge), a running
    // chase or follow generator (whoever started it) ends here, on every engine tick; only that generator ends.
    MotionMaster& chaseMm = *bot->GetMotionMaster();
    auto const generator = chaseMm.GetCurrentMovementGeneratorType();
    if ((generator == CHASE_MOTION_TYPE || generator == FOLLOW_MOTION_TYPE) && bot->GetMap() && bot->GetMap()->IsDungeon() &&
        StandLeashHoldsMember(ai, bot)) // a stand pull is a dungeon's: the one run-table read comes only for a chasing or following bot
    {
        Unit* const generated = sServerFacade.GetChaseTarget(bot);
        // Player control first: the core chase of the bot's current player-issued attack target is the player's, not the leash's.
        // Erase the guarded point-move record it replaced; the record half must not judge that chase either.
        if (generator == CHASE_MOTION_TYPE && generated && StandPullPlayerOrdered(ai, generated))
        {
            StandLeashRouteForget(bot);
            return;
        }
        bool held = false;
        if (generator == FOLLOW_MOTION_TYPE && generated && generated->IsInWorld() && generated->GetMapId() == bot->GetMapId())
        {
            // r21: the follow walks to its formation slot, not to the followed unit, so the edge rule asks where the launched spline
            // ends (the slot the generator chose, re-read after every re-plan); the target's own position let a leader inside the stand
            // pass its follower a slot past the edge. A finished spline has no end to judge: the target's position answers then, as before.
            float endX = 0.0f, endY = 0.0f, endZ = 0.0f;
            bool const hasEnd = StandLeashSplineEnd(bot, endX, endY, endZ);
            held = StandLeashJudgeDestination(ai, bot, StandLeashSource::Follow, hasEnd ? endX : generated->GetPositionX(),
                hasEnd ? endY : generated->GetPositionY(), hasEnd ? endZ : generated->GetPositionZ()).move != StandLeashMove::Allow;
        }
        if (!held)
        {
            // The route read walks the navmesh: a spline the member did not have last time is read at once (a re-plan is a route no
            // read has judged yet), an unchanged one once per kStandLeashChaseReadMs per member, not every tick.
            struct ChaseRead
            {
                uint32 splineId = 0;
                uint32 readMs = 0;
            };
            static thread_local std::unordered_map<uint64, ChaseRead> chaseReads;
            uint32 const nowMs = WorldTimer::getMSTime();
            ChaseRead& read = chaseReads[TortoiseBots::guid::Key(bot->GetGUID())];
            uint32 const splineId = bot->movespline->GetId();
            if (read.splineId != splineId || nowMs - read.readMs >= kStandLeashChaseReadMs)
            {
                read.splineId = splineId;
                read.readMs = nowMs;
                // Codex r19: the route the generator walks is the spline it launched (a follow walks to its formation slot, a chase
                // to its offset, and each re-plan launches a new one), never a path query to the target's own position.
                held = StandLeashLaunchedSplineHeld(ai, bot,
                    generator == FOLLOW_MOTION_TYPE ? StandLeashSource::Follow : StandLeashSource::HostileReach);
            }
            if (chaseReads.size() > 4096)
                chaseReads.clear();
        }
        if (held)
        {
            RememberPlayerGroundWalk(ai);
            chaseMm.Clear();
            chaseMm.Clear(MOTION_SLOT_DEFAULT);
            chaseMm.MoveIdle();
            bot->StopMoving();
            RestorePlayerGroundWalk(ai);
            if (generator == CHASE_MOTION_TYPE)
                NoteGroundReachRefused(ai, generated);
            // A follow or chase the bot re-issues every tick is ended (and would log) every tick: one line per member per 5 s, the
            // stand-chase veto's own cadence.
            static thread_local std::unordered_map<uint64, uint32> endsLogMs;
            uint32 const logNow = WorldTimer::getMSTime();
            uint64 const botKey = TortoiseBots::guid::Key(bot->GetGUID());
            auto const logged = endsLogMs.find(botKey);
            if (logged == endsLogMs.end() || logNow - logged->second >= 5000)
            {
                if (endsLogMs.size() > 4096)
                    endsLogMs.clear();
                endsLogMs[botKey] = logNow;
                sLog.outString("TortoiseBots: a core %s of %s ends during the stand pull",
                    generator == CHASE_MOTION_TYPE ? "chase" : "follow", bot->GetName().c_str());
            }
        }
    }
    auto& routes = StandLeashRoutes();
    uint64 const botKey = TortoiseBots::guid::Key(bot->GetGUID());
    auto const it = routes.find(botKey);
    uint32 const current = bot->movespline->GetId();
    MovementGenerator* const currentGenerator = bot->GetMotionMaster()->GetCurrentMovementGenerator();
    bool const moveAlive = currentGenerator && currentGenerator->GetMovementGeneratorType() == POINT_MOTION_TYPE;
    bool const charging = bot->HasUnitState(UNIT_STATE_CHARGING);
    if (it == routes.end())
    {
        // Retire an exemption the moment its movement is gone or replaced (also so a reused generator address cannot inherit it).
        auto& exempt = StandLeashExemptMoves();
        auto const ignored = exempt.find(botKey);
        bool const sameGenerator = ignored != exempt.end() && ignored->second.generator &&
            ignored->second.generator == currentGenerator;
        bool const sameSpline = ignored != exempt.end() && ignored->second.splineId == current;
        bool const exemptOwns = ignored != exempt.end() &&
            StandLeashExemptMoveStillOwns(ignored->second.generator != nullptr, sameGenerator, ignored->second.splineId != 0,
                sameSpline, moveAlive);
        if (!exemptOwns && ignored != exempt.end())
            exempt.erase(ignored);
        // TortoiseBots.Run.LeashLivePath: a point move launched before the leash held the member has no route record. Read its live
        // spline before it walks on, record it only when its remaining route and destination pass the same guard, and stop one that fails.
        if (!moveAlive || bot->movespline->Finalized())
            return;
        bool const livePath = tbhost::livekeys::Get().leashLivePath;
        if (!livePath)
            return;
        if (exemptOwns)
        {
            ignored->second.splineId = current; // the same generator's new spline (initialization, re-path) stays exempt
            return;
        }
        StandPullLeash liveLeash;
        bool liveTankFighting = false, liveIsLead = false;
        StandLeashPhase livePhase = StandLeashPhase::Off;
        if (StandLeashRead(ai, bot, liveLeash, liveTankFighting, liveIsLead))
        {
            if (liveIsLead && liveLeash.awayPull)
                livePhase = StandLeashPhase::Window;
            else if (!liveIsLead)
                livePhase = StandLeashPhaseOf(liveLeash, liveTankFighting);
        }
        if (!StandLeashLivePointPathRead(livePhase, livePath, moveAlive, bot->movespline->Finalized(), charging))
            return;
        std::vector<WorldPosition> liveRoute;
        liveRoute.emplace_back(bot);
        auto const& liveSpline = bot->movespline->_Spline();
        for (int32 i = std::max(0, bot->movespline->_currentSplineIdx()) + 1; i <= liveSpline.last() && i < liveSpline.getPointCount(); ++i)
        {
            G3D::Vector3 const& p = liveSpline.getPoint(i);
            liveRoute.emplace_back(bot->GetMapId(), p.x, p.y, p.z);
        }
        float endX = 0.0f, endY = 0.0f, endZ = 0.0f;
        bool const hasEnd = StandLeashSplineEnd(bot, endX, endY, endZ);
        bool const destHeld = hasEnd &&
            StandLeashJudgeDestination(ai, bot, StandLeashSource::PointMove, endX, endY, endZ).move != StandLeashMove::Allow;
        if (!destHeld && (liveRoute.size() < 2 || !StandLeashRouteVetoed(ai, bot, StandLeashSource::PointMove, liveRoute)))
        {
            StandLeashRouteRecord record;
            record.splineId = current;
            record.source = StandLeashSource::PointMove;
            record.checkedMs = WorldTimer::getMSTime();
            routes[botKey] = record;
            return;
        }
        Unit* const target = GroundReachSplineTarget(ai, current);
        RememberPlayerGroundWalk(ai);
        MotionMaster& mm = *bot->GetMotionMaster();
        mm.Clear();
        mm.Clear(MOTION_SLOT_DEFAULT);
        mm.MoveIdle();
        bot->StopMoving();
        RestorePlayerGroundWalk(ai);
        NoteGroundReachRefused(ai, target);
        sLog.outString("TortoiseBots: a point walk of %s already under way crosses an idle pack or stands past the leash during the stand pull: the walk is stopped",
            bot->GetName().c_str());
        return;
    }
    StandPullLeash leash;
    bool tankFighting = false, isLead = false;
    StandLeashPhase phase = StandLeashPhase::Off;
    if (StandLeashRead(ai, bot, leash, tankFighting, isLead))
    {
        if (isLead && leash.awayPull)
            phase = StandLeashPhase::Window;
        else if (!isLead)
            phase = StandLeashPhaseOf(leash, tankFighting);
    }
    switch (StandLeashRouteRecheck(phase, bot->movespline->Finalized(), current == it->second.splineId, it->second.source, moveAlive))
    {
        case StandLeashRouteCheck::Forget:
        {
            bool const exemptHazard = it->second.source == StandLeashSource::Hazard && current == it->second.splineId &&
                !bot->movespline->Finalized();
            routes.erase(it);
            if (exemptHazard)
                StandLeashRouteExempt(bot);
            return;
        }
        case StandLeashRouteCheck::Keep:
            // dmn-r11 (Codex r11 high 2): the same spline is read again against the live idle packs on a bounded cadence: a patrol that
            // walks into a later segment after the launch is no route the launch approved.
            if (bot->movespline->Finalized() || WorldTimer::getMSTime() - it->second.checkedMs < kStandLeashRouteRecheckMs)
                return; // a paused move (rooted, casting: the generator resumes with a new spline) has no route to read until it does
            break; // the clock is restarted below, only once the route has passed
        case StandLeashRouteCheck::Judge:
            break;
    }
    // The replacement's route: the member, then what is left of the spline (the core's own first vertex is the member's position).
    std::vector<WorldPosition> route;
    route.emplace_back(bot);
    auto const& spline = bot->movespline->_Spline();
    for (int32 i = std::max(0, bot->movespline->_currentSplineIdx()) + 1; i <= spline.last() && i < spline.getPointCount(); ++i)
    {
        G3D::Vector3 const& p = spline.getPoint(i);
        route.emplace_back(bot->GetMapId(), p.x, p.y, p.z);
    }
    if (route.size() < 2 || !StandLeashRouteVetoed(ai, bot, StandLeashSource::PointMove, route))
    {
        it->second.splineId = current; // it passes the same guard: it is the guarded route now
        it->second.checkedMs = WorldTimer::getMSTime();
        return;
    }
    Unit* const target = GroundReachSplineTarget(ai, current);
    RememberPlayerGroundWalk(ai);
    MotionMaster& mm = *bot->GetMotionMaster();
    mm.Clear();
    mm.Clear(MOTION_SLOT_DEFAULT);
    mm.MoveIdle();
    bot->StopMoving();
    RestorePlayerGroundWalk(ai);
    NoteGroundReachRefused(ai, target);
    routes.erase(it);
    sLog.outString("TortoiseBots: a replaced route of %s's walk crosses an idle pack during the stand pull: the walk is stopped",
        bot->GetName().c_str());
}

// ---- #1049: the fight tether (FightTetherPolicy.h) -------------------------------------------------------------------------------

namespace
{
constexpr uint32 kFightTetherReadMs = 250;   // the run's read (and a healer's sight ray) is shared this long by one bot's asks

struct FightTetherRead
{
    uint32 ms = 0;
    bool on = false;
    ai::FightTether tether;
    bool seesTank = true;
};

// The tether and the member's facts for this bot, read live; false when the bot is not tethered (no bot-only running run, the tank, a
// dead bot, not in a dungeon, the key off, or no fight now).
bool ReadFightTether(PlayerbotAI* ai, Player* bot, ai::FightTether& tether, ai::FightTetherMember& m)
{
    if (!ai || !bot || !bot->IsAlive() || !bot->IsInWorld() || sPlayerbotAIConfig.dungeonRunFightTetherYd <= 0.0f)
        return false;
    Map* const map = bot->GetMap();
    if (!map || !map->IsDungeon() || PlayerbotAI::IsTank(bot, true))
        return false;
    bool const healer = PlayerbotAI::IsHeal(bot, true);
    // The bots of a map are updated by that map's thread: one table per thread.
    thread_local std::unordered_map<uint64, FightTetherRead> cache;
    uint64 const key = TortoiseBots::guid::Key(bot->GetGUID());
    uint32 const now = WorldTimer::getMSTime();
    FightTetherRead& read = cache[key];
    if (!read.ms || now - read.ms >= kFightTetherReadMs)
    {
        if (cache.size() > 4096)
        {
            cache.clear();
            return false;
        }
        read.ms = now ? now : 1;
        read.on = TortoiseBots::run::FightTetherOfMember(bot, read.tether);
        if (read.on)
            read.tether.sideRoomReturn = SideRoomFight(bot) && !SideRoomCutOff(ai, bot);
        read.seesTank = true;
        if (read.on && healer && read.tether.tankAlive)
            read.seesTank = PointSeesPoint(bot, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                read.tether.tx, read.tether.ty, read.tether.tz);
    }
    if (!read.on)
        return false;
    tether = read.tether;
    m = ai::FightTetherMember();
    m.role = healer ? ai::FightTetherRole::Healer : (ai->IsRanged(bot) ? ai::FightTetherRole::Ranged : ai::FightTetherRole::Melee);
    m.x = bot->GetPositionX();
    m.y = bot->GetPositionY();
    m.z = bot->GetPositionZ();
    m.healRangeYd = ai->GetRange("spell");
    m.seesTank = read.seesTank;
    m.casting = bot->IsNonMeleeSpellCast(false, false, true);
    return true;
}

// Whether the unit the melee member chases runs from the fight (a melee member is tethered only then).
bool MemberTargetFleeing(PlayerbotAI* ai, Unit* target)
{
    if (target)
        return TortoiseBots::run::UnitIsFleeing(target);
    Unit* const current = ai->GetAiObjectContext() ? ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() : nullptr;
    return current && TortoiseBots::run::UnitIsFleeing(current);
}
}

namespace
{
// The walk back's bookkeeping per bot (one table per map thread): the policy's FightTetherWalkState, read and written by its
// functions here.
std::unordered_map<uint64, ai::FightTetherWalkState>& FightTetherWalkStateTable()
{
    thread_local std::unordered_map<uint64, ai::FightTetherWalkState> table;
    return table;
}

// The tether idle guard's running walk record: the guarded point generator's spline and the target hold its dispatch created,
// committed only once the launched spline has passed the guard.
struct FightTetherGuardRoute
{
    uint32 splineId = 0;
    uint32 checkedMs = 0;
    bool validated = false;     // the launched spline has been judged at least once
    uint64 pendingHoldKey = 0;  // the target of the walk, held after the launch passes
    uint32 pendingHoldMs = 0;
};

std::unordered_map<uint64, FightTetherGuardRoute>& FightTetherGuardRoutes()
{
    static thread_local std::unordered_map<uint64, FightTetherGuardRoute> routes;
    return routes;
}

// Whether the member shoots (or hits) the unit from where it stands: in reach and in sight.
bool ShootableFromHere(PlayerbotAI* ai, Player* bot, Unit* target, ai::FightTetherMember const& m, float reachYd)
{
    float const reach = reachYd > 0.0f ? reachYd :
        (m.role == ai::FightTetherRole::Melee ? sPlayerbotAIConfig.meleeDistance : ai->GetRange("spell"));
    return bot->GetDistance(target) <= reach && bot->IsWithinLOSInMap(target);
}
}

bool ai::FightTetherHoldsTarget(PlayerbotAI* ai, Player* bot, Unit* target, float reachYd)
{
    if (!target || !target->IsInWorld() || target->GetMapId() != bot->GetMapId())
        return false;
    FightTether tether;
    FightTetherMember m;
    if (!ReadFightTether(ai, bot, tether, m))
        return false;
    {
        auto& table = FightTetherWalkStateTable();
        auto const walked = table.find(TortoiseBots::guid::Key(bot->GetGUID()));
        // A unit the member was just walked back from stays out of its reach, unless it can shoot it where it stands (in range and in
        // sight): then it is no reason to move, and the unit it shares with the tank is its pick again. The sight ray is asked only for
        // the held unit: with no hold on it, nothing casts it.
        uint64 const targetKey = TortoiseBots::guid::Key(target->GetGUID());
        if (walked != table.end() && walked->second.holdOn && walked->second.targetKey == targetKey &&
            FightTetherTargetHeld(walked->second, targetKey, WorldTimer::getMSTime(),
                                  [&] { return ShootableFromHere(ai, bot, target, m, reachYd); }))
            return true;
    }
    if (m.role == FightTetherRole::Melee)
        m.targetFleeing = TortoiseBots::run::UnitIsFleeing(target);
    if (reachYd <= 0.0f)
        reachYd = m.role == FightTetherRole::Melee ? sPlayerbotAIConfig.meleeDistance : ai->GetRange("spell");
    if (FightTetherMayReach(tether, m, target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(), reachYd))
        return false;
    // Past what the bound's edge reaches: still no reason to hold a unit the member shoots from where it stands, inside the bound.
    return !(!FightTetherOutside(tether, m) && ShootableFromHere(ai, bot, target, m, reachYd));
}

void ai::FightTetherNoteRefusedReach(PlayerbotAI*, Player* bot, Unit* target)
{
    if (!bot || !target)
        return;
    auto& table = FightTetherWalkStateTable();
    if (table.size() > 4096)
        table.clear();
    FightTetherWalkState& walked = table[TortoiseBots::guid::Key(bot->GetGUID())];
    FightTetherHoldTarget(walked, TortoiseBots::guid::Key(target->GetGUID()), WorldTimer::getMSTime());
}

// TortoiseBots.Run.TetherHoldAfterChecks: the host calls this once the walk checks (party walk, walk-back veto, remember) pass, so a
// refused or unremembered walk holds no target. With the key off FightTetherSupervise already stamped the hold: nothing here.
// A guarded walk under TetherIdleGuard waits for its launched spline to pass (FightTetherIdleGuardSupervise commits the hold).
void ai::FightTetherHoldCurrentTarget(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot)
        return;
    FightTether tether;
    FightTetherMember m;
    if (!ReadFightTether(ai, bot, tether, m) || !FightTetherHoldAwaitsWalk(tether))
        return;
    Unit* const current = ai->GetAiObjectContext() ? ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() : nullptr;
    if (!current)
        return;
    uint64 const botKey = TortoiseBots::guid::Key(bot->GetGUID());
    uint64 const targetKey = TortoiseBots::guid::Key(current->GetGUID());
    uint32 const now = WorldTimer::getMSTime();
    auto& routes = FightTetherGuardRoutes();
    auto const guard = routes.find(botKey);
    if (guard != routes.end() && !guard->second.validated)
    {
        guard->second.pendingHoldKey = targetKey;
        guard->second.pendingHoldMs = now;
        return;
    }
    auto& table = FightTetherWalkStateTable();
    if (table.size() > 4096)
        table.clear();
    FightTetherWalkState& walked = table[botKey];
    FightTetherHoldTarget(walked, targetKey, now);
}

bool ai::FightTetherReachHeld(PlayerbotAI* ai, Player* bot, Unit* target, float reachYd)
{
    if (!FightTetherHoldsTarget(ai, bot, target, reachYd))
        return false;
    // Only a chase of THIS target under way ends (the core's chase follows a runner past the bound); a dodge, a follow, a run walk stay.
    MotionMaster& mm = *bot->GetMotionMaster();
    if (mm.GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE && sServerFacade.GetChaseTarget(bot) == target)
    {
        mm.Clear();
        mm.Clear(MOTION_SLOT_DEFAULT);
        mm.MoveIdle();
    }
    return true;
}

bool ai::FightTetherAllowsPoint(PlayerbotAI* ai, Player* bot, float x, float y, float z)
{
    FightTether tether;
    FightTetherMember m;
    if (!ReadFightTether(ai, bot, tether, m))
        return true;
    // A kite or a flee is a ranged member's: a melee member's own landing is the chase's.
    m.targetFleeing = false;
    return FightTetherPointAllowed(tether, m, x, y, z);
}

bool ai::FightTetherAllowsPointForTarget(PlayerbotAI* ai, Player* bot, Unit* target, float x, float y, float z)
{
    FightTether tether;
    FightTetherMember m;
    if (!ReadFightTether(ai, bot, tether, m))
        return true;
    // A melee member chasing a runner stays tethered; a fallback landing keeps that fact instead of clearing it like a kite.
    m.targetFleeing = m.role == FightTetherRole::Melee && target && target->IsInWorld() &&
        TortoiseBots::run::UnitIsFleeing(target);
    return FightTetherPointAllowed(tether, m, x, y, z);
}


// The runner-liquid safety move is due: the target runs and the bot itself stands in a damaging liquid with the
// chase vetoed (RunnerLiquidPolicy.h DecideRunnerChase WalkOut; RunnerChaseNow is that decision without its exit search).
static bool RunnerLiquidWalkOutDue(Player* bot, Unit* target)
{
    return bot && target && AttackersValue::IsRunningMob(target) &&
        ai::RunnerChaseNow(bot, target) == ai::RunnerChase::WalkOut;
}

bool ai::LedgeHoldBeyondFor(PlayerbotAI* ai, Player* bot, Unit* target, char const* source, LedgeHold* line)
{
    if (!ai || !bot || !target || !target->IsInWorld() || target->GetMapId() != bot->GetMapId() ||
        sServerFacade.IsFriendlyTo(bot, target))
        return false;
    // Read for the row in and out of combat (a chase before the pull is as much a walk over the pit as one in the fight). The pet's
    // order is read on the pets' row, which lasts until the marked row's fight is over.
    ai::LedgeHold hold;
    bool const forPet = source && std::strcmp(source, "pet") == 0;
    if (!(forPet ? TortoiseBots::run::LedgeHoldPetRowOfMember(bot, hold) : TortoiseBots::run::LedgeHoldRowOfMember(bot, hold)))
        return false;
    // A member already in the pit (the line ignores height) is never refused: he must be able to come back.
    if (ai::LedgeHoldMemberInPit(hold, bot->GetPositionZ()))
        return false;
    // Player control first: an explicit player's or GM's attack order is not the run's automation (the same distinction
    // the stand-pull leash makes; the run's own orders carry its automated mark).
    if (StandPullPlayerOrdered(ai, target))
        return false;
    bool const beyond = ai::LedgeHoldBeyond(hold, target->GetPositionX(), target->GetPositionY());
    if (beyond && line)
        *line = hold;
    if (beyond && source)
        LedgeHoldNote(bot, target, source);
    return beyond;
}

void ai::LedgeHoldNote(Player* bot, Unit* target, char const* source)
{
    if (!bot || !target || !source)
        return;
    TortoiseBots::run::NoteLedgeHold(bot, source, target->GetEntry(), target->GetPositionX(), target->GetPositionY(), target->GetPositionZ());
}

bool ai::LedgeHoldReachBlocked(PlayerbotAI* ai, Player* bot, Unit* target, char const* source, LedgeHold* line)
{
    if (!LedgeHoldBeyondFor(ai, bot, target, nullptr, line))
        return false;
    if (!ai::LedgeHoldChaseBlocked(true, RunnerLiquidWalkOutDue(bot, target)))
        return false;
    LedgeHoldNote(bot, target, source);
    return true;
}

bool ai::LedgeHoldMeleeLine(PlayerbotAI* ai, Player* bot, Unit* target, LedgeHold& line)
{
    return !PlayerbotAI::IsTank(bot, true) && !PlayerbotAI::IsHeal(bot, true) && ai->IsMelee(bot) &&
        LedgeHoldBeyondFor(ai, bot, target, nullptr, &line) &&
        LedgeHoldMeleeTargetAllowed(line, target->GetPositionX(), target->GetPositionY());
}

bool ai::LedgeHoldMemberOnNoFloor(Player* bot)
{
    if (!bot || !bot->IsInWorld() || !bot->GetMap())
        return false;
    float const z = bot->GetPositionZ();
    float const floorZ = GetHeightCompat(bot->GetMap(), bot->GetPositionX(), bot->GetPositionY(), z);
    return !ai::LedgeHoldFloorBelow(floorZ > INVALID_HEIGHT, z, floorZ);
}

bool ai::LedgeHoldKeepsWalk(Player* bot)
{
    if (!bot)
        return false;
    ai::LedgeHold hold;
    if (!TortoiseBots::run::LedgeHoldRowOfMember(bot, hold))
        return false;
    return LedgeHoldMemberOnNoFloor(bot);
}

namespace
{
// TortoiseBots.Run.HoldClearOfIdle: whether `target` has a healer of the party as its victim (the healer comes first).
bool IdleClearHurtsHealer(Player* bot, Unit* target)
{
    Unit* const victim = target ? target->GetVictim() : nullptr;
    Player* const owner = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
    return owner && bot->IsInSameRaidWith(owner) && PlayerbotAI::IsHeal(owner, true);
}

// Whether a tank or melee member of the party can hit an attacker of the party from where he stands (melee reach), and the
// party's health. A ranged damage dealer or a healer does not count, even when the attacker is on him and in spell range.
// meleeOnly false (HoldClearOfIdle without the rest rule): a ranged damage dealer with range and sight counts too.
bool IdleClearPartyInReach(PlayerbotAI* ai, Player* bot, bool meleeOnly, std::uint64_t& health)
{
    std::vector<Player*> party;
    health = 0;
    if (Group* const group = bot->GetGroup())
        for (Player* member : LiveGroupMembers(group))
            if (member && member->IsAlive() && member->IsInWorld() && member->GetMap() == bot->GetMap())
            {
                party.push_back(member);
                health += member->GetHealth();
            }
    for (Player* victim : party)
        for (Unit* attacker : victim->getAttackers())
            for (Player* member : party)
            {
                bool const tank = PlayerbotAI::IsTank(member, true);
                bool const ranged = ai->IsRanged(member);
                bool const healer = PlayerbotAI::IsHeal(member, true);
                if ((meleeOnly || ai::IdleClearHolds(tank, ranged, healer))
                        ? ai::IdleClearMeleeReaches(tank, ranged, healer, member->IsWithinMeleeRange(attacker))
                        : !healer && member->GetDistance(attacker) <= ai->GetRange("spell") &&
                            member->IsWithinLOSInMap(attacker, LINEOFSIGHT_ALL_CHECKS))
                    return true;
            }
    return false;
}

// Whether `target` is in combat with the party: it attacks a party member (or its pet), or a party member is on it.
bool IdleClearTargetFightsParty(Player* bot, Unit* target)
{
    if (!target || !target->IsInCombat())
        return false;
    Group* const group = bot ? bot->GetGroup() : nullptr;
    if (!group)
        return false;
    Unit* const victim = target->GetVictim();
    Player* const victimOwner = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
    if (victimOwner && (victimOwner == bot || bot->IsInSameRaidWith(victimOwner)))
        return true;
    for (Unit* attacker : target->getAttackers())
    {
        Player* const owner = attacker ? attacker->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        if (owner && (owner == bot || bot->IsInSameRaidWith(owner)))
            return true;
    }
    for (Player* member : LiveGroupMembers(group))
    {
        if (!member || member == bot || !member->IsAlive() || !member->IsInWorld() || member->GetMap() != bot->GetMap())
            continue;
        for (Unit* attacker : member->getAttackers())
            if (attacker == target)
                return true;
    }
    return false;
}

// The navmesh walking route from the bot to the target, the straight line when the mesh has none.
// `end` (#1319) is where that route stops: the bot's own place when the mesh has none.
float IdleClearRouteYd(Player* bot, Unit* target, WorldPosition* end = nullptr)
{
    WorldPosition const from(bot);
    WorldPosition const to(target);
    std::vector<WorldPosition> const path = from.GetPathTo(to, bot);
    if (end)
        *end = path.size() < 2 ? from : path.back();
    if (path.size() < 2)
        return from.distance(to);
    float yd = 0.0f;
    WorldPosition prev = from;
    for (WorldPosition const& point : path)
    {
        yd += prev.distance(point);
        prev = point;
    }
    return yd + prev.distance(to);
}
}

// #1319: the player-floor rule's scope: a real player's party, in a dungeon or outdoors. Runs led by bots, battlegrounds,
// flight, transports and water are left as they were.
static bool LeaderFloorScope(PlayerbotAI* ai, Player* bot, Unit* leader)
{
    if (!ai || !bot || !leader || leader == bot || !bot->IsInWorld() || !bot->IsAlive() || !leader->IsInWorld() ||
        !leader->IsAlive() || leader->GetMap() != bot->GetMap() || !ai->GetAiObjectContext())
        return false;
    if (bot->InBattleground() || bot->IsFlying() || bot->IsInFlight() || bot->GetTransport() || leader->IsFlying() ||
        leader->IsInFlight() || leader->GetTransport() || bot->IsInWater() || leader->IsInWater())
        return false;
    if (TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed)
        return false;
    return FormationPlayerLead(ai, bot, leader) != nullptr;
}

float ai::LeaderFloorApartYd(PlayerbotAI* ai, Player* bot, Unit* leader)
{
    // The height first: a member at the player's height asks nothing.
    if (!bot || !leader || !ai::LeaderFloorApart(bot->GetPositionZ(), leader->GetPositionZ()) ||
        !LeaderFloorScope(ai, bot, leader))
        return 0.0f;
    // Beyond sight the follow walks to him himself; no route is read that far.
    if (bot->GetDistance(leader) > sPlayerbotAIConfig.sightDistance)
        return 0.0f;
    ai::LeaderFloorVerdict& memory =
        ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().leaderFloor;
    return ai::LeaderFloorApartAnswer(memory,
        ai::LeaderFloorPoint{ bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ() },
        ai::LeaderFloorPoint{ leader->GetPositionX(), leader->GetPositionY(), leader->GetPositionZ() },
        WorldTimer::getMSTime(), [&] {
            WorldPosition end;
            float const yd = IdleClearRouteYd(bot, leader, &end);
            return ai::LeaderFloorRoute{ yd, { end.getX(), end.getY(), end.getZ() } };
        });
}

// TortoiseBots.Run.HoldClearOfIdle: a tank, melee or ranged bot does not start a reach or a charge to a hostile on
// another floor whose way is much longer than the straight line, for the first 8 s the target is in combat with the
// party. The clock lives on the lead bot's memory, per target and party, so no member starts it anew.
bool ai::IdleClearClimbReachHeld(PlayerbotAI* ai, Player* bot, Unit* target)
{
    if (!ai || !bot || !bot->IsAlive() || !bot->IsInWorld() || !target || !target->IsInWorld() || !target->IsAlive() ||
        !target->GetMap() || target->GetMap() != bot->GetMap() || !ai::ClearOfIdleStepsOn(bot))
        return false;
    if (!ai->GetAiObjectContext())
        return false;
    ObjectGuid const automated =
        ai->GetAiObjectContext()->GetValue<ObjectGuid>("automated attack target")->Get();
    bool const ordered = ai::StandPullPlayerOrdered(ai, target) || automated == target->GetGUID();
    bool const hurtsHealer = IdleClearHurtsHealer(bot, target);
    ObjectGuid const leadGuid = TortoiseBots::run::BotLedRunLead(bot);
    Player* const lead = leadGuid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, leadGuid);
    PlayerbotAI* const leadAi = lead ? PlayerbotAIStorage::Instance().GetAI(lead) : nullptr;
    if (!leadAi || !leadAi->GetAiObjectContext())
        return false;
    ai::IdleClearMemory& run =
        leadAi->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().idleClear;
    bool const fightsParty = IdleClearTargetFightsParty(bot, target);
    Group* const group = bot->GetGroup();
    std::uint64_t const partyKey = group ? TortoiseBots::guid::Key(group->GetGUID()) : 0;
    std::uint32_t const elapsed = ai::IdleClearClimbElapsedMs(run.climb, partyKey,
        TortoiseBots::guid::Key(target->GetGUID()), fightsParty, WorldTimer::getMSTime());
    float const heightYd = std::fabs(target->GetPositionZ() - bot->GetPositionZ());
    if (ordered || hurtsHealer || !fightsParty || !(heightYd > ai::kIdleClearClimbHeightYd) ||
        elapsed >= ai::kIdleClearClimbMs)
        return false;
    WorldPosition const from(bot);
    WorldPosition const to(target);
    float const straightYd = from.distance(to);
    float const routeYd = IdleClearRouteYd(bot, target);
    if (!ai::IdleClearClimbHeld(true, ordered, hurtsHealer, fightsParty, heightYd, routeYd, straightYd, elapsed))
        return false;
    ai::IdleStepRefusedLog(bot, "reach climb");
    return true;
}

bool ai::IdleClearReachHeld(PlayerbotAI* ai, Player* bot, Unit* target, float reachYd, bool restOnly)
{
    if (IdleClearClimbReachHeld(ai, bot, target))
        return true;
    std::uint64_t fight = 0;
    Player* lead = nullptr;
    bool restRule = false;
    if (!TortoiseBots::run::IdleClearOfMember(bot, fight, lead, restRule) || !target || !target->IsInWorld() ||
        (restOnly && !restRule) ||
        !IdleClearRoleHeld(restRule, PlayerbotAI::IsTank(bot, true), ai->IsRanged(bot), PlayerbotAI::IsHeal(bot, true)))
        return false;
    PlayerbotAI* const leadAi = PlayerbotAIStorage::Instance().GetAI(lead);
    if (!leadAi || !leadAi->GetAiObjectContext())
        return false;
    ai::IdleClearMemory& run = leadAi->GetAiObjectContext()->GetValue<ai::LastMovement&>("last movement")->Get().idleClear;
    if (run.fight != fight)
    {
        run.fight = fight;
        run.stall = ai::IdleClearStall();
    }
    std::vector<ai::StandPullIdlePack> packs;
    if (run.stall.off || !StandLeashIdlePacksOf(ai, bot, packs))
        return false;
    ai::StandPullWalkPoint const end = ai::IdleClearWalkEnd({bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()},
        {target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()},
        std::max(reachYd, bot->GetMeleeRange(target)));
    if (!ai::IdleClearEndHeld(end, packs, IdleClearHurtsHealer(bot, target), StandPullPlayerOrdered(ai, target),
            [&](ai::StandPullIdlePack const& pack) { return ai::FormationPackSeen(bot, end.x, end.y, end.z, pack); }))
        return false;
    std::uint64_t health = 0;
    bool const inReach = IdleClearPartyInReach(ai, bot, restRule, health);
    if (!ai::IdleClearStallTick(run.stall, inReach, health, WorldTimer::getMSTime()))
        return true;
    sLog.outString("TortoiseBots: %s: nothing in reach while the party takes damage: off for this fight (%s)",
        restRule ? "rest-chase-clear" : "hold-clear-of-idle", lead->GetName().c_str());
    return false;
}

bool ai::IdleClearEngageDue(PlayerbotAI* ai, Player* bot)
{
    // The key and the run first (IdleClearOfMember): with the key off no target value is computed.
    std::uint64_t fight = 0;
    Player* lead = nullptr;
    bool restRule = false;
    if (!ai || !bot || !bot->IsAlive() || !TortoiseBots::run::IdleClearOfMember(bot, fight, lead, restRule) ||
        !PlayerbotAI::IsTank(bot, true))
        return false;
    Unit* target = bot->GetVictim();
    if (!target)
        target = ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || bot->IsWithinMeleeRange(target) ||
        !IdleClearReachHeld(ai, bot, target, sPlayerbotAIConfig.meleeDistance))
        return false;
    std::uint32_t& last = ai->GetAiObjectContext()->GetValue<ai::LastMovement&>("last movement")->Get().idleClear.engageMs;
    std::uint32_t const now = WorldTimer::getMSTime();
    if (last && now - last < 1000)
        return false;
    last = now;
    return true;
}

bool ai::LedgeHoldReachHeld(PlayerbotAI* ai, Player* bot, Unit* target, char const* source)
{
    if (!LedgeHoldReachBlocked(ai, bot, target, source))
        return false;
    // A member with no floor within a few yards below him stands on the link over the pit: the chase is refused but his walk is
    // never cut short there (a stop ends it over the pit); he finishes it.
    if (LedgeHoldMemberOnNoFloor(bot))
        return true;
    MotionMaster& mm = *bot->GetMotionMaster();
    if (mm.GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE && sServerFacade.GetChaseTarget(bot) == target)
    {
        mm.Clear();
        mm.Clear(MOTION_SLOT_DEFAULT);
        mm.MoveIdle();
        bot->StopMoving();
    }
    return true;
}

void ai::LedgeHoldSupervise(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot || !bot->IsAlive() || !bot->IsInWorld())
        return;
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != CHASE_MOTION_TYPE)
        return;
    Unit* const chaseTarget = sServerFacade.GetChaseTarget(bot);
    if (chaseTarget)
        LedgeHoldReachHeld(ai, bot, chaseTarget, "chase");
}

namespace
{
// Whether a unit has a floor within a few yards below its feet (the glue's floor read; ai::LedgeHoldFloorBelow).
bool LedgeHoldUnitHasFloor(Unit* unit)
{
    if (!unit || !unit->IsInWorld() || !unit->GetMap())
        return false;
    float const z = unit->GetPositionZ();
    float const floorZ = GetHeightCompat(unit->GetMap(), unit->GetPositionX(), unit->GetPositionY(), z);
    return ai::LedgeHoldFloorBelow(floorZ > INVALID_HEIGHT, z, floorZ);
}

// The net's read of one mover's motion: the launched spline's remaining points; with none live, the target spot of a chase or follow
// generator. `name` is the generator's name for the event; false when there is no motion to read.
bool LedgeHoldNetRemaining(Unit* mover, char const*& name, std::vector<ai::LedgeHoldXY>& remaining, float& endX, float& endY, float& endZ)
{
    MotionMaster* const mm = mover->GetMotionMaster();
    if (!mm)
        return false;
    uint32 const type = mm->GetCurrentMovementGeneratorType();
    name = type == CHASE_MOTION_TYPE ? "chase" : type == FOLLOW_MOTION_TYPE ? "follow" : type == POINT_MOTION_TYPE ? "point" : "spline";
    remaining.clear();
    if (mover->movespline && mover->movespline->Initialized() && !mover->movespline->Finalized())
    {
        if (mover->movespline->isFalling())
            return false;
        auto const& spline = mover->movespline->_Spline();
        for (int32 i = std::max(0, mover->movespline->_currentSplineIdx()) + 1; i <= spline.last() && i < spline.getPointCount(); ++i)
        {
            G3D::Vector3 const& p = spline.getPoint(i);
            remaining.push_back(ai::LedgeHoldXY{p.x, p.y});
            endX = p.x;
            endY = p.y;
            endZ = p.z;
        }
        return !remaining.empty();
    }
    // A chase generator without a spline yet walks to its target. A follow generator without one is not moving (its slot is the formation's,
    // not the followed unit's centre): no motion, nothing to read; the spline it launches is read on the next check.
    if (type == CHASE_MOTION_TYPE)
    {
        Unit* const target = sServerFacade.GetChaseTarget(mover);
        if (target && target->IsInWorld() && target->GetMapId() == mover->GetMapId() &&
            ai::LedgeHoldChaseWaitingMotion(mover->ToPlayer() != nullptr, target->GetPositionX(), target->GetPositionY(), remaining))
        {
            endX = target->GetPositionX();
            endY = target->GetPositionY();
            endZ = target->GetPositionZ();
            return true;
        }
    }
    return false;
}

// The route test's verdict on a walk that starts at the member's OWN spot (never the route's first vertex, which the dispatch may
// have placed elsewhere) and visits `vertices` in order (ai::LedgeHoldRouteCrosses). Named in the `ledge-hold` event (source "route",
// the last vertex as the end point) when refused.
bool LedgeHoldRouteVerdict(Player* bot, ai::LedgeHold const& hold, std::vector<G3D::Vector3> const& vertices)
{
    if (vertices.empty() || ai::LedgeHoldMemberInPit(hold, bot->GetPositionZ()))
        return false;
    std::vector<ai::LedgeHoldXY> route;
    route.reserve(vertices.size() + 1);
    route.push_back(ai::LedgeHoldXY{bot->GetPositionX(), bot->GetPositionY()});
    for (G3D::Vector3 const& p : vertices)
        route.push_back(ai::LedgeHoldXY{p.x, p.y});
    if (!ai::LedgeHoldRouteCrosses(hold, route))
        return false;
    TortoiseBots::run::NoteLedgeHold(bot, "route", 0, vertices.back().x, vertices.back().y, vertices.back().z);
    return true;
}

// The vertices of the walk from the member's own spot to (x, y, z): the navmesh route (what the core walks), completed with the
// point itself when the mesh read has none or ends short of it (the read seeds its result with the start point and may be partial).
std::vector<G3D::Vector3> LedgeHoldWalkVertices(Player* bot, float x, float y, float z)
{
    std::vector<WorldPosition> const route = WorldPosition(bot).GetPathTo(WorldPosition(bot->GetMapId(), x, y, z), bot);
    std::vector<G3D::Vector3> vertices;
    vertices.reserve(route.size() + 1);
    for (WorldPosition const& p : route)
        vertices.push_back(G3D::Vector3(p.getX(), p.getY(), p.getZ()));
    if (vertices.empty() ||
        ai::LedgeHoldRouteEndsShort(vertices.size(), vertices.back().x, vertices.back().y, x, y))
        vertices.push_back(G3D::Vector3(x, y, z));
    return vertices;
}

// The hold a step out is judged by; false when nothing is to be refused (no row read, or an exempt member).
bool LedgeHoldStepOutRead(Player* bot, ai::LedgeHold& hold)
{
    if (!bot || !bot->IsInWorld() || !TortoiseBots::run::LedgeHoldRowOfMember(bot, hold))
        return false;
    return !ai::LedgeHoldStepOutExempt(bot->IsAlive(), bot->HasUnitState(UNIT_STATE_FLEEING | UNIT_STATE_CONFUSED),
        ai::LedgeHoldMemberInPit(hold, bot->GetPositionZ()), ai::LedgeHoldMemberOnNoFloor(bot));
}

// The strict test of `vertices`, walked from the member's own spot: with more than one, the first is that spot (the dispatch
// replaces it at launch) and is not judged.
bool LedgeHoldStepOutVerdict(Player* bot, ai::LedgeHold const& hold, std::vector<G3D::Vector3> const& vertices)
{
    if (vertices.empty())
        return false;
    std::vector<ai::LedgeHoldXY> route;
    route.reserve(vertices.size());
    for (std::size_t i = vertices.size() > 1 ? 1 : 0; i < vertices.size(); ++i)
        route.push_back(ai::LedgeHoldXY{vertices[i].x, vertices[i].y});
    return ai::LedgeHoldStepOutCrosses(hold, ai::LedgeHoldXY{bot->GetPositionX(), bot->GetPositionY()}, route);
}
}

void ai::LedgeHoldNet(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot || !bot->IsInWorld() || !bot->GetMotionMaster())
        return;
    // The key and the row first: nothing else is read without them. The pets' row reaches further than the member's.
    ai::LedgeHold hold;
    bool const onRow = TortoiseBots::run::LedgeHoldRowOfMember(bot, hold);
    ai::LedgeHold petHold = hold;
    if (!onRow && !TortoiseBots::run::LedgeHoldPetRowOfMember(bot, petHold))
        return;
    // The member. Out of the net's contract: a charge, an effect motion (Blink, a knockback), a flight, a movement the guard exempted
    // (a hazard step-out, a player's ordered walk and the exact routes the dispatch sends unchanged) and the chase of a player's target.
    MotionMaster& mm = *bot->GetMotionMaster();
    uint32 const type = mm.GetCurrentMovementGeneratorType();
    bool member = onRow && bot->IsAlive() && !bot->HasUnitState(UNIT_STATE_CHARGING) && type != EFFECT_MOTION_TYPE && !bot->IsFlying() &&
        !bot->IsInFlight();
    if (member)
    {
        auto& exempt = StandLeashExemptMoves();
        auto const ignored = exempt.find(TortoiseBots::guid::Key(bot->GetGUID()));
        if (ignored != exempt.end() &&
            ((ignored->second.splineId != 0 && bot->movespline && ignored->second.splineId == bot->movespline->GetId()) ||
             (ignored->second.generator && ignored->second.generator == mm.GetCurrentMovementGenerator())))
            member = false;
    }
    if (member && (type == CHASE_MOTION_TYPE || type == FOLLOW_MOTION_TYPE))
    {
        Unit* const chased = sServerFacade.GetChaseTarget(bot);
        if (chased && StandPullPlayerOrdered(ai, chased))
            member = false;
    }
    char const* name = "spline";
    std::vector<ai::LedgeHoldXY> remaining;
    float endX = 0.0f, endY = 0.0f, endZ = 0.0f;
    if (member && LedgeHoldNetRemaining(bot, name, remaining, endX, endY, endZ) &&
        ai::LedgeHoldNetStops(hold, bot->GetPositionX(), bot->GetPositionY(), LedgeHoldUnitHasFloor(bot),
            ai::LedgeHoldMemberInPit(hold, bot->GetPositionZ()), remaining))
    {
        mm.Clear();
        mm.Clear(MOTION_SLOT_DEFAULT);
        mm.MoveIdle();
        bot->StopMoving();
        std::string const source = std::string("net:") + name;
        TortoiseBots::run::NoteLedgeHold(bot, source.c_str(), 0, endX, endY, endZ);
    }
    // Every pet and guardian of his, the same way and whatever ordered it (the owner's pet order, the core's pet AI, the bot's own
    // action). A totem does not walk; a possessed unit is the player's own to steer.
    std::vector<Unit*> const controlled(bot->m_Controlled.begin(), bot->m_Controlled.end());
    for (Unit* const pet : controlled)
    {
        if (!pet || !pet->ToCreature() || pet->IsTotem() || pet->isPossessed() || !pet->IsAlive() || !pet->IsInWorld() ||
            pet->GetMapId() != bot->GetMapId() || !pet->GetMotionMaster() || pet->HasUnitState(UNIT_STATE_CHARGING) ||
            pet->GetMotionMaster()->GetCurrentMovementGeneratorType() == EFFECT_MOTION_TYPE ||
            (pet->movespline && pet->movespline->Initialized() && !pet->movespline->Finalized() && pet->movespline->isFalling()))
            continue;
        char const* petName = "spline";
        remaining.clear();
        bool const moving = LedgeHoldNetRemaining(pet, petName, remaining, endX, endY, endZ);
        Unit* target = pet->GetVictim();
        if (!target && pet->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE)
            target = sServerFacade.GetChaseTarget(pet);
        if (!moving && !target)
            continue;
        if (!ai::LedgeHoldPetNetStops(petHold, pet->GetPositionX(), pet->GetPositionY(), LedgeHoldUnitHasFloor(pet),
                ai::LedgeHoldMemberInPit(petHold, pet->GetPositionZ()), bot->GetPositionX(), bot->GetPositionY(), target != nullptr,
                target ? target->GetPositionX() : 0.0f, target ? target->GetPositionY() : 0.0f, remaining))
            continue;
        if (!moving)
        {
            petName = "idle";
            endX = target->GetPositionX();
            endY = target->GetPositionY();
            endZ = target->GetPositionZ();
        }
        // The recall sends the pet to follow its owner: when that walk is itself a way over the line (the owner stands past it) the pet
        // only ends its attack and holds where it stands.
        ai::LedgeHoldNetPetRecall(ai, bot, pet,
            ai::LedgeHoldPetRecallAllowed(petHold, pet->GetPositionX(), pet->GetPositionY(), bot->GetPositionX(), bot->GetPositionY()));
        std::string const source = std::string("net:pet-") + petName;
        TortoiseBots::run::NoteLedgeHold(bot, source.c_str(), 0, endX, endY, endZ);
    }
}

bool ai::LedgeHoldRouteRefused(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& path)
{
    if (!ai || !bot || path.empty())
        return false;
    ai::LedgeHold hold;
    if (!TortoiseBots::run::LedgeHoldRowOfMember(bot, hold))
        return false;
    return LedgeHoldRouteVerdict(bot, hold, path);
}

bool ai::LedgeHoldWalkRefused(PlayerbotAI* ai, Player* bot, float x, float y, float z)
{
    if (!ai || !bot || !bot->IsInWorld())
        return false;
    ai::LedgeHold hold;
    if (!TortoiseBots::run::LedgeHoldRowOfMember(bot, hold))
        return false;
    // The navmesh route to the point (what the core walks), the straight line when it has none.
    std::vector<WorldPosition> const route = WorldPosition(bot).GetPathTo(WorldPosition(bot->GetMapId(), x, y, z), bot);
    std::vector<G3D::Vector3> vertices;
    vertices.reserve(route.size() + 1);
    for (WorldPosition const& p : route)
        vertices.push_back(G3D::Vector3(p.getX(), p.getY(), p.getZ()));
    // The mesh read seeds its result with the start point and may be partial: with no route, or one that ends short of the point,
    // the straight line to the point is what the walk is tested as (the target is appended).
    if (vertices.empty() ||
        ai::LedgeHoldRouteEndsShort(vertices.size(), vertices.back().x, vertices.back().y, x, y))
        vertices.push_back(G3D::Vector3(x, y, z));
    return LedgeHoldRouteVerdict(bot, hold, vertices);
}

bool ai::LedgeHoldStepOutArmed(PlayerbotAI* ai, Player* bot)
{
    ai::LedgeHold hold;
    return ai && LedgeHoldStepOutRead(bot, hold) && hold.on;
}

void ai::LedgeHoldStepOutNote(Player* bot, float x, float y, float z)
{
    if (bot)
        TortoiseBots::run::NoteLedgeHold(bot, "hazard", 0, x, y, z);
}

bool ai::LedgeHoldStepOutRefused(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& path, bool note)
{
    ai::LedgeHold hold;
    if (!ai || !LedgeHoldStepOutRead(bot, hold) || !LedgeHoldStepOutVerdict(bot, hold, path))
        return false;
    if (note)
        ai::LedgeHoldStepOutNote(bot, path.back().x, path.back().y, path.back().z);
    return true;
}

bool ai::LedgeHoldStepOutWalkRefused(PlayerbotAI* ai, Player* bot, float x, float y, float z, bool note)
{
    ai::LedgeHold hold;
    if (!ai || !LedgeHoldStepOutRead(bot, hold))
        return false;
    if (!LedgeHoldStepOutVerdict(bot, hold, {G3D::Vector3(x, y, z)}) &&
        !LedgeHoldStepOutVerdict(bot, hold, LedgeHoldWalkVertices(bot, x, y, z)))
        return false;
    if (note)
        ai::LedgeHoldStepOutNote(bot, x, y, z);
    return true;
}

bool ai::LedgeHoldPetOnNoFloor(PlayerbotAI* ai, Player* bot, Unit* pet)
{
    if (!ai || !bot || !pet || !pet->IsInWorld() || !pet->GetMap())
        return false;
    ai::LedgeHold hold;
    if (!TortoiseBots::run::LedgeHoldOfMember(bot, hold))
        return false;
    float const z = pet->GetPositionZ();
    float const floorZ = GetHeightCompat(pet->GetMap(), pet->GetPositionX(), pet->GetPositionY(), z);
    return !ai::LedgeHoldFloorBelow(floorZ > INVALID_HEIGHT, z, floorZ);
}

namespace
{
// An active hazard (fire, a ground effect) covering the member's own feet or the walk's end: hazard avoidance comes first, so a hazard
// at the feet is no walk at all, while a hazard that covers only the end is shortened out by ShortenOutOfHazards. `atMember` tells the
// two apart.
bool FightTetherHazardNear(PlayerbotAI* ai, Player* bot, float x, float y, float z, bool& atMember)
{
    atMember = false;
    AiObjectContext* const context = ai->GetAiObjectContext();
    if (!context)
        return false;
    WorldPosition const here(bot);
    WorldPosition const end(bot->GetMapId(), x, y, z);
    bool found = false;
    for (HazardPosition const& hazard : context->GetValue<std::list<HazardPosition>>("hazards")->Get())
    {
        if (here.distance(hazard.first) <= hazard.second)
        {
            atMember = true;
            return true;
        }
        if (end.distance(hazard.first) <= hazard.second)
            found = true;
    }
    return found;
}

// The walk (wx, wy, wz) moved out of the hazards that cover its end: each of them, in the list's order, proposes its edge on the
// member's side (FightTetherHazardShortPoint), and the first point that no hazard covers and no walk to which crosses one is taken, so
// the order of the list does not decide whether a usable point is found. False when none is: no walk.
bool ShortenOutOfHazards(PlayerbotAI* ai, Player* bot, ai::FightTether const& tether, ai::FightTetherMember const& m,
    float& wx, float& wy, float& wz)
{
    AiObjectContext* const context = ai->GetAiObjectContext();
    if (!context)
        return false;
    std::list<HazardPosition> const& hazards = context->GetValue<std::list<HazardPosition>>("hazards")->Get();
    WorldPosition const end(bot->GetMapId(), wx, wy, wz);
    for (HazardPosition const& hazard : hazards)
    {
        if (end.distance(hazard.first) > hazard.second)
            continue;
        float ox = 0.0f, oy = 0.0f, oz = 0.0f;
        if (!ai::FightTetherHazardShortPoint(tether, m, wx, wy, wz, hazard.first.getX(), hazard.first.getY(), hazard.first.getZ(),
                hazard.second, ox, oy, oz))
            continue;
        WorldPosition const point(bot->GetMapId(), ox, oy, oz);
        bool blocked = false;
        for (HazardPosition const& other : hazards)
            if (point.distance(other.first) <= other.second ||
                ai::FightTetherSegmentDistance(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), ox, oy, oz,
                    other.first.getX(), other.first.getY(), other.first.getZ()) <= other.second)
            {
                blocked = true;
                break;
            }
        if (blocked)
            continue;
        wx = ox;
        wy = oy;
        wz = oz;
        return true;
    }
    return false;
}
}

// TortoiseBots.Run.SideRoomGates (SideRoomPolicy.h): the Gandling side-room fight and its shut published doors. All door
// tests read the published snapshot (safe off the map thread); the map's own door grid read and the core's global
// PathGenerator door switch are never touched.
namespace
{
static bool SideRoomFightScan(Player* bot, std::uint32_t* roomAdd, ObjectGuid* bossGuid, float* bossX, float* bossY, float* bossZ)
{
    if (!TortoiseBots::run::tuning::SideRoomGatesOn())
        return false;
    if (!bot || !bot->IsInWorld())
        return false;
    Map* const map = bot->GetMap();
    if (!map || !map->IsNonRaidDungeon())
        return false;
    bool const botLed = !TortoiseBots::BotCommands::BotLedRunLead(bot).IsEmpty();
    if (!botLed && bot->GetMapId() != 289)
        return false;
    Group* const group = bot->GetGroup();
    Player* const lead = !botLed && group && !group->isRaidGroup() && group->GetMembersCount() <= 5
        ? ObjectAccessor::FindPlayer(group->GetLeaderGUID()) : nullptr;
    if (!botLed && (!lead || !lead->GetSession() || lead->GetSession()->IsBot() ||
        (lead->FindMap() != map && !TortoiseBots::BotMgr::Instance().HoldsDungeonExit(bot, lead->GetGUID()) &&
            !TortoiseBots::BotMgr::DungeonReleaseCopy(lead, map))))
        return false;
    if (lead && !TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot).IsEmpty())
        return false;
    if (botLed)
    {
        if (!group)
            return false;
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (!TortoiseBots::BotMgr::Instance().IsBot(slot.guid))
                return false;
    }
    std::vector<ai::BossTacticRow> const rows = ai::GetBossTactics().RowsOnMap(bot->GetMapId());
    std::vector<std::pair<std::uint32_t, std::uint32_t>> bosses;
    for (ai::BossTacticRow const& row : rows)
        if (row.kind == ai::BossTacticKind::TankIgnore && (!lead || row.targetEntry == ai::kSideRoomGuardian))
        {
            bool seen = false;
            for (auto const& boss : bosses)
                if (boss.first == row.bossEntry)
                {
                    seen = true;
                    break;
                }
            if (!seen)
                bosses.emplace_back(row.bossEntry, row.targetEntry);
        }
    if (bosses.empty())
        return false;
    bool bossFights = false;
    std::uint32_t foundTarget = 0;
    ObjectGuid foundGuid;
    float fx = 0.0f, fy = 0.0f, fz = 0.0f;
    for (auto const& boss : bosses)
    {
        std::list<Creature*> creatures;
        Trinity::AllCreaturesOfEntryInRange check(bot, lead ? boss.second : boss.first, 150.0f);
        Trinity::CreatureListSearcher<Trinity::AllCreaturesOfEntryInRange> searcher(bot, creatures, check);
        Cell::VisitGridObjects(bot, searcher, 150.0f);
        for (Creature* creature : creatures)
        {
            if (!creature || !creature->IsInWorld() || !creature->IsAlive() ||
                (lead ? !bot->IsWithinLOSInMap(creature) : !creature->IsInCombat()) ||
                creature->IsInEvadeMode())
                continue;
            bossFights = true;
            foundTarget = boss.second;
            foundGuid = lead ? ObjectGuid() : creature->GetGUID();
            fx = lead ? ai::kSideRoomChamber.x : creature->GetPositionX();
            fy = lead ? ai::kSideRoomChamber.y : creature->GetPositionY();
            fz = lead ? ai::kSideRoomChamber.z : creature->GetPositionZ();
            break;
        }
        if (bossFights)
            break;
    }
    ai::SideRoomScope scope;
    scope.key = true;
    scope.nonRaidDungeon = true;
    scope.botLedRun = true;
    scope.allBots = true;
    scope.bossFights = bossFights;
    if (!(lead ? bossFights : ai::SideRoomOn(scope)))
        return false;
    if (roomAdd)
        *roomAdd = foundTarget;
    if (bossGuid)
        *bossGuid = foundGuid;
    if (bossX)
        *bossX = fx;
    if (bossY)
        *bossY = fy;
    if (bossZ)
        *bossZ = fz;
    return true;
}

void SideRoomFightRefresh(Player* bot, ai::SideRoomMemory& mem, uint32 now)
{
    std::uint32_t roomAdd = 0;
    ObjectGuid bossGuid;
    float bx = 0.0f, by = 0.0f, bz = 0.0f;
    bool const fight = SideRoomFightScan(bot, &roomAdd, &bossGuid, &bx, &by, &bz);
    mem.valid = true;
    mem.ms = now ? now : 1;
    mem.fight = fight;
    mem.roomAdd = fight ? roomAdd : 0;
    mem.bossGuid = fight ? bossGuid : ObjectGuid();
    mem.bossX = fight ? bx : 0.0f;
    mem.bossY = fight ? by : 0.0f;
    mem.bossZ = fight ? bz : 0.0f;
    mem.cutOffValid = false;
}

std::vector<ai::SideRoomXYZ> SideRoomPathWay(Player* bot, float x, float y, float z)
{
    std::vector<ai::SideRoomXYZ> way;
    way.push_back(ai::SideRoomXYZ{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()});
    PathGenerator path(bot);
    bool const calculated = PathCalculateCompat(path, x, y, z, false);
    uint32 const type = calculated ? PathTypeCompat(path) : uint32(PATHFIND_NOPATH);
    auto const& points = PathPointsCompat(path);
    if (!calculated || (type & (PATHFIND_NOPATH | PATHFIND_NOT_USING_PATH)) != 0 || points.size() < 2)
    {
        way.push_back(ai::SideRoomXYZ{x, y, z});
        return way;
    }
    for (G3D::Vector3 const& p : points)
        way.push_back(ai::SideRoomXYZ{p.x, p.y, p.z});
    if (way.size() < 2 || ai::LedgeHoldRouteEndsShort(way.size(), way.back().x, way.back().y, x, y))
        way.push_back(ai::SideRoomXYZ{x, y, z});
    return way;
}

bool SideRoomWayCrosses(Player* bot, std::vector<ClosedDoorShape> const& doors, std::vector<ai::SideRoomXYZ> const& way,
    float* doorX, float* doorY, float* doorZ)
{
    if (!bot || doors.empty() || way.size() < 2)
        return false;
    G3D::Vector3 hit;
    bool found = false;
    auto const crosses = [&](ai::SideRoomXYZ const& a, ai::SideRoomXYZ const& b) -> bool
    {
        G3D::Vector3 h;
        if (!FindClosedDoorOnSegment(doors, bot->GetPhaseShift(), G3D::Vector3(a.x, a.y, a.z),
                G3D::Vector3(b.x, b.y, b.z), h))
            return false;
        if (!found)
        {
            hit = h;
            found = true;
        }
        return true;
    };
    if (!ai::SideRoomRouteCrosses(way, crosses))
        return false;
    if (doorX)
        *doorX = hit.x;
    if (doorY)
        *doorY = hit.y;
    if (doorZ)
        *doorZ = hit.z - 1.0f;   // the crossing test lifts both points one yard in z
    return true;
}

// The net's 3D read of one member's live motion (LedgeHoldNetRemaining with z: the lower and upper gates lie above each other).
bool SideRoomNetRemaining(Unit* mover, char const*& name, std::vector<ai::SideRoomXYZ>& remaining, float& endX, float& endY,
    float& endZ)
{
    MotionMaster* const mm = mover->GetMotionMaster();
    if (!mm)
        return false;
    uint32 const type = mm->GetCurrentMovementGeneratorType();
    name = type == CHASE_MOTION_TYPE ? "chase" : type == FOLLOW_MOTION_TYPE ? "follow" : type == POINT_MOTION_TYPE ? "point" : "spline";
    remaining.clear();
    if (mover->movespline && mover->movespline->Initialized() && !mover->movespline->Finalized())
    {
        if (mover->movespline->isFalling())
            return false;
        auto const& spline = mover->movespline->_Spline();
        for (int32 i = std::max(0, mover->movespline->_currentSplineIdx()) + 1; i <= spline.last() && i < spline.getPointCount(); ++i)
        {
            G3D::Vector3 const& p = spline.getPoint(i);
            remaining.push_back(ai::SideRoomXYZ{p.x, p.y, p.z});
            endX = p.x;
            endY = p.y;
            endZ = p.z;
        }
        return !remaining.empty();
    }
    if (type == CHASE_MOTION_TYPE && mover->ToPlayer() != nullptr)
    {
        Unit* const target = sServerFacade.GetChaseTarget(mover);
        if (target && target->IsInWorld() && target->GetMapId() == mover->GetMapId())
        {
            remaining.push_back(ai::SideRoomXYZ{target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()});
            endX = target->GetPositionX();
            endY = target->GetPositionY();
            endZ = target->GetPositionZ();
            return true;
        }
    }
    return false;
}
}

bool ai::SideRoomFight(Player* bot, std::uint32_t* roomAdd)
{
    if (!TortoiseBots::run::tuning::SideRoomGatesOn())
        return false;
    if (!bot || !bot->IsInWorld())
        return false;
    PlayerbotAI* const ai = PlayerbotAIStorage::Instance().GetAI(bot);
    if (ai && ai->GetAiObjectContext())
    {
        LastMovement& lm = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
        SideRoomMemory& mem = lm.sideRoom;
        uint32 const now = WorldTimer::getMSTime();
        if (!mem.valid || uint32(now - mem.ms) >= kSideRoomCacheMs)
            SideRoomFightRefresh(bot, mem, now);
        if (roomAdd)
            *roomAdd = mem.fight ? mem.roomAdd : 0;
        return mem.fight;
    }
    return SideRoomFightScan(bot, roomAdd, nullptr, nullptr, nullptr, nullptr);
}

bool ai::SideRoomCutOff(PlayerbotAI* ai, Player* bot)
{
    if (!TortoiseBots::run::tuning::SideRoomGatesOn())
        return false;
    if (!ai || !bot || !bot->IsInWorld() || !ai->GetAiObjectContext())
        return false;
    LastMovement& lm = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    SideRoomMemory& mem = lm.sideRoom;
    uint32 const now = WorldTimer::getMSTime();
    if (!mem.valid || uint32(now - mem.ms) >= kSideRoomCacheMs)
        SideRoomFightRefresh(bot, mem, now);
    if (!mem.cutOffValid)
    {
        bool cut = false;
        float dx = 0.0f, dy = 0.0f, dz = 0.0f;
        if (mem.fight)
        {
            Map* const map = bot->GetMap();
            std::shared_ptr<std::vector<ClosedDoorShape> const> const doors = map ? map->GetPublishedClosedDoors() : nullptr;
            if (doors && !doors->empty())
            {
                std::vector<SideRoomXYZ> const way = SideRoomPathWay(bot, mem.bossX, mem.bossY, mem.bossZ);
                cut = SideRoomWayCrosses(bot, *doors, way, &dx, &dy, &dz);
            }
        }
        bool const was = mem.cutOff;
        mem.cutOffValid = true;
        mem.cutOff = cut;
        if (cut)
        {
            mem.doorX = dx;
            mem.doorY = dy;
            mem.doorZ = dz;
        }
        if (cut && !was)
        {
            mem.cutOffSinceMs = now ? now : 1;
            char why[192];
            std::snprintf(why, sizeof why, "%s cut off at %.1f %.1f %.1f, door at %.1f %.1f %.1f",
                bot->GetName().c_str(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), dx, dy, dz);
            TortoiseBots::run::NoteSideRoom(bot, why);
        }
        else if (!cut && was)
        {
            uint32 const secs = mem.cutOffSinceMs ? uint32(now - mem.cutOffSinceMs) / 1000u : 0u;
            char why[160];
            std::snprintf(why, sizeof why, "%s free again after %u s", bot->GetName().c_str(), secs);
            TortoiseBots::run::NoteSideRoom(bot, why);
            mem.cutOffSinceMs = 0;
        }
    }
    return mem.cutOff;
}

bool ai::SideRoomRouteRefused(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& path)
{
    if (!TortoiseBots::run::tuning::SideRoomGatesOn())
        return false;
    if (!ai || !bot || !bot->IsInWorld() || path.empty())
        return false;
    if (!SideRoomFight(bot))
        return false;
    Map* const map = bot->GetMap();
    std::shared_ptr<std::vector<ClosedDoorShape> const> const doors = map ? map->GetPublishedClosedDoors() : nullptr;
    if (!doors || doors->empty())
        return false;
    std::vector<SideRoomXYZ> way;
    way.reserve(path.size() + 1);
    way.push_back(SideRoomXYZ{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()});
    for (G3D::Vector3 const& p : path)
        way.push_back(SideRoomXYZ{p.x, p.y, p.z});
    return SideRoomWayCrosses(bot, *doors, way, nullptr, nullptr, nullptr);
}

bool ai::SideRoomWalkRefused(PlayerbotAI* ai, Player* bot, float x, float y, float z)
{
    if (!TortoiseBots::run::tuning::SideRoomGatesOn())
        return false;
    if (!ai || !bot || !bot->IsInWorld())
        return false;
    if (!SideRoomFight(bot))
        return false;
    Map* const map = bot->GetMap();
    std::shared_ptr<std::vector<ClosedDoorShape> const> const doors = map ? map->GetPublishedClosedDoors() : nullptr;
    if (!doors || doors->empty())
        return false;
    std::vector<SideRoomXYZ> const way = SideRoomPathWay(bot, x, y, z);
    return SideRoomWayCrosses(bot, *doors, way, nullptr, nullptr, nullptr);
}

void ai::SideRoomNet(PlayerbotAI* ai, Player* bot)
{
    if (!TortoiseBots::run::tuning::SideRoomGatesOn())
        return;
    if (!ai || !bot || !bot->IsInWorld() || !bot->GetMotionMaster())
        return;
    if (!SideRoomFight(bot))
        return;
    if (bot->HasUnitState(UNIT_STATE_CHARGING))
        return;
    MotionMaster& mm = *bot->GetMotionMaster();
    if (mm.GetCurrentMovementGeneratorType() == EFFECT_MOTION_TYPE)
        return;
    if (bot->movespline && bot->movespline->Initialized() && !bot->movespline->Finalized() && bot->movespline->isFalling())
        return;
    Map* const map = bot->GetMap();
    std::shared_ptr<std::vector<ClosedDoorShape> const> const doors = map ? map->GetPublishedClosedDoors() : nullptr;
    if (!doors || doors->empty())
        return;
    char const* name = "spline";
    std::vector<SideRoomXYZ> remaining;
    float endX = 0.0f, endY = 0.0f, endZ = 0.0f;
    if (!SideRoomNetRemaining(bot, name, remaining, endX, endY, endZ))
        return;
    std::vector<SideRoomXYZ> way;
    way.reserve(remaining.size() + 1);
    way.push_back(SideRoomXYZ{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()});
    way.insert(way.end(), remaining.begin(), remaining.end());
    float dx = 0.0f, dy = 0.0f, dz = 0.0f;
    if (!SideRoomWayCrosses(bot, *doors, way, &dx, &dy, &dz))
        return;
    mm.Clear();
    mm.Clear(MOTION_SLOT_DEFAULT);
    mm.MoveIdle();
    bot->StopMoving();
    if (AiObjectContext* const ctx = ai->GetAiObjectContext())
    {
        SideRoomMemory& mem = ctx->GetValue<LastMovement&>("last movement")->Get().sideRoom;
        uint32 const now = WorldTimer::getMSTime();
        if (!mem.netLogMs || uint32(now - mem.netLogMs) >= 3000u)
        {
            mem.netLogMs = now ? now : 1;
            char why[192];
            std::snprintf(why, sizeof why, "%s stopped at a shut gate %.1f %.1f %.1f (net:%s)",
                bot->GetName().c_str(), dx, dy, dz, name);
            TortoiseBots::run::NoteSideRoom(bot, why);
        }
    }
}

bool ai::SideRoomPlayerGuardian(PlayerbotAI* ai, Player* bot, Unit* unit)
{
    if (!unit || unit->GetEntry() != kSideRoomGuardian || !SideRoomCutOff(ai, bot))
        return false;
    auto const& room = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().sideRoom;
    return SideRoomPlayerGuardianAllowed(room.bossGuid.IsEmpty(), room.cutOff, unit->IsAlive(), bot->IsWithinLOSInMap(unit));
}

bool ai::SideRoomRefusesTarget(PlayerbotAI* ai, Player* bot, Unit* unit)
{
    if (!ai || !bot || !unit)
        return false;
    std::uint32_t roomAdd = 0;
    bool const on = SideRoomFight(bot, &roomAdd);
    if (!on)
        return false;
    bool const cutOff = SideRoomCutOff(ai, bot);
    bool const room = roomAdd != 0 && unit->GetEntry() == roomAdd;
    bool const seen = bot->IsWithinLOSInMap(unit);
    Unit* const victim = unit->GetVictim();
    bool hitsMe = false;
    if (victim)
    {
        if (victim == bot)
            hitsMe = true;
        else
        {
            Player* const owner = victim->GetCharmerOrOwnerPlayerOrPlayerItself();
            hitsMe = owner == bot;
        }
    }
    return !SideRoomTargetAllowed(on, cutOff, room, seen, hitsMe);
}

// TetherIdleGuard (Fix B, brd-r23-1217): the idle packs of the member's read, with their entries. The read is the leash's own
// (StandPullIdlePackRadius: hostile, aggressive, no victim, not in combat, not crowd-controlled), so the fight's own pack never blocks it.
static void FightTetherIdleRead(PlayerbotAI* ai, Player* bot, std::vector<ai::StandPullIdlePack>& packs, std::vector<uint32>& entries)
{
    if (!ai || !bot || !ai->GetAiObjectContext())
        return;
    for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible targets no los")->Get())
    {
        float const radius = StandPullIdlePackRadius(ai, bot, guid);
        if (radius <= 0.0f)
            continue;
        Unit* const unit = ai->GetUnit(guid);
        if (!unit || !unit->IsInWorld())
            continue;
        packs.push_back(ai::StandPullIdlePack{unit->GetPositionX(), unit->GetPositionY(), radius, unit->GetPositionZ()});
        entries.push_back(unit->GetEntry());
    }
}

// Whether a route passes an idle pack's wake range plus the slack (the leash's own segment read, every segment and every pack).
static bool FightTetherRouteWakesIdle(std::vector<WorldPosition> const& route, std::vector<ai::StandPullIdlePack> const& packs)
{
    std::vector<ai::StandPullWalkPoint> points;
    points.reserve(route.size());
    for (WorldPosition const& point : route)
        points.push_back(ai::StandPullWalkPoint{point.getX(), point.getY(), point.getZ()});
    for (ai::StandPullIdlePack const& pack : packs)
        if (ai::StandPullSupportWalkPassesIdlePack(points.data(), points.size(),
                ai::StandPullIdlePack{pack.x, pack.y, pack.radius + ai::kFightTetherIdleSlackYd, pack.z}))
            return true;
    return false;
}

// Whether a walk to (x, y, z) wakes an idle pack: its end point inside a wake range plus the slack, or its navmesh route passing one. A
// route that cannot be stated wakes it (no route, no walk to test): with an idle pack in the read, the walk is not taken as it stands.
static bool FightTetherWalkWakesIdle(Player* bot, float x, float y, float z, std::vector<ai::StandPullIdlePack> const& packs)
{
    if (packs.empty())
        return false;
    if (ai::FightTetherPointWakesIdle(x, y, z, packs.data(), packs.size()))
        return true;
    WorldPosition const from(bot);
    WorldPosition const to(bot->GetMapId(), x, y, z);
    std::vector<WorldPosition> const route = from.GetPathTo(to, bot);
    if (route.size() < 2 || !to.IsPathTo(route))
        return true;
    return FightTetherRouteWakesIdle(route, packs);
}

void ai::FightTetherWalkHeld(Player* bot)
{
    if (!bot)
        return;
    auto& table = FightTetherWalkStateTable();
    auto const it = table.find(TortoiseBots::guid::Key(bot->GetGUID()));
    if (it != table.end())
        FightTetherWalkNotMade(it->second, WorldTimer::getMSTime());
}

bool ai::FightTetherSupervise(PlayerbotAI* ai, Player* bot, float& wx, float& wy, float& wz)
{
    if (!ai || !bot || !bot->IsAlive() || !ai->CanMove())
        return false;
    // A member cut off from Gandling by a shut side-room gate stands its own fight: the tether never walks it out.
    if (SideRoomCutOff(ai, bot))
        return false;
    FightTether tether;
    FightTetherMember m;
    if (!ReadFightTether(ai, bot, tether, m))
        return false;
    if (m.role == FightTetherRole::Melee)
        m.targetFleeing = MemberTargetFleeing(ai, nullptr);
    auto& table = FightTetherWalkStateTable();
    uint32 const now = WorldTimer::getMSTime();
    uint64 const key = TortoiseBots::guid::Key(bot->GetGUID());
    if (table.size() > 4096)
        table.clear();
    FightTetherWalkState& walked = table[key];
    // Back inside the bound, backing off, or walked too recently: no walk this tick.
    if (FightTetherSuperviseGate(walked, FightTetherOutside(tether, m), now) != FightTetherGate::Go)
        return false;
    if (!FightTetherWalkBack(tether, m, wx, wy, wz, FightTetherWalkDirect(walked)))
        return false; // a cast under way
    // The walk's end gets its own floor before anything is asked about it: the reference's height beside the reference lies
    // under a ramp or over a step, and the core walks to it as asked (a knockback from under the floor then drops the bot to
    // whatever lies below).
    auto endFloor = [&](float probeZ, float& z) { return WalkEndFloorAt(bot, wx, wy, probeZ, z); };
    auto wetEnd = [&] { return WalkEndSwims(bot, wx, wy, wz); };
    bool floored = ai::FightTetherWalkFloor(tether, m, wx, wy, wz, wetEnd(), endFloor);
    // Gandling's room: the straight way back can lie in a wall (no floor). A five-man boss with a tank_ignore row walks the
    // member to its reference's own spot instead (the tank's or the anchor's), and that spot's floor is read there.
    if (!floored && ai::FightTetherWalksToReference(SideRoomFight(bot) ? 1u : 0u, floored))
    {
        ai::FightTetherReference(tether, m, wx, wy, wz);
        float z = 0.0f;
        floored = WalkEndFloorAt(bot, wx, wy, wz, z);
        if (floored)
            wz = z;
    }
    // A healer outside the tether only for sight stays where the walk would hide the friend he has to heal.
    FightTetherMember seeing = m;
    seeing.seesTank = true;
    if (!FightTetherOutside(tether, seeing) && HealSightBlindSpot(ai, bot, wx, wy, wz))
        return false;
    // The hazard covering the walk point, if any: hazard avoidance comes first at the member's own feet, and one that covers only the
    // point the walk heads for shortens the walk below. The rejection is still counted, like a ring's: a point a hazard covers for
    // good (the bot's own spot in a damaging liquid, the escape action's to leave) must not freeze the walk-back on the same point.
    bool hazardAtMember = false;
    bool hazardNear = FightTetherHazardNear(ai, bot, wx, wy, wz, hazardAtMember);
    // Headway is measured to the spot the walk heads for (a healer walks to the living tank, whatever the anchor: with the tank out
    // fetching a pack, a walk toward it takes the healer away from the stand and is still headway).
    if (!FightTetherNoteWalkHeadway(walked, FightTetherHeadwayDist(tether, m), now))
        return false; // no headway for a while: the member is left to its own movement
    // No floor near: no walk. The refusal comes after the headway note and so counts as none, and the direct walk and the
    // backoff apply.
    if (!floored)
    {
        sLog.outString("TortoiseBots: the fight tether does not walk %s: no floor at %.1f %.1f near %.1f", bot->GetName().c_str(),
            wx, wy, wz);
        return false;
    }
    // TetherIdleGuard (Fix B, brd-r23-1217): a walk back whose end point or route wakes an idle pack is not made. The walk tries a ring of
    // points about its reference instead, nearest the member first (ai::FightTetherIdleRingPick); none fits: no walk. The refusal counts as
    // headway, like the keep-out veto below, so the direct walk and the backoff still engage. Key off: nothing here is read.
    std::vector<ai::StandPullIdlePack> packs;
    std::vector<uint32> entries;
    // A ring pick for a walk that wakes an idle pack: nearest pack first, the reference's ring, and a candidate checked for its own
    // floor (resolved before the policy's bound and idle-distance checks, within the step-out drop of the reference's), sight of the
    // reference, the active stand leash's clearance (matching PartyWalkAllowed in TbOrders.cpp), no keep-out or mine ring, no hazard,
    // and a navmesh route that reaches the point and passes no idle pack.
    auto pickIdleRing = [&]() -> bool
    {
        if (packs.empty())
            return false;
        size_t nearest = 0;
        for (size_t p = 1; p < packs.size(); ++p)
            if (FightTetherDist(wx, wy, wz, packs[p].x, packs[p].y, packs[p].z) < FightTetherDist(wx, wy, wz, packs[nearest].x, packs[nearest].y, packs[nearest].z))
                nearest = p;
        float const nearestYd = FightTetherDist(wx, wy, wz, packs[nearest].x, packs[nearest].y, packs[nearest].z);
        float rx = 0.0f, ry = 0.0f, rz = 0.0f;
        FightTetherReference(tether, m, rx, ry, rz);
        bool const leashed = sPlayerbotAIConfig.avoidCreatureAuras && ai::StandLeashHoldsMember(ai, bot);
        auto floorAt = [&](float px, float py, float& pz) -> bool
        {
            WorldPosition const point(bot->GetMapId(), px, py, rz);
            if (!bot->GetMap() || !point.isValid() || !point.isMmapLoaded(bot->GetInstanceId()))
                return false;
            float const groundZ = GetHeightCompat(bot->GetMap(), px, py, rz);
            if (groundZ <= INVALID_HEIGHT || std::fabs(groundZ - rz) > kStandLeashStepOutDropYd)
                return false;
            pz = groundZ;
            return true;
        };
        auto accept = [&](float px, float py, float groundZ) -> bool
        {
            float const h = 2.0f;   // eye height, the stand checks' own line
            if (!IsInLineOfSightCompat(bot->GetMap(), px, py, groundZ + h, rx, ry, rz + h))
                return false;
            if ((sPlayerbotAIConfig.avoidCreatureAuras &&
                    (leashed ? ai::StandLeashEndRinged(ai, px, py, groundZ) : ai::StandLeashEndKeepout(ai, px, py, groundZ))) ||
                StandPullWalkEntersMineRing(bot, px, py, groundZ))
                return false;
            bool atMember = false;
            if (FightTetherHazardNear(ai, bot, px, py, groundZ, atMember))
                return false;
            WorldPosition const from(bot);
            WorldPosition const to(bot->GetMapId(), px, py, groundZ);
            std::vector<WorldPosition> const route = from.GetPathTo(to, bot);
            if (route.size() < 2 || !to.IsPathTo(route) || FightTetherRouteWakesIdle(route, packs))
                return false;
            return true;
        };
        float ox = 0.0f, oy = 0.0f, oz = 0.0f;
        if (!ai::FightTetherIdleRingPick(tether, m, rx, ry, rz, FightTetherRingRadiusYd(tether, m), packs.data(), packs.size(), floorAt, accept, ox, oy, oz))
        {
            sLog.outString("TortoiseBots: the fight tether keeps %s off idle %u (%.1f yd): no clear point", bot->GetName().c_str(),
                entries[nearest], nearestYd);
            return false;
        }
        wx = ox;
        wy = oy;
        wz = oz;
        sLog.outString("TortoiseBots: the fight tether keeps %s off idle %u (%.1f yd): walk to %.1f %.1f %.1f", bot->GetName().c_str(),
            entries[nearest], nearestYd, wx, wy, wz);
        hazardAtMember = false;
        hazardNear = FightTetherHazardNear(ai, bot, wx, wy, wz, hazardAtMember);
        return true;
    };
    if (tether.idleGuard)
    {
        FightTetherIdleRead(ai, bot, packs, entries);
        if (ai::FightTetherIdleGuardWanted(tether, FightTetherWalkWakesIdle(bot, wx, wy, wz, packs)))
        {
            if (!pickIdleRing())
                return false;
        }
    }
    bool hazardShortened = false;
    if (hazardNear)
    {
        // Only the walk's end is covered: move it out to the edge of the hazard(s), on the member's side, as long as a point the
        // tether allows is left clear of every hazard. A hazard at the member's own feet is the escape action's; no point is no walk.
        if (hazardAtMember || !ShortenOutOfHazards(ai, bot, tether, m, wx, wy, wz))
            return false;
        hazardShortened = true;
        // The shortening moved the point: its floor again, wanted at the height it had (a ring pick's own), never another one.
        if (!ai::FightTetherFloorNear(wz, ai::kWalkFloorLineBandYd, wetEnd(), endFloor, wz))
            return false;
    }
    // ShortenOutOfHazards moves the point on the straight member line, off the route the guard read: a shortened point or its new
    // route can wake an idle pack, so the guard tries the same ring once more before refusing the walk.
    if (tether.idleGuard && hazardShortened &&
        ai::FightTetherIdleGuardWanted(tether, FightTetherWalkWakesIdle(bot, wx, wy, wz, packs)))
    {
        if (!pickIdleRing())
            return false;
    }
    // #1088 r3: a walk into a creature keep-out ring is never made (the host's PartyWalkAllowed refuses it too, the single check
    // point of both leash walks). The veto comes after the headway and the throttle on purpose: a blocked point is a walk that makes
    // no headway, so the existing direct walk (the reference's own spot, tried after kFightTetherDirectAfterWalks) and the backoff
    // still engage, and a member whose edge point stays ringed is not stuck retrying it forever; the retry costs one read per
    // throttle slot, not one per tick. What it must not do is hold the member's target for a move it did not make: no target hold.
    // #1083 (Gnomeregan's mine rings) is part of the same veto, on the final point and before the hold: a tether walk that crosses
    // into a live mine's ring is refused here as well, so the walk-back never leads the member into the blast.
    if ((sPlayerbotAIConfig.avoidCreatureAuras && ai::StandLeashEndKeepout(ai, wx, wy, wz)) ||
        StandPullWalkEntersMineRing(bot, wx, wy, wz))
        return false;
    // The unit the member fights: no pick and no reach toward it for a while (it was shot from outside the bound). With
    // TetherHoldAfterChecks the host stamps it only once the walk checks pass (FightTetherHoldCurrentTarget).
    if (!FightTetherHoldAwaitsWalk(tether))
    {
        Unit* const current = ai->GetAiObjectContext() ? ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() : nullptr;
        if (current)
            FightTetherHoldTarget(walked, TortoiseBots::guid::Key(current->GetGUID()), now);
    }
    return true;
}

// The tether idle guard's running walk (TortoiseBots.Run.TetherIdleGuard follow-up): the guarded move is the point generator with
// the guard's own id; its launched spline (a patrol moving onto it, or a route the core re-plans after a root or speed change) is
// read from the remaining vertices and an unsafe one is stopped.
namespace
{
// The guarded point move of the bot: its own generator id, never a destination match (an explicit order uses id 0). A point-typed
// generic movement is not a PointMovementGenerator, so the downcast is checked.
PointMovementGenerator const* FightTetherGuardGenerator(Player* bot)
{
    if (!bot || !bot->GetMotionMaster())
        return nullptr;
    MovementGenerator const* gen = bot->GetMotionMaster()->GetMovementGenerator([](MovementGenerator const* g)
    {
        PointMovementGenerator const* point = dynamic_cast<PointMovementGenerator const*>(g);
        return point && point->GetMovementGeneratorType() == POINT_MOTION_TYPE &&
            ai::FightTetherGuardOwnsMove(true, point->GetId());
    });
    return dynamic_cast<PointMovementGenerator const*>(gen);
}

// The remaining vertices of the spline the core is walking, the member first.
std::vector<WorldPosition> FightTetherRemainingRoute(Player* bot)
{
    std::vector<WorldPosition> route;
    route.emplace_back(bot);
    if (!bot->movespline)
        return route;
    auto const& spline = bot->movespline->_Spline();
    for (int32 i = std::max(0, bot->movespline->_currentSplineIdx()) + 1; i <= spline.last() && i < spline.getPointCount(); ++i)
    {
        G3D::Vector3 const& p = spline.getPoint(i);
        route.emplace_back(bot->GetMapId(), p.x, p.y, p.z);
    }
    return route;
}

// Whether the actual spline wakes an idle pack: an unstated route passes (no route to judge), its end point is checked like the
// preview's (a route moving away from a pack the member already stands inside still ends in its wake range), and so are its segments.
bool FightTetherLaunchedRouteWakesIdle(std::vector<WorldPosition> const& route, std::vector<ai::StandPullIdlePack> const& packs)
{
    if (route.size() < 2)
        return true;
    WorldPosition const& end = route.back();
    return ai::FightTetherSplineWakesIdle(end.getX(), end.getY(), end.getZ(), FightTetherRouteWakesIdle(route, packs),
        packs.data(), packs.size());
}

void FightTetherGuardStop(Player* bot, char const* reason)
{
    MotionMaster& mm = *bot->GetMotionMaster();
    mm.Clear();
    mm.Clear(MOTION_SLOT_DEFAULT);
    mm.MoveIdle();
    bot->StopMoving();
    ai::StandLeashRouteForget(bot);
    sLog.outString("TortoiseBots: the fight tether's guarded walk of %s is stopped: %s", bot->GetName().c_str(), reason);
}
}

bool ai::FightTetherIdleGuardRemember(PlayerbotAI* ai, Player* bot, float wx, float wy, float wz)
{
    (void)wx;
    (void)wy;
    (void)wz;
    if (!ai || !bot)
        return false;
    auto& routes = FightTetherGuardRoutes();
    uint64 const key = TortoiseBots::guid::Key(bot->GetGUID());
    FightTether tether;
    FightTetherMember m;
    if (!ReadFightTether(ai, bot, tether, m) || !FightTetherIdleGuardActive(tether))
    {
        routes.erase(key); // key off or no tether now: today's walk, nothing tracked
        return true;
    }
    if (routes.size() > 4096)
        routes.clear();
    if (!FightTetherGuardGenerator(bot))
    {
        routes.erase(key);
        return true; // not the guard's own point move
    }
    // The generator launches its spline on its next update; the previous movement's spline is never judged as this walk's.
    FightTetherGuardRoute& rec = routes[key];
    rec.splineId = 0;
    rec.checkedMs = WorldTimer::getMSTime();
    rec.validated = false;
    rec.pendingHoldKey = 0;
    rec.pendingHoldMs = 0;
    return true;
}

void ai::FightTetherIdleGuardSupervise(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot)
        return;
    auto& routes = FightTetherGuardRoutes();
    auto const it = routes.find(TortoiseBots::guid::Key(bot->GetGUID()));
    if (it == routes.end())
        return;
    FightTether tether;
    FightTetherMember m;
    if (!ReadFightTether(ai, bot, tether, m) || !FightTetherIdleGuardActive(tether))
    {
        routes.erase(it);
        return;
    }
    FightTetherGuardRoute& rec = it->second;
    MotionMaster& mm = *bot->GetMotionMaster();
    PointMovementGenerator const* gen = FightTetherGuardGenerator(bot);
    bool const owned = gen != nullptr;
    bool const top = owned && mm.GetCurrentMovementGenerator() == gen;
    bool const launchPending = owned && gen->HasFlag(MOVEMENTGENERATOR_FLAG_INITIALIZATION_PENDING |
        MOVEMENTGENERATOR_FLAG_INTERRUPTED | MOVEMENTGENERATOR_FLAG_DEACTIVATED | MOVEMENTGENERATOR_FLAG_FINALIZED);
    bool const splineReady = bot->movespline && !bot->movespline->Finalized();
    uint32 const splineId = splineReady ? bot->movespline->GetId() : 0;
    bool const newSpline = !rec.validated || (splineReady && splineId != rec.splineId);
    uint32 const now = WorldTimer::getMSTime();
    switch (ai::PlanFightTetherGuardRecheck(owned, top, launchPending, splineReady, newSpline, now - rec.checkedMs))
    {
        case ai::GuardedWalkRecheck::Forget:
            routes.erase(it);
            return;
        case ai::GuardedWalkRecheck::Hold:
            return;
        case ai::GuardedWalkRecheck::Wait:
            return;
        case ai::GuardedWalkRecheck::Check:
            break;
    }
    bool const launch = !rec.validated;
    std::vector<ai::StandPullIdlePack> packs;
    std::vector<uint32> entries;
    FightTetherIdleRead(ai, bot, packs, entries);
    if (!packs.empty())
    {
        std::vector<WorldPosition> const route = FightTetherRemainingRoute(bot);
        if (FightTetherLaunchedRouteWakesIdle(route, packs))
        {
            routes.erase(it);
            FightTetherGuardStop(bot, launch ? "the launched route wakes an idle pack" : "its remaining route now wakes an idle pack");
            return;
        }
    }
    if (!rec.validated && rec.pendingHoldKey)
    {
        auto& table = FightTetherWalkStateTable();
        if (table.size() > 4096)
            table.clear();
        FightTetherWalkState& walked = table[TortoiseBots::guid::Key(bot->GetGUID())];
        FightTetherHoldTarget(walked, rec.pendingHoldKey, rec.pendingHoldMs);
    }
    rec.pendingHoldKey = 0;
    rec.pendingHoldMs = 0;
    rec.splineId = splineId;
    rec.checkedMs = now;
    rec.validated = true;
}
