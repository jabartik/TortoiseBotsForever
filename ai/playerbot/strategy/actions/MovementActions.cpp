
#include "playerbot/GroupMembers.h"
#include "playerbot/TaxiRouteGuard.h"
#include "playerbot/playerbot.h"
#include "playerbot/GuildOrderSources.h"
#include "playerbot/PerformanceMonitor.h"
#include "AttackAction.h"
#include "MovementActions.h"
#include "playerbot/strategy/values/AttackersValue.h"
#include "playerbot/strategy/values/DpsTargetValue.h"
#include "playerbot/strategy/values/PossibleAttackTargetsValue.h"
#include "playerbot/strategy/values/TargetValue.h"
#include "playerbot/policy/combat/RangedApproachPolicy.h"
#include "playerbot/policy/combat/OwnSideReachPolicy.h"
#include "playerbot/ReachChaseAngle.h"
#include "playerbot/CastCancelLog.h"
#include "BossTacticsActions.h"
#include "FollowActions.h"
#include "playerbot/BossStandPolicy.h"
#include "playerbot/BossTacticsStand.h"
#include "MotionMaster.h"
#include "MovementGenerator.h"
#include "ObjectAccessor.h"
#include "playerbot/FleeManager.h"
#include "playerbot/FightTetherGlue.h"
#include "playerbot/LedgeHoldGlue.h"
#include "playerbot/SideRoomGlue.h"
#include "playerbot/StandLeashSummonGlue.h"
#include "playerbot/FollowShutDoorGlue.h"
#include "playerbot/LeadWayGlue.h"
#include "runtime/DungeonRunPolicy.h"
#include "../../../../runtime/RunTrace.h"
#include "../../../../runtime/MeshHolePolicy.h"
#include "../../../../runtime/PathRequestSwitch.h"
#include "../../../../runtime/policy/OrderGuardPolicy.h"
#include "playerbot/LootObjectStack.h"
#include "../../../../runtime/RemoteCommanderTasks.h"
#include "../../../../runtime/RemoteCommanderPolicy.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/DungeonPlanMgr.h"
#include "playerbot/DungeonFollowStallPolicy.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/values/PositionValue.h"
#include "playerbot/strategy/values/Stances.h"
#include "playerbot/strategy/values/Formations.h"
#include "playerbot/ExitTriggerSpotPolicy.h"
#include "playerbot/policy/move/RunFollowTrailPolicy.h"
#include "playerbot/policy/move/RunSwimFollowPolicy.h"
#include "playerbot/FormationStationPolicy.h"
#include "ChaseMovementGenerator.h"
#include "FollowMovementGenerator.h"
#include "PointMovementGenerator.h"
#include "MoveSplineInit.h"
#include "MoveSpline.h"
#include "playerbot/TravelMgr.h"
#include "host/travel/TbTravelNodeCore.h"
#include "host/travel/TbAsyncTravelPathRequest.h"
#include "host/TbActionHelpers.h"
#include "host/TbGroundFollowWalk.h"
#include "host/TbHostWalkFloor.h"
#include "host/TbGuidKey.h"
#include "host/TbAoeKeepLanding.h"
#include "host/TbGameObjectUse.h"
#include "host/TbAreaTriggerUse.h"
#include "host/TbPerfGuard.h"
#include "host/TbSwimState.h"
#include "host/run/TbRunFollowLiquid.h"
#include "host/run/TbRunLiquid.h"
#include "host/run/TbRunHooks.h"      // BotInLiveRun
#include "host/run/TbRunTuning.h"     // ChaseSlotFloorOn
#include "host/bg/TbBgObjective.h"
#include "playerbot/GrindSpotPolicy.h"
#include "playerbot/TravelRepickPolicy.h"
#include "playerbot/TravelRouteCachePolicy.h"
#include "playerbot/policy/travel/TravelRoutePolicy.h"
#include "playerbot/AvoidAoePolicy.h"
#include "playerbot/PullAggroEstimatePolicy.h" // AggroWakeRangeYd: the pack guard of the step out of an effect
#include "host/run/TbRunPlan.h"            // NoteCloudStep
#include "playerbot/strategy/values/NearestGameObjects.h"
#include "playerbot/strategy/values/PossibleTargetsValue.h"
#include "playerbot/PoolFleePolicy.h"
#include "playerbot/strategy/generic/FleeStrategy.h"   // #1317: the solo pack reader
#include "playerbot/strategy/generic/PullStrategy.h"
#include <optional>
#include "playerbot/CastKeepsRunningPolicy.h"
#include "playerbot/JumpPolicy.h"
#include "GameTime.h"
#include "../../../../runtime/policy/movement/WalkModePolicy.h"
#include "../../../../runtime/policy/movement/TransportFollowPolicy.h"
#include "playerbot/policy/travel/TransportWaitPolicy.h" // the stop's own exit walks the ride's ground edge search
#include "host/TbHostTransport.h"
#include "playerbot/SwimPathPolicy.h"
#include "playerbot/policy/move/UnderwaterShorePolicy.h"
#include "playerbot/policy/move/BotSwimPolicy.h"
#include "playerbot/policy/move/LeadRoutePolicy.h"
#include "../../../../runtime/DungeonRunTuning.h" // TortoiseBots.Run.HoldUnreachableLead
#include "playerbot/policy/move/PathTurnSmoothingPolicy.h"
#include "SpellAuraDefines.h"
#include "playerbot/MoveFailNotePolicy.h"
#include "playerbot/PlaceUnstickPolicy.h"
#include "playerbot/policy/travel/TravelGraphGenPolicy.h" // the isolation probe's nearest-poly ceiling
#include "playerbot/policy/travel/WalkTargetOffsetPolicy.h"
#include "playerbot/policy/travel/TravelLinkPolicy.h"
#include "playerbot/policy/travel/TravelInstancePolicy.h"
#include "UseMeetingStoneAction.h"
#include "PathGenerator.h"
#include "Pet.h"
#include "playerbot/TravelLegChainPolicy.h"
// The stored route only says where to go: the dispatch replays the leg over
// the live navmesh and walks the mesh's answer (RouteReplayPolicy.h).
#include "playerbot/RouteReplayPolicy.h"
#include "playerbot/strategy/actions/MoveToTravelTargetAction.h"
#include "playerbot/MagmaHazardPolicy.h"
#include "playerbot/MovementReasonLogPolicy.h"
// The shared checked step's verdict (WalkChecked below).
#include "playerbot/LandWalkPolicy.h"
#include "playerbot/BoundRunMapGuard.h"
#include "../../../../runtime/CommandedGroupQuery.h"
#include "host/ModuleLog.h"
#include "VMapFactory.h"
#include "playerbot/BotActionLog.h"
#include "DB2Stores.h"
#include "PetPackets.h"
#include "playerbot/policy/travel/PointDangerPolicy.h"
#include "playerbot/policy/combat/RunnerLiquidPolicy.h"
#include "playerbot/policy/combat/MoveOutCollisionPolicy.h"
#include "playerbot/policy/combat/FleeClearIdlePolicy.h"
#include "playerbot/policy/move/FloorLevelPolicy.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>
#include <unordered_map>
#include "Phasing/PhasingHandler.h"

using namespace ai;

void ai::NoteFollowPlace(Player* bot, Unit* leader, float x, float y, float z, char const* why)
{
    if (TortoiseBots::RunTraceService::Instance().Active())
        TortoiseBots::RunTraceService::Instance().NoteFollowPlace(bot, leader, x, y, z, why);
}

void ai::LogMovementReason(PlayerbotAI* ai, Player* bot, char const* actionName, char const* kind,
    uint32 mapId, float x, float y, float z)
{
    if (!ai || !bot || !sPlayerbotAIConfig.movementReasonLog)
        return;
    if (!ai::MovementReasonLogApplies(true, bot->IsInCombat(), bot->GetGroup() != nullptr))
        return;
    AiObjectContext* context = ai->GetAiObjectContext();
    if (!context)
        return;
    LastMovement& lastMove = context->GetValue<LastMovement&>("last movement")->Get();
    uint32 const nowMs = WorldTimer::getMSTime();
    if (!ai::MovementReasonLogDue(lastMove.movementReasonLog, nowMs))
        return;
    float const distance = ai::MovementReasonLogDistance(bot->GetPositionX(), bot->GetPositionY(),
        bot->GetPositionZ(), x, y, z);
    sLog.outString("TortoiseBots: move-reason bot=%s action=%s kind=%s target=%.1f %.1f %.1f map=%u dist=%.1f suppressed=%u",
        bot->GetName().c_str(), actionName ? actionName : "?", kind ? kind : "?", x, y, z, mapId,
        distance, lastMove.movementReasonLog.suppressed);
    lastMove.movementReasonLog.suppressed = 0;
}

namespace
{
    // The route guard's liquid vocabulary: its type flags are the classic map's bits.
    uint32 ClassicLiquidFlags(EnumFlag<map_liquidHeaderTypeFlags> flags)
    {
        uint32 legacy = 0;
        if (flags.HasFlag(map_liquidHeaderTypeFlags::Water)) legacy |= 0x08;
        if (flags.HasFlag(map_liquidHeaderTypeFlags::Ocean)) legacy |= 0x02;
        if (flags.HasFlag(map_liquidHeaderTypeFlags::Magma)) legacy |= 0x01;
        if (flags.HasFlag(map_liquidHeaderTypeFlags::Slime)) legacy |= 0x04;
        if (flags.HasFlag(map_liquidHeaderTypeFlags::DarkWater)) legacy |= 0x10;
        return legacy;
    }

    // The core's liquid status at a point, every liquid type.
    ZLiquidStatus TerrainLiquidStatus(TerrainInfo const* terrain, float x, float y, float z, LiquidData* data = nullptr)
    {
        return const_cast<TerrainInfo*>(terrain)->GetLiquidStatus(PhasingHandler::GetEmptyPhaseShift(), terrain->GetId(), x, y, z,
            map_liquidHeaderTypeFlags::AllLiquids, data);
    }

    // Swim-depth water at a point (the classic rule: the column is deeper than the body's radius).
    bool TerrainSwimmable(TerrainInfo const* terrain, float x, float y, float z, float radius = 1.5f, LiquidData* data = nullptr)
    {
        LiquidData local;
        LiquidData* liquid = data ? data : &local;
        ZLiquidStatus const status = TerrainLiquidStatus(terrain, x, y, z, liquid);
        if (status == LIQUID_MAP_IN_WATER || status == LIQUID_MAP_UNDER_WATER || status == LIQUID_MAP_WATER_WALK ||
            (status == LIQUID_MAP_ABOVE_WATER && liquid->level + 0.6f >= z))
            return liquid->level - liquid->depth_level > radius;
        return false;
    }

    // The run swim rule's water at a point (TbRunLiquid.h SwimWaterOf, with DungeonRunSwim on): a liquid present there that is
    // no magma and no dark water and whose type record names no damage spell. Water, ocean, a cave pool the game stores as slime
    // without damage and an untyped liquid pass; a damaging one does not.
    // The swim rule's kind test over one liquid read (a liquid is present in `data`).
    bool RunSwimWaterOfData(LiquidData const& data)
    {
        if (data.type_flags.HasFlag(map_liquidHeaderTypeFlags::Magma) ||
            data.type_flags.HasFlag(map_liquidHeaderTypeFlags::DarkWater))
            return false;
        if (LiquidTypeEntry const* type = sLiquidTypeStore.LookupEntry(data.entry))
            return type->SpellID == 0;
        return true;
    }

    bool RunSwimWaterAt(TerrainInfo const* terrain, float x, float y, float z)
    {
        LiquidData data{};
        ZLiquidStatus const status = TerrainLiquidStatus(terrain, x, y, z, &data);
        if (status == LIQUID_MAP_NO_WATER)
            return false;
        return RunSwimWaterOfData(data);
    }

    bool SwimApproachWaterAt(TerrainInfo const* terrain, float x, float y, float z, float bodyHeight,
        bool allowAboveSurface = true, bool playerSwim = false, Unit* phaseGuide = nullptr)
    {
        LiquidData liquid{};
        ZLiquidStatus const status = const_cast<TerrainInfo*>(terrain)->GetLiquidStatus(
            phaseGuide ? phaseGuide->GetPhaseShift() : PhasingHandler::GetEmptyPhaseShift(),
            terrain->GetId(), x, y, z, {}, &liquid, bodyHeight);
        if ((phaseGuide ? !(status & ai::kSwimLiquidStatus) : status == LIQUID_MAP_NO_WATER) ||
            !(allowAboveSurface || z <= liquid.level) ||
            ((!allowAboveSurface || playerSwim) && !RunSwimWaterOfData(liquid)))
            return false;
        return ai::SwimApproachSample(status, playerSwim ? ai::kLiquidTypeWater : ClassicLiquidFlags(liquid.type_flags),
            z, liquid.level, liquid.depth_level, bodyHeight, phaseGuide != nullptr);
    }

    // Whether every sample of the line from -> to lies in the run's swim water (at most 1.5 yd apart, both ends included): the
    // lead's line a member follows when its own core route is clipped (SwimHandoffLeadRouteAllowed).
    bool RunSwimLineInWater(TerrainInfo const* terrain, WorldPosition const& from, WorldPosition const& to)
    {
        constexpr float kStepYd = 1.5f;
        float const dx = to.getX() - from.getX(), dy = to.getY() - from.getY(), dz = to.getZ() - from.getZ();
        float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
        std::uint32_t const steps = static_cast<std::uint32_t>(std::ceil(length / kStepYd));
        for (std::uint32_t i = 0; i <= steps; ++i)
        {
            float const t = steps == 0 ? 0.0f : static_cast<float>(i) / static_cast<float>(steps);
            if (!RunSwimWaterAt(terrain, from.getX() + dx * t, from.getY() + dy * t, from.getZ() + dz * t))
                return false;
        }
        return true;
    }

    // Whether a creature hostile to the bot whose own combat reach touches the line, or a hazard whose range covers it, stands
    // on the line from -> to: the rules ClipPath applies to a route point (TravelNode.cpp ClipPath), read at every 1.5-yd
    // sample. ClipPath itself cannot screen this line: its window start skips the bot's own spot, so a two-point line keeps
    // only its end and every hostile or hazard on the way would go unseen.
    bool RunLeadLineBlocked(PlayerbotAI* ai, Unit* mover, bool ignoreEnemyTargets, WorldPosition const& from,
        WorldPosition const& to)
    {
        AiObjectContext* context = ai->GetAiObjectContext();
        std::list<ObjectGuid> targets;
        if (!ai->IsStateActive(BotState::BOT_STATE_COMBAT) && !ai->GetBot()->isDead() && !ignoreEnemyTargets)
            targets = AI_VALUE_LAZY(std::list<ObjectGuid>, "possible attack targets");
        std::list<HazardPosition> const hazards = AI_VALUE(std::list<HazardPosition>, "hazards");
        constexpr float kStepYd = 1.5f;
        float const dx = to.getX() - from.getX(), dy = to.getY() - from.getY(), dz = to.getZ() - from.getZ();
        float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
        std::uint32_t const steps = static_cast<std::uint32_t>(std::ceil(length / kStepYd));
        for (std::uint32_t i = 0; i <= steps; ++i)
        {
            float const t = steps == 0 ? 0.0f : static_cast<float>(i) / static_cast<float>(steps);
            WorldPosition const p(mover->GetMapId(), from.getX() + dx * t, from.getY() + dy * t, from.getZ() + dz * t);
            for (HazardPosition const& hazard : hazards)
                if (p.sqDistance(hazard.first) <= hazard.second * hazard.second)
                    return true;
            for (ObjectGuid const& guid : targets)
            {
                if (!guid.IsCreature())
                    continue;
                Unit* const unit = ai->GetUnit(guid);
                if (!unit || unit->isDead() || unit->GetLevel() > mover->GetLevel() + 5)
                    continue;
                float const range = unit->GetCombatReach();
                if (WorldPosition(unit).sqDistance(p) > range * range)
                    continue;
                if (!unit->IsHostileTo(mover) || !unit->IsWithinLOSInMap(mover))
                    continue;
                return true;
            }
        }
        return false;
    }

    // A member's run lead: the bot-led run's leader when it is another player in the world. No lead for the lead itself.
    Player* RunLeadOf(Player* bot, PlayerbotAI* ai)
    {
        ObjectGuid const guid = TortoiseBots::BotCommands::BotLedRunLead(bot);
        if (guid.IsEmpty() || guid == bot->GetGUID())
            return nullptr;
        Unit* const unit = ai->GetUnit(guid);
        if (!unit || !unit->IsPlayer() || !unit->IsInWorld() || unit == bot)
            return nullptr;
        return unit->ToPlayer();
    }

    // TortoiseBots.Run.HoldUnreachableLead (LeadRoutePolicy.h): the run lead this `follow` / `reach leader` walk is held against: a
    // fighting one, or one whose fight refused the walk a moment ago.
    Player* LeadHoldingWalk(Player* bot, PlayerbotAI* ai, std::string const& action, ai::LeadRouteRefusal const& refusal, std::uint32_t nowMs)
    {
        if (!TortoiseBots::DungeonRun::Tuning().holdUnreachableLead || (action != "follow" && action != "reach leader"))
            return nullptr;
        Player* const lead = RunLeadOf(bot, ai);
        if (!lead || lead->FindMap() != bot->FindMap() || !ai::LeadRouteHoldApplies(refusal, lead->IsInCombat(), bot->GetMapId(), nowMs))
            return nullptr;
        return lead;
    }

    ai::LeadRoutePoint LeadRoutePointOf(Player const* player)
    {
        return { player->GetPositionX(), player->GetPositionY(), player->GetPositionZ() };
    }

    // Judged by the route's own points: a node route leaves no path type.
    bool RouteLeadsAwayFrom(Player* bot, Player* lead, TravelPath& route, WorldPosition const& goal)
    {
        std::vector<ai::LeadRoutePoint> points;
        for (PathNodePoint const& p : route.getPath())
            points.push_back({ p.point.getX(), p.point.getY(), p.point.getZ() });
        return ai::LeadRouteLeadsAway(points, { goal.getX(), goal.getY(), goal.getZ() }, LeadRoutePointOf(lead), LeadRoutePointOf(bot),
            sPlayerbotAIConfig.spellDistance);
    }

    // The map's own height with the bot's retry of a vmap miss at the full search distance.
    float MapHeight(Map* map, float x, float y, float z, bool vmap = true, float maxSearchDist = DEFAULT_HEIGHT_SEARCH)
    {
        PhaseShift const& phaseShift = PhasingHandler::GetEmptyPhaseShift();
        float height = map->GetHeight(phaseShift, x, y, z + 2.0f, vmap, maxSearchDist);
        if (vmap && height <= INVALID_HEIGHT)
            height = map->GetHeight(phaseShift, x, y, z + 2.0f, vmap, 10000.0f);
        return height;
    }

    // Same-level floor height query (FloorLevelPolicy.h): searches downward from refZ + headroom
    // with vmaps enabled and no 10000 yd retry, rejecting points whose floor differs by more than
    // maxStepYd from refZ.
    bool SameLevelFloorHeight(Map* map, float x, float y, float refZ, float& outZ,
        float maxStepYd = ai::kFloorMaxStepYd)
    {
        if (!map || !MaNGOS::IsValidMapCoord(x, y, refZ))
            return false;
        PhaseShift const& phaseShift = PhasingHandler::GetEmptyPhaseShift();
        return ai::ResolveFloorHeightAtLevel(refZ, x, y, outZ,
            [map, &phaseShift](float qx, float qy, float startZ, float maxDist)
            {
                return map->GetHeight(phaseShift, qx, qy, startZ, true, maxDist);
            },
            ai::kFloorSearchHeadroomYd, maxStepYd);
    }

    bool MapLineOfSight(Map const* map, float x1, float y1, float z1, float x2, float y2, float z2, bool checkDynLos = true)
    {
        return map->isInLineOfSight(PhasingHandler::GetEmptyPhaseShift(), x1, y1, z1, x2, y2, z2,
            checkDynLos ? LINEOFSIGHT_ALL_CHECKS : LINEOFSIGHT_CHECK_VMAP, VMAP::ModelIgnoreFlags::Nothing);
    }

    bool RunFollowFloorSupported(Player* bot, WorldPosition const& point)
    {
        Map* const map = bot->GetMap();
        constexpr float tolerance = 2.5f;
        auto const supports = [&](float floor)
        {
            return floor <= point.z + 0.5f && ai::FloorHeightOnSameLevel(point.z, floor, tolerance);
        };
        if (supports(map->GetHeight(bot->GetPhaseShift(), point.x, point.y, point.z + 2.0f, true, 4.5f)))
            return true;
        // On a steep model the usual ray can start inside it and hit the terrain below.
        constexpr float headroom = 8.0f;
        float const rayZ = point.z + headroom;
        float const depth = headroom + tolerance;
        float const model = VMAP::VMapFactory::createOrGetVMapManager()->getHeight(
            map->GetId(), point.x, point.y, rayZ, depth);
        if (supports(model))
            return true;
        return supports(map->GetHeight(bot->GetPhaseShift(), point.x, point.y, rayZ, true, depth));
    }

    // The first point on the line that hits a static model; false and an untouched destination when the line is clear.
    bool LineHitPosition(Map* map, float srcX, float srcY, float srcZ, float& destX, float& destY, float& destZ, float modifyDist)
    {
        float hitX = destX, hitY = destY, hitZ = destZ;
        bool const hit = map->getObjectHitPos(PhasingHandler::GetEmptyPhaseShift(), srcX, srcY, srcZ, destX, destY, destZ,
            hitX, hitY, hitZ, modifyDist);
        if (hit)
        {
            destX = hitX;
            destY = hitY;
            destZ = hitZ;
        }
        return hit;
    }

    float BoundingRadius(WorldObject const* obj)
    {
        if (Unit const* unit = obj->ToUnit())
            return unit->GetBoundingRadius();
        return DEFAULT_PLAYER_BOUNDING_RADIUS;
    }
}

// A damaging liquid at a point (RunnerLiquidPolicy.h): the point lies in the liquid (or within a jump above its surface, the run
// liquid rule's level slack; the status BITS, as the host's liquid rule reads it) and the liquid is magma, dark water, or one whose type record names a damage spell: the liquids the
// run's swim rule refuses (RunSwimWaterAt is the complement among the liquids present). Water, ocean and a cave pool stored as
// slime without a damage spell are no damage.
// Eye height for the exit point's line of sight, yards.
static constexpr float kExitSightHeightYd = 1.5f;

static bool RunDamagingLiquidAt(TerrainInfo const* terrain, float x, float y, float z)
{
    // ONE terrain read: presence by the status bits (the core ORs OCEAN_FLOOR in near a pool's floor), then the liquid's own kind.
    LiquidData data{};
    ZLiquidStatus const status = TerrainLiquidStatus(terrain, x, y, z, &data);
    if (!ai::LiquidPresentAt(static_cast<uint32>(status), data.level, z))
        return false;
    return !RunSwimWaterOfData(data);
}

ai::RunnerChase ai::RunnerChaseNow(Player* bot, Unit* target)
{
    if (!bot || !target || !bot->GetMap())
        return ai::RunnerChase::Chase;
    TerrainInfo const* terrain = bot->GetMap()->GetTerrain();
    if (!terrain)
        return ai::RunnerChase::Chase;
    auto const damagingAt = [terrain](float x, float y, float z) { return RunDamagingLiquidAt(terrain, x, y, z); };
    return ai::DecideRunnerChase(true, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
        target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(), damagingAt);
}

ai::RunnerChase ai::DecideRunnerChaseAt(Player* bot, Unit* target, bool runner, float& exitX, float& exitY, float& exitZ,
    ai::DryExitCache& cache)
{
    ai::RunnerChase decision = runner ? ai::RunnerChaseNow(bot, target) : ai::RunnerChase::Chase;   // the terrain is read for a runner only
    if (decision != ai::RunnerChase::WalkOut)
    {
        ai::DryExitCacheDrop(cache);                        // out of the liquid (or no runner): the next wet spell searches afresh
        return decision;
    }
    uint32 const nowMs = WorldTimer::getMSTime();
    if (ai::DryExitCacheNoneHeld(cache, nowMs))
        return ai::RunnerChase::Stop;                       // no exit a moment ago (or its walk was refused): no search this tick
    if (ai::DryExitCacheUsable(cache, nowMs, bot->GetPositionX(), bot->GetPositionY()))
    {
        exitX = cache.x;
        exitY = cache.y;
        exitZ = cache.z;
        return decision;
    }
    // The bot itself stands in the liquid: the nearest dry floor point around it, with line of sight from the bot (one with no
    // dry point found stops it instead). Kept while the bot stays wet (ai::DryExitCache).
    Map* const map = bot->GetMap();
    TerrainInfo const* const terrain = map->GetTerrain();
    auto const damagingAt = [terrain](float x, float y, float z) { return RunDamagingLiquidAt(terrain, x, y, z); };
    auto const floorAt = [map](float x, float y, float zHint)
    {
        float const h = GetHeightCompat(map, x, y, zHint, true, 10.0f);
        return h > INVALID_HEIGHT ? h : std::numeric_limits<float>::quiet_NaN();
    };
    float const eyeX = bot->GetPositionX(), eyeY = bot->GetPositionY(), eyeZ = bot->GetPositionZ() + kExitSightHeightYd;
    auto const visible = [map, eyeX, eyeY, eyeZ](float x, float y, float z)
    {
        return MapLineOfSight(map, eyeX, eyeY, eyeZ, x, y, z + kExitSightHeightYd);
    };
    if (!ai::FindDryExitPoint(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), floorAt, damagingAt, visible,
            exitX, exitY, exitZ))
    {
        ai::DryExitCacheHoldNone(cache, nowMs);
        return ai::RunnerChase::Stop;
    }
    ai::DryExitCacheSet(cache, exitX, exitY, exitZ, nowMs);
    return decision;
}

// ---- #1265: one AI rule for every bot: leave the magma ----
// The liquid of the rule at a point: its CONTACT (the status bits the core's own lava damage reads, no slack above the surface) and its
// kind: magma, or a liquid whose type record names a damage spell. Water, plain slime and dark water are none of it.
static bool LeaveContactAt(TerrainInfo const* terrain, float x, float y, float z)
{
    LiquidData data{};
    ZLiquidStatus const status = TerrainLiquidStatus(terrain, x, y, z, &data);
    uint32 const bits = static_cast<uint32>(status);
    if (!(bits & ai::kLiquidInBits))
        return false;
    LiquidTypeEntry const* type = sLiquidTypeStore.LookupEntry(data.entry);
    return ai::LeaveLiquidDamaging(bits, data.type_flags.HasFlag(map_liquidHeaderTypeFlags::Magma), type && type->SpellID != 0);
}

// The same kind, read as the exit search needs it: a floor point within a jump above the surface is not dry (the run liquid rule's slack).
static bool LeaveLiquidNearAt(TerrainInfo const* terrain, float x, float y, float z, bool atTrackHeight = false)
{
    LiquidData data{};
    ZLiquidStatus const status = TerrainLiquidStatus(terrain, x, y, z, &data);
    auto const bits = static_cast<uint32>(status);
    if (!(atTrackHeight ? ai::LiquidPresentAtTrackHeight(bits, data.level, z) : ai::LiquidPresentAt(bits, data.level, z)))
        return false;
    LiquidTypeEntry const* type = sLiquidTypeStore.LookupEntry(data.entry);
    return data.type_flags.HasFlag(map_liquidHeaderTypeFlags::Magma) || (type && type->SpellID != 0);
}

bool ai::DamagingLiquidAtPoint(Player* bot, float x, float y, float z)
{
    TerrainInfo const* terrain = bot && bot->GetMap() ? bot->GetMap()->GetTerrain() : nullptr;
    return terrain && LeaveContactAt(terrain, x, y, z);
}

// A boss tactic's own movement holds the bot (the slice's boss tactics; no such owner in the other build).
static bool LeaveBossMoves(PlayerbotAI* ai, Player* bot)
{
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
    return ai::BossMovementOwnedByTactics(ai, bot);
#else
    (void)ai;
    (void)bot;
    return false;
#endif
}

// A running bot always moves a little between the read and its stop, and the launch starts the line at its real place. Only a stop
// that put it somewhere else makes the checked line worthless.
static bool WalkStartLeft(Player* bot, G3D::Vector3 const& start)
{
    constexpr float kStopRunOutYd = 2.0f;
    return (WorldPosition(bot).getVector3() - start).squaredLength() > kStopRunOutYd * kStopRunOutYd;
}

static std::vector<AoeHazardCircle> const* GroundWalkClouds(PlayerbotAI* ai, Player* bot)
{
    if (bot->IsFlying() || bot->IsInFlight() || bot->GetTransport() || !bot->GetMap())
        return nullptr;
    bool const firmClouds = TortoiseBots::DungeonRun::Tuning().hazardWalkOutFirm &&
        TortoiseBots::aoe::KeepLandingOn(bot) && CloudWalkAppliesTo(PlayerbotAI::IsHeal(bot, true));
    if (!firmClouds && (!bot->GetMap()->IsDungeon() || bot->GetMap()->IsRaid()))
        return nullptr;

    auto const& clouds = CreatureGroundCloudsThisTurn(ai, bot, !firmClouds);
    if (clouds.empty() || (!firmClouds && LeaveBossMoves(ai, bot)))
        return nullptr;
    return &clouds;
}

static bool WalkCloudLandingRefused(PlayerbotAI* ai, Player* bot, G3D::Vector3 const& end,
    std::optional<AoePoint> start = std::nullopt)
{
    auto const* clouds = GroundWalkClouds(ai, bot);
    if (!clouds)
        return false;
    AoePoint const from = start.value_or(AoePoint{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()});
    AoePoint const to{end.x, end.y, end.z};
    if (CorpseCloudWalkEnters(*clouds, from, to) && !LeaveBossMoves(ai, bot))
        return true;
    return CloudWalkEnters(true, *clouds, from, to) && (!bot->IsInCombat() || !PlayerbotAI::IsTank(bot));
}

// #1265: the magma on a route walked from the bot's spot, read the one way for starting a walk and for keeping it (the liquid and the slack of
// the exit search: magma or a liquid that names a damage spell).
static ai::MagmaStretches MagmaOnWalk(Player* bot, std::vector<ai::MagmaPoint> const& route)
{
    TerrainInfo const* const terrain = bot->GetMap()->GetTerrain();
    ai::MagmaPoint start;
    start.x = bot->GetPositionX();
    start.y = bot->GetPositionY();
    start.z = bot->GetPositionZ();
    return ai::RouteMagmaStretches(start, route, [terrain](ai::MagmaPoint const& m) { return LeaveLiquidNearAt(terrain, m.x, m.y, m.z); });
}

// The mesh route to (x, y, z) as a walk would take it. Empty: no route to read.
static std::vector<ai::MagmaPoint> MagmaMeshRoute(Player* bot, float x, float y, float z)
{
    PathGenerator path(bot);
    path.CalculatePath(x, y, z, false);
    std::vector<ai::MagmaPoint> route;
    Movement::PointsArray const& meshPoints = path.GetPath();
    if (meshPoints.size() < 2)
        return route;
    route.reserve(meshPoints.size());
    for (G3D::Vector3 const& p : meshPoints)
    {
        ai::MagmaPoint m;
        m.x = p.x;
        m.y = p.y;
        m.z = p.z;
        route.push_back(m);
    }
    return route;
}

// A point walk that ends this near the follow target is the walk to him.
static constexpr float kFollowWalkEndYd = 10.0f;

// The walk under way, judged by the rule that would have let it start (MagmaHazardPolicy.h MagmaWalkAllowed / MagmaFollowAllowed) over the
// points the core still walks. True: it goes on to its dry end.
static bool WalkUnderWayAllowed(PlayerbotAI* ai, Player* bot)
{
    auto const& spline = bot->movespline->_Spline();
    std::vector<ai::MagmaPoint> route;
    for (int32 i = std::max(0, bot->movespline->_currentSplineIdx()) + 1; i <= spline.last() && i < spline.getPointCount(); ++i)
    {
        G3D::Vector3 const& p = spline.getPoint(i);
        ai::MagmaPoint m;
        m.x = p.x;
        m.y = p.y;
        m.z = p.z;
        route.push_back(m);
    }
    if (route.empty())
        return false;
    uint32 const generator = bot->GetMotionMaster()->GetCurrentMovementGeneratorType();
    bool follows = generator == FOLLOW_MOTION_TYPE;
    if (!follows && generator == POINT_MOTION_TYPE)
    {
        Unit* const leader = ai->GetAiObjectContext()->GetValue<Unit*>("follow target")->Get();
        if (leader && leader != bot && leader->IsInWorld() && leader->GetMapId() == bot->GetMapId())
        {
            float const dx = leader->GetPositionX() - route.back().x, dy = leader->GetPositionY() - route.back().y;
            follows = dx * dx + dy * dy <= kFollowWalkEndYd * kFollowWalkEndYd;
        }
    }
    ai::MagmaStretches const ahead = MagmaOnWalk(bot, route);
    // The speed of the spline under way: the health a follow costs is what he really takes to cross.
    if (follows)
        return ai::MagmaFollowAllowed(ahead, bot->movespline->Velocity(), bot->GetHealth(), bot->GetMaxHealth(), true);
    return ai::MagmaWalkAllowed(ahead, ai::kMagmaChaseCrossYd, true);
}

bool ai::LeaveMagmaWantedNow(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot || !bot->IsInWorld() || !sServerFacade.IsAlive(bot) || bot->IsBeingTeleported() || bot->GetTransport() ||
        bot->IsFlying() || bot->IsInFlight())
        return false;
    // The one read a bot that stands dry pays: the core keeps the liquid status of the bot's own position with the position.
    if (!(static_cast<uint32>(bot->GetLiquidStatus()) & ai::kLiquidInBits))
        return false;
    Map* const map = bot->GetMap();
    TerrainInfo const* const terrain = map ? map->GetTerrain() : nullptr;
    if (!terrain)
        return false;
    ai::LeaveMagmaGate gate;
    gate.alive = true;
    gate.damagingContact = LeaveContactAt(terrain, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    if (!gate.damagingContact)
        return false;
    gate.canMove = ai->CanMove(true);   // the run's revive hold does not keep a bot in the fire
    gate.onVehicle = bot->GetVehicle() != nullptr;
    gate.fireImmune = bot->IsImmunedToDamage(SPELL_SCHOOL_MASK_FIRE);   // lava is fire: a bot immune to it burns nothing
    // A walk under way that the walk rule takes (it is short enough from here and ends dry) is finished, not turned back in the middle.
    bool const moving = bot->movespline && bot->movespline->Initialized() && !bot->movespline->Finalized();
    if (moving)
    {
        gate.bossMoves = LeaveBossMoves(ai, bot);
        gate.walkAllowed = WalkUnderWayAllowed(ai, bot);
    }
    LastMovement const& lastMove = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    gate.playerOrderRecent = lastMove.playerOrderMs != 0 &&
        static_cast<uint32>(WorldTimer::getMSTime() - lastMove.playerOrderMs) < ai::kLeaveMagmaPlayerOrderMs;
    return ai::LeaveMagmaWanted(gate);
}

// The exit latch (RunnerLiquidPolicy.h ExitLatch): true while the way out of a damaging liquid is under way and a move that is not the exit's own
// would replace, stop or turn it. A bot with no exit under way pays one load. A player's order since the start and a boss tactic's own
// movement release it; so does the bot's standing dry (the latch then notes when it left: the personal chase wait reads that).
bool ai::ExitLatchBlocks(PlayerbotAI* ai, Player* bot)
{
    LastMovement& lastMove = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    ai::ExitLatch& latch = lastMove.exitLatch;
    if (!latch.started)
        return false;
    uint32 const nowMs = WorldTimer::getMSTime();
    bool const inContact = (static_cast<uint32>(bot->GetLiquidStatus()) & ai::kLiquidInBits) != 0;
    bool const playerOrdered = lastMove.playerOrderMs != 0 && static_cast<int32>(lastMove.playerOrderMs - latch.startMs) >= 0;
    bool const released = playerOrdered || (latch.started && LeaveBossMoves(ai, bot));
    return latch.Blocks(nowMs, inContact, released);
}

static bool RouteEntersMagma(Player* bot, const WorldPosition& startPos, TravelPath& movePath, WorldPosition& magmaAt);
static void NoteMagmaSeenOnMap(uint32 mapId);

// The real way to an exit point, for the exit search: the length of the mesh route from the bot's spot, or -1 when it is no way out. It must end
// within kLeaveExitEndYd of the point in 3D (a rock in the pool the mesh does not reach is refused: the route ends at the shore) and pass the
// run's own exit judge (TbRunLiquid.h ExitPrefix): one wet stretch from the start, at most kExitPrefixMaxYd to the first dry point, a dry end.
// A sample is wet with the same slack above the surface as the exit search (a shallow pool whose floor rises to its surface is wet all the
// way, not dry-then-wet), and the liquid is magma or a damage-spell liquid.
static float LeaveExitWayYd(Player* bot, float x, float y, float z)
{
    PathGenerator path(bot);
    path.CalculatePath(x, y, z, false);
    Movement::PointsArray const& meshPoints = path.GetPath();
    if (meshPoints.size() < 2)
        return -1.0f;
    G3D::Vector3 const& end = meshPoints.back();
    float const ex = end.x - x, ey = end.y - y, ez = end.z - z;
    if (std::sqrt(ex * ex + ey * ey + ez * ez) > ai::kLeaveExitEndYd)
        return -1.0f;
    TerrainInfo const* terrain = bot->GetMap()->GetTerrain();
    std::vector<G3D::Vector3> way;
    way.reserve(meshPoints.size() + 1);
    way.push_back(G3D::Vector3(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()));
    way.insert(way.end(), meshPoints.begin(), meshPoints.end());
    return TortoiseBots::run::liquid::ExitWayYd(way, way.size(),
        [terrain](float px, float py, float pz) { return LeaveLiquidNearAt(terrain, px, py, pz); });
}

bool LeaveMagmaAction::isUseful()
{
    return !TortoiseBots::bg::BgObjectiveWalkHolds(bot) && ai::LeaveMagmaWantedNow(ai, bot);
}

// The exit's reaction ends when the bot stands dry (or cannot walk on: dead, out of the world, its walk cut), before its booked walking
// time is up.
bool LeaveMagmaAction::ReactionEndsEarly() const
{
    if (!bot || !bot->IsInWorld() || !sServerFacade.IsAlive(bot))
        return true;
    // A walk that was cut (stun, knockback, a stop from outside) leaves him standing in it: end now, so the rule tries again at once.
    if (!bot->movespline || !bot->movespline->Initialized() || bot->movespline->Finalized())
        return true;
    if (!(static_cast<uint32>(bot->GetLiquidStatus()) & ai::kLiquidInBits))
        return true;
    Map* const map = bot->GetMap();
    TerrainInfo const* const terrain = map ? map->GetTerrain() : nullptr;
    return !terrain || !LeaveContactAt(terrain, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
}

// The move toward the party when no exit was found: a bot in the fire is never left standing still without a line saying why.
bool LeaveMagmaAction::StepTowardsParty()
{
    // Nothing of its own to walk right now: a move under way that the exit judge takes (the run's walk out) is not replaced.
    if (bot->movespline && bot->movespline->Initialized() && !bot->movespline->Finalized())
    {
        G3D::Vector3 const fin = bot->movespline->FinalDestination();
        if (LeaveExitWayYd(bot, fin.x, fin.y, fin.z) >= 0.0f)
        {
            BookWalk(fin.x, fin.y, fin.z);
            return true;
        }
    }
    Unit* const target = AI_VALUE(Unit*, "follow target");
    if (!target || target == bot || !target->IsInWorld() || target->GetMapId() != bot->GetMapId())
        return false;
    if (ai::DamagingLiquidAtPoint(bot, target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()))
        return false;
    if (ai::OwnStepShutDoorPathVetoed(ai, bot, target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(),
            "leave magma"))
        return false;
    if (ai->PartyReclaimHeld() && LeaveExitWayYd(bot, target->GetPositionX(), target->GetPositionY(),
            target->GetPositionZ()) < 0.0f)
        return false;
    uint32 const splineBefore = bot->movespline->GetId();
    bool const moved = MoveTo(target->GetMapId(), target->GetPositionX(), target->GetPositionY(),
        target->GetPositionZ(), false, IsReaction(), false, true);
    if (moved)
    {
        ai->NoteLiquidEscape();
        ai->NoteReclaimMagmaMove(splineBefore);
    }
    return moved;
}

// The reaction lasts the rest of a walk that is already under way (RunnerLiquidPolicy.h ExitBookMs), as for a fresh one.
void LeaveMagmaAction::BookWalk(float x, float y, float z)
{
    ai->NoteLiquidEscape();
    float const dx = x - bot->GetPositionX(), dy = y - bot->GetPositionY(), dz = z - bot->GetPositionZ();
    SetDuration(ai::ExitBookMs(0, std::sqrt(dx * dx + dy * dy + dz * dz), bot->GetSpeed(MOVE_RUN)));
}

bool LeaveMagmaAction::Execute(Event& event)
{
    (void)event;
    LeashSourceScope const leashScope(*this, ai::StandLeashSource::Hazard);   // a hazard step wins over the stand, as the AoE step-out does
    SetDuration(sPlayerbotAIConfig.reactDelay);                               // an execution that books no walk keeps the ordinary reaction time
    if (!ai::LeaveMagmaWantedNow(ai, bot))
    {
        ai::DryExitCacheDrop(dryExit);
        leaveSkip = 0;
        leaveRejects.Clear();
        return false;
    }
    // The map is known as a magma map from here on (after a restart it is not, and the follow/chase guards and the dispatch read that).
    NoteMagmaSeenOnMap(bot->GetMapId());
    uint32 const nowMs = WorldTimer::getMSTime();
    float exitX = 0.0f, exitY = 0.0f, exitZ = 0.0f;
    // The booked time ran out while the bot still walks to its own exit: the walk goes on (a new dispatch to the same point could be refused).
    if (dryExit.valid && bot->movespline && bot->movespline->Initialized() && !bot->movespline->Finalized())
    {
        G3D::Vector3 const fin = bot->movespline->FinalDestination();
        float const dx = fin.x - dryExit.x, dy = fin.y - dryExit.y;
        if (std::sqrt(dx * dx + dy * dy) <= ai::kDryExitReachedYd)
        {
            BookWalk(dryExit.x, dryExit.y, dryExit.z);
            return true;
        }
    }
    if (ai::DryExitCacheNoneHeld(dryExit, nowMs, leaveHoldMs))
        return StepTowardsParty();                          // no exit a moment ago: a rest, a step toward the party meanwhile
    if (dryExit.valid && std::sqrt((dryExit.x - bot->GetPositionX()) * (dryExit.x - bot->GetPositionX()) +
            (dryExit.y - bot->GetPositionY()) * (dryExit.y - bot->GetPositionY())) <= ai::kDryExitReachedYd)
    {
        leaveRejects.Add(dryExit.x, dryExit.y);             // standing at the point and still wet: not an exit, the next one
        ai::DryExitCacheDrop(dryExit);
    }
    if (ai::DryExitCacheUsable(dryExit, nowMs, bot->GetPositionX(), bot->GetPositionY()))
    {
        exitX = dryExit.x;
        exitY = dryExit.y;
        exitZ = dryExit.z;
    }
    else
    {
        Map* const map = bot->GetMap();
        TerrainInfo const* const terrain = map->GetTerrain();
        auto const damagingAt = [terrain](float x, float y, float z) { return LeaveLiquidNearAt(terrain, x, y, z); };
        auto const floorAt = [map](float x, float y, float zHint)
        {
            float const h = GetHeightCompat(map, x, y, zHint, true, 10.0f);
            return h > INVALID_HEIGHT ? h : std::numeric_limits<float>::quiet_NaN();
        };
        float const eyeX = bot->GetPositionX(), eyeY = bot->GetPositionY(), eyeZ = bot->GetPositionZ() + kExitSightHeightYd;
        auto const visible = [map, eyeX, eyeY, eyeZ](float x, float y, float z)
        {
            return MapLineOfSight(map, eyeX, eyeY, eyeZ, x, y, z + kExitSightHeightYd);
        };
        auto const wayYd = [this](float x, float y, float z)
        {
            if (ai::OwnStepShutDoorPathVetoed(ai, bot, x, y, z, "leave magma", false))
                return -1.0f;
            return LeaveExitWayYd(bot, x, y, z);
        };
        // An exit next to an idle pack wakes it: such a point is taken only when there is no other (a second search without the veto).
        IdleMobVeto const idleMobs(ai, bot, AI_VALUE(std::list<ObjectGuid>, "possible targets no los"), nullptr, ai::kLeaveIdlePackYd);
        auto const quietWayYd = [this, &idleMobs](float x, float y, float z)
        {
            if (idleMobs.Wakes(x, y) || ai::OwnStepShutDoorPathVetoed(ai, bot, x, y, z, "leave magma", false))
                return -1.0f;
            return LeaveExitWayYd(bot, x, y, z);
        };
        ai::DryExitPrefer prefer;
        if (Unit* const party = AI_VALUE(Unit*, "follow target"))
            if (party != bot && party->IsInWorld() && party->GetMapId() == bot->GetMapId())
            {
                prefer.set = true;
                prefer.x = party->GetPositionX();
                prefer.y = party->GetPositionY();
            }
        uint32 next = leaveSkip;
        bool found = ai::FindNearestExitByWay(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), floorAt, damagingAt, visible,
            quietWayYd, prefer, leaveRejects, leaveSkip, ai::kLeaveExitMaxQueries, exitX, exitY, exitZ, next);
        if (!found)
        {
            next = leaveSkip;
            found = ai::FindNearestExitByWay(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), floorAt, damagingAt, visible,
                wayYd, prefer, leaveRejects, leaveSkip, ai::kLeaveExitMaxQueries, exitX, exitY, exitZ, next);
        }
        if (!found)
        {
            leaveSkip = next;
            if (next == 0)
                leaveRejects.Clear();                       // every candidate has been seen: the next search starts over, the rejects too
            ai::DryExitCacheHoldNone(dryExit, nowMs);
            leaveHoldMs = ai::kLeaveMagmaRetryMs;           // two seconds, then a new search from wherever the bot stands by then
            if (!leaveLogMs || nowMs - leaveLogMs >= 5000)
            {
                leaveLogMs = nowMs;
                TB_LOG_BASIC("TortoiseBots: %s: stands in magma at %.1f %.1f %.1f and no dry floor within 21 yd has a way out: tries again in 2 s",
                    bot->GetName().c_str(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
            }
            return StepTowardsParty();
        }
        leaveSkip = next;
        ai::DryExitCacheSet(dryExit, exitX, exitY, exitZ, nowMs);
        TB_LOG_BASIC("TortoiseBots: %s: stands in magma at %.1f %.1f %.1f: walks out to %.1f %.1f %.1f", bot->GetName().c_str(),
            bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), exitX, exitY, exitZ);
    }
    if (ai::OwnStepShutDoorPathVetoed(ai, bot, exitX, exitY, exitZ, "leave magma", false))
    {
        leaveRejects.Add(exitX, exitY);
        ai::DryExitCacheDrop(dryExit);
        return false;
    }
    // The exit latch starts with the exit and holds until the bot stands dry (6 s at most): the exit's own move passes it (`own`), nothing else does.
    ai::ExitLatch& latch = AI_VALUE(LastMovement&, "last movement").exitLatch;
    bool const turnedBack = !latch.started;                 // a new exit, not the one under way asked again
    latch.Start(nowMs);
    latch.own = true;
    uint32 const splineBefore = bot->movespline->GetId();
    bool const moved = MoveTo(bot->GetMapId(), exitX, exitY, exitZ, false, IsReaction(), false, true);
    latch.own = false;
    if (moved)
    {
        ai->NoteLiquidEscape();
        ai->NoteReclaimMagmaMove(splineBefore);
        // A turn-back: three at one place within a minute and no walk into that magma is started for 30 s.
        if (turnedBack && AI_VALUE(LastMovement&, "last movement").magmaTurnBacks.Note(nowMs, bot->GetMapId(), bot->GetPositionX(),
                bot->GetPositionY()))
            TB_LOG_BASIC("TortoiseBots: %s: turned back from magma three times at %.1f %.1f %.1f: no new walk into it for 30 s",
                bot->GetName().c_str(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        // The reaction lasts the whole walk (RunnerLiquidPolicy.h ExitBookMs): the normal engine (a meal, a cast probe, a cast) does not run and
        // stop the bot on its way out. It ends earlier when the bot stands dry (ReactionEndsEarly).
        uint32 splineMs = 0;
        if (bot->movespline && bot->movespline->Initialized() && !bot->movespline->Finalized())
        {
            int32 const length = bot->movespline->Duration();
            splineMs = length > 0 ? static_cast<uint32>(length) : 0;
        }
        float const dx = exitX - bot->GetPositionX(), dy = exitY - bot->GetPositionY(), dz = exitZ - bot->GetPositionZ();
        SetDuration(ai::ExitBookMs(splineMs, std::sqrt(dx * dx + dy * dy + dz * dz), bot->GetSpeed(MOVE_RUN)));
        return true;
    }
    // The move was refused (a wet waypoint, a path the dispatcher took back): that point rests, the next search takes the next one.
    latch.Abandon();
    leaveRejects.Add(exitX, exitY);
    ai::DryExitCacheHoldNone(dryExit, nowMs);
    leaveHoldMs = ai::kLeaveRefusedRetryMs;
    return StepTowardsParty();
}

// Crypt stairs (issue #217): how far UpdateAllowedPositionZ may pull a navmesh
// waypoint down before the rewrite is treated as a missed floor lookup instead
// of a real ground clamp. A stair step or slope is well under this; the
// subterranean terrain fallback is not.
static constexpr float kMaxWaypointDrop = 4.0f;

// Thin floor over magma (specs/dmr-step453.md Fix B): collision (vmap-only)
// floor confirmation, in yards — probe from navmeshZ + 1.0, accept within 1.0,
// search down 2.0. VMapManager2::getHeight is a pure vmap raycast (StaticMapTree):
// VMAP_INVALID_HEIGHT_VALUE when nothing is hit (IVMapManager.h). Map::GetHeight
// is banned here: it mixes .map terrain and dynamic trees and retries a failed
// vmap lookup with a 10000 yd search.
static constexpr float kMagmaFloorProbeAboveZ = 1.0f;
static constexpr float kMagmaFloorWindowZ = 1.0f;
static constexpr float kMagmaFloorSearchDistZ = 2.0f;

// MagmaHazardPolicy.h mirrors the core's liquid values (it has no core
// includes); these pin the copies to GridMapDefines.h.
static_assert(ai::kMagmaLiquidTypeFlag == MAP_LIQUID_TYPE_MAGMA, "magma type flag differs from the core");
static_assert(ai::kSlimeLiquidTypeFlag == MAP_LIQUID_TYPE_SLIME, "slime type flag differs from the core");
static_assert(ai::kLiquidStatusWaterWalk == static_cast<uint32>(LIQUID_MAP_WATER_WALK), "water-walk status differs from the core");
static_assert(ai::kLiquidStatusInWater == static_cast<uint32>(LIQUID_MAP_IN_WATER), "in-water status differs from the core");

// One "replay kept the stored leg" line per bot per this many seconds: the
// lead measures how often the raw fallback below still runs.
static constexpr time_t kRouteReplayLogSeconds = 60;
static constexpr float kRouteReplayReachYd = 3.0f;
static constexpr float kRouteReplayReachZYd = 5.0f;

// The leg replay (RouteReplayPolicy.h): the navmesh replays the stored
// stretch instead of the spline walking the stored points. `stored` are the
// leg's points past the bot (head first); `botPos` is the live start. Tries
// the leg's end first, then nearer stored points (half the index, a bounded
// number of times), and walks the mesh's answer to the first goal it
// reaches without an absurd detour (a jump down, a gap). Sets `replayedOut`
// and `replayedGoal` (index into `stored`) then. A refused grade falls back
// to the stored points, like getPathStepFrom's own strict answer does.
static bool DispatchPointAirborne(Player* bot, WorldPosition const& pos, float& surfaceOut)
{
    surfaceOut = INVALID_HEIGHT;
    if (!bot || bot->IsFlying() || bot->GetTransport())
        return false;
    Map* const map = bot->GetMap();
    if (!map)
        return false;
    float const surface = map->GetWaterOrGroundLevel(bot->GetPhaseShift(), pos.getX(), pos.getY(), pos.getZ());
    surfaceOut = surface;
    if (!ai::StoredLegHangsInTheAir(pos.getZ(), surface))
        return false;
    WorldPosition probe = pos;
    bool const hasNavmeshFloor = probe.isMmapLoaded(bot->GetInstanceId()) &&
        probe.ClosestCorrectPoint(2.0f, 3.0f, bot->GetInstanceId()) &&
        std::fabs(probe.getZ() - pos.getZ()) <= 3.0f;
    return ai::DispatchPointHangsInTheAir(bot->IsFlying(), bot->GetTransport() != nullptr,
        pos.getZ(), surface, hasNavmeshFloor);
}

bool ai::FollowLedgeWading(Player* player)
{
    return player->IsInWater() && !player->IsUnderWater() && !player->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING) &&
        GroundFollowOnFoot(player, true) && !InSwimmableWater(player);
}

Player* ai::GroundFollowLeader(PlayerbotAI* ai, Player* bot, Unit* target, bool ledge)
{
    Map const* const map = bot->FindMap();
    if (!ai || !map || !(map->IsDungeon() || map->IsRaid()) || !bot->GetGroup() || ai->IsRealPlayer() ||
        (!GroundFollowOnFoot(bot) && !(ledge && FollowLedgeWading(bot))) || bot->IsFalling() || ai->IsJumping())
        return nullptr;
    auto* const context = ai->GetAiObjectContext();
    if (!context)
        return nullptr;
    if (!target)
    {
        if (!ai->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) &&
            !ai->HasStrategy("follow", BotState::BOT_STATE_COMBAT))
            return nullptr;
        target = context->GetValue<Unit*>("follow target")->Get();
    }
    if (!target || !ai->IsRealPlayer(target))
    {
        if (context->GetValue<GuidPosition>("manual follow target")->Get().GetUnit(bot->GetInstanceId()))
            return nullptr;
        target = ai->GetLiveMaster();
    }
    if (!target || target == bot || !ai->IsRealPlayer(target) || !target->IsInWorld() || target->FindMap() != map ||
        target->ToPlayer()->GetGroup() != bot->GetGroup() || TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed)
        return nullptr;
    return target->ToPlayer();
}

bool ai::GroundFollowRetryDue(PlayerbotAI* ai, Player* bot, Unit* target)
{
    auto const& move = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    if (move.gapBlocked.IsEmpty() || !bot->movespline->Finalized() || !ai->CanMove() || ai->IsFollowDrinkHold() ||
        bot->IsInCombat() || ai->IsStateActive(BotState::BOT_STATE_COMBAT) || ExitLatchBlocks(ai, bot) ||
        ai->HasStrategy("stay", ai->GetState()) || FollowBlockedByCast(bot->IsNonMeleeSpellCast(false, true, true)))
        return false;
    Player* const leader = GroundFollowLeader(ai, bot, target);
    if (!leader || leader->GetGUID() != move.gapBlocked || !ai::GroundFollowOnFoot(leader) || leader->IsFalling() ||
        (!move.refusedFollowWalk.pending && !move.gapFloorBlocked && bot->GetDistance(leader) <= ai->GetRange("follow") &&
            std::fabs(bot->GetPositionZ() - leader->GetPositionZ()) <= ai::kGroundWalkCheckDz))
        return false;
    auto const goal = GroundFollowPoint(leader);
    return move.followRefusal.ProbeDue(WorldTimer::getMSTime(), goal.x, goal.y, goal.z);
}

bool ai::GroundFollowCatchUpNeeded(PlayerbotAI* ai, Player* bot, Unit* target, bool takeRetry)
{
    LastMovement& movement = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    auto& watch = movement.groundFollowStall;
    auto const* map = bot->FindMap();
    if (!map || !map->IsDungeon() || !target || !bot->IsAlive() || !target->IsAlive() || !ai->IsSafe(target) ||
        bot->IsInCombat() || ai->IsStateActive(BotState::BOT_STATE_COMBAT))
    {
        watch.Reset();
        return false;
    }
    bool const playerLed = !ai->IsRealPlayer() && target->IsPlayer() && target->FindMap() == map &&
        TortoiseBots::aoe::PlayerLedDungeon(bot) && bot->GetGroup()->IsLeader(target->GetGUID());
    auto const* swim = playerLed ? ai->GetPlayerSwimTrail(target) : nullptr;
    if (target->IsInCombat() &&
        (!swim || !swim->Last() || !PlayerSwimInLiquid(target) || !ai->PlayerDungeonSwimFollow(target)))
    {
        watch.Reset();
        return false;
    }
    if (takeRetry && !playerLed)
        return false;
    float const distance = bot->GetExactDist(target);
    float const dz = bot->GetPositionZ() - target->GetPositionZ();
    bool const separated = playerLed && (distance > 5.0f || (swim && swim->failedSince) ||
        (dz > 1.0f && movement.followLevelPlace && FollowLedgeWading(target->ToPlayer())) ||
        !bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS));
    Player* const leader = !playerLed && GroundFollowSeparated(distance, dz) ? GroundFollowLeader(ai, bot, target) : nullptr;
    if (playerLed ? !separated || bot->IsBeingTeleported() || target->ToPlayer()->IsBeingTeleported() :
        !leader || leader != target || !GroundFollowOnFoot(leader) || leader->IsFalling() ||
            InWaterForApproach(bot) || InWaterForApproach(target))
    {
        watch.Reset();
        return false;
    }
    uint32 const now = WorldTimer::getMSTime();
    if (movement.groundFollowTarget != target->GetGUID() || movement.groundFollowInstance != bot->GetInstanceId() ||
        (playerLed && (movement.groundFollowTransition != ai->GetTransitionGeneration() ||
            (movement.playerOrderMs && now - movement.playerOrderMs < now - watch.anchorMs))))
    {
        watch.Reset();
        movement.groundFollowTarget = target->GetGUID();
        movement.groundFollowInstance = bot->GetInstanceId();
        movement.groundFollowTransition = ai->GetTransitionGeneration();
    }
    bool const held = ai->HasStrategy("stay", ai->GetState()) || ai->IsFollowDrinkHold() || !ai->CanMove() ||
        (playerLed && (ai->HasStrategy("guard", ai->GetState()) || bot->GetTransport() || bot->IsInFlight())) ||
        FollowBlockedByCast(bot->IsNonMeleeSpellCast(false, true, true));
    // A leader who runs ahead leaves the distance as it is. A bot that gets nearer to where they stood is not stalled.
    float const advanced = watch.ground ? watch.goalAway - bot->GetExactDist(watch.goalX, watch.goalY, watch.goalZ) : 0.0f;
    bool const stalled = watch.ObserveGround(now, distance, dz, held, advanced, playerLed);
    bool const ready = stalled && (!playerLed || bot->movespline->Finalized() ||
        bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE);
    if (ready && takeRetry)
        watch.ObserveGround(now, distance, dz, true, advanced, true);
    if (watch.ground && watch.anchorMs == now)
    {
        watch.goalX = target->GetPositionX();
        watch.goalY = target->GetPositionY();
        watch.goalZ = target->GetPositionZ();
        watch.goalAway = distance;
    }
    return ready;
}

static ai::OwnerTrail* FollowWalkTrail(PlayerbotAI* ai, Player* bot, Player* leader)
{
    auto& steps = ai->GetOwnerSteps();
    return steps.ownerKey == leader->GetGUID().GetCounter() && steps.mapId == bot->GetMapId() &&
        steps.instanceId == bot->GetInstanceId() ? &steps.trail : nullptr;
}

static bool FollowStepNearHeight(ai::OwnerTrail const* trail, float x, float y, float z, bool sameHeight, float reachYd = 5.0f)
{
    return trail && std::any_of(trail->steps.begin(), trail->steps.end(), [&](auto const& step) {
        return !step.jump && z - step.z <= 1.0f && (!sameHeight || step.z - z <= 1.0f) &&
            std::hypot(x - step.x, y - step.y) <= reachYd;
    });
}

static Player* GroundWalkLeader(PlayerbotAI* ai, Player* bot, bool requirePartyLeader = false, bool ledge = false)
{
    auto* const map = bot->FindMap();
    auto* const group = bot->GetGroup();
    if (!ai || !map || !(map->IsDungeon() || map->IsRaid()) || !group || ai->IsRealPlayer() ||
        !ai::GroundFollowOnFoot(bot, ledge && ai::FollowLedgeWading(bot)) || bot->IsFalling() || ai->IsJumping())
        return nullptr;
    auto const here = [&](Player* player)
    {
        return player && player->IsInWorld() && player->FindMap() == map && player->GetGroup() == group &&
            ai->IsRealPlayer(player);
    };
    Player* leader = ai->GetLiveMaster();
    if (!here(leader) || (requirePartyLeader && !group->IsLeader(leader->GetGUID())))
        leader = ObjectAccessor::FindPlayer(group->GetLeaderGUID());
    return here(leader) && TortoiseBots::run::RunRoleOf(bot) != ai::OwnerRunRole::BotLed ? leader : nullptr;
}

Player* ai::GroundDropLeader(PlayerbotAI* ai, Player* bot)
{
    return GroundWalkLeader(ai, bot, true);
}

static Player* PlayerDungeonGroundLeader(PlayerbotAI* ai, Player* bot, bool ledge = false)
{
    auto* const group = bot->GetGroup();
    auto* const map = bot->FindMap();
    return map && map->IsNonRaidDungeon() && group && !group->isRaidGroup() && group->GetMembersCount() <= 5 ?
        GroundWalkLeader(ai, bot, true, ledge) : nullptr;
}

static bool GroundTrailWalkArrived(Player* bot, LastMovement const& move)
{
    auto const& spline = *bot->movespline;
    if (move.followGroundTrailSpline != spline.GetId() || !spline.Finalized() || !spline.Initialized() ||
        spline.isFalling())
        return false;
    auto const& end = spline.FinalDestination();
    return (end - spline._Spline().getPoint(spline._Spline().first())).squaredLength() > 0.01f &&
        bot->GetExactDist(end.x, end.y, end.z) <= 0.1f;
}

static bool GroundFloorMissing(PlayerbotAI* ai, Player* bot, bool allowWalkDuringReturn = true)
{
    auto const& move = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    auto const& footing = move.groundFooting;
    auto const feet = ai::GroundFollowPoint(bot);
    auto const id = bot->movespline->GetId();
    if (allowWalkDuringReturn && footing.olderReturn &&
        WorldTimer::getMSTime() - *footing.olderReturn < 30000)
        return false;
    if (!footing.anchor.last || footing.mapId != bot->GetMapId() || footing.instanceId != bot->GetInstanceId() ||
        footing.anchor.last->z - feet.z <= ai::kGroundTrailHeightYd || !ai::GroundStopOnFoot(bot) ||
        bot->movespline->isFalling() || move.gapDropSpline == id ||
        (!bot->movespline->Finalized() && (move.followGroundTrailSpline == id ||
            (move.followMapLinkSpline == id && ai::GroundSplineOnMapLink(bot, move.followMapLinks)))))
        return false;
    Player* const leader = PlayerDungeonGroundLeader(ai, bot);
    if (!leader || GroundTrailWalkArrived(bot, move) || ai::GroundTrailSupports(FollowWalkTrail(ai, bot, leader), feet))
        return false;
    auto const& spline = *bot->movespline;
    if (move.groundCheckedSpline == id && move.groundMeshSpline != id && (spline.Finalized() ?
        (WorldPosition(bot).getVector3() - spline.FinalDestination()).squaredLength() <= 0.01f :
        std::fabs(feet.z - spline.ComputePosition(0).z) <= 0.5f))
        return false;
    ai::GroundMeshProbe mesh(bot);
    if (move.groundMeshSpline == id && spline.Initialized())
    {
        auto const& from = spline._Spline().getPoint(spline._Spline().first());
        ai::TrailStep const start{from.x, from.y, from.z};
        if (ai::CompleteGroundPathFloor(feet, mesh, &start))
            return false;
    }
    float const floor = mesh.Height(feet.x, feet.y, feet.z + 0.1f, 3.1f);
    return !ai::LedgeHoldFloorBelow(floor > INVALID_HEIGHT, feet.z, floor);
}

template <typename At>
static bool GroundWalkSupported(Player* bot, ai::OwnerTrail const* trail, int32 first, int32 end, At at,
    std::vector<int32> const& links = {}, ai::GroundPathProof proof = ai::GroundPathProof::Unchecked)
{
    return ai::GroundWalkBlockedAt(bot, trail, first, end, at, nullptr, links, nullptr, proof) == end;
}

bool ai::PlayerGroundRouteBlocked(PlayerbotAI* ai, Player* bot, Movement::PointsArray const& points)
{
    return GroundWalkLeader(ai, bot) &&
        !GroundWalkSupported(bot, nullptr, 1, points.size(), [&](int32 i) { return points[i]; });
}

static ai::GroundStopAnchor<ai::TrailStep>* PlayerGroundStopAnchor(PlayerbotAI* ai)
{
    Player* const bot = ai->GetBot();
    auto* const context = ai->GetAiObjectContext();
    auto const* map = bot->FindMap();
    if (!context || !map || !(map->IsDungeon() || map->IsRaid()) || !bot->movespline)
        return nullptr;
    auto& move = AI_VALUE(LastMovement&, "last movement");
    auto& footing = move.groundFooting;
    if (footing.mapId != bot->GetMapId() || footing.instanceId != bot->GetInstanceId())
        footing = {bot->GetMapId(), bot->GetInstanceId(), {}, {}};
    auto const id = bot->movespline->GetId();
    auto const feet = ai::GroundFollowPoint(bot);
    if (footing.trailEnd && ai::GroundWalkDistance(*footing.anchor.last, feet) > 1.0f)
        footing.trailEnd = false;
    if (Player* const leader = PlayerDungeonGroundLeader(ai, bot); leader && ai::GroundStopOnFoot(bot))
    {
        if (footing.recoveryProgressMs && !GroundTrailWalkArrived(bot, move))
            return nullptr;
        auto* const trail = FollowWalkTrail(ai, bot, leader);
        if (GroundTrailWalkArrived(bot, move))
        {
            footing.anchor = {feet, false};
            footing.trailEnd = true;
            if (trail && trail->ground.end)
                trail->ground.reached = trail->ground.end;
        }
        if (auto const* step = ai::GroundTrailSupport(trail, feet);
            !footing.trailEnd && step && (!footing.anchor.last || bot->GetExactDist(step->x, step->y, step->z) <= 0.1f))
            footing.anchor = {*step, false};
        if (footing.trailEnd || move.followGroundTrailSpline == id)
            return nullptr;
    }
    if (footing.trailEnd)
        return nullptr;
    if (move.followGroundTrailSpline == id || !ai::GroundStopOnFoot(bot) || !GroundWalkLeader(ai, bot) ||
        move.gapDropSpline == id || (move.followMapLinkSpline == id && ai::GroundSplineOnMapLink(bot, move.followMapLinks)))
    {
        footing.anchor = {};
        if (move.followGroundTrailSpline == id && bot->movespline->Finalized())
            footing.anchor.last = ai::GroundFollowPoint(bot);
        return nullptr;
    }
    return &footing.anchor;
}

void ai::RememberPlayerGroundWalk(PlayerbotAI* ai)
{
    if (auto* const anchor = PlayerGroundStopAnchor(ai))
        RememberGroundStop(ai->GetBot(), *anchor);
}

bool ai::RestorePlayerGroundWalk(PlayerbotAI* ai)
{
    auto* const anchor = PlayerGroundStopAnchor(ai);
    return anchor && RestoreGroundStop(ai->GetBot(), *anchor, !PlayerDungeonGroundLeader(ai, ai->GetBot()));
}

void ai::StopPlayerGroundWalk(PlayerbotAI* ai)
{
    RememberPlayerGroundWalk(ai);
    Player* const bot = ai->GetBot();
    bot->StopMoving();
    RestorePlayerGroundWalk(ai);
}

static bool GroundReachOnFoot(PlayerbotAI* ai, Unit* target)
{
    Player* const bot = ai->GetBot();
    auto const* map = bot->FindMap();
    return target && map && target->FindMap() == map && GroundWalkLeader(ai, bot) &&
        ai::GroundStopOnFoot(bot) && !ai::InWaterForApproach(bot) && !ai::InWaterForApproach(target);
}

static LastMovement::GroundReach& GroundReachState(PlayerbotAI* ai)
{
    auto* const context = ai->GetAiObjectContext();
    auto& reach = AI_VALUE(LastMovement&, "last movement").groundReach;
    Player* const bot = ai->GetBot();
    if (reach.mapId != bot->GetMapId() || reach.instanceId != bot->GetInstanceId())
        reach = {bot->GetMapId(), bot->GetInstanceId(), {}, {}, {}};
    return reach;
}

bool ai::GroundReachHeld(PlayerbotAI* ai, Unit* target)
{
    if (!GroundReachOnFoot(ai, target))
        return false;
    auto const& reach = GroundReachState(ai);
    auto const found = reach.refusals.find(target->GetGUID());
    return found != reach.refusals.end() &&
        !found->second.Due(GameTime::GetGameTimeMS(), GroundFollowPoint(ai->GetBot()), GroundFollowPoint(target));
}

void ai::NoteGroundReachRefused(PlayerbotAI* ai, Unit* target)
{
    if (!GroundReachOnFoot(ai, target))
        return;
    auto& refusals = GroundReachState(ai).refusals;
    // The time is fixed for the world update, even if a stop changes position within it.
    uint32 const now = GameTime::GetGameTimeMS();
    for (auto it = refusals.begin(); it != refusals.end();)
        it = it->second.Recent(now) ? std::next(it) : refusals.erase(it);
    auto& retry = refusals[target->GetGUID()];
    auto const from = GroundFollowPoint(ai->GetBot()), goal = GroundFollowPoint(target);
    if (retry.Due(now, from, goal))
        retry.Refused(now, from, goal);
}

void ai::NoteGroundReachSpline(PlayerbotAI* ai, Unit* target, uint32 spline)
{
    if (!GroundReachOnFoot(ai, target))
        return;
    auto& reach = GroundReachState(ai);
    reach.launchedTarget = target->GetGUID();
    reach.launchedSpline = spline;
}

Unit* ai::GroundReachSplineTarget(PlayerbotAI* ai, uint32 spline)
{
    if (!GroundWalkLeader(ai, ai->GetBot()))
        return nullptr;
    auto const& reach = GroundReachState(ai);
    return reach.launchedSpline == spline ? ai->GetUnit(reach.launchedTarget) : nullptr;
}

static void NoteGroundFightBlocked(PlayerbotAI* ai, LastMovement& move, Player* bot, Unit* target, uint32 now)
{
    if (!target || !target->IsAlive() || !bot->IsValidAttackTarget(target) || !GroundWalkLeader(ai, bot))
        return;
    auto& fight = move.groundFight;
    auto const from = ai::GroundFollowPoint(bot), goal = ai::GroundFollowPoint(target);
    if (fight.target != target->GetGUID() || fight.instanceId != bot->GetInstanceId() || fight.retry.Due(now, from, goal))
    {
        fight = {target->GetGUID(), bot->GetInstanceId(), true, false, std::nullopt, {}};
        fight.retry.Refused(now, from, goal);
    }
}

static bool GroundFightHopping(Player* bot, LastMovement::GroundFight const& fight)
{
    return fight.hopSpline == bot->movespline->GetId() && !bot->movespline->Finalized();
}

bool ai::GroundFightHeld(PlayerbotAI* ai, Unit* target)
{
    Player* const bot = ai->GetBot();
    auto const* map = bot->FindMap();
    if (!target || !map || !(map->IsDungeon() || map->IsRaid()) || !bot->GetGroup())
        return false;
    auto* const context = ai->GetAiObjectContext();
    auto const& fight = AI_VALUE(LastMovement&, "last movement").groundFight;
    return fight.target == target->GetGUID() && fight.instanceId == bot->GetInstanceId() && GroundWalkLeader(ai, bot) &&
        (GroundFightHopping(bot, fight) ||
            !fight.retry.Due(WorldTimer::getMSTime(), GroundFollowPoint(bot), GroundFollowPoint(target)));
}

bool ai::GroundFightApproachBlocked(PlayerbotAI* ai, Unit* target, bool checkGap)
{
    if (GroundFightHeld(ai, target))
        return true;
    Player* const bot = ai->GetBot();
    if (!target || target->FindMap() != bot->FindMap() || !target->IsAlive() || !bot->IsValidAttackTarget(target))
        return false;
    Player* const leader = checkGap && (ai->IsTank(bot) || (!ai->IsRanged(bot) && !ai->IsHeal(bot))) &&
        GroundStopOnFoot(bot) && !InWaterForApproach(target) ? PlayerDungeonGroundLeader(ai, bot) : nullptr;
    bool const meleeFloor = leader != nullptr;
    bool const offFloor = meleeFloor && GroundFloorMissing(ai, bot);
    auto const* trail = leader && std::fabs(bot->GetPositionZ() - target->GetPositionZ()) <= kGroundTrailHeightYd ?
        FollowWalkTrail(ai, bot, leader) : nullptr;
    bool const gap = meleeFloor && !offFloor && bot->GetExactDist(target) <= sPlayerbotAIConfig.sightDistance &&
        !GroundCrossingLineClear(bot, WorldPosition(bot).getVector3(), WorldPosition(target).getVector3(),
            [](auto const&) { return false; }, false, false, trail);
    if (!offFloor && ((checkGap && !meleeFloor) || (!gap && !GroundFightNeedsPath(bot, target)) ||
            !GroundWalkLeader(ai, bot) || !ai->CanMove() || GroundFightReachable(bot, target, true,
                sPlayerbotAIConfig.sightDistance, !meleeFloor && GroundDropLeader(ai, bot), gap)))
        return false;
    auto* const context = ai->GetAiObjectContext();
    NoteGroundFightBlocked(ai, AI_VALUE(LastMovement&, "last movement"), bot, target, WorldTimer::getMSTime());
    if (meleeFloor && ((bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE &&
            sServerFacade.GetChaseTarget(bot) == target) ||
            GroundReachSplineTarget(ai, bot->movespline->GetId()) == target))
        ai->StopMoving(false);
    return true;
}

static bool GroundFightBlocksDrop(PlayerbotAI* ai, Player* bot, Unit* target)
{
    if (bot->GetPositionZ() - target->GetPositionZ() <= ai::kTrailArriveDz)
        return false;
    auto* const context = ai->GetAiObjectContext();
    auto const& fight = AI_VALUE(LastMovement&, "last movement").groundFight;
    return fight.target == target->GetGUID() && fight.instanceId == bot->GetInstanceId() && GroundWalkLeader(ai, bot);
}

static bool CanJudgeFollowDetour(PlayerbotAI* ai, Player* bot, Player* leader, bool ledge = false)
{
    return leader && !bot->IsMounted() && !bot->IsInCombat() && !ai->IsStateActive(BotState::BOT_STATE_COMBAT) &&
        !ai->OwnerShoreReady() && !ai->TrackedShoreRunning() &&
        (!ai::InWaterForApproach(bot) || (ledge && ai::FollowLedgeWading(bot))) &&
        (!ai::InWaterForApproach(leader) || (ledge && ai::FollowLedgeWading(leader)));
}

static bool CanReadFollowTrail(Player* bot, Player* leader)
{
    return leader && bot->GetExactDist(leader) <= ai::kFollowTrailLeaderYd && ai::GroundFollowOnFoot(leader) &&
        !leader->IsFalling();
}

static bool CanTryPlayerGroundTrail(PlayerbotAI* ai, Player* bot, Player* leader, bool ledge = false)
{
    auto* const group = bot->GetGroup();
    return CanJudgeFollowDetour(ai, bot, leader, ledge) && ai::GroundFollowLeader(ai, bot, leader, ledge) == leader &&
        bot->GetMap()->IsNonRaidDungeon() && !group->isRaidGroup() && group->GetMembersCount() <= 5 &&
        !leader->IsInCombat() && !leader->IsMounted() && !leader->IsFalling() &&
        (ai::GroundFollowOnFoot(leader) || (ledge && ai::FollowLedgeWading(leader)));
}

static bool RefusedFollowWalkApplies(PlayerbotAI* ai, Player* bot, Player* leader, bool ledge = false)
{
    return leader && PlayerDungeonGroundLeader(ai, bot, ledge) == leader &&
        CanTryPlayerGroundTrail(ai, bot, leader, ledge) && bot->IsAlive() && leader->IsAlive() && ai->IsSafe(leader) &&
        !ai->HasStrategy("stay", ai->GetState()) && !ai->HasStrategy("guard", ai->GetState());
}

static bool SameRefusedFollow(Player* bot, LastMovement const& move, Unit const* target)
{
    return target && move.refusedFollowLeader == target->GetGUID() && move.refusedFollowMap == bot->GetMapId() &&
        move.refusedFollowInstance == bot->GetInstanceId();
}

bool ai::GroundFollowTrailDue(PlayerbotAI* ai, Player* bot, Unit* target)
{
    auto* const context = ai->GetAiObjectContext();
    auto const& move = AI_VALUE(LastMovement&, "last movement");
    if (!bot->movespline->Finalized() || !target || !ai->IsRealPlayer(target) || !TortoiseBots::aoe::PlayerLedDungeon(bot))
        return false;
    if (move.followGroundTrailSpline == bot->movespline->GetId())
        return true;
    bool const refused = move.refusedFollowWalk.pending && SameRefusedFollow(bot, move, target);
    if ((move.followStartProbeMs && WorldTimer::getMSTime() - *move.followStartProbeMs < kOwnerStepsProbeMs) ||
        (!refused && !GroundFollowRetryDue(ai, bot, target)) || !CanReadFollowTrail(bot, target->ToPlayer()))
        return false;
    auto const* trail = FollowWalkTrail(ai, bot, target->ToPlayer());
    return trail && !trail->falling && trail->steps.size() >= 2 && GroundTrailSupports(trail, GroundFollowPoint(bot));
}

static bool FollowFallbackDrops(PlayerbotAI* ai, Player* bot, Player* leader, float endZ)
{
    if (!leader)
        return false;
    auto const* trail = FollowWalkTrail(ai, bot, leader);
    return ai::FollowFallbackTooLow(bot->GetPositionZ(), leader->GetPositionZ(), endZ,
        trail && !trail->falling && trail->steps.size() >= 2) && CanTryPlayerGroundTrail(ai, bot, leader) &&
        !ai::DungeonFollowFloorReaches(ai, bot, WorldPosition(bot).getVector3(), leader);
}

static bool FollowGroundLineClear(PlayerbotAI* ai, Player* bot, G3D::Vector3 const& from, G3D::Vector3 const& end,
    float liquidProbeAbove = 0.5f, bool checkFloor = true)
{
    auto* const map = bot->GetMap();
    float const eye = bot->GetCollisionHeight();
    if (!MapLineOfSight(map, from.x, from.y, from.z + 0.5f, end.x, end.y, end.z + 0.5f) ||
        !MapLineOfSight(map, from.x, from.y, from.z + eye, end.x, end.y, end.z + eye))
        return false;
    G3D::Vector3 const lift(0.0f, 0.0f, 1.0f);
    G3D::Vector3 door;
    if (!checkFloor && ai::FollowFindClosedDoorOnSegment(bot, from + lift, end + lift, door))
        return false;
    auto const* terrain = map->GetTerrain();
    auto const& hazards = ai->GetAiObjectContext()->GetValue<std::list<HazardPosition>>("hazards")->Get();
    int const samples = std::max(checkFloor ? 0 : 1, static_cast<int>(std::ceil((end - from).length())));
    ai::GroundMeshProbe mesh(bot);
    for (int i = checkFloor ? 1 : 0; i <= samples; ++i)
    {
        auto const p = from + (end - from) * (static_cast<float>(i) / samples);
        if ((checkFloor && !ai::GroundFollowFloor(mesh, p.x, p.y, p.z)) ||
            (terrain && (static_cast<uint32>(TerrainLiquidStatus(terrain, p.x, p.y, p.z + liquidProbeAbove)) &
                ai::kLiquidInBits)))
            return false;
        WorldPosition const sample(bot->GetMapId(), p.x, p.y, p.z);
        for (auto const& hazard : hazards)
            if (sample.distance(hazard.first) <= hazard.second)
                return false;
    }
    return true;
}

static bool FollowRouteClear(PlayerbotAI* ai, Player* bot, Movement::PointsArray const& line,
    Player* dropTarget = nullptr, std::vector<int32> const& links = {}, bool trailSupported = false,
    bool island = false)
{
    if (line.size() < 2 || (!trailSupported &&
        !GroundWalkSupported(bot, nullptr, 1, line.size(), [&](int32 i) { return line[i]; }, links) &&
        !(line.size() == 2 && dropTarget && ai::GroundDropLeader(ai, bot) &&
            ai::GroundDropLine(bot, dropTarget, line.back(), island))))
        return false;
    auto const& end = line.back();
    WorldPosition const spot(bot->GetMapId(), end.x, end.y, end.z);
    return !ai::PathCrossesExit(bot, line) && !ai::PlayerDungeonFollowRouteBlocked(ai, bot, line, spot) &&
        !ai::RunWalkDoorVetoed(ai, bot, line, "follow", false) && !ai::SideRoomRouteRefused(ai, bot, line) &&
        !ai::LedgeHoldRouteRefused(ai, bot, line) && !ai::HealSightWalkWakes(ai, bot, spot, &line, true) &&
        !WalkCloudLandingRefused(ai, bot, end);
}

static bool FollowWalkWakesIdlePack(Player* bot, Movement::PointsArray const& route,
    std::vector<ai::StandPullIdlePack> const& packs)
{
    std::vector<ai::StandPullWalkPoint> walk;
    walk.reserve(route.size());
    for (auto const& p : route)
        walk.push_back({p.x, p.y, p.z});
    return ai::WalkWakesIdlePack(bot, walk, packs);
}

static ai::GroundWalkFailure<ai::TrailStep> NoteUnsupportedFollowWalk(Player* bot, Player* leader,
    ai::OwnerTrail const* trail, Movement::PointsArray const& route, char const* trace, bool lower,
    ai::GroundPathProof proof)
{
    auto const& end = route.back();
    ai::GroundWalkFailure<ai::TrailStep> failure{{end.x, end.y, end.z}, 0.0f, "lower floor"};
    if (!lower)
        ai::GroundWalkBlockedAt(bot, trail, 1, route.size(), [&](int32 i) { return route[i]; },
            nullptr, {}, &failure, proof);
    if (!failure.reason)
        failure = {{end.x, end.y, end.z}, 0.0f, "unconfirmed floor"};
    auto const& p = failure.point;
    using TortoiseBots::RunTrace::FixedStr;
    std::string const why = std::string(trace) + ": " + failure.reason + " at " + FixedStr(p.x, 1) +
        " " + FixedStr(p.y, 1) + " " + FixedStr(p.z, 1);
    ai::NoteFollowPlace(bot, leader, p.x, p.y, p.z, why.c_str());
    return failure;
}

static bool TryRefusedFollowPrefix(PlayerbotAI* ai, Player* bot, Player* leader, LastMovement& move,
    Movement::PointsArray& points, ai::GroundWalkFailure<ai::TrailStep> const& failure, bool complete)
{
    if (!RefusedFollowWalkApplies(ai, bot, leader))
        return false;
    auto& refusal = move.refusedFollowWalk;
    if (!SameRefusedFollow(bot, move, leader))
    {
        refusal = {};
        move.refusedFollowLeader = leader->GetGUID();
        move.refusedFollowMap = bot->GetMapId();
        move.refusedFollowInstance = bot->GetInstanceId();
    }
    uint32 const now = WorldTimer::getMSTime();
    auto const goal = ai::GroundFollowPoint(leader);
    move.followRefusal.Probed(now, goal.x, goal.y, goal.z);
    refusal.pending = true;
    refusal.refusedAt = failure.walked > 0.0f ? std::optional{failure.point} : std::nullopt;
    if (!complete)
        return false;
    auto prefix = ai::RefusedFollowPrefix(points, failure.walked);
    if (prefix.empty() || ai::GroundWalkDistance(prefix.front(), prefix.back()) < 1.0f ||
        (refusal.prefixEnd && ai::TrailDist(refusal.prefixEnd->x, refusal.prefixEnd->y, refusal.prefixEnd->z,
            prefix.back().x, prefix.back().y, prefix.back().z) < 1.0f))
        return false;

    // As with a recorded leg, the floor was already checked. With no trail, ordinary sight checks apply.
    bool const meshSupported = failure.reason && std::string_view(failure.reason).rfind("mesh ", 0) == 0;
    auto const* clouds = GroundWalkClouds(ai, bot);
    auto const& hazards = ai->GetAiObjectContext()->GetValue<std::list<HazardPosition>>("hazards")->Get();
    auto const hazard = [&](G3D::Vector3 const& p)
    {
        WorldPosition const spot(bot->GetMapId(), p.x, p.y, p.z);
        return std::any_of(hazards.begin(), hazards.end(),
            [&](auto const& h) { return spot.distance(h.first) <= h.second; });
    };
    for (std::size_t i = 1; i < prefix.size(); ++i)
    {
        auto const& p = prefix[i];
        auto const& from = prefix[i - 1];
        if (!ai::GroundCrossingLineClear(bot, from, p, hazard, false, meshSupported) ||
            (clouds && (CloudWalkEnters(true, *clouds, {from.x, from.y, from.z}, {p.x, p.y, p.z}) ||
                CorpseCloudWalkEnters(*clouds, {from.x, from.y, from.z}, {p.x, p.y, p.z}))))
            return false;
    }
    std::vector<ai::StandPullIdlePack> packs;
    ai::CollisionIdlePacksRead(ai, bot, packs);
    if (FollowWalkWakesIdlePack(bot, prefix, packs) || !FollowRouteClear(ai, bot, prefix, nullptr, {}, meshSupported))
        return false;
    points.swap(prefix);
    return true;
}

static void RememberRefusedFollowPrefix(Player* bot, Player* leader, LastMovement& move, G3D::Vector3 const& end)
{
    move.refusedFollowWalk.prefixEnd = ai::TrailStep{end.x, end.y, end.z};
    move.refusedFollowWalk.prefixSpline = bot->movespline->GetId();
    move.directFollowerSplineId = move.playerDungeonDoors.splineId = bot->movespline->GetId();
    ai::NoteFollowPlace(bot, leader, end.x, end.y, end.z, "follow-supported-prefix");
}

static ai::FollowFloorRepair TryFollowFloorPoints(PlayerbotAI* ai, Player* bot, Player* leader, ai::OwnerTrail const* trail,
    Movement::PointsArray& points)
{
    if (!CanJudgeFollowDetour(ai, bot, leader) || !bot->GetMap()->IsNonRaidDungeon() || !bot->GetMap()->GetTerrain() ||
        ai::GroundFollowLeader(ai, bot, leader) != leader || bot->GetGroup()->isRaidGroup() ||
        bot->IsInCombat() || leader->IsInCombat())
        return {};
    ai::GroundMeshProbe mesh(bot);
    auto const* clouds = GroundWalkClouds(ai, bot);
    auto const clear = [&](G3D::Vector3 const& a, G3D::Vector3 const& b, bool checkFloor = true)
    {
        return FollowGroundLineClear(ai, bot, a, b, 0.01f, checkFloor) &&
            (!clouds || (!CloudWalkEnters(true, *clouds, {a.x, a.y, a.z}, {b.x, b.y, b.z}) &&
                !CorpseCloudWalkEnters(*clouds, {a.x, a.y, a.z}, {b.x, b.y, b.z})));
    };
    auto [repaired, repair] = ai::FollowFloorPoints(ai::FollowPointsApart(points), [&](auto const& route, auto const& links)
    {
        return ai::GroundWalkBlockedAt(bot, trail, 1, route.size(), [&](int32 i) { return route[i]; }, nullptr, links);
    }, [&](G3D::Vector3 const& from, G3D::Vector3 const& to, int samples, Movement::PointsArray& leg)
    {
        if (!ai::GroundMeshChain(mesh, {from.x, from.y, from.z}, {to.x, to.y, to.z}, samples, leg))
            return false;
        auto previous = from;
        for (auto const& point : leg)
        {
            if (!clear(previous, point))
                return false;
            previous = point;
        }
        return clear(previous, to);
    }, [&](G3D::Vector3 const& from, G3D::Vector3 const& to)
    {
        if (!ai::GroundMapLink(mesh, {from.x, from.y, from.z}, {to.x, to.y, to.z}))
            return false;
        if (ai::FollowMapLinkSafe(from, to, [&](auto const& p) { return ai::GroundFollowFloor(mesh, p.x, p.y, p.z); },
                [&](auto const& a, auto const& b) { return clear(a, b, false); }))
            return true;
        ai::NoteFollowPlace(bot, leader, to.x, to.y, to.z, "follow-map-link-refused");
        return false;
    });
    if (!repair || !FollowRouteClear(ai, bot, repaired, nullptr, repair.links))
        return {};
    points.swap(repaired);
    return repair;
}

static void RememberFollowFloorRepair(Player* bot, Player* leader, LastMovement& move,
    Movement::PointsArray const& points, ai::FollowFloorRepair& repair)
{
    if (!repair)
        return;
    auto const note = [&](int32 i, char const* reason)
    {
        auto const& point = points[i];
        ai::NoteFollowPlace(bot, leader, point.x, point.y, point.z, reason);
    };
    if (repair.floorPoint)
        note(repair.floorPoint, "follow-floor-points");
    for (int32 link : repair.links)
        note(link, "follow-map-link");
    move.followMapLinkSpline = move.directFollowerSplineId = bot->movespline->GetId();
    move.followMapLinks = std::move(repair.links);
}

static float FollowDetourSpotLimit(Player* bot)
{
    return TortoiseBots::aoe::PlayerLedDungeon(bot) ? ai::kPlayerFollowDetourSpotYd : ai::kFollowDetourSpotYd;
}

// An empty input means pathfinding failed. An empty replacement stops the walk.
static std::optional<Movement::PointsArray> FollowDetourReplacement(PlayerbotAI* ai, Player* bot, Player* leader,
    Movement::PointsArray const& points, bool allowShortDetour, MovementAction::LaunchGuard const* guard,
    ai::OwnerTrail const* recordedTrail = nullptr, bool replacementOnly = false)
{
    if (points.size() == 1)
        return std::nullopt;
    G3D::Vector3 const start(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    float const spotLimit = FollowDetourSpotLimit(bot);
    float const straight = points.empty() ? 0.0f : (points.back() - start).length();
    bool const nearbySpot = allowShortDetour && points.size() >= 3 && straight <= spotLimit;
    auto const* trail = recordedTrail ? recordedTrail :
        (CanReadFollowTrail(bot, leader) ? FollowWalkTrail(ai, bot, leader) : nullptr);
    if (!nearbySpot && (!trail || trail->steps.empty()))
        return std::nullopt;
    float walked = points.empty() ? std::numeric_limits<float>::infinity() : (points[1] - start).length();
    for (std::size_t i = 2; i < points.size(); ++i)
        walked += (points[i] - points[i - 1]).length();

    auto const owner = ai::GroundFollowPoint(leader);
    ai::GroundMeshProbe mesh(bot);
    int const join = trail ? ai::FollowTrailDetourJoin(*trail, {start.x, start.y, start.z}, owner, walked,
        [&](ai::TrailStep const& step)
        {
            if (points.empty())
                return FollowGroundLineClear(ai, bot, start, {step.x, step.y, step.z});
            return ai::GroundFollowFloor(mesh, step.x, step.y, step.z) &&
                bot->IsWithinLOS(step.x, step.y, step.z + bot->GetCollisionHeight(), LINEOFSIGHT_ALL_CHECKS);
        }, points.empty()) : -1;
    bool const shortDetour = nearbySpot && ai::IsFollowDetour(straight, walked, spotLimit);
    if (join < 0 && !shortDetour)
        return std::nullopt;

    uint32 const mapId = bot->GetMapId();
    Map* const map = bot->GetMap();
    auto const routeClear = [&](Movement::PointsArray const& line, bool checkFloor = true)
    {
        return !FollowFallbackDrops(ai, bot, leader, line.back().z) &&
            FollowRouteClear(ai, bot, line, nullptr, {}, !checkFloor) && (!guard || (*guard)(line));
    };
    if (join >= 0)
    {
        Movement::PointsArray line{start};
        line.reserve(trail->steps.size() - join + 2);
        auto const append = [&](G3D::Vector3 const& point)
        {
            float const distance = (point - line.back()).length();
            if (distance == 0.0f)
                return true;
            if (!FollowGroundLineClear(ai, bot, line.back(), point))
                return false;
            line.push_back(point);
            return true;
        };
        bool clear = true;
        for (std::size_t i = join; clear && i < trail->steps.size(); ++i)
        {
            auto const& step = trail->steps[i];
            clear = append({step.x, step.y, step.z});
        }
        if (clear && append({owner.x, owner.y, owner.z}))
        {
            if (routeClear(line))
                return line;
        }
    }
    if (!shortDetour)
        return std::nullopt;

    bool returnRefused = false;
    auto const straightClear = [&](G3D::Vector3 const& end, bool checkFloor = true)
    {
        float const distance = (end - start).length();
        if (distance < sPlayerbotAIConfig.targetPosRecalcDistance || distance > spotLimit ||
            !FollowGroundLineClear(ai, bot, start, end, 0.5f, checkFloor))
            return false;
        if (checkFloor && spotLimit == ai::kPlayerFollowDetourSpotYd &&
            leader->GetExactDist(end.x, end.y, end.z) > 0.1f &&
            !ai::DungeonFollowFloorReaches(ai, bot, end, leader, true, true))
        {
            returnRefused = true;
            return false;
        }
        Movement::PointsArray const line{start, end};
        return routeClear(line, checkFloor);
    };
    if (straightClear(points.back()))
        return Movement::PointsArray{start, points.back()};

    float const orientation = leader->GetOrientation();
    for (float const offset : {M_PI_F / 2.0f, -M_PI_F / 2.0f, M_PI_F})
    {
        float const x = leader->GetPositionX() + 2.0f * std::cos(orientation + offset);
        float const y = leader->GetPositionY() + 2.0f * std::sin(orientation + offset);
        float const leaderZ = leader->GetPositionZ();
        float z = leaderZ;
        if (SameLevelFloorHeight(map, x, y, leaderZ, z, 1.5f) && straightClear({x, y, z}))
            return Movement::PointsArray{start, {x, y, z}};
    }

    if (replacementOnly)
        return std::nullopt;
    if (!returnRefused &&
        ai::FollowDetourHoldNear(WorldPosition(bot).distance(WorldPosition(leader)), bot->IsWithinLOSInMap(leader)))
    {
        auto const& end = points.back();
        if (CanTryPlayerGroundTrail(ai, bot, leader) && straightClear(end, false))
            ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get()
                .BlockFollow(leader->GetGUID(), false, WorldTimer::getMSTime());
        ai::NoteFollowPlace(bot, leader, end.x, end.y, end.z, "follow-detour-hold");
        return Movement::PointsArray{};
    }

    auto const& end = points.back();
    WorldPosition const goal(mapId, end.x, end.y, end.z);
    if (ai::HealSightWalkWakes(ai, bot, goal, &points, true))
    {
        ai::NoteFollowPlace(bot, leader, end.x, end.y, end.z, "follow-detour-pack");
        return Movement::PointsArray{};
    }
    return std::nullopt;
}

// Only the timed check swaps a detour. Stopping also asks BrakePlayerGroundWalk, so a swap in there would call itself.
static bool SwapFollowDetour(PlayerbotAI* ai, Player* bot, LastMovement& move)
{
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != FOLLOW_MOTION_TYPE)
        return false;
    Unit* const followed = sServerFacade.GetChaseTarget(bot);
    Player* const followLeader = followed ? ai::GroundFollowLeader(ai, bot, followed) : nullptr;
    auto const& spline = bot->movespline->_Spline();
    int32 const first = std::max(0, bot->movespline->_currentSplineIdx()) + 1;
    int32 const end = std::min<int32>(spline.last() + 1, spline.getPointCount());
    if (followLeader && first < end && CanJudgeFollowDetour(ai, bot, followLeader))
    {
        G3D::Vector3 const start(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        if (CanReadFollowTrail(bot, followLeader) ||
            (spline.getPoint(end - 1) - start).length() <= FollowDetourSpotLimit(bot))
        {
            Movement::PointsArray points{start};
            for (int32 i = first; i < end; ++i)
                points.push_back(spline.getPoint(i));
            if (auto replacement = FollowDetourReplacement(ai, bot, followLeader, points, true, nullptr))
            {
                bool const walk = bot->HasUnitMovementFlag(MOVEMENTFLAG_WALKING);
                ai->StopMoving();
                if (replacement->empty())
                    move.BlockFollow(followLeader->GetGUID());
                else if (ai->CanMove() && !ai::ExitLatchBlocks(ai, bot))
                {
                    bot->GetMotionMaster()->Update(0);
                    ai::RestorePlayerGroundWalk(ai);
                    // The ground stop can relocate the start of the checked line: a few feet of run-out are fine, a jump elsewhere is not.
                    if (WalkStartLeft(bot, start))
                        return false;
                    bool drop = false;
                    if (!GroundWalkSupported(bot, nullptr, 1, replacement->size(),
                            [&](int32 i) { return (*replacement)[i]; }) &&
                        !(drop = ai::GroundDropLeader(ai, bot) && ai::GroundDropRoute(bot, followLeader, *replacement) &&
                            FollowRouteClear(ai, bot, *replacement, followLeader)))
                        return false;
                    Movement::MoveSplineInit init(bot);
                    init.MovebyPath(*replacement);
                    init.SetWalk(walk);
                    if (init.Launch() > 0)
                    {
                        if (drop)
                            move.gapDropSpline = bot->movespline->GetId();
                        move.directFollowerSplineId = bot->movespline->GetId();
                        move.ClearFollowRefusal();
                    }
                }
                return true;
            }
        }
    }
    return false;
}

bool ai::UpdatePlayerFollowWalk(PlayerbotAI* ai)
{
    Player* const bot = ai->GetBot();
    auto* const context = ai->GetAiObjectContext();
    auto const* map = bot->FindMap();
    if (!context)
        return false;
    auto& move = context->GetValue<LastMovement&>("last movement")->Get();
    if (!map || !(map->IsDungeon() || map->IsRaid()) || !bot->GetGroup())
    {
        move.followLevelPlace.reset();
        return false;
    }
    uint32 const now = WorldTimer::getMSTime();
    auto const motion = bot->GetMotionMaster()->GetCurrentMovementGeneratorType();
    bool const coreWalk = motion == FOLLOW_MOTION_TYPE || motion == CHASE_MOTION_TYPE;
    auto const& spline = *bot->movespline;
    uint32 const id = spline.GetId();
    if (move.followGroundTrailSpline && move.followGroundTrailSpline != id && TortoiseBots::aoe::PlayerLedDungeon(bot))
    {
        move.followGroundTrailSpline.reset();
        ai::NoteFollowPlace(bot, AI_VALUE(Unit*, "follow target"), bot->GetPositionX(), bot->GetPositionY(),
            bot->GetPositionZ(), "follow-ground-trail-end: interrupted");
    }
    auto& footing = move.groundFooting;
    if (move.groundFollowStall.ground && TortoiseBots::aoe::PlayerLedDungeon(bot))
        GroundFollowCatchUpNeeded(ai, bot, AI_VALUE(Unit*, "follow target"));
    if (footing.trailEnd && GroundWalkDistance(*footing.anchor.last, GroundFollowPoint(bot)) > 1.0f)
        footing.trailEnd = false;
    Player* const dungeonLeader = PlayerDungeonGroundLeader(ai, bot);
    bool const allowWading = !bot->IsInCombat();
    bool const wading = map->IsNonRaidDungeon() && FollowLedgeWading(bot);
    Player* const ledgeLeader = wading ? PlayerDungeonGroundLeader(ai, bot, true) : dungeonLeader;
    bool const followsPlayer = ledgeLeader && AI_VALUE(Unit*, "follow target") == ledgeLeader;
    bool const ledgeFoot = followsPlayer && GroundStopOnFoot(bot, wading) && !ai->IsJumping() &&
        (spline.Finalized() || move.gapDropSpline != id);
    WorldPosition const feet(bot);
    auto const point = feet.getVector3();
    if (auto& place = move.followLevelPlace; place && (!ledgeFoot || (point - place->last).length() > 3.0f ||
        !place->Matches(bot->GetMapId(), bot->GetInstanceId(), ledgeLeader->GetGUID(), ai->GetTransitionGeneration())))
        place.reset();
    else if (place)
    {
        place->last = point;
        // Back at an earlier step: the loop between is no part of the way back.
        std::size_t known = 0;
        while (known + 1 < place->count && ((point - place->steps[known]).length() >= 1.0f ||
            !bot->IsWithinLOS(place->steps[known].x, place->steps[known].y, place->steps[known].z + 0.5f)))
            ++known;
        if (known + 1 < place->count)
        {
            place->count = known + 1;
            // Keep the bend: the next step may start behind a corner.
            if ((point - place->steps[known]).length() > 0.1f)
                place->steps[place->count++] = point;
        }
        else if ((point - place->steps[known]).length() >= 1.0f)
            place->steps[place->count++] = point;
        if (place->count == place->steps.size())
            place.reset();
    }
    if (dungeonLeader && GroundStopOnFoot(bot))
    {
        if (footing.mapId != bot->GetMapId() || footing.instanceId != bot->GetInstanceId() ||
            (!footing.trailEnd && (spline.isFalling() || move.gapDropSpline == id)))
            footing = {bot->GetMapId(), bot->GetInstanceId(), {}, {}};
        auto const from = GroundFollowPoint(bot);
        bool const recovering = footing.recoveryProgressMs.has_value();
        if (recovering && move.followGroundTrailSpline == id && !spline.Finalized())
        {
            if (GroundWalkDistance(footing.recoveryProgress, from) >= 0.5f)
            {
                footing.recoveryProgress = from;
                footing.recoveryProgressMs = now;
            }
            // A stalled trail spline would otherwise mask the missing-floor check.
            if (now - *footing.recoveryProgressMs >= kDungeonFollowStallMs)
                move.followGroundTrailSpline.reset();
        }
        if (GroundFloorMissing(ai, bot, false))
        {
            auto const safe = *footing.anchor.last;
            if (std::optional<bool> floorReaches; !recovering && AI_VALUE(Unit*, "follow target") == dungeonLeader &&
                MovementAction(ai, "follow").TryFollowGroundTrail(dungeonLeader, floorReaches, true))
            {
                footing.recoveryProgress = from;
                footing.recoveryProgressMs = now;
                return true;
            }
            constexpr float kShortFootingReturnYd = 8.0f;
            bool const longWay = GroundWalkDistance(from, safe) > kShortFootingReturnYd;
            if (longWay)
            {
                GroundMeshProbe mesh(bot);
                if (auto const floor = mesh(from); floor && *floor <= from.z && GroundStopFloorNear(from.z, *floor))
                {
                    footing.anchor = {};
                    footing.recoveryProgressMs.reset();
                    return false;
                }
            }
            footing.recoveryProgressMs.reset();
            if (GroundWalkDistance(footing.returnedAnchor, safe) > 0.5f)
                footing.olderReturn = footing.lastReturn = std::nullopt;
            if (!footing.olderReturn || now - *footing.olderReturn >= 30000)
            {
                ai->StopMoving(false);
                if (GroundWalkDistance(from, GroundFollowPoint(bot)) > 0.0f)
                    return true;
                move.BlockFollow(dungeonLeader->GetGUID(), false, now);
                footing.returnedAnchor = safe;
                footing.olderReturn = footing.lastReturn;
                footing.lastReturn = now;
                move.followLevelPlace.reset();
                if (auto& trace = TortoiseBots::RunTraceService::Instance(); trace.Active())
                {
                    using namespace TortoiseBots::RunTrace;
                    std::string const detail = "from " + FixedStr(from.x, 1) + " " + FixedStr(from.y, 1) + " " +
                        FixedStr(from.z, 1) + " reason missing floor" + (longWay ? " and no walk" : "");
                    trace.NoteFollowPlace(bot, dungeonLeader, safe.x, safe.y, safe.z, kFollowFootingRescue, detail.c_str());
                }
                bot->NearTeleportTo(safe.x, safe.y, safe.z, bot->GetOrientation());
                return true;
            }
            return false;
        }
        if (spline.Finalized() || move.followGroundTrailSpline != id)
            footing.recoveryProgressMs.reset();
    }
    if ((!GroundStopOnFoot(bot) || ai->IsJumping()) &&
        (!footing.trailEnd || footing.mapId != bot->GetMapId() || footing.instanceId != bot->GetInstanceId()))
        footing = {};
    else if ((footing.anchor.last || move.followGroundTrailSpline == id) &&
        bot->movespline->Finalized() && footing.checkedStop != id)
    {
        footing.checkedStop = id;
        if (RestorePlayerGroundWalk(ai))
        {
            Unit* const target = motion == CHASE_MOTION_TYPE ? sServerFacade.GetChaseTarget(bot) :
                GroundReachSplineTarget(ai, id);
            ai->StopMoving();
            NoteGroundReachRefused(ai, target);
            return true;
        }
        if (move.followGroundTrailSpline == id && GroundFollowTrailDue(ai, bot, AI_VALUE(Unit*, "follow target")))
            return true;
    }
    // The player's jump pauses the record; the place he left stays.
    if (ledgeFoot && (!wading || allowWading) &&
        GroundStopOnFoot(ledgeLeader, allowWading && FollowLedgeWading(ledgeLeader)) &&
        ai->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) && !ai->HasStrategy("stay", ai->GetState()) &&
        !ai->HasStrategy("guard", ai->GetState()))
    {
        if (feet.z - ledgeLeader->GetPositionZ() <= 1.0f ||
            FollowStepNearHeight(FollowWalkTrail(ai, bot, ledgeLeader), feet.x, feet.y, feet.z, false, 2.0f))
            move.followLevelPlace = LastMovement::FollowLevelPlace{feet, ledgeLeader->GetGUID(), bot->GetInstanceId(),
                ai->GetTransitionGeneration(), {{point}}, point};
    }
    auto& fight = move.groundFight;
    if (move.refusedFollowWalk.pending &&
        (!bot->IsAlive() || bot->IsInCombat() || bot->GetMapId() != move.refusedFollowMap ||
            bot->GetInstanceId() != move.refusedFollowInstance))
        move.refusedFollowWalk = {};
    if (fight.instanceId != bot->GetInstanceId() && !fight.target.IsEmpty())
        fight = {};
    if (fight.pending && bot->movespline->Finalized())
    {
        fight.pending = false;
        if (Player* const leader = GroundWalkLeader(ai, bot))
        {
            if (Unit* const target = ai->GetUnit(fight.target); target && target->IsAlive())
            {
                fight.wakeAtRetry = true;
                if (!fight.retry.Due(now, GroundFollowPoint(bot), GroundFollowPoint(target)))
                    MovementAction(ai, "ground fight recovery").RecoverGroundFight(leader, target);
            }
            return true;
        }
    }
    bool const canWakeFight = fight.wakeAtRetry && GroundWalkLeader(ai, bot) && !GroundFightHopping(bot, fight);
    Unit* const retryTarget = canWakeFight ? ai->GetUnit(fight.target) : nullptr;
    bool const retryDue = canWakeFight &&
        (!retryTarget || fight.retry.Due(now, GroundFollowPoint(bot), GroundFollowPoint(retryTarget)));
    if (retryDue)
        fight.wakeAtRetry = false;
    if (move.gapDropSpline == id && !bot->movespline->Finalized())
        return retryDue;
    bool const moving = GroundFollowMoving(bot);
    bool const checkChase = dungeonLeader && motion == CHASE_MOTION_TYPE;
    bool const checkWalk = (moving || checkChase) && move.gapRead.Due(id, now);
    if (checkWalk && checkChase)
        if (Unit* const chaseTarget = sServerFacade.GetChaseTarget(bot);
            GroundFightApproachBlocked(ai, chaseTarget, true))
        {
            if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE)
                ai->StopMoving(false);
            return true;
        }
    if (coreWalk && GroundWalkLeader(ai, bot) && GroundCoreStartBlocked(bot))
    {
        Unit* const target = motion == CHASE_MOTION_TYPE ? sServerFacade.GetChaseTarget(bot) : nullptr;
        ai->StopMoving();
        NoteGroundReachRefused(ai, target);
        return true;
    }
    if (!GroundFollowMoving(bot))
    {
        if (move.refusedFollowWalk.prefixSpline == id && spline.Finalized())
        {
            move.refusedFollowWalk.prefixSpline.reset();
            return true;
        }
        if (!move.gapBlocked.IsEmpty() && bot->movespline->Finalized())
        {
            Player* const leader = GroundFollowLeader(ai, bot);
            if (!move.refusedFollowWalk.pending && !move.gapFloorBlocked && leader &&
                leader->GetGUID() == move.gapBlocked && bot->GetDistance(leader) <= ai->GetRange("follow") &&
                std::fabs(bot->GetPositionZ() - leader->GetPositionZ()) <= kGroundWalkCheckDz)
                move.ClearFollowRefusal();
            else if (leader && GroundFollowRetryDue(ai, bot, leader))
            {
                auto const goal = GroundFollowPoint(leader);
                return move.followRefusal.WakeDue(now, goal.x, goal.y, goal.z) || retryDue;
            }
        }
        return retryDue;
    }
    if (!checkWalk)
        return retryDue;
    RememberPlayerGroundWalk(ai);
    if (SwapFollowDetour(ai, bot, move) || BrakePlayerGroundWalk(ai, true))
        return true;
    if (!move.gapBlocked.IsEmpty() && bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
        move.ClearFollowRefusal();
    return retryDue;
}

bool ai::BrakePlayerGroundWalk(PlayerbotAI* ai, bool keepPrefix)
{
    Player* const bot = ai->GetBot();
    auto* const context = ai->GetAiObjectContext();
    auto const* map = bot->FindMap();
    if (!map || !(map->IsDungeon() || map->IsRaid()) || !context || !bot->GetGroup() || !GroundFollowMoving(bot))
        return false;
    auto& move = AI_VALUE(LastMovement&, "last movement");
    uint32 const id = bot->movespline->GetId();
    if (move.gapDropSpline == id || move.followGroundTrailSpline == id)
        return false;

    auto const motion = bot->GetMotionMaster()->GetCurrentMovementGeneratorType();
    bool const follows = motion == FOLLOW_MOTION_TYPE;
    Unit* const followed = follows ? sServerFacade.GetChaseTarget(bot) : nullptr;
    Player* const followLeader = followed ? GroundFollowLeader(ai, bot, followed) : nullptr;
    Player* const leader = followLeader ? followLeader : GroundWalkLeader(ai, bot);
    if (!leader)
        return false;
    auto const& spline = bot->movespline->_Spline();
    int32 const first = std::max(0, bot->movespline->_currentSplineIdx()) + 1;
    int32 const end = std::min<int32>(spline.last() + 1, spline.getPointCount());
    auto const* trail = followed == leader || move.gapTrailSpline == id ? FollowWalkTrail(ai, bot, leader) : nullptr;
    std::vector<int32> const noLinks;
    auto const& links = move.followMapLinkSpline == id ? move.followMapLinks : noLinks;
    bool const lowerEnd = first < end && (followLeader || move.gapTrailSpline == id) &&
        FollowFallbackDrops(ai, bot, leader, spline.getPoint(end - 1).z);
    // This spline's floor was checked from its actual launch point. Core replans have a different spline ID.
    int32 const blocked = lowerEnd ? first :
        (move.groundMeshSpline == id || move.groundCheckedSpline == id) ? end :
        GroundSplineBlockedAt(bot, trail, first, end, links);
    if (blocked == end)
        return false;

    Unit* target = motion == CHASE_MOTION_TYPE ? sServerFacade.GetChaseTarget(bot) :
        GroundReachSplineTarget(ai, id);
    if (!target && move.playerChaseWait.reachSplineId == id)
        target = ai->GetUnit(move.playerChaseWait.reachTarget);
    Unit* const dropTarget = followed ? followed : target;
    if (!lowerEnd && keepPrefix && dropTarget && GroundDropLeader(ai, bot) && ai->CanMove() && !ExitLatchBlocks(ai, bot) &&
        (!target || !bot->IsValidAttackTarget(target) || !PlayerDungeonGroundLeader(ai, bot) ||
            (!ai->IsTank(bot) && (ai->IsRanged(bot) || ai->IsHeal(bot)))))
    {
        WorldPosition const start(bot);
        Movement::PointsArray line{start.getVector3(), spline.getPoint(end - 1)};
        auto const landing = line.back();
        auto const source = follows ? StandLeashSource::Follow :
            (bot->IsValidAttackTarget(dropTarget) ? StandLeashSource::HostileReach : StandLeashSource::SupportWalk);
        char const* action = follows ? "follow" : "ground fight recovery";
        if (GroundDropRoute(bot, dropTarget, line) &&
            StandLeashJudgeDestination(ai, bot, source, landing.x, landing.y, landing.z).move == StandLeashMove::Allow &&
            !StandLeashRouteVetoed(ai, bot, source, start.fromPointsArray(line)) &&
            !RunWalkDoorVetoed(ai, bot, line, action) && !LedgeHoldRouteRefused(ai, bot, line) &&
            !SideRoomRouteRefused(ai, bot, line) && !WalkCloudLandingRefused(ai, bot, landing) &&
            (!followLeader || FollowRouteClear(ai, bot, line, followLeader)))
        {
            bool const walk = bot->HasUnitMovementFlag(MOVEMENTFLAG_WALKING);
            StopGroundWalk(bot, [&] { ai->StopMoving(false); });
            bot->GetMotionMaster()->Update(0);
            if (!WalkStartLeft(bot, line.front()))
                if (uint32 const dropId = LaunchGroundDrop(bot, dropTarget, line, walk))
                {
                    move.gapDropSpline = dropId;
                    if (follows)
                    {
                        move.directFollowerSplineId = dropId;
                        move.ClearFollowRefusal();
                    }
                }
            return true;
        }
    }
    uint32 const now = WorldTimer::getMSTime();
    if (followed && !followLeader)
    {
        move.gapBlockedFollow = followed->GetGUID();
        move.gapBlockedInstanceId = bot->GetInstanceId();
        move.gapBlockedMs = now;
    }
    if (followLeader || move.gapTrailSpline == id)
    {
        move.BlockFollow(leader->GetGUID(), false, lowerEnd ? std::nullopt : std::optional{now});
        if (keepPrefix && blocked > first && FollowFallbackDrops(ai, bot, leader, spline.getPoint(blocked - 1).z))
            keepPrefix = false;
        auto const& point = spline.getPoint(lowerEnd ? end - 1 : blocked);
        ai::NoteFollowPlace(bot, leader, point.x, point.y, point.z, "follow-unsupported-leg");
    }
    uint32 const prefix = BrakeGroundFollow(bot, first, blocked, keepPrefix, [&] { ai->StopMoving(false); },
        PlayerGroundStopAnchor(ai));
    if (!followLeader && move.gapTrailSpline != id)
    {
        NoteGroundFightBlocked(ai, move, bot, target, now);
        NoteGroundReachRefused(ai, target);
    }
    move.moveFailReason = MOVE_FAIL_NO_LAND_PATH;
    if (prefix && follows)
        move.directFollowerSplineId = prefix;
    return true;
}

static bool ReplayStoredLeg(Player* bot, const WorldPosition& botPos, const std::vector<WorldPosition>& stored,
    std::size_t& replayedGoal, std::vector<WorldPosition>& replayedOut)
{
    replayedOut.clear();
    if (stored.size() < 2)
        return false;
    for (std::size_t goal : ai::RouteReplayGoals(stored.size()))
    {
        WorldPosition const& goalPos = stored[goal];
        if (goalPos.GetMapId() != botPos.GetMapId())
            break;
        std::vector<WorldPosition> meshPath = goalPos.getPathStepFrom(botPos, bot);
        uint32 const type = WorldPosition::LastPathStepType();
        if (type & (ai::kPathTypeNoPath | ai::kPathTypeNotUsingPath | ai::kPathTypeShortcut))
            continue;
        if (meshPath.size() < 2)
            continue;
        float storedLen = 0.0f;
        WorldPosition prev = botPos;
        for (std::size_t i = 0; i <= goal; ++i)
        {
            storedLen += prev.distance(stored[i]);
            prev = stored[i];
        }
        float meshLen = 0.0f;
        for (std::size_t i = 1; i < meshPath.size(); ++i)
            meshLen += meshPath[i - 1].distance(meshPath[i]);
        ai::RouteReplayProbe probe;
        // The mesh path ends on the mesh; a stored point sits a little beside or
        // above it, so "reached" needs room.
        probe.reachable = !(type & ai::kPathTypeIncomplete) && goalPos.isPathTo(meshPath, kRouteReplayReachYd, kRouteReplayReachZYd);
        probe.meshLengthYd = meshLen;
        probe.storedLengthYd = storedLen;
        probe.lastPoint = goal + 1 == stored.size();
        if (!ai::RouteReplayAcceptsProbe(probe))
            continue;
        replayedOut = std::move(meshPath);
        replayedGoal = goal;
        return true;
    }
    return false;
}

// One "move refused: magma" line per bot per this many seconds.
static constexpr time_t kMagmaLogSeconds = 10;

// A bot already standing in magma walks out: spline points within this many
// yards of its own spot are its current footing, not a new entry, so the
// dispatch guard lets them through instead of trapping the bot.
static constexpr float kMagmaWalkOutYd = 3.0f;

// MagmaHazardPolicy.h, MagmaRouteCheckAllowed: maps where the guard has
// actually seen magma, so an unlisted map upgrades to the full guard once its
// own liquid data answers magma. One relaxed flag per map id, written by
// whichever map thread finds the first hit and read on every follow/chase
// tick. A map is learned by MoveTo2's end-point and route checks (every move
// order) and by the melee ring; the follow/chase guard itself runs on listed
// or learned maps only. Map ids are the .map file's three digits (custom ones
// below 1000); anything past the table is simply never learned.
static constexpr uint32 kMagmaSeenMapLimit = 4096;
static std::atomic<bool> gMagmaSeenOnMap[kMagmaSeenMapLimit];

static bool MagmaSeenOnMap(uint32 mapId)
{
    return mapId < kMagmaSeenMapLimit && gMagmaSeenOnMap[mapId].load(std::memory_order_relaxed);
}

static void NoteMagmaSeenOnMap(uint32 mapId)
{
    if (mapId < kMagmaSeenMapLimit)
        gMagmaSeenOnMap[mapId].store(true, std::memory_order_relaxed);
}

// MagmaHazardPolicy.h: the follow/chase guard runs on an instance map where
// magma can be (MagmaGuardApplies, MagmaRouteCheckAllowed). Elsewhere it costs
// nothing at all, terrain queries included: MoveTo2's end-point and route
// checks still learn a map that is missing from the list.
static bool MagmaGuardOn(Player* bot)
{
    return ai::MagmaGuardApplies(bot->GetMap()->IsDungeon()) &&
        ai::MagmaRouteCheckAllowed(ai::MagmaMapLiquidListed(bot->GetMapId()), MagmaSeenOnMap(bot->GetMapId()));
}

static void LogMagmaRefusal(Player* bot, LastMovement& lastMove, const WorldPosition& at, const char* what)
{
    time_t const now = time(nullptr);
    if (lastMove.magmaLogAt && now - lastMove.magmaLogAt < kMagmaLogSeconds)
        return;
    lastMove.magmaLogAt = now;
    TB_LOG_DETAIL("TortoiseBots: %s: move refused: magma at %.1f %.1f %.1f (map %u, %s)", (bot->GetName().c_str()), at.getX(),
        at.getY(), at.getZ(), at.GetMapId(), what);
}

// One row per magma decision (site, bot, x/y/z, the z the core's clamp will
// move the bot to, the navmesh z), on the same per-bot clock as the refusal
// line. Level 1: a live check must see these rows with the stock config.
static void LogMagmaMoveZ(Player* bot, LastMovement& lastMove, const char* site, float x, float y,
    ai::MagmaMoveProbe const& move)
{
    time_t const now = time(nullptr);
    if (lastMove.magmaLogAt && now - lastMove.magmaLogAt < kMagmaLogSeconds)
        return;
    lastMove.magmaLogAt = now;
    TB_LOG_BASIC("TortoiseBots: %s: magma %s at %.1f %.1f %.1f: move z %.1f, navmesh z %.1f (map %u)",
        (bot->GetName().c_str()), site, x, y, move.navmeshZ, move.moveZ, move.navmeshZ, bot->GetMapId());
}

// MagmaHazardPolicy.h: whether the route walks into a liquid hazard after dry
// ground (`hazardAt` then says roughly where: the path point ending the leg).
// ONE sampled guard for magma AND slime (round 2): the predicate asks the
// core's liquid at every CutPathBeforeMagma sample (same spacing, same
// traversal), magma always, slime too when `withSlime` (the 0x81, 0x1 and
// swim-out hand-off routes); `hazardIsSlime` tells a slime hit from magma.
static bool RouteEntersLiquidHazard(Player* bot, const WorldPosition& startPos, TravelPath& movePath,
    WorldPosition& hazardAt, bool withSlime, bool& hazardIsSlime)
{
    TerrainInfo const* terrain = bot->GetMap()->GetTerrain();
    std::vector<PathNodePoint>& points = movePath.GetPath();
    std::vector<ai::MagmaPoint> route;
    route.reserve(points.size());
    for (PathNodePoint const& p : points)
    {
        ai::MagmaPoint m;
        m.x = p.point.getX();
        m.y = p.point.getY();
        m.z = p.point.getZ();
        route.push_back(m);
    }
    ai::MagmaPoint start;
    start.x = startPos.getX();
    start.y = startPos.getY();
    start.z = startPos.getZ();
    ai::LiquidHazard hazard = ai::LiquidHazard::None;
    uint32 const mapId = bot->GetMapId();
    ai::MagmaPathCut const cut = ai::CutPathBeforeMagma(start, route, [terrain, mapId, withSlime, &hazard](ai::MagmaPoint const& m)
    {
        LiquidData liquid{};
        ZLiquidStatus const status = TerrainLiquidStatus(terrain, m.x, m.y, m.z + 0.01f, &liquid);
        if (status == LIQUID_MAP_NO_WATER)
            return false;
        ai::LiquidHazard const at = ai::ClassifyLiquidHazard(ClassicLiquidFlags(liquid.type_flags), static_cast<uint32>(status), withSlime);
        if (at == ai::LiquidHazard::None)
            return false;
        hazard = at;
        return true;
    });
    if (!cut.cut)
        return false;
    if (hazard == ai::LiquidHazard::Magma)
        NoteMagmaSeenOnMap(mapId);
    hazardIsSlime = hazard == ai::LiquidHazard::Slime;
    hazardAt = points[cut.keepPoints].point;
    return true;
}

// Ordinary moves: the same sampled guard, magma only (slime does no damage in
// this core and refusing it would strand bots in Undercity).
static bool RouteEntersMagma(Player* bot, const WorldPosition& startPos, TravelPath& movePath, WorldPosition& magmaAt)
{
    bool hazardIsSlime = false;
    return RouteEntersLiquidHazard(bot, startPos, movePath, magmaAt, false, hazardIsSlime);
}

// The magma guard refuses the whole move: nothing is dispatched (no hop to
// the dry part of the route), the caller sees MOVE_FAIL_MAGMA, and the same
// destination is refused from memory for kMagmaRefusalSeconds: from anywhere
// for an end point in magma (`origin` null), from the same origin cell only
// for a route into magma.
static void RefuseMagmaMove(Player* bot, LastMovement& lastMove, const WorldPosition& endPos, const WorldPosition& magmaAt,
    const WorldPosition* origin, const char* what)
{
    std::int64_t const now = static_cast<std::int64_t>(time(nullptr));
    lastMove.magmaRefusal = origin
        ? ai::MagmaRouteRefusalFor(endPos.GetMapId(), endPos.getX(), endPos.getY(), endPos.getZ(),
              origin->getX(), origin->getY(), origin->getZ(), now)
        : ai::MagmaRefusalFor(endPos.GetMapId(), endPos.getX(), endPos.getY(), endPos.getZ(), now);
    lastMove.moveFailReason = MOVE_FAIL_MAGMA;
    LogMagmaRefusal(bot, lastMove, magmaAt, what);
}

// The magma verdict for ONE point a dispatch is about to send the core to,
// the one-point legs included: the same lowered-z check DispatchMovement's
// waypoint loop runs per point (ai::MagmaAtMoveZ at the z the core's own clamp
// will move the bot to). Round 6's policy applies: a dry navmesh floor more
// than kMagmaDryFloorAboveYd over the clamp reroutes the point there, anything
// else writes the MagmaRefuse row and refuses the whole move before a
// generator exists. A bot already standing in lava keeps walking its own
// footing (kMagmaWalkOutYd) so the guard cannot trap it. `z` is rewritten on a
// reroute; the caller dispatches nothing on false.
static bool DispatchPointMagmaChecked(Player* bot, LastMovement& lastMove, float& x, float& y, float& z,
    const char* site)
{
    if (!ai::MagmaGuardApplies(bot->GetMap()->IsDungeon()) || bot->GetTransport())
        return true;
    ai::MagmaMoveProbe const move = ai::MagmaAtMoveZ(bot, x, y, z);
    if (!move.moveInMagma)
        return true;
    ai::MagmaMoveZPlan const plan = ai::PlanMagmaMoveZ(true, move.moveInMagma, move.navmeshDry,
        move.navmeshZ, move.moveZ);
    if (plan == ai::MagmaMoveZPlan::KeepNavmeshZ)
    {
        z = move.navmeshZ;
        LogMagmaMoveZ(bot, lastMove, site, x, y, move);
        return true;
    }
    float const dx = x - bot->GetPositionX();
    float const dy = y - bot->GetPositionY();
    bool const walkingOut = WorldPosition(bot).isInMagma(bot->GetMap()->GetTerrain()) &&
        dx * dx + dy * dy <= kMagmaWalkOutYd * kMagmaWalkOutYd;
    LogMagmaMoveZ(bot, lastMove, walkingOut ? "walking out" : site, x, y, move);
    if (walkingOut)
    {
        z = move.moveZ;
        return true;
    }
    WorldPosition const magmaAt(bot->GetMapId(), x, y, move.moveZ);
    RefuseMagmaMove(bot, lastMove, magmaAt, magmaAt, nullptr, site);
    return false;
}

// The follow slot / chase goal of HoldFollowOutOfMagma and
// HoldChaseOutOfMagma: magma at the goal, or a route to it that walks into
// magma after dry ground. The goal is probed at the z the core will MOVE the
// bot to (ai::MagmaAtMoveZ: its UpdateAllowedPositionZ clamp), not at the
// unclamped z it was planned at: a slot over a thin floor above magma reads
// dry at the navmesh z and liquid level - 2, inside the lava, at the clamp
// (RFC first-bridge deaths 2026-11-14). `moveOut` carries that probe for the
// decision log. The route is the plain PathFinder (the core's, which excludes
// no liquid) sampled by the SAME guard MoveTo uses (RouteEntersMagma), so a
// hold stands exactly where a MoveTo to that spot would be refused; the
// guard's own rules are in ai::FollowSlotHolds. `magmaAt` is the goal's move
// point or the route's first magma point, for the log.
//
// The route calculation is the expensive half and runs only where magma can
// be (MagmaRouteCheckAllowed): a listed lava instance, or a map whose own
// liquid has answered magma before. Everywhere else the goal's probe stays
// (it is one clamp and one grid read, and it is what learns a map missing
// from the list), the path is skipped.
static bool SlotGoesIntoMagma(Player* bot, const WorldPosition& slot, WorldPosition& magmaAt,
    ai::MagmaMoveProbe* moveOut = nullptr)
{
    if (!ai::MagmaGuardApplies(bot->GetMap()->IsDungeon()))
        return false;
    ai::MagmaMoveProbe const move = ai::MagmaAtMoveZ(bot, slot.getX(), slot.getY(), slot.getZ());
    if (moveOut)
        *moveOut = move;
    if (move.moveInMagma)
    {
        NoteMagmaSeenOnMap(slot.GetMapId());
        magmaAt = WorldPosition(slot.GetMapId(), slot.getX(), slot.getY(), move.moveZ);
        return true;
    }
    bool const routeCheck = ai::MagmaRouteCheckAllowed(ai::MagmaMapLiquidListed(bot->GetMapId()),
        MagmaSeenOnMap(bot->GetMapId()));
    if (!routeCheck)
        return false;
    PathGenerator path(bot);
    path.CalculatePath(slot.getX(), slot.getY(), slot.getZ(), false);
    std::vector<WorldPosition> points;
    Movement::PointsArray const& meshPoints = path.GetPath();
    points.reserve(meshPoints.size());
    for (G3D::Vector3 const& p : meshPoints)
        points.push_back(WorldPosition(slot.GetMapId(), p.x, p.y, p.z));
    if (points.size() < 2)
        return false;
    TravelPath route(std::move(points));
    return RouteEntersMagma(bot, WorldPosition(bot), route, magmaAt);
}

// A point the module can move a follower or chaser to instead of the core's
// sinking goal: (x, y) at the navmesh z the leader's own path uses, when that
// z is dry and the core's clamp there is either dry too or rescuable by the
// navmesh z (ai::PlanMagmaMoveZ: dry and more than kMagmaDryFloorAboveYd
// above the clamp). `out` is the point to dispatch; a navmesh z the move
// guard would refuse is no escape (false). One path calculation; the move
// dispatched to `out` plans its own route.
static bool DryNavmeshPoint(Player* bot, float x, float y, float zRef, WorldPosition& out)
{
    PathGenerator path(bot);
    path.CalculatePath(x, y, zRef, false);
    Movement::PointsArray const& points = path.GetPath();
    if (points.size() < 2)
        return false;
    G3D::Vector3 const& end = points.back();
    ai::MagmaMoveProbe const move = ai::MagmaAtMoveZ(bot, end.x, end.y, end.z);
    if (!move.navmeshDry)
        return false;
    if (ai::PlanMagmaMoveZ(ai::MagmaGuardApplies(bot->GetMap()->IsDungeon()), move.moveInMagma,
            move.navmeshDry, move.navmeshZ, move.moveZ) == ai::MagmaMoveZPlan::Refuse)
        return false;
    out = WorldPosition(bot->GetMapId(), end.x, end.y, end.z);
    return true;
}

// Mounted follow spacing: the on-foot follow slot (FollowDistance 1.5 yd) is
// smaller than a mount model, so mounted companions parked on top of the
// master and each other after every ride. Out of combat and outside
// instances a mounted bot follows this much further out (mod-playerbots
// MovementAction::Follow also widens the follow distance for mounted bots).
static constexpr float kMountedFollowSpacing = 3.0f;

void MovementAction::CreateWp(Player* wpOwner, float x, float y, float z, float o, uint32 entry, bool important)
{
    float dist = wpOwner->GetDistance(x, y, z);
    float delay = 1000.0f * dist / wpOwner->GetSpeed(MOVE_RUN) + sPlayerbotAIConfig.reactDelay;

    //if(!important)
    //    delay *= 0.25;

    Creature* wpCreature = wpOwner->SummonCreature(entry, x, y, z - 1, o, TEMPSUMMON_TIMED_DESPAWN, Milliseconds(uint32(delay)));
    if (!wpCreature)
        return;

    ai->AddAura(wpCreature, 246);

    if (!important)
        wpCreature->SetObjectScale(0.5f);
}

// The module launches its checked path spline itself; the point generator under it is only the
// "walk in flight" marker (POINT_MOTION_TYPE, speed-change re-path on Update). The core
// PointMovementGenerator launches its own path from Initialize() on the next MotionMaster::Update,
// which stops the live player spline (PlayerSideUnit Stop) and replaces the module's checked route
// with the core pathfinder's. Reuse the spline already flying to the same destination; anything
// else (a reset after an interruption, a different spline) falls back to the core behaviour.
class DispatchedPathPointGenerator : public PointMovementGenerator
{
public:
    DispatchedPathPointGenerator(uint32 id, float x, float y, float z, MovementWalkRunSpeedSelectionMode mode)
        : PointMovementGenerator(id, x, y, z, true, {}, {}, nullptr, nullptr, mode), _x(x), _y(y), _z(z) { }

    bool Initialize(Unit* owner) override
    {
        if (!owner->movespline->Finalized())
        {
            G3D::Vector3 const& dest = owner->movespline->FinalDestination();
            float const dx = dest.x - _x;
            float const dy = dest.y - _y;
            float const dz = dest.z - _z;
            // A speed change pending since launch falls through to the core relaunch below: the reuse branch
            // would clear the pending flag (it rides in TRANSITORY) without ever applying the new speed.
            if (dx * dx + dy * dy + dz * dz < 0.01f && !HasFlag(MOVEMENTGENERATOR_FLAG_SPEED_UPDATE_PENDING))
            {
                RemoveFlag(MOVEMENTGENERATOR_FLAG_INITIALIZATION_PENDING | MOVEMENTGENERATOR_FLAG_TRANSITORY | MOVEMENTGENERATOR_FLAG_DEACTIVATED);
                AddFlag(MOVEMENTGENERATOR_FLAG_INITIALIZED);
                if (owner->HasUnitState(UNIT_STATE_NOT_MOVE) || owner->IsMovementPreventedByCasting())
                {
                    AddFlag(MOVEMENTGENERATOR_FLAG_INTERRUPTED);
                    owner->StopMoving();
                    return true;
                }
                owner->AddUnitState(UNIT_STATE_ROAMING_MOVE);
                return true;
            }
            // Debug: another spline is still flying to a different destination, so the core point generator will
            // stop it and launch its own path (the override this helper exists to avoid). The gap says how far off.
            if (Player* bot = owner->ToPlayer())
                if (PlayerbotAI* botAi = PlayerbotAIStorage::Instance().GetAI(bot))
                    sPlayerbotAIConfig.logEvent(botAi, "WalkSplineRelaunch", std::to_string((int)std::sqrt(dx * dx + dy * dy + dz * dz)),
                        std::to_string((int)(bot->movespline->timeRemaining())));
        }
        return PointMovementGenerator::Initialize(owner);
    }

private:
    float _x, _y, _z;
};

namespace
{
namespace mesh = TortoiseBots::MeshHole;

bool MeshHoleRun(Player* bot)
{
    return bot->GetMapId() == mesh::kShadowfangKeep && TortoiseBots::run::BotInRunningRun(bot) &&
        TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed;
}

void NoteMeshHole(PlayerbotAI* ai, mesh::Hole const& hole, char const* reason)
{
    auto& trace = TortoiseBots::RunTraceService::Instance();
    if (trace.Active())
        trace.NoteBotEvent(ai, "mesh-hole", reason, std::to_string(hole.id));
}

bool MeshHolePlanPoint(Player* bot, mesh::Point const& goal)
{
    auto const* plan = TortoiseBots::run::PlanOfMember(bot);
    return plan && std::any_of(plan->steps.begin(), plan->steps.end(), [&](ai::PlanStep const& row)
    {
        // Run orders serialize the coordinates before the engine reads them.
        return goal.Distance({row.x, row.y, row.z}) <= 0.02f;
    });
}

std::optional<bool> MeshHoleEscape(PlayerbotAI* ai, Player* bot, LastMovement::MeshHoleMemory& memo,
    mesh::Hole const& hole, mesh::Point const& from, mesh::Point const& goal, char const* action,
    MovementAction::LaunchGuard const* launchGuard, bool walk)
{
    if (!memo.hole || from.Distance(memo.from) >= 1.0f)
    {
        bool const triedEdge = memo.hole == &hole && memo.edge;
        memo = {&hole, from, {}, bot->GetInstanceId()};
        auto* const vmap = VMAP::VMapFactory::createOrGetVMapManager();
        auto const floor = [&](mesh::Point const& p)
        {
            return vmap->getHeight(bot->GetMapId(), p.x, p.y, p.z + 1.2f, 2.2f);
        };
        unsigned tests = 0;
        auto const clear = [&](mesh::Point const& end)
        {
            float const distance = from.Distance(end);
            if (distance < 0.05f || distance > 16.0f || tests >= 6)
                return false;
            ++tests;
            if (!bot->GetMap()->isInLineOfSight(bot->GetPhaseShift(), from.x, from.y, from.z + 1.2f,
                    end.x, end.y, end.z + 1.2f, LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing))
                return false;
            int const steps = static_cast<int>(std::ceil(distance / 0.5f));
            for (int i = 0; i <= steps; ++i)
            {
                float const t = static_cast<float>(i) / steps;
                mesh::Point const p{from.x + t * (end.x - from.x), from.y + t * (end.y - from.y),
                    from.z + t * (end.z - from.z)};
                if (floor(p) < p.z - 1.0f)
                    return false;
            }
            return true;
        };
        if (auto const* exit = mesh::ExitForBot(hole, from, goal, clear))
        {
            memo.end = *exit;
            memo.found = true;
        }
        else if (!triedEdge)
        {
            mesh::Point edges[] = {{hole.low.x, from.y, from.z}, {hole.high.x, from.y, from.z},
                {from.x, hole.low.y, from.z}, {from.x, hole.high.y, from.z}};
            for (std::size_t i = 0; i < std::size(edges); ++i)
            {
                mesh::Point& edge = edges[i];
                // The next probe needs a full yard of progress even when the bot starts beside the edge.
                constexpr float step = 1.05f;
                float const toEdge = from.Distance(edge);
                if (toEdge >= step)
                    continue;
                float const along = std::sqrt(step * step - toEdge * toEdge);
                if (i < 2)
                    edge.y += from.y + along <= hole.high.y ? along : -along;
                else
                    edge.x += from.x + along <= hole.high.x ? along : -along;
            }
            std::sort(std::begin(edges), std::end(edges), [&](mesh::Point const& a, mesh::Point const& b)
            {
                return from.Distance(a) < from.Distance(b);
            });
            for (mesh::Point& edge : edges)
            {
                if (tests >= 6)
                    break;
                edge.z = floor(edge);
                if (std::abs(edge.z - from.z) > 1.0f || from.Distance(edge) < 1.0f || !clear(edge))
                    continue;
                memo.end = edge;
                memo.found = true;
                memo.edge = true;
                break;
            }
        }
        if (!memo.found)
            NoteMeshHole(ai, hole, "mesh-hole no exit");
    }
    if (!memo.found)
        return std::nullopt;
    std::vector<G3D::Vector3> const points{{from.x, from.y, from.z}, {memo.end.x, memo.end.y, memo.end.z}};
    if (!ai->CanMove() || ai::ExitLatchBlocks(ai, bot) ||
        (launchGuard && !(*launchGuard)(points)) || ai::RunWalkDoorVetoed(ai, bot, points, action))
        return false;
    if (bot->IsSitState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);
    ai::RememberPlayerGroundWalk(ai);
    MotionMaster& mm = *bot->GetMotionMaster();
    mm.Clear();
    mm.Clear(MOTION_SLOT_DEFAULT);
    mm.MoveIdle();
    mm.Update(0);
    ai::RestorePlayerGroundWalk(ai);
    if (WalkStartLeft(bot, points.front()))
        return false;
    Movement::MoveSplineInit init(bot);
    init.MovebyPath(points);
    init.SetWalk(walk);
    if (init.Launch() <= 0)
        return false;
    memo.spline = bot->movespline->GetId();
    NoteMeshHole(ai, hole, memo.edge ? "edge" : "exit");
    return true;
}
}

static std::optional<bool> PrepareMeshHoleWalk(PlayerbotAI* ai, Player* bot, WorldPosition& destination,
    char const* action, bool& redirected, MovementAction::LaunchGuard const* launchGuard = nullptr,
    bool walk = false, Unit* enemy = nullptr, float stopDistance = 0.0f, float spellRange = 0.0f,
    std::function<bool()> const& inReach = {}, bool fixedPoint = true)
{
    uint32 const map = bot->GetMapId();
    if (map != mesh::kShadowfangKeep || destination.GetMapId() != map || !ai || !bot->IsInWorld() ||
        !TortoiseBots::run::BotInRunningRun(bot) || TortoiseBots::run::RunRoleOf(bot) != ai::OwnerRunRole::BotLed ||
        !bot->IsAlive() || bot->IsFalling() || bot->IsFlying() || bot->IsInFlight() ||
        bot->GetTransport() || bot->IsInWater())
        return std::nullopt;

    mesh::Point const from{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
    mesh::Point const goal{destination.getX(), destination.getY(), destination.getZ()};
    mesh::Hole const* source = mesh::FindHole(map, from);
    if (enemy && spellRange >= 8.0f && !source)
        return std::nullopt;
    mesh::Hole const* const goalHole = mesh::FindHole(map, goal);
    if (!enemy && goalHole && MeshHolePlanPoint(bot, goal))
        return std::nullopt;
    bool const ranged = spellRange > ATTACK_DISTANCE;
    if (enemy && goalHole &&
        (ranged ? (inReach ? inReach() : bot->GetDistance(enemy) <= stopDistance) : bot->IsWithinMeleeRange(enemy)) &&
        bot->IsWithinLOSInMap(enemy, LINEOFSIGHT_ALL_CHECKS))
    {
        if (!bot->IsStopped())
            ai->StopMoving();
        NoteMeshHole(ai, *goalHole, "in reach");
        return true;
    }

    auto& memo = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().meshHole;
    if (memo.instance != bot->GetInstanceId())
        memo = {};
    if (memo.spline && bot->movespline && !bot->movespline->Finalized() && bot->movespline->GetId() == memo.spline)
        return true;

    if (memo.edge && memo.hole && from.Distance(memo.end) < 0.1f)
        source = memo.hole;
    if (source)
    {
        if (auto const escaped = MeshHoleEscape(ai, bot, memo, *source, from, goal, action, launchGuard, walk))
            return escaped;
        return std::nullopt;
    }
    if (memo.hole && from.Distance(memo.from) >= 1.0f)
        memo = {};

    if (!goalHole)
        return std::nullopt;
    auto const free = [&](mesh::Point const& point)
    {
        if (from.Distance(point) < 0.05f)
            return true;
        WorldPosition const end(map, point.x, point.y, point.z);
        auto const path = end.getPathStepFrom(WorldPosition(bot), bot, true);
        return path.size() >= 2 && end.isPathTo(path) && !ai::RouteCrossesShutDoor(bot, path, end);
    };
    mesh::Point const* const nearest = fixedPoint ? mesh::ExitForBot(*goalHole, goal, goal, free) : nullptr;
    mesh::Point const& exit = nearest ? *nearest : mesh::ExitForGoal(*goalHole, enemy ? goal : from, goal);
    if (enemy && !ranged && exit.Distance(goal) >= bot->GetMeleeRange(enemy))
        return std::nullopt;
    NoteMeshHole(ai, *goalHole, "goal");
    destination = WorldPosition(map, exit.x, exit.y, exit.z);
    redirected = true;
    return std::nullopt;
}

static void ResumeMeshHolePoint(PlayerbotAI* ai, Player* bot, uint32 id, mesh::Point goal, bool generatePath,
    char const* action, MovementWalkRunSpeedSelectionMode mode)
{
    uint32 const spline = bot->movespline->GetId();
    uint32 const instance = bot->GetInstanceId();
    uint32 const epoch = ai->MovementEpoch();
    auto const& end = bot->movespline->FinalDestination();
    mesh::Point const exit{end.x, end.y, end.z};
    bot->m_Events.AddEventAtOffset(
        [bot, id, goal, generatePath, reason = std::string(action ? action : ""), mode, spline, instance, epoch, exit]
        {
            if (!bot->IsInWorld() || !bot->IsAlive() || bot->GetMapId() != mesh::kShadowfangKeep ||
                bot->GetInstanceId() != instance || bot->movespline->GetId() != spline || !bot->movespline->Finalized() ||
                exit.Distance({bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()}) > 0.1f ||
                !TortoiseBots::run::BotInRunningRun(bot) || TortoiseBots::run::RunRoleOf(bot) != ai::OwnerRunRole::BotLed)
                return;
            PlayerbotAI* const owner = PlayerbotAIStorage::Instance().GetAI(bot);
            if (owner && owner->MovementEpoch() == epoch && owner->CanMove())
                ai::RunDoorPoint(owner, bot, id, goal.x, goal.y, goal.z, generatePath, reason.c_str(), mode);
        }, Milliseconds(bot->movespline->timeRemaining() + 100));
}

bool ai::RunDoorPoint(PlayerbotAI* ai, Player* bot, uint32 id, float x, float y, float z, bool generatePath,
    char const* action, MovementWalkRunSpeedSelectionMode mode, bool meshHoleChecked, bool straightSwim)
{
    if (generatePath && ai && ai->KeepTrackedShore())
        return true;
    if (!meshHoleChecked && bot->GetMapId() == mesh::kShadowfangKeep)
    {
        WorldPosition destination(bot->GetMapId(), x, y, z);
        bool redirected = false;
        uint32 const before = bot->movespline->GetId();
        if (auto const result = PrepareMeshHoleWalk(ai, bot, destination, action, redirected, nullptr,
                mode == MovementWalkRunSpeedSelectionMode::ForceWalk))
        {
            if (*result && bot->movespline->GetId() != before)
                ResumeMeshHolePoint(ai, bot, id, {x, y, z}, generatePath, action, mode);
            return *result;
        }
        if (redirected)
        {
            x = destination.getX();
            y = destination.getY();
            z = destination.getZ();
            generatePath = true;
        }
    }
    if (!straightSwim && GroundWalkLeader(ai, bot))
    {
        bool const walk = mode == MovementWalkRunSpeedSelectionMode::ForceWalk ||
            (mode == MovementWalkRunSpeedSelectionMode::Default && bot->HasUnitMovementFlag(MOVEMENTFLAG_WALKING));
        if (generatePath)
            return MovementAction::LaunchLandWalk(bot, WorldPosition(bot->GetMapId(), x, y, z),
                walk, nullptr, action);
        ai->StopMoving();
        bot->GetMotionMaster()->Update(0);
        ai::RestorePlayerGroundWalk(ai);
        Movement::PointsArray const line{WorldPosition(bot).getVector3(), {x, y, z}};
        if (ai::PlayerGroundRouteBlocked(ai, bot, line) || RunWalkDoorVetoed(ai, bot, line, action))
            return false;
        Movement::MoveSplineInit init(bot);
        init.MovebyPath(line);
        init.SetWalk(walk);
        return init.Launch() > 0;
    }
    if (RunWalkDoorGate(ai, bot, action))
    {
        if (TortoiseBots::run::BotRunNearGates(bot, true))
        {
            // Match the core's point path, including partial paths and its straight fallback.
            std::vector<G3D::Vector3> points{{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()}, {x, y, z}};
            if (generatePath)
            {
                PathGenerator path(bot);
                if (path.CalculatePath(x, y, z) && !(path.GetPathType() & PATHFIND_NOPATH))
                    points.assign(path.GetPath().begin(), path.GetPath().end());
            }
            if (RunWalkDoorVetoed(ai, bot, points, action))
                return false;
        }
        else
            ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().runDoorAction =
                action && *action ? action : "move";
    }
    else if (ai && bot && !TortoiseBots::run::BotInRunningRun(bot) && TortoiseBots::run::BotRunNearGates(bot, true))
        ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().runDoorAction.clear();
    MotionMaster& mm = *bot->GetMotionMaster();
    if (straightSwim)
        TortoiseBots::swim::Update(bot, true);
    mm.MovePoint(id, x, y, z, generatePath, {}, {}, mode);
    return true;
}

// A rounded-corner point must still be on walkable ground: nearest navmesh polygon within a short offset, at roughly
// the expected height. The probe also snaps the point onto the navmesh surface when it is accepted.
bool PathTurnPointOnMesh(Player* bot, G3D::Vector3& point)
{
    if (!bot || !bot->FindMap())
        return false;
    WorldPosition probe(bot->GetMapId(), point.x, point.y, point.z);
    if (!probe.isMmapLoaded(bot->GetInstanceId()))
        return false;
    // Roads are walkable ground of their own polygon kind: a ground-only probe failed every point on a road.
    if (!probe.ClosestCorrectPoint(0.7f, 1.2f, bot->GetInstanceId(), false, NAV_GROUND | NAV_ROAD))
        return false;
    if (std::hypot(probe.getX() - point.x, probe.getY() - point.y) > 0.2f)
        return false;
    if (std::fabs(probe.getZ() - point.z) > 0.8f)
        return false;
    point.x = probe.getX();
    point.y = probe.getY();
    point.z = probe.getZ();
    return true;
}

// Two on-mesh endpoints do not make the segment between them walkable: a rounded corner can still cut across a
// fence, a hole or an unwalkable strip between samples. The segment is walked along the navmesh surface (through
// every connected polygon it crosses) before it is launched; a failed walk keeps the original path or corner.
bool PathTurnSegmentOnMesh(Player* bot, G3D::Vector3 const& from, G3D::Vector3 const& to)
{
    tbhost::travel::NavMeshQueryScope navMesh(bot->GetMapId(), bot->GetInstanceId());
    if (!navMesh.Ready())
        return false;
    dtNavMeshQuery const* query = navMesh.Query();
    TerrainInfo const* terrain = bot->FindMap() ? bot->FindMap()->GetTerrain() : nullptr;
    bool const swim = terrain && RunSwimWaterAt(terrain, from.x, from.y, from.z);
    dtQueryFilter filter;
    filter.setIncludeFlags(swim ? NAV_WATER : (NAV_GROUND | NAV_ROAD));
    filter.setExcludeFlags(NAV_MAGMA_SLIME | NAV_GROUND_STEEP | (swim ? 0 : NAV_WATER));
    float const startPoint[3] = { from.y, from.z, from.x };
    float const endPoint[3] = { to.y, to.z, to.x };
    float const extend[3] = { swim ? 1.0f : 0.7f, swim ? 3.0f : 1.2f, swim ? 1.0f : 0.7f };
    dtPolyRef startRef = INVALID_POLYREF;
    float startNearest[3];
    if (dtStatusFailed(query->findNearestPoly(startPoint, extend, &filter, &startRef, startNearest)) || !startRef)
        return false;
    float result[3];
    dtPolyRef visited[64];
    int visitedCount = 0;
    if (dtStatusFailed(query->moveAlongSurface(startRef, startNearest, endPoint, &filter, result, visited, &visitedCount, 64)))
        return false;
    float const dx = result[2] - to.x, dy = result[0] - to.y, dz = result[1] - to.z;
    return dx * dx + dy * dy < 0.25f && std::fabs(dz) < 1.2f;
}

// Cuts a path's waypoint corners (Chaikin): each corner is replaced by points a quarter of the way back along the
// incoming leg and out along the outgoing leg, so the bot keeps advancing while its direction changes across the
// cut instead of turning at the waypoint. Any cut that leaves the navmesh is left exactly as it was. Combat,
// instances and battlegrounds keep their raw checked routes.
void SmoothGroundPathTurns(Player* bot, std::vector<G3D::Vector3>& points)
{
    Map* const map = bot ? bot->FindMap() : nullptr;
    if (!bot || !map || points.size() < 3 || bot->IsFlying() || bot->IsInFlight() ||
        bot->IsInCombat() || bot->GetTransport() || bot->IsInWater() || bot->IsUnderWater() ||
        bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING) || map->IsDungeon() || bot->InBattleground())
        return;

    std::vector<G3D::Vector3> smoothed;
    smoothed.reserve(points.size() + 8);
    smoothed.push_back(points.front());
    for (std::size_t i = 1; i + 1 < points.size(); ++i)
    {
        G3D::Vector3 const& prev = points[i - 1];
        G3D::Vector3 const& cur = points[i];
        G3D::Vector3 const& next = points[i + 1];
        ai::PathTurnCut const cut = ai::ChaikinCornerCut(
            ai::PathTurnPoint{prev.x, prev.y, prev.z},
            ai::PathTurnPoint{cur.x, cur.y, cur.z},
            ai::PathTurnPoint{next.x, next.y, next.z});
        G3D::Vector3 candidateIn(cut.incoming.x, cut.incoming.y, cut.incoming.z);
        G3D::Vector3 candidateOut(cut.outgoing.x, cut.outgoing.y, cut.outgoing.z);
        if (!cut.cut || !PathTurnPointOnMesh(bot, candidateIn) || !PathTurnPointOnMesh(bot, candidateOut) ||
            !PathTurnSegmentOnMesh(bot, smoothed.back(), candidateIn) ||
            !PathTurnSegmentOnMesh(bot, candidateIn, candidateOut) ||
            !PathTurnSegmentOnMesh(bot, candidateOut, next))
        {
            smoothed.push_back(cur);
            continue;
        }
        smoothed.push_back(candidateIn);
        smoothed.push_back(candidateOut);
    }
    smoothed.push_back(points.back());
    points.swap(smoothed);
}

PlayerbotAI::MovePurpose MovementAction::WalkPurpose() const
{
    if (leashSource == ai::StandLeashSource::Hazard)
        return PlayerbotAI::MovePurpose::Hazard;
    return IsPartyRaiseWalk() ? PlayerbotAI::MovePurpose::PartyRaise : PlayerbotAI::MovePurpose::Ordinary;
}

bool MovementAction::isPossible()
{
    // CanMove also checks the current walk and turns. Only a new walk competes with CarryHome.
    return !TortoiseBots::bg::BgObjectiveWalkHolds(bot) && ai->CanMove(false, WalkPurpose());
}

bool MovementAction::isUseful()
{
    return !ai->HasStrategy("stay", ai->GetState());
}

bool MovementAction::MoveNear(uint32 mapId, float x, float y, float z, float distance)
{
    float angle = GetFollowAngle();
    float const nx = x + cos(angle) * distance;
    float const ny = y + sin(angle) * distance;
    float nz = z;
    bool const floorExempt = bot->IsFlying() || bot->IsInFlight() || bot->GetTransport() ||
        bot->IsInWater() || bot->IsUnderWater() || bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING) ||
        sServerFacade.IsUnderwater(bot);
    if (!floorExempt && mapId == bot->GetMapId() && !SameLevelFloorHeight(bot->GetMap(), nx, ny, z, nz))
        return false;
    return MoveTo(mapId, nx, ny, nz);
}

static bool LandWalkRouteRefused(PlayerbotAI* botAi, Player* bot, Movement::PointsArray const& points,
    ai::LedgeHoldGate ledgeGate, bool checkCloud)
{
    return ai::SideRoomRouteRefused(botAi, bot, points) ||
        (ledgeGate == ai::LedgeHoldGate::Route && ai::LedgeHoldRouteRefused(botAi, bot, points)) ||
        (ledgeGate == ai::LedgeHoldGate::StepOut && ai::LedgeHoldStepOutRefused(botAi, bot, points, true)) ||
        (checkCloud && WalkCloudLandingRefused(botAi, bot, points.back()));
}

void MovementAction::RunFollowLaunch::Record(Movement::PointsArray const& path, int32 ms)
{
    points = path.size();
    length = 0;
    for (std::size_t i = 1; i < points; ++i)
        length += (path[i] - path[i - 1]).length();
    launchMs = ms;
}

// A short walk that never leaves the navmesh: the path comes from the same
// query the routes use (steep ground excluded, stairs allowed), and with no
// real path the bot does not move. The point generator under the spline only
// marks a walk in flight and re-paths in the core when the bot's speed changes.
bool MovementAction::LaunchLandWalk(Player* bot, const WorldPosition& requested, bool walk, uint32* pathTypeOut,
    char const* actionName, int32* launchMsOut, LaunchGuard const* launchGuard, bool meshHoleChecked, Player* followLeader,
    Unit* fightTarget, bool allowShortDetour, ai::LedgeHoldGate ledgeGate, bool checkCloud, WorldObject* dropTarget,
    RunFollowLaunch* followLaunch, WalkFloorGoal const& floorGoal)
{
    if (TortoiseBots::bg::BgObjectiveWalkHolds(bot))
        return false;
    PlayerbotAI* const botAi = PlayerbotAIStorage::Instance().GetAI(bot);
    if (!botAi || !botAi->GetAiObjectContext())
        return false;
    if (botAi->KeepTrackedShore() || GroundFloorMissing(botAi, bot) ||
        (fightTarget && GroundStopOnFoot(bot) && PlayerDungeonGroundLeader(botAi, bot) &&
            ai::GroundFightApproachBlocked(botAi, fightTarget, true)))
        return false;
    WorldPosition endPos(requested);
    bool redirected = false;
    if (!meshHoleChecked)
    {
        LaunchGuard const escapeGuard = [&](Movement::PointsArray const& line)
        {
            return !LandWalkRouteRefused(botAi, bot, line, ledgeGate, checkCloud) && !ai::PathCrossesExit(bot, line) &&
                (!launchGuard || (*launchGuard)(line));
        };
        if (auto const result = PrepareMeshHoleWalk(botAi, bot, endPos, actionName, redirected, &escapeGuard, walk))
        {
            if (*result && launchMsOut)
                *launchMsOut = bot->movespline->timeRemaining();
            return *result;
        }
    }
    WorldPosition botPos(bot);
    std::vector<WorldPosition> path = endPos.getPathStepFrom(botPos, bot);
    uint32 const type = WorldPosition::LastPathStepType();
    if (pathTypeOut)
        *pathTypeOut = type;
    if (path.size() < 2)
        return false;
    Player* const groundLeader = GroundWalkLeader(botAi, bot);
    WorldObject* dropGoal = followLeader ? followLeader : (dropTarget ? dropTarget : fightTarget);
    if (dropGoal && (!groundLeader || !ai::GroundDropLeader(botAi, bot)))
        dropGoal = nullptr;
    bool const pathReaches = ai::GroundDropPathReaches(type, path.back().distance(endPos));
    bool const landPath = ai::ClassifyLandPath(type, botPos.getX(), botPos.getY(), botPos.getZ(),
            path.back().getX(), path.back().getY(), path.back().getZ(), endPos.getX(), endPos.getY(), endPos.getZ()) ==
        ai::LandWalkVerdict::Walk || (dropGoal && pathReaches);
    if (!landPath)
        return false;
    WorldPosition const& reached = path.back();
    LastMovement& lastMove = botAi->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();

    auto points = botPos.toPointsArray(path);
    Player* const following = !fightTarget && dropTarget && actionName && std::strcmp(actionName, "follow") == 0 ?
        dropTarget->ToPlayer() : nullptr;
    Player* const leader = followLeader ? followLeader : following;
    auto groundProof = ai::GroundPathProof::Unchecked;
    if (leader && !redirected && CanTryPlayerGroundTrail(botAi, bot, leader))
        groundProof = type == PATHFIND_NORMAL && pathReaches ? ai::GroundPathProof::Complete : ai::GroundPathProof::Partial;
    bool drop = dropGoal && pathReaches &&
        !GroundWalkSupported(bot, nullptr, 1, points.size(), [&](int32 i) { return points[i]; }, {}, groundProof) &&
        ai::GroundDropRoute(bot, dropGoal, points, true);
    // Apply the same shaft and airborne guards as DispatchMovement so single-point
    // land walks cannot drop down a shaft or walk onto an airborne point.
    std::size_t const shaftAt = drop ? path.size() : ai::FirstShaftIndex(path.size(),
        [&](std::size_t i, float& x, float& y, float& z)
        { x = path[i].getX(); y = path[i].getY(); z = path[i].getZ(); }, path.size());
    if (shaftAt < path.size())
    {
        TB_LOG_DETAIL("TortoiseBots: %s: land walk stops at a shaft (%.1f %.1f %.1f -> %.1f; walking %u of %u)",
            bot->GetName().c_str(), path[shaftAt - 1].getX(), path[shaftAt - 1].getY(), path[shaftAt - 1].getZ(),
            path[shaftAt].getZ(), static_cast<uint32>(shaftAt), static_cast<uint32>(path.size()));
        lastMove.shaftRefusal = ai::ShaftRefusalFor(endPos.GetMapId(), endPos.getX(), endPos.getY(), endPos.getZ(),
            botPos.getX(), botPos.getY(), botPos.getZ(), WorldTimer::getMSTime());
        if (groundLeader && path[shaftAt - 1].getZ() - path[shaftAt].getZ() > ai::kGroundWalkCheckDz)
            NoteGroundFightBlocked(botAi, lastMove, bot, fightTarget, WorldTimer::getMSTime());
        return false;
    }
    std::size_t const airAt = drop ? path.size() : ai::FirstAirborneIndex(path.size(), [&](std::size_t i)
    {
        float surface = INVALID_HEIGHT;
        return DispatchPointAirborne(bot, path[i], surface);
    });
    if (airAt < path.size())
        return false;

    // `reached` is the point the core generator walks to, and the checked
    // step can resolve somewhere other than the asked point: it takes the
    // same magma verdict as every other launch, before the generator exists.
    float reachedX = reached.getX();
    float reachedY = reached.getY();
    float reachedZ = reached.getZ();
    if (!DispatchPointMagmaChecked(bot, lastMove, reachedX, reachedY, reachedZ, "land walk"))
        return false;

    // Keep the navmesh floor Z whenever UpdateAllowedPositionZ would pull a
    // waypoint down below a WMO floor onto subterranean terrain, or down into magma the navmesh point stood clear of.
    bool const magmaGuard = ai::MagmaGuardApplies(bot->GetMap()->IsDungeon()) && !bot->GetTransport();
    for (G3D::Vector3& p : points)
    {
        if (drop)
            break;
        float const navZ = p.z;
        bot->UpdateAllowedPositionZ(p.x, p.y, p.z);
        if (navZ - p.z > kMaxWaypointDrop ||
            (magmaGuard && p.z < navZ && ai::MagmaAtMoveZ(bot, p.x, p.y, p.z).moveInMagma))
            p.z = navZ;
    }

    // Already walking our own spline to this destination in the same walk/run mode: keep it instead of
    // relaunching every turn. (The classify, shaft, airborne and magma checks above have already run for
    // this call, so retaining the checked spline here skips none of them.)
    if (!launchGuard && bot->movespline && lastMove.splineId != 0 && lastMove.splineWalk == walk &&
        bot->movespline->Initialized() && !bot->movespline->Finalized() &&
        bot->movespline->GetId() == lastMove.splineId)
    {
        G3D::Vector3 const& fin = bot->movespline->FinalDestination();
        float const dx = fin.x - endPos.getX(), dy = fin.y - endPos.getY(), dz = fin.z - endPos.getZ();
        if (endPos.GetMapId() == bot->GetMapId() && dx * dx + dy * dy + dz * dz < 1.0f)
        {
            if (launchMsOut)
                *launchMsOut = bot->movespline->Duration();
            return true;
        }
    }

    if (!drop)
        SmoothGroundPathTurns(bot, points);
    auto replacement = followLeader && !drop ?
        FollowDetourReplacement(botAi, bot, followLeader, points, allowShortDetour, launchGuard) : std::nullopt;
    if (replacement)
    {
        lastMove.setPath(TravelPath());
        if (replacement->empty())
        {
            botAi->StopMoving();
            lastMove.moveFailReason = MOVE_FAIL_LEAD_UNREACHABLE;
            lastMove.BlockFollow(followLeader->GetGUID());
            return false;
        }
        points = std::move(*replacement);
        groundProof = ai::GroundPathProof::Unchecked;
    }
    points.front() = botPos.getVector3();
    if (FollowFallbackDrops(botAi, bot, leader, points.back().z))
        return false;
    ai::FollowFloorRepair repair;
    bool refusedPrefix = false;
    if (groundLeader && !drop &&
        !GroundWalkSupported(bot, nullptr, 1, points.size(), [&](int32 i) { return points[i]; }, {}, groundProof) &&
        !(drop = pathReaches && ai::GroundDropRoute(bot, dropGoal, points, !replacement)) &&
        !(repair = replacement ? ai::FollowFloorRepair{} : TryFollowFloorPoints(botAi, bot, following, nullptr, points)))
    {
        if (leader && (followLeader || ai::GroundFollowLeader(botAi, bot, leader) == leader))
        {
            lastMove.BlockFollow(leader->GetGUID(), false, WorldTimer::getMSTime());
            auto const failure = NoteUnsupportedFollowWalk(bot, leader, nullptr, points, "follow-unsupported-walk",
                false, groundProof);
            if (following == leader)
                refusedPrefix = TryRefusedFollowPrefix(botAi, bot, leader, lastMove, points, failure,
                    type == PATHFIND_NORMAL && pathReaches && !replacement && !redirected);
        }
        if (!refusedPrefix)
        {
            NoteGroundFightBlocked(botAi, lastMove, bot, fightTarget, WorldTimer::getMSTime());
            return false;
        }
    }
    Player* const dropFollow = followLeader ? followLeader : (dropGoal == dropTarget && dropTarget && !fightTarget ?
        dropTarget->ToPlayer() : nullptr);
    if (drop && dropFollow && !FollowRouteClear(botAi, bot, points, dropFollow))
        return false;
    if (launchGuard && !(*launchGuard)(points))
        return false;
    if (ai::RunWalkDoorVetoed(botAi, bot, points, actionName) || ai::PathCrossesExit(bot, points))
        return false;
    if (LandWalkRouteRefused(botAi, bot, points, ledgeGate, checkCloud))
        return false;
    if (floorGoal.run && ai::WalkFloorRefused(bot, lastMove, floorGoal, points))
    {
        lastMove.moveFailReason = MOVE_FAIL_WALK_FLOOR;
        return false;
    }

    if (replacement || groundLeader)
    {
        botAi->StopMoving();
        bot->GetMotionMaster()->Update(0);
        ai::RestorePlayerGroundWalk(botAi);
        if (WalkStartLeft(bot, botPos.getVector3()))
            return false;
        if ((repair || refusedPrefix) && (WorldPosition(bot).getVector3() - points.front()).squaredLength() > 0.0f)
            return false;
        if (groundLeader && !refusedPrefix && (drop ? !ai::GroundDropLine(bot, dropGoal, points.back()) :
            !GroundWalkSupported(bot, nullptr, 1, points.size(), [&](int32 i) { return points[i]; }, repair.links,
                groundProof)))
            return false;
        reachedX = points.back().x;
        reachedY = points.back().y;
        reachedZ = points.back().z;
    }
    else
        bot->GetMotionMaster()->Add(new DispatchedPathPointGenerator(endPos.GetMapId(), reachedX, reachedY, reachedZ,
            walk ? MovementWalkRunSpeedSelectionMode::ForceWalk : MovementWalkRunSpeedSelectionMode::ForceRun));
    LogMovementReason(botAi, bot, actionName, "MovePoint", endPos.GetMapId(), reachedX, reachedY, reachedZ);
    Movement::MoveSplineInit init(bot);
    init.MovebyPath(points);
    init.SetWalk(walk);
    int32 const launchMs = init.Launch();
    if (launchMs > 0)
    {
        RememberFollowFloorRepair(bot, following, lastMove, points, repair);
        if (refusedPrefix)
            RememberRefusedFollowPrefix(bot, leader, lastMove, points.back());
        else if (SameRefusedFollow(bot, lastMove, following))
            lastMove.refusedFollowWalk = {};
    }
    if (launchMs > 0 && leader && lastMove.gapBlocked == leader->GetGUID())
        lastMove.followRefusal.unsupportedSinceMs.reset();
    if (followLaunch)
        followLaunch->Record(points, launchMs);
    if (launchMs > 0 && groundLeader && !drop && groundProof == ai::GroundPathProof::Complete)
        lastMove.groundMeshSpline = bot->movespline->GetId();
    if (launchMs > 0 && groundLeader && !drop && CanTryPlayerGroundTrail(botAi, bot, leader))
        lastMove.groundCheckedSpline = lastMove.playerDungeonDoors.splineId = bot->movespline->GetId();
    if (launchMsOut)
        *launchMsOut = launchMs;
    lastMove.splineId = bot->movespline->GetId();
    if (drop && launchMs > 0)
        lastMove.gapDropSpline = lastMove.splineId;
    if ((replacement || (drop && dropFollow)) && launchMs > 0)
        lastMove.directFollowerSplineId = lastMove.splineId;
    if (groundLeader && launchMs > 0)
        lastMove.gapRead.Due(lastMove.splineId, WorldTimer::getMSTime());
    lastMove.splineWalk = walk;
    lastMove.splineTravel = false;
    return launchMs > 0 || (!replacement && !groundLeader);
}

// Water, transports, flight and ghosts keep their own movement.
bool MovementAction::WalkChecked(const WorldPosition& endPos, bool walk, bool checkCloud, bool meshHoleChecked,
    Player* followLeader, bool allowShortDetour, bool supportWalkRouteGuard, Unit* followTarget,
    WalkFloorGoal const& floorGoal)
{
    if (!ai->CanMove(false, WalkPurpose()) || !endPos.isValid() || endPos.GetMapId() != bot->GetMapId() ||
        bot->IsFlying() || bot->IsInFlight() || bot->GetTransport() || !bot->IsAlive() ||
        bot->IsInWater() || bot->IsUnderWater() || bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING) ||
        sServerFacade.IsUnderwater(bot))
        return false;

    WorldPosition botPos(bot);
    if (botPos.distance(endPos) < sPlayerbotAIConfig.targetPosRecalcDistance)
        return false;

    auto const* clouds = checkCloud ? CloudsForWalk() : nullptr;
    if (CloudWalkVerdict(clouds, endPos.getX(), endPos.getY(), endPos.getZ()) != CloudWalk::Allow)
    {
        AI_VALUE(LastMovement&, "last movement").moveFailReason = MOVE_FAIL_GROUND_CLOUD;
        return false;
    }

    auto const ledgeGate = ai::LedgeHoldGateFor(false, leashSource == ai::StandLeashSource::Hazard,
        LeavesDamagingLiquid(), leashSource == ai::StandLeashSource::Blink,
        ai::StandPullPlayerOrdered(ai, leashOrderedTarget));
    LaunchGuard checkedRoute;
    bool cloudRefused = false;
    if (clouds || supportWalkRouteGuard || leashFallbackLandingTarget)
        checkedRoute = [&](Movement::PointsArray const& points)
        {
            G3D::Vector3 const& end = points.back();
            cloudRefused = CloudWalkVerdict(clouds, end.x, end.y, end.z) != CloudWalk::Allow;
            if (cloudRefused || (launchGuard && !launchGuard(points)))
                return false;
            if (leashFallbackLandingTarget && !ai::StandLeashFallbackLandingAllowed(ai, bot, leashFallbackLandingTarget,
                    end.x, end.y, end.z, leashReachYd))
                return false;
            if (!supportWalkRouteGuard)
                return true;
            auto const route = botPos.fromPointsArray(points);
            return route.size() >= 2 && !ai::StandLeashRouteVetoed(ai, bot, leashSource, route) &&
                (!leashFallbackLandingTarget || !ai::StandPullWalkRouteEntersMineRing(bot, route));
        };
    uint32 type = 0;
    int32 launchMs = 0;
    auto const* guard = checkedRoute ? &checkedRoute : (launchGuard ? &launchGuard : nullptr);
    WorldObject* const dropTarget = followTarget ? followTarget :
        (IsPartyRaiseWalk() ? ai->PartyRaiseBody(groundFightTarget) : groundFightTarget);
    if (!LaunchLandWalk(bot, endPos, walk, &type, getName().c_str(), &launchMs, guard, meshHoleChecked, followLeader,
            groundFightTarget, allowShortDetour, ledgeGate, false, dropTarget,
            recordRunFollowLaunch ? &runFollowLaunch : nullptr, floorGoal))
    {
        LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
        if ((!floorGoal.run || lastMove.moveFailReason != MOVE_FAIL_WALK_FLOOR) &&
            (!followLeader || lastMove.moveFailReason != MOVE_FAIL_LEAD_UNREACHABLE))
            lastMove.moveFailReason = cloudRefused ? MOVE_FAIL_GROUND_CLOUD : MOVE_FAIL_NO_LAND_PATH;
        lastMove.movePathType = type;
        if (!type && (followLeader || followTarget) && bot->GetMap()->IsNonRaidDungeon())
            ai::NoteFollowPlace(bot, followLeader ? followLeader : followTarget,
                endPos.x, endPos.y, endPos.z, "follow-no-land-query");
        return false;
    }
    dispatchLaunched = launchMs > 0;
    auto const& move = AI_VALUE(LastMovement&, "last movement");
    bool const refusedPrefix = dispatchLaunched && move.refusedFollowWalk.prefixSpline == bot->movespline->GetId();
    WaitForReach(refusedPrefix ? (bot->movespline->FinalDestination() - botPos.getVector3()).length() :
        botPos.distance(endPos));
    return true;
}


bool MovementAction::MoveNear(WorldObject* target, float distance, IdleMobVeto const* veto, bool supportWalkRouteGuard,
    char const* ownStep, std::function<bool(float, float, float)> const& routeVeto)
{
    if (!target)
        return false;

#ifdef MANGOS
    distance += target->getObjectBoundingRadius();
#endif

    Unit const* targetUnit = target->ToUnit();
    bool const floorExempt = bot->IsFlying() || bot->IsInFlight() || bot->GetTransport() ||
        bot->IsInWater() || bot->IsUnderWater() || bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING) ||
        sServerFacade.IsUnderwater(bot) || target->GetTransport() ||
        (targetUnit && (targetUnit->IsFlying() || targetUnit->IsInFlight() ||
            targetUnit->IsInWater() || targetUnit->IsUnderWater() ||
            targetUnit->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING) ||
            sServerFacade.IsUnderwater(const_cast<Unit*>(targetUnit))));

    float x = target->GetPositionX();
    float y = target->GetPositionY();
    float z = target->GetPositionZ();
    float followAngle = GetFollowAngle();
    unsigned doorRefusals = 0;
    for (float angle = followAngle; angle <= followAngle + 2 * M_PI; angle += M_PI_F / 4.0f)
    {
#ifdef CMANGOS
        float dist = distance + BoundingRadius(target);
        target->GetNearPoint(bot, x, y, z, std::min(dist, ai->GetRange("follow")), angle);
#endif
#ifdef MANGOS
        float x = target->GetPositionX() + cos(angle) * distance,
             y = target->GetPositionY()+ sin(angle) * distance,
             z = target->GetPositionZ();
#endif
        if (!floorExempt && !SameLevelFloorHeight(target->GetMap(), x, y, target->GetPositionZ(), z))
            continue;
        if (!bot->IsWithinLOS(x, y, z + bot->GetCollisionHeight(), LINEOFSIGHT_ALL_CHECKS))
            continue;
        // #947: the flee to a member lands only on a point that wakes no unpulled pack.
        if (veto && veto->Wakes(x, y))
            continue;
        if (routeVeto && routeVeto(x, y, z))
            continue;
        if (ownStep && ai::OwnStepShutDoorPathVetoed(ai, bot, x, y, z, ownStep))
        {
            if (++doorRefusals >= 3)
                return false;
            continue;
        }
        bool moved = MoveTo(target->GetMapId(), x, y, z, false, false, false, false, nullptr, supportWalkRouteGuard);
        if (moved)
            return true;
        if (leashSource == ai::StandLeashSource::Flee && fleeMeshHoleRefused)
            return false;
    }

    //ai->TellError("All paths not in LOS");
    return false;
}

bool MovementAction::FlyDirect(const WorldPosition &startPosition, const WorldPosition &endPosition, WorldPosition& movePosition, TravelPath movePath)
{
    //Fly directly.
    return false;
}

bool MovementAction::UseTaxi(PlayerbotAI* ai, uint32 entry, bool /*needNpc*/)
{
    // A graph flight leg boards through the W5 host seam (the core's ActivateTaxi opcode, never instant flight or a
    // teleport); a refusal fails the move so the travel layer drops the target.
    return tbhost::travel::TaxiFly(ai, entry, nullptr);
}

static bool StartGraphRide(PlayerbotAI* ai, PathNodePoint const& boarding, PathNodePoint const& arrival,
    LastMovement& lastMove)
{
    if (!boarding.entry || arrival.type != PathNodeType::NODE_TRANSPORT || arrival.entry != boarding.entry)
        return false;

    WorldPosition const botPos(ai->GetBot());
    if (boarding.point.GetMapId() != botPos.GetMapId() || boarding.point.distance(botPos) >= INTERACTION_DISTANCE)
    {
        lastMove.setPath(TravelPath());
        return false;
    }

    WorldLocation const destinationDock = arrival.point.ToWorldLocation();
    if (!tbhost::travel::RideBoard(ai, boarding.entry, nullptr, &destinationDock))
        return false;

    lastMove.setPath(TravelPath());
    return true;
}

bool MovementAction::MinimalMove(PlayerbotAI* ai)
{
    if (!sPlayerbotAIConfig.enableMinimalMove)
        return false;

    auto pmo1 = sPerformanceMonitor.start(PERF_MON_ACTION, "minimalMove", ai);

    AiObjectContext* context = ai->GetAiObjectContext();
    Player* bot = ai->GetBot();
    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");

    if (bot->IsInFlight())
        return false;

    if (lastMove.lastPath.empty())
        return false;

    time_t now = time(0);

    if (lastMove.nextTeleport > now)
        return false;

    lastMove.nextTeleport = now + sPlayerbotAIConfig.passiveDelay/1000; //For teleports/transports/ect

    std::vector<PathNodePoint>& path = lastMove.lastPath.GetPath();

    auto nextStep = path.begin();

    bool doDelay = true;

    //Taxi handling: Start taxi and remove path until it ends.
    if (nextStep->type == PathNodeType::NODE_FLIGHTPATH)
    {
        // Same-map only (live 2026-10-03: bots on quest/grind trips teleported
        // cross-map onto auctioneer spots). A taxi leg stamped with another
        // map id is a bad path point, not a flight: the hop below would carry
        // the bot there. Refuse it instead so the stale path is dropped and a
        // fresh destination is picked.
        if (!sRandomBotFacade.IsFreeBot(bot) || nextStep->point.GetMapId() != bot->GetMapId())
        {
            lastMove.lastPath.clear();
            return false;
        }
        if (nextStep->point.sqDistance(bot) > INTERACTION_DISTANCE * INTERACTION_DISTANCE)
        {
            bot->TeleportTo(nextStep->point.ToWorldLocation());

            return true;
        }

        bool didTaxi = UseTaxi(ai, nextStep->entry, false);
        if (!didTaxi)
            return false; // Retain this leg: the taxi was rejected, retry later.

        for (auto& step : path)
        {
            if (step.type == PathNodeType::NODE_FLIGHTPATH && step.entry == nextStep->entry)
                continue;

            lastMove.lastPath.cutTo(step, false); //Remove path until next walk or taxi.
            break;
        }

        return true;
    }

    if (nextStep->type == PathNodeType::NODE_TRANSPORT)
    {
        auto const exitStep = std::next(nextStep);
        return exitStep != path.end() && StartGraphRide(ai, *nextStep, *exitStep, lastMove);
    }

    //Skip over stuff we don't walk.
    if (!nextStep->IsWalkable())
    {
        auto it = std::find_if(std::next(nextStep), path.end(), [](const auto& step) {
            return step.isWalkable();
        });

        if (it != path.end())
        {
            nextStep = it;
            doDelay = true;
        }
    }

    if (!nextStep->IsWalkable())
        return false;

    // Same-map only (live 2026-10-03: bots on quest/grind trips teleported
    // cross-map onto auctioneer spots). This hop stands in for a walk: a path
    // point stamped with another map id is a bad point, not a destination.
    // Drop the stale path so a fresh one is built instead of teleporting.
    if (nextStep->point.GetMapId() != bot->GetMapId())
    {
        lastMove.lastPath.clear();
        return false;
    }

    if (ai->HasPlayerNearby(nextStep->point, sWorld->getFloatConfig(CONFIG_LISTEN_RANGE_YELL)))
        return true;

    bot->TeleportTo(nextStep->point.ToWorldLocation());

    if (std::next(nextStep) == path.end())
    {
        lastMove.lastPath.clear();
        return true;
    }

    uint32 time = 0;

    auto const walkStart = nextStep;
    for (auto it = std::next(nextStep); it != path.end(); ++it)
    {
        time += (nextStep->point.distance(bot) / bot->GetSpeed(MOVE_RUN)) * 1000;

        if (it->type == PathNodeType::NODE_TRANSPORT && nextStep != walkStart)
            break;

        nextStep = it;

        if (!it->IsWalkable() || time > sPlayerbotAIConfig.passiveDelay)
            break;
    }

    lastMove.nextTeleport = now + (time / 1000);

    lastMove.lastPath.cutTo(*nextStep, false);

    return true;
}

void MovementAction::BeforeExecute()
{
    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
    failNoteMark = lastMove.moveTries;
    lastMove.heldReason = 0;
    lastMove.heldEntry = 0;
}

std::string MovementAction::GetFailNote()
{
    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
    bool const tried = lastMove.moveTries != failNoteMark;
    char const* const held = !tried && lastMove.heldReason ? MoveFailReasonName(lastMove.heldReason) : nullptr;
    std::string note = MoveFailNote(MoveFailNoteReason(failNoteMark, lastMove.moveTries,
        MoveFailReasonName(lastMove.moveFailReason), held),
        bot->IsInWater(), bot->IsUnderWater(), bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING), tried ? lastMove.movePathType : 0);
    if (!tried && lastMove.heldEntry)
        note += " by=" + std::to_string(lastMove.heldEntry);
    return note;
}

std::atomic<uint32_t> MovementAction::routeReuseCount{ 0 };
std::atomic<uint32_t> MovementAction::routeRebuildCount{ 0 };

namespace
{
    ai::TravelMemoPoint TravelMemoPointOf(WorldPosition const& pos)
    {
        return { pos.GetMapId(), pos.getX(), pos.getY(), pos.getZ() };
    }
}

ai::TravelSearchAnswer const* MovementAction::HeldTravelSearch(WorldPosition const& startPosition,
    WorldPosition const& searched, bool nodeRoute) const
{
    if (!travelMemory)
        return nullptr;
    return travelMemory->Find(TravelMemoPointOf(startPosition), TravelMemoPointOf(searched), nodeRoute,
        WorldTimer::getMSTime());
}

void MovementAction::NoteTravelSearch(WorldPosition const& startPosition, WorldPosition const& searched,
    TravelPath& found, bool nodeRoute)
{
    if (!travelMemory)
        return;
    bool const empty = found.empty();
    float fromStart = 0.0f;
    if (!empty)
    {
        WorldPosition const back = found.GetBack();
        if (back.GetMapId() != startPosition.GetMapId())
            return;
        fromStart = back.distance(startPosition);
    }
    if (!ai::TravelSearchGaveNoWalk(empty, fromStart))
        return;
    travelMiss.set = true;
    travelMiss.start = TravelMemoPointOf(startPosition);
    travelMiss.goal = TravelMemoPointOf(searched);
    travelMiss.answer = { nodeRoute, empty, WorldPosition::LastPathStepType(), TravelNodeMap::LastRouteFail() };
}

TravelPath MovementAction::ResolveMovePath(const WorldPosition& startPosition, const WorldPosition& endPosition, Unit* mover, LastMovement& lastMove, bool& routePending)
{
    routePending = false;
    float totalDistance = startPosition.distance(endPosition);
    float maxDistChange = totalDistance * 0.1f;

    // Last long path still leads to roughly the same destination.
    if (!lastMove.lastPath.empty() && lastMove.lastPath.GetBack().distance(endPosition) < maxDistChange)
    {
        WorldPosition::LastPathStepType() = lastMove.cachedMovePathType;
        routeReuseCount.fetch_add(1, std::memory_order_relaxed);
        return lastMove.lastPath;
    }

    bool const canSearchDirect = startPosition.CanSearchPathTo(endPosition);
    bool const needsLongPath = !canSearchDirect || totalDistance > sPlayerbotAIConfig.sightDistance;

    TravelPath outMovePath;

    bool const useNodeRoute = needsLongPath && !sTravelNodeMap.GetNodes().empty() && !bot->InBattleground();
    uint32 rebuiltPathType = 0;

    if (useNodeRoute)
    {
        // A route that stops short of the destination (no node route, or an incomplete
        // navmesh path) misses the check above on every turn, and rebuilding it is the
        // most expensive thing a travelling bot does. Keep walking the route it has for
        // a few seconds while the same question is asked. Nothing downstream changes:
        // the shortcut, clip and dispatch below still run each turn, so a move that
        // fails still fails (and is counted by the caller) at the same cadence.
        if (!lastMove.lastPath.empty())
        {
            WorldPosition const lastBack = lastMove.lastPath.GetBack();
            if (TravelRouteCacheDecide(lastMove.routeCache, WorldTimer::getMSTime(),
                    startPosition.GetMapId(), startPosition.getX(), startPosition.getY(), startPosition.getZ(),
                    endPosition.GetMapId(), endPosition.getX(), endPosition.getY(), endPosition.getZ(),
                    lastMove.lastPath.GetPath().size(),
                    lastBack.GetMapId(), lastBack.getX(), lastBack.getY(), lastBack.getZ()) == TravelRouteCacheVerdict::Reuse)
            {
                // The rebuild also left its verdict for the TravelMoveFailed row and the
                // off-graph rescue; replay it.
                TravelNodeMap::LastRouteFail() = lastMove.routeCache.routeFail;
                WorldPosition::LastPathStepType() = lastMove.cachedMovePathType;
                routeReuseCount.fetch_add(1, std::memory_order_relaxed);
                return lastMove.lastPath;
            }
        }

        // A search this thread just ran for nothing is not run again: its answer stands in and the move goes on as then.
        if (ai::TravelSearchAnswer const* held = HeldTravelSearch(startPosition, endPosition, true))
        {
            TravelNodeMap::LastRouteFail() = held->routeFail;
            WorldPosition::LastPathStepType() = held->pathType;
            if (!held->emptyRoute)
                outMovePath.addPath(std::vector<WorldPosition>{ startPosition });
        }
        else
        {
        tbhost::travel::asyncpath::Answer answer;
        switch (tbhost::travel::asyncpath::Request(bot, startPosition, endPosition, answer))
        {
            case tbhost::travel::asyncpath::Ask::Ready:
                // The worker's route, and the verdicts its search left on the worker's thread.
                TravelNodeMap::LastRouteFail() = answer.routeFail;
                WorldPosition::LastPathStepType() = answer.pathStepType;
                outMovePath = std::move(answer.path);
                break;
            case tbhost::travel::asyncpath::Ask::Pending:
                routePending = true;
                return TravelPath();
            case tbhost::travel::asyncpath::Ask::Inline:
                outMovePath = sTravelNodeMap.GetFullPath(startPosition, endPosition, bot); //Pathfind using nodes.
                NoteTravelSearch(startPosition, endPosition, outMovePath, true);
                break;
        }
        }
    }
    else if (canSearchDirect)
    {
        std::vector<WorldPosition> path;
        ai::TravelSearchAnswer const* held = HeldTravelSearch(startPosition, endPosition, false);
        if (held)
        {
            WorldPosition::LastPathStepType() = held->pathType;
            if (!held->emptyRoute)
                path.push_back(startPosition);
        }
        else
            path = startPosition.GetPathTo(endPosition, bot); //Navemesh pathfinding only.
        rebuiltPathType = WorldPosition::LastPathStepType();

        outMovePath.addPath(path);
        if (!held)
            NoteTravelSearch(startPosition, endPosition, outMovePath, false);
    }
    else if (startPosition.GetMapId() == endPosition.GetMapId())
        TravelNodeMap::LastRouteFail() = ai::kTravelTooFarWithoutLink;

    // A route-cache hit returned above, so reaching this line means the route was planned.
    routeRebuildCount.fetch_add(1, std::memory_order_relaxed);

    if (!lastMove.lastPath.empty() && !outMovePath.empty() && lastMove.lastPath.GetBack().distance(endPosition) <= outMovePath.GetBack().distance(endPosition))
    {
        outMovePath = lastMove.lastPath;
        WorldPosition::LastPathStepType() = lastMove.cachedMovePathType;
    }
    else
        lastMove.cachedMovePathType = rebuiltPathType;

    if (useNodeRoute && !outMovePath.empty())
    {
        WorldPosition const back = outMovePath.GetBack();
        lastMove.routeCache = TravelRouteCacheStamp(WorldTimer::getMSTime(),
            startPosition.GetMapId(), startPosition.getX(), startPosition.getY(), startPosition.getZ(),
            endPosition.GetMapId(), endPosition.getX(), endPosition.getY(), endPosition.getZ(),
            back.GetMapId(), back.getX(), back.getY(), back.getZ(),
            TravelNodeMap::LastRouteFail());
    }
    else if (useNodeRoute)
        lastMove.routeCache = TravelRouteCacheEntry();

    // A NOPATH fallback carries no route at all: tag the point so the dispatch
    // below can tell it from a clipped real path and keep failing (retry/drop)
    // instead of walking toward an unreachable target forever. PORTAL with no
    // entry is not a real route node (portals/teleports always carry one).
    if (outMovePath.empty() && (canSearchDirect || startPosition.GetMapId() != endPosition.GetMapId()))
        outMovePath.addPoint(PathNodePoint{ endPosition, PathNodeType::NODE_STATIC_PORTAL, 0 });

    return outMovePath;
}
bool MovementAction::HandleSpecialMovement(TravelPath& path)
{
    PathNodePoint currentPoint = path.GetPath().front();
    PathNodePoint nextPoint;
    if (path.GetPath().size() > 1)
        nextPoint = *std::next(path.GetPath().begin());

    //Game object portals: walk to the object and click it through the core's typed game-object use, the way a player
    //would. The transport legs and area triggers below stay the engine's own seams.
    if (currentPoint.type == PathNodeType::NODE_STATIC_PORTAL && currentPoint.entry)
    {
        GameObjectTemplate const* data = sObjectMgr->GetGameObjectTemplate(currentPoint.entry);
        if (!data || data->type != GAMEOBJECT_TYPE_SPELLCASTER)
            return false;

        if (bot->IsMounted())
        {
            if (bot->IsFlying() && WorldPosition(bot).currentHeight() > 10.0f)
                return false;
            ai->Unmount();
        }

        for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "nearest game objects no los"))
        {
            GameObject* go = ai->GetGameObject(guid);
            if (!go || go->GetEntry() != currentPoint.entry)
                continue;

            if (tbhost::UseGameObject(bot, go))
                return true;
        }

        return false;
    }

    if (currentPoint.type == PathNodeType::NODE_AREA_TRIGGER)
    {
        if (currentPoint.entry)
        {
            AI_VALUE(LastMovement&, "last area trigger").lastAreaTrigger = currentPoint.entry;
            if (tbhost::EnterAreaTrigger(bot, currentPoint.entry))
                return true;
            // The core said no (conditions, level, an instance rule): the route planner leaves this trigger out for a
            // while (TravelCostContext::canUseAreaTrigger), so the next route goes another way or the target drops.
            SET_AI_VALUE2(time_t, "manual time", "area trigger refused::" + std::to_string(currentPoint.entry),
                time(nullptr) + 600);
            return false;
        }
        else
            return bot->TeleportTo(nextPoint.point.GetMapId(), nextPoint.point.getX(), nextPoint.point.getY(), nextPoint.point.getZ(), nextPoint.point.getO(), TELE_TO_NONE);
    }

    if (currentPoint.type == PathNodeType::NODE_TRANSPORT)
        return StartGraphRide(ai, currentPoint, nextPoint, AI_VALUE(LastMovement&, "last movement"));

    if (nextPoint.type == PathNodeType::NODE_FLIGHTPATH && nextPoint.entry)
        return UseTaxi(ai, nextPoint.entry, true) ? true : false;

    if (nextPoint.type == PathNodeType::NODE_TELEPORT && nextPoint.entry)
    {
        // The hearthstone and the class teleports are 10 s casts: wait for the one in
        // progress instead of declining the leg, which made the travel step walk on
        // and interrupt it every few seconds (live: bots re-hearthing every ~13 s).
        Spell* currentSpell = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (currentSpell && currentSpell->m_spellInfo->Id == nextPoint.entry)
            return true;

        bool canCastNow = !bot->IsFlying() || WorldPosition(bot).currentHeight() < 10.0f;

        if (nextPoint.entry == ai::travel_link::kHearthstoneSpell) // Hearthstone
        {
            if (AI_VALUE2(bool, "action useful", "hearthstone") && canCastNow)
                return ai->DoSpecificAction("hearthstone", Event("move action"), true) ? true : false;
        }
        else if (sServerFacade.IsSpellReady(bot, nextPoint.entry) && canCastNow && AI_VALUE2(uint32, "has reagents for", nextPoint.entry) > 0)
        {
            if (AI_VALUE2(uint32, "current mount speed", "self target"))
            {
                ai->Unmount();
            }

            ai->RemoveShapeshift();

            // Cast directly: the "cast" chat command read the spell id as a repeat
            // count after the bot link and never found the spell.
            if (bot->isMoving())
                ai->StopMoving();

            if (ai->CastSpell(nextPoint.entry, bot))
                return true;
        }

        AI_VALUE(LastMovement&, "last movement").setPath(TravelPath());
        return false;
    }

    return false;
}

void MovementAction::UpdateFlyingState(
    WorldPosition& movePosition,
    float totalDistance,
    float originalZ,
    float maxDist,
    bool isWalking)
{
}

// The last point of the bot's current spline, when it holds points.
static bool StandLeashSplineEnd(Player* bot, float& x, float& y, float& z)
{
    if (!bot || !bot->movespline)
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

// The end of the spline the dispatch launched for this walk: its recorded id must still be the member's spline, and
// its endpoint is the one recorded with that launch (a failed launch leaves the previous, possibly completed spline).
static bool StandLeashLaunchedWalkEnd(Player* bot, LastMovement const& lastMove, float& x, float& y, float& z)
{
    uint32 const current = bot && bot->movespline ? bot->movespline->GetId() : 0;
    if (!ai::StandLeashLaunchedWalkMatches(current, lastMove.plannedRouteSplineId, lastMove.plannedRouteSplineEndSet))
        return false;
    x = lastMove.plannedRouteSplineEnd.getX();
    y = lastMove.plannedRouteSplineEnd.getY();
    z = lastMove.plannedRouteSplineEnd.getZ();
    return true;
}

// TortoiseBots.Run.ChasePathCache: a successful swim hand-off launch is the guarded fallback's walk too: record the spline
// it launched and where that spline ends, and mark the route full only when the hand-off walked its whole route (a clipped
// or substituted leg is not a settleable route end).
static void StandLeashRecordHandoffLaunch(Player* bot, LastMovement& lastMove, const WorldPosition& routeEnd, bool fullRoute)
{
    if (!bot || !bot->movespline)
        return;
    float endX = 0.0f, endY = 0.0f, endZ = 0.0f;
    if (!StandLeashSplineEnd(bot, endX, endY, endZ))
        return;
    lastMove.plannedRouteSplineId = bot->movespline->GetId();
    lastMove.plannedRouteSplineEnd = WorldPosition(bot->GetMapId(), endX, endY, endZ);
    lastMove.plannedRouteSplineEndSet = true;
    lastMove.plannedRouteEnd = routeEnd;
    lastMove.plannedRouteEndSet = true;
    lastMove.plannedRouteEndFull = fullRoute && ai::StandLeashWalkEndIsRouteEnd(endX, endY, endZ,
        routeEnd.getX(), routeEnd.getY(), routeEnd.getZ());
}

bool MovementAction::DispatchMovement(TravelPath movePath, WorldPosition const& requested, bool generatePath,
    bool masterWalking, bool exactRoute, bool supportWalkRouteGuard, bool travelDispatch, bool walkStartRestored,
    std::vector<AoeHazardCircle> const* clouds, bool leadTrackPath, bool fixedSpline, bool swimLeg, Player* followLeader,
    Unit* followTarget, bool allowShortDetour, WalkFloorGoal const& floorGoal)
{
    MotionMaster& mm = *bot->GetMotionMaster();
    // The recorded walk checked hazards along the lead's linked steps. Replacing their heights loses that route.
    bool const recordedRunFollow = exactRoute && leadTrackPath;
    LastMovement& dispatchMove = AI_VALUE(LastMovement&, "last movement");
    dispatchLaunched = true;    // until a launch below says the core dropped the walk
    if (ai::ExitLatchBlocks(ai, bot))   // #1265: the way out of a damaging liquid is not replaced by a dispatch that is not its own
    {
        dispatchMove.moveFailReason = MOVE_FAIL_EXIT_LATCH;
        return false;
    }

    bool const desiredWalk = ai::WalkModePolicy::DispatchWalks(masterWalking, bot->m_movementInfo.HasMovementFlag(MOVEMENTFLAG_WALKING));

    // Already walking our own spline to this very destination (a loot/service/combat action re-issuing its
    // MoveTo every turn): keep the flying spline instead of clearing and relaunching it each turn, which read
    // as the bot stepping back and forth in place. A walk/run mode change since launch, or a destination the
    // magma verdict no longer accepts as-is, always falls through to a fresh checked dispatch below. (A
    // swim-exit takeover dispatches a different destination than the swim spline's, so it never matches here.)
    // A guarded walk keeps no spline under way: it was not judged.
    if (!swimLeg && !launchGuard && !movePath.GetPath().empty() && bot->movespline && dispatchMove.splineId != 0 &&
        dispatchMove.splineWalk == desiredWalk &&
        bot->movespline->Initialized() && !bot->movespline->Finalized() &&
        bot->movespline->GetId() == dispatchMove.splineId)
    {
        WorldPosition const& dest = movePath.GetPath().back().point;
        G3D::Vector3 const& fin = bot->movespline->FinalDestination();
        float const dx = fin.x - dest.getX(), dy = fin.y - dest.getY(), dz = fin.z - dest.getZ();
        if (dest.GetMapId() == bot->GetMapId() && dx * dx + dy * dy + dz * dz < 1.0f)
        {
            float checkedX = dest.getX(), checkedY = dest.getY(), checkedZ = dest.getZ();
            if (CloudWalkVerdict(clouds, fin.x, fin.y, fin.z) == CloudWalk::Allow &&
                DispatchPointMagmaChecked(bot, dispatchMove, checkedX, checkedY, checkedZ, "dispatch point") &&
                std::fabs(checkedX - dest.getX()) < 0.01f && std::fabs(checkedY - dest.getY()) < 0.01f &&
                std::fabs(checkedZ - dest.getZ()) < 0.01f)
                return true;
        }
    }

    bool const checkGroundFollow = !swimLeg && !recordedRunFollow;
    Player* const following = checkGroundFollow && followTarget ? ai::GroundFollowLeader(ai, bot, followTarget) : nullptr;
    Player* const dropCheckLeader = checkGroundFollow && (getName() == "follow" || getName() == "formation station") ?
        (followTarget ? following : ai::GroundFollowLeader(ai, bot)) : nullptr;
    Player* const groundLeader = following ? following : (checkGroundFollow ? GroundWalkLeader(ai, bot) : nullptr);
    if (groundLeader && GroundFloorMissing(ai, bot))
        return false;
    if (!groundLeader)
        mm.Clear();
    dispatchMove.plannedRouteEndFull = false;
    dispatchMove.plannedRouteSplineId = 0;
    dispatchMove.plannedRouteSplineEnd = WorldPosition();
    dispatchMove.plannedRouteSplineEndSet = false;

    // A walk flag an action has just set (MoveToRpgTargetAction) must ride this
    // same dispatch, and a walking bot is never flipped to run here: the core
    // sends a launch's walk/run change with the pre-launch mode restored last,
    // so a run spline launched on walk flags leaves watching clients walking
    // until they reload. Leftover flags are cleared before the next tick's
    // moves are dispatched (PlayerbotAI::DoNextAction); the master's walking is
    // mimicked only through the walkDistance gate above.
    ForcedMovement moveMode = desiredWalk ? FORCED_MOVEMENT_WALK : FORCED_MOVEMENT_RUN;

    std::vector<WorldPosition> path = movePath.GetPointPath();

    // Same-map only (live 2026-10-03: cross-map walks landed on auctioneer
    // spots). A walk point stamped with another map id can never ride a
    // same-map spline: MovePoint below launches on the bot's own map, so a
    // far point with the wrong id walks somewhere unrelated instead of
    // failing. Refuse it so the travel target counts a retry and cools down.
    // Transport/scripted legs are not walks: HandleSpecialMovement consumes
    // them before this dispatch (RideTaxi/UseTransport), so skip them here.
    for (auto const& step : movePath.GetPath())
        if (step.IsWalkable() && step.point.GetMapId() != bot->GetMapId())
            return false;

    // A path that leads nowhere - empty, or only the point the bot stands on - must not be
    // launched: the core rejects a one-point spline (MoveSplineInitArgs::Validate, path[0]
    // is always the current position) and the caller would ask for the same move every
    // tick. Report the failure instead, so the travel target counts a retry and cools down.
    // A clipped route tail (or a sparse first hop cut by the gap rule) can also leave a
    // single point further ahead: that still walks via a plain MovePoint below. The
    // ResolveMovePath NOPATH fallback (a lone entry-less portal point, no route behind
    // it) is not a real path: walking it would DecRetry forever and the unreachable
    // target would never drop. Mesh-hole self-paths and cross-map stubs fail too.
    WorldPosition botPos(bot);
    bool noRouteFallback = false;
    if (!movePath.GetPath().empty())
    {
        const PathNodePoint& front = movePath.GetPath().front();
        noRouteFallback = TravelIsNoRouteFallbackPoint(movePath.GetPath().size(),
            (int)front.type, front.entry);
    }
    bool singlePointMove = !noRouteFallback && path.size() == 1 && path.front().GetMapId() == botPos.GetMapId() &&
        path.front().distance(botPos) >= sPlayerbotAIConfig.targetPosRecalcDistance;
    if (path.size() < 2 && (!singlePointMove || fixedSpline))
    {
        AI_VALUE(LastMovement&, "last movement").moveFailReason = MOVE_FAIL_DISPATCH_SHORT;
        return false;
    }

    // #1265 ledge hold: which line test this walk takes (ai::LedgeHoldGateFor). A step out of a ground effect or a mine is tested
    // strictly; the way out of a damaging liquid, Blink and a player's or GM's order are not tested; the run's direct and hop rows
    // walk their own spline, not this dispatch.
    ai::LedgeHoldGate const ledgeGate = ai::LedgeHoldGateFor(false, leashSource == ai::StandLeashSource::Hazard,
        LeavesDamagingLiquid(), leashSource == ai::StandLeashSource::Blink, ai::StandPullPlayerOrdered(ai, leashOrderedTarget));

    if (singlePointMove)
    {
        // A support walk that cannot state its route (a lone point ahead, no segment where it walks) is no walk under the guard:
        // the route is what the guard reads, so a move without one waits.
        if (supportWalkRouteGuard && ai::StandLeashRouteUnstated(ai, bot, leashSource))
        {
            PullStrategy const* const pull = generatePath && getName() == "reach pull" ? PullStrategy::Get(ai) : nullptr;
            // WalkChecked can judge the generated foot route before the puller moves.
            bool const checkBodyRoute = pull && pull->IsCommandBodyOrder() && groundFightTarget &&
                pull->GetTarget() == groundFightTarget && TortoiseBots::run::StandPullAwayPullLead(bot);
            if (!checkBodyRoute)
            {
                dispatchMove.moveFailReason = MOVE_FAIL_SUPPORT_WALK_PACK;
                return false;
            }
        }
        // A single point ahead cannot seed a spline (path[0] is the current
        // position). A leg the pathfinder owns (generatePath) walks as a
        // checked launch; a noPath/fly/swim leg keeps its plain MovePoint.
        // The hazard rewrite is skipped: with no segment there is nothing to
        // bend around a hazard. This point IS what the dispatch hands the
        // core (a clipped route tail can clamp into lava even when the end
        // point MoveTo2 probed was dry), so it takes the same magma verdict
        // as every spline waypoint before either launch below.
        WorldPosition movePosition = path.back();
        float airSurface = INVALID_HEIGHT;
        if (DispatchPointAirborne(bot, movePosition, airSurface))
        {
            TB_LOG_DETAIL("TortoiseBots: %s: move dispatch refuses a point in the air (%.1f %.1f %.1f, surface %.1f)",
                bot->GetName().c_str(), movePosition.getX(), movePosition.getY(), movePosition.getZ(), airSurface);
            dispatchMove.moveFailReason = MOVE_FAIL_INVALID_DEST;
            dispatchMove.setPath(TravelPath());
            return false;
        }
        // When generatePath is true, WalkChecked -> LaunchLandWalk resolves the live
        // navmesh path and checks FirstShaftIndex on actual segments; avoid refusing
        // single-point stair moves upfront on the raw chord before navmesh pathing.
        bool const singleShaftCheck = !generatePath && !bot->IsFlying() && !bot->IsInFlight() && !bot->GetTransport() && !bot->IsInWater() &&
            !bot->IsUnderWater() && !bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING);
        if (singleShaftCheck && ai::SegmentIsShaft(botPos.getX(), botPos.getY(), botPos.getZ(),
                movePosition.getX(), movePosition.getY(), movePosition.getZ(), false))
        {
            TB_LOG_DETAIL("TortoiseBots: %s: single-point move dispatch stops at a shaft (%.1f %.1f %.1f -> %.1f)",
                bot->GetName().c_str(), botPos.getX(), botPos.getY(), botPos.getZ(), movePosition.getZ());
            dispatchMove.shaftRefusal = ai::ShaftRefusalFor(movePosition.GetMapId(), movePosition.getX(),
                movePosition.getY(), movePosition.getZ(), botPos.getX(), botPos.getY(), botPos.getZ(),
                WorldTimer::getMSTime());
            dispatchMove.moveFailReason = MOVE_FAIL_INVALID_DEST;
            if (botPos.getZ() - movePosition.getZ() > ai::kGroundWalkCheckDz)
                NoteGroundFightBlocked(ai, dispatchMove, bot, groundFightTarget, WorldTimer::getMSTime());
            dispatchMove.setPath(TravelPath());
            return false;
        }
        float checkedX = movePosition.getX();
        float checkedY = movePosition.getY();
        float checkedZ = movePosition.getZ();
        if (!DispatchPointMagmaChecked(bot, dispatchMove, checkedX, checkedY, checkedZ, "dispatch point"))
        {
            dispatchMove.setPath(TravelPath());
            return false;
        }
        movePosition = WorldPosition(movePosition.GetMapId(), checkedX, checkedY, checkedZ);
        if (FollowFallbackDrops(ai, bot, dropCheckLeader, checkedZ))
        {
            dispatchMove.moveFailReason = MOVE_FAIL_NO_LAND_PATH;
            dispatchMove.BlockFollow(dropCheckLeader->GetGUID());
            return false;
        }
        if (CloudWalkVerdict(clouds, checkedX, checkedY, checkedZ) != CloudWalk::Allow)
        {
            dispatchMove.moveFailReason = MOVE_FAIL_GROUND_CLOUD;
            return false;
        }
        // The lone point is a walk too (a MovePoint or a checked land walk): the same route test as the spline below, on the navmesh
        // route from the member's own spot to the point.
        bool const stepOverLine = ledgeGate == ai::LedgeHoldGate::StepOut &&
            ai::LedgeHoldStepOutWalkRefused(ai, bot, movePosition.getX(), movePosition.getY(), movePosition.getZ(), true);
        ledgeStepRefused |= stepOverLine;
        bool const sideRoomGate = ai::SideRoomWalkRefused(ai, bot, movePosition.getX(), movePosition.getY(), movePosition.getZ());
        if (stepOverLine || sideRoomGate || (ledgeGate == ai::LedgeHoldGate::Route &&
                ai::LedgeHoldWalkRefused(ai, bot, movePosition.getX(), movePosition.getY(), movePosition.getZ())))
        {
            dispatchMove.moveFailReason = MOVE_FAIL_STAND_LEASH;
            dispatchMove.setPath(TravelPath());
            return false;
        }
        if (leashFallbackLandingTarget && !ai::StandLeashFallbackLandingAllowed(ai, bot, leashFallbackLandingTarget,
                movePosition.getX(), movePosition.getY(), movePosition.getZ(), leashReachYd))
        {
            dispatchMove.moveFailReason = MOVE_FAIL_STAND_LEASH;
            dispatchMove.setPath(TravelPath());
            return false;
        }
        // A guarded walk is no queued MovePoint: nothing says it launched, and the cast is cut only for a launched walk.
        if (!generatePath && launchGuard)
        {
            dispatchMove.moveFailReason = MOVE_FAIL_SUPPORT_WALK_PACK;
            dispatchMove.setPath(TravelPath());
            return false;
        }
        if (!generatePath)
        {
            // A noPath/fly/swim leg keeps its plain launch (a MovePoint with
            // pathfinding): these legs asked for no module route, so only the
            // point itself is checked.
            auto const mode = moveMode == FORCED_MOVEMENT_WALK
                ? MovementWalkRunSpeedSelectionMode::ForceWalk : MovementWalkRunSpeedSelectionMode::ForceRun;
            if (!ai::RunDoorPoint(ai, bot, movePosition.GetMapId(), movePosition.getX(), movePosition.getY(),
                    movePosition.getZ(), true, getName().c_str(), mode, true))
                return false;
            WaitForReach(botPos.distance(movePosition));
            // Codex r16: a single-point walk is a guarded route too: recorded, so the supervision reads it against the live idle packs
            // (a patrol entering its route after the launch) and judges the spline the point generator launches again after an interruption.
            if (ai::StandPullPlayerOrdered(ai, leashOrderedTarget))
                ai::StandLeashRouteForget(bot);
            else if (supportWalkRouteGuard)
                ai::StandLeashRouteRemember(bot, leashSource);
            if (leashSource == ai::StandLeashSource::Hazard)
                ai::StandLeashRouteExempt(bot);
            return true;
        }
        if (!WalkChecked(movePosition, moveMode == FORCED_MOVEMENT_WALK, clouds != nullptr, true, followLeader,
                allowShortDetour, supportWalkRouteGuard, followTarget,
                !exactRoute && !swimLeg ? floorGoal : WalkFloorGoal{}))
        {
            dispatchMove.setPath(TravelPath());
            return false;
        }
        if (ai::StandPullPlayerOrdered(ai, leashOrderedTarget))
            ai::StandLeashRouteForget(bot);
        else if (supportWalkRouteGuard)
            ai::StandLeashRouteRemember(bot, leashSource);
        if (leashSource == ai::StandLeashSource::Hazard)
            ai::StandLeashRouteExempt(bot);
        return true;
    }

    // The hazard rewrite and the stored-leg replay below both re-path the
    // points; an exact route (the mine step-out's scored path) must reach the
    // spline as checked.
    bool const hazardRewrote = exactRoute ? false : GeneratePathAvoidingHazards(path);
    if (path.size() < 2)
    {
        AI_VALUE(LastMovement&, "last movement").moveFailReason = MOVE_FAIL_HAZARD_SHORT;
        return false; // the hazard rewrite left nothing to walk
    }

    // The stored stretch only says where to go: ask the live navmesh for a
    // path from the bot to the leg's end and walk that instead; when the end
    // cannot be reached, try a nearer stored point (half the index, a bounded
    // number of times). Only on land, and never over a hazard rewrite (which
    // keeps its own bent shape) or an exact route: a mesh answer over a water
    // or missing leg must never replace the stored points. The fallback keeps
    // today's stored points, rate-limited on its own stamp so the lead can
    // measure how often it still runs.
    LastMovement& replayLog = AI_VALUE(LastMovement&, "last movement");
    bool usedStoredFallback = false;
    std::size_t navmeshPointCount = 0;
    uint32 groundPathType = dispatchMove.movePathType;
    if (!exactRoute && !leadTrackPath && !hazardRewrote && ai::RouteReplayApplies(hazardRewrote,
            bot->IsInWater() || bot->IsUnderWater() || bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING) ||
            sServerFacade.IsUnderwater(bot)))
    {
        std::vector<WorldPosition> replayPath;
        std::size_t replayedGoal = 0;
        if (ReplayStoredLeg(bot, botPos, path, replayedGoal, replayPath))
        {
            // Walk the mesh's answer to the goal, then the stored tail past
            // it: progress (makeShortCut, leg chaining) still matches the
            // bot's position to stored points within TooCloseDistance.
            navmeshPointCount = replayPath.size();
            groundPathType = WorldPosition::LastPathStepType();
            replayPath.insert(replayPath.end(), path.begin() + replayedGoal + 1, path.end());
            path = std::move(replayPath);
        }
        else
            usedStoredFallback = true;
    }
    bool const liveNavmeshType =
        (dispatchMove.movePathType & (ai::kPathTypeNormal | ai::kPathTypeIncomplete)) != 0 &&
        (dispatchMove.movePathType & (ai::kPathTypeNoPath | ai::kPathTypeNotUsingPath | ai::kPathTypeShortcut)) == 0;
    if (!navmeshPointCount && !exactRoute && !hazardRewrote && !usedStoredFallback && liveNavmeshType)
        navmeshPointCount = path.size();
    auto const* groundTrail = following && followTarget == following ? FollowWalkTrail(ai, bot, following) : nullptr;
    auto groundProof = ai::GroundPathProof::Unchecked;
    if (following && navmeshPointCount == path.size() && CanTryPlayerGroundTrail(ai, bot, following))
        groundProof = groundPathType == PATHFIND_NORMAL &&
            ai::GroundDropPathReaches(groundPathType, path.back().distance(requested)) ?
            ai::GroundPathProof::Complete : ai::GroundPathProof::Partial;
    bool const reaches = followIsland || !(dispatchMove.movePathType & ai::kPathTypeIncomplete) ||
        (dispatchMove.plannedRouteEndSet &&
            ai::GroundDropPathReaches(dispatchMove.movePathType, dispatchMove.plannedRouteEnd.distance(requested)));
    WorldObject* const dropTarget = (followTarget || groundFightTarget) && reaches && !hazardRewrote &&
        (followIsland || (groundLeader && ai::GroundDropLeader(ai, bot))) ?
        (followTarget ? followTarget : (IsPartyRaiseWalk() ? ai->PartyRaiseBody(groundFightTarget) : groundFightTarget)) :
        nullptr;
    bool drop = followRim;
    if (!drop && dropTarget && !GroundWalkSupported(bot, groundTrail, 1, path.size(),
            [&](int32 i) { return path[i].getVector3(); }, {}, groundProof))
    {
        auto line = botPos.toPointsArray(path);
        if ((drop = ai::GroundDropRoute(bot, dropTarget, line, followIsland, followIsland)))
            path = botPos.fromPointsArray(line);
    }

    // Refuse or trim any waypoint hanging in the air across every multi-point
    // branch (stored fallback, replayed prefix with stored tail, hazard
    // rewrite, water transition, or fresh 2-point path). Keep the grounded
    // prefix before the first airborne point in path order; fail the move
    // when none remains.
    float airSurface = INVALID_HEIGHT;
    std::size_t const airAt = drop ? path.size() : ai::FirstAirborneIndex(path.size(), [&](std::size_t i)
    {
        float surface = INVALID_HEIGHT;
        bool const airborne = !swimLeg && !recordedRunFollow && DispatchPointAirborne(bot, path[i], surface);
        if (airborne)
            airSurface = surface;
        return airborne;
    });
    // A stored stretch down (or up) a lift shaft is no walk: stop at its edge, the lift
    // logic (MoveToTravelTargetAction::TryMesaLift) or a re-route takes it from there.
    // Live navmesh segments (< navmeshPointCount) allow short spiral-stair steps up to
    // kNavmeshStairMaxDzYd while sheer floor drops and stored lift shafts still stop.
    bool const shaftCheck = !drop && !swimLeg && !recordedRunFollow && !bot->IsFlying() && !bot->IsInFlight() &&
        !bot->GetTransport() && !bot->IsInWater() &&
        !bot->IsUnderWater() && !bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING);
    std::size_t const shaftAt = !shaftCheck ? path.size() : ai::FirstShaftIndex(path.size(), [&](std::size_t i, float& x, float& y, float& z)
        { x = path[i].getX(); y = path[i].getY(); z = path[i].getZ(); }, navmeshPointCount);
    bool const walkTrimmed = shaftAt < path.size() || airAt < path.size();
    if (shaftAt < path.size())
    {
        TB_LOG_DETAIL("TortoiseBots: %s: move dispatch stops at a shaft (%.1f %.1f %.1f -> %.1f; walking %u of %u)",
            bot->GetName().c_str(), path[shaftAt - 1].getX(), path[shaftAt - 1].getY(), path[shaftAt - 1].getZ(),
            path[shaftAt].getZ(), static_cast<uint32>(shaftAt), static_cast<uint32>(path.size()));
        bool const drops = path[shaftAt - 1].getZ() - path[shaftAt].getZ() > ai::kGroundWalkCheckDz;
        path.resize(shaftAt);
        if (path.size() < 2)
        {
            WorldPosition const& shaftDest = movePath.GetBack();
            dispatchMove.shaftRefusal = ai::ShaftRefusalFor(shaftDest.GetMapId(), shaftDest.getX(), shaftDest.getY(),
                shaftDest.getZ(), botPos.getX(), botPos.getY(), botPos.getZ(), WorldTimer::getMSTime());
            replayLog.moveFailReason = groundLeader ? MOVE_FAIL_NO_LAND_PATH : MOVE_FAIL_INVALID_DEST;
            if (groundLeader && drops)
                NoteGroundFightBlocked(ai, dispatchMove, bot, groundFightTarget, WorldTimer::getMSTime());
            dispatchMove.setPath(TravelPath());
            return false;
        }
    }
    if (airAt < path.size())
    {
        TB_LOG_DETAIL("TortoiseBots: %s: move dispatch bypasses a point in the air (%.1f %.1f "
            "%.1f, surface %.1f; walking %u of %u)", bot->GetName().c_str(), path[airAt].getX(),
            path[airAt].getY(), path[airAt].getZ(), airSurface, static_cast<uint32>(airAt),
            static_cast<uint32>(path.size()));
        path.resize(airAt);
        if (path.size() < 2)
        {
            replayLog.moveFailReason = groundLeader ? MOVE_FAIL_NO_LAND_PATH : MOVE_FAIL_INVALID_DEST;
            dispatchMove.setPath(TravelPath());
            return false;
        }
    }
    else if (usedStoredFallback)
    {
        time_t const now = time(nullptr);
        if (now - replayLog.routeReplayLogAt >= kRouteReplayLogSeconds)
        {
            replayLog.routeReplayLogAt = now;
            TB_LOG_DETAIL("TortoiseBots: %s: route replay kept the stored leg (%u points) to %.1f %.1f %.1f",
                (bot->GetName().c_str()), static_cast<uint32>(path.size()),
                path.back().getX(), path.back().getY(), path.back().getZ());
        }
    }

    bool const routeEndFull = dispatchMove.plannedRouteEndSet &&
        ai::StandLeashWalkEndIsRouteEnd(path.back().getX(), path.back().getY(), path.back().getZ(),
            dispatchMove.plannedRouteEnd.getX(), dispatchMove.plannedRouteEnd.getY(), dispatchMove.plannedRouteEnd.getZ());

    std::vector<G3D::Vector3> pointPath = WorldPosition().toPointsArray(path);
    float size = WorldPosition().GetPathLength(path);

    // Hoisted for the magma floor guard below: the loop runs per path
    // point, the two liquid lookups only on a lowered point.
    TerrainInfo const* dispatchTerrain = bot->GetMap()->GetTerrain();
    bool const dispatchMagmaGuard = ai::MagmaGuardApplies(bot->GetMap()->IsDungeon());
    bool botMagmaChecked = false;
    bool botInMagma = false;
    // #1265: on a map where magma can be, the bot's own spot is read once, up front, so the leading wet run of the route (the way out of the
    // magma it stands in) is known from the first waypoint on. dryWaypointSeen: a waypoint whose launched z is dry came before this one.
    bool const leadingWetTracked = dispatchMagmaGuard && !bot->GetTransport() && MagmaGuardOn(bot);
    if (leadingWetTracked)
    {
        botMagmaChecked = true;
        botInMagma = WorldPosition(bot).isInMagma(dispatchTerrain);
    }
    bool dryWaypointSeen = false;

    // Only a point the route lowering moved (WorldPosition::swimLowered, AiPlayerbot.DungeonRunSwim) is kept against the core's
    // clamp: a shallow waypoint the clamp raised from under the floor is no lowered point and takes the floor.
    bool const swimKnob = ai::DungeonRunSwimOn(bot->GetMapId());
    for (std::size_t i = 0; i < pointPath.size(); ++i)
    {
        G3D::Vector3& p = pointPath[i];
        bool const swimLowered = swimKnob && i < path.size() && path[i].swimLowered;
        if (Transport* botTransport = dynamic_cast<Transport*>(bot->GetTransport()))
        {
            Position const world = botTransport->GetPositionWithOffset(Position(p.x, p.y, p.z));
            p.x = world.GetPositionX();
            p.y = world.GetPositionY();
            p.z = world.GetPositionZ();
        }
        float const navmeshZ = p.z;
        if (!drop && !swimLeg && !recordedRunFollow)
            bot->UpdateAllowedPositionZ(p.x, p.y, p.z);
        // ORIGINAL clamp, before either restore path below: the magma/slime
        // classification must see what the core produced, not what the stair
        // workaround already restored.
        float const clampedZ = p.z;
        // A lowered swim point sits a body's depth under the surface; the clamp raises some water points (a WMO deck's liquid
        // level), which would put the bot back on top of the pool. Keep the lowered z; wet water is no stair floor either, so
        // the two restores below are not for it.
        bool navmeshWetWater = false;
        if (swimLowered && !bot->GetTransport() && clampedZ > navmeshZ)
            p.z = navmeshZ;
        bool const magmaFloorLowered = p.z < navmeshZ;
        bool const waypointBigDrop = navmeshZ - clampedZ > kMaxWaypointDrop;
        if (swimLowered && !bot->GetTransport() && magmaFloorLowered && waypointBigDrop)
        {
            WorldPosition const point(bot->GetMapId(), p.x, p.y, navmeshZ);
            navmeshWetWater = !point.isInMagma(dispatchTerrain) && !point.isInSlime(dispatchTerrain) &&
                (point.isInWater() || point.isUnderWater());
        }
        // Cheap first: the clamped point's liquid status is usually dry, so
        // it gates the navmesh lookup and the vmap query behind it. Both
        // WorldPosition overloads are null-terrain safe.
        bool magmaFloorClampedWet = false;
        bool magmaFloorClampedMagma = false;
        bool magmaFloorNavmeshWet = false;
        if (!bot->GetTransport() && magmaFloorLowered && dispatchMagmaGuard)
        {
            bool const clampedMagma =
                WorldPosition(bot->GetMapId(), p.x, p.y, clampedZ).isInMagma(dispatchTerrain);
            bool const clampedSlime = !clampedMagma &&
                WorldPosition(bot->GetMapId(), p.x, p.y, clampedZ).isInSlime(dispatchTerrain);
            if (clampedMagma || clampedSlime)
            {
                magmaFloorClampedWet = true;
                magmaFloorClampedMagma = clampedMagma;
                magmaFloorNavmeshWet =
                    WorldPosition(bot->GetMapId(), p.x, p.y, navmeshZ).isInMagma(dispatchTerrain);
            }
        }
        // Crypt stairs (issue #217): a 3D navmesh waypoint carries the true
        // floor elevation. UpdateAllowedPositionZ re-derives the floor with a
        // downward raycast; when that ray starts underneath an uphill step it
        // misses the structure and the waypoint is clamped to the
        // subterranean terrain fallback - the bot then walks through the
        // floor. Keep the navmesh elevation on a big dry drop only: a big
        // drop into magma/slime (an unconfirmed polygon over a hole or an
        // open liquid pool) needs the confirmed-floor path below instead.
        float stairSurface = INVALID_HEIGHT;
        bool const stairAirborne = !bot->GetTransport() && !bot->IsFlying() &&
            ai::StoredLegHangsInTheAir(navmeshZ, clampedZ) &&
            DispatchPointAirborne(bot, WorldPosition(bot->GetMapId(), p.x, p.y, navmeshZ), stairSurface);
        bool const stairRestore = !stairAirborne && ai::KeepStairNavmeshZ(magmaFloorLowered,
            navmeshZ - clampedZ > kMaxWaypointDrop, magmaFloorClampedWet || navmeshWetWater);
        if (stairRestore)
            p.z = navmeshZ;
        // Thin floor over magma (specs/dmr-step453.md Fix B): over a WMO
        // magma bed under a floor the core's GetWaterOrGroundLevel answers
        // liquid level - 2 (swim=true, LIQUID_MAP_ABOVE_WATER), inside the
        // magma; the 2.35 yd drop there is under the stair limit above.
        // Keep the navmesh floor only when the core's COLLISION (vmap-only,
        // no .map terrain, no dynamic tree) height confirms a real floor at
        // the navmesh point: a dry navmesh z alone is no proof (bridged or
        // eroded point over a hole, or a polygon a little above open lava).
        // The vmap query runs only on the guard path that would otherwise
        // restore — small drops want it (the thin floor), big drops too
        // (the hole the stair path above refused to restore blindly).
        bool magmaFloorConfirmed = false;
        bool magmaFloorGuardFire = false;
        if (!bot->GetTransport() && magmaFloorLowered && dispatchMagmaGuard && magmaFloorClampedWet &&
            !magmaFloorNavmeshWet && !stairRestore)
        {
            // VMapManager2::getHeight is a pure vmap raycast down from
            // navmeshZ + 1.0 over 2.0 yd: it reaches a thin floor at the
            // navmesh point but not the lava bed or a deck far below/above.
            // VMAP_INVALID_HEIGHT_VALUE (IVMapManager.h) means no hit.
            float const collisionFloor = VMAP::VMapFactory::createOrGetVMapManager()->getHeight(
                bot->GetMapId(), p.x, p.y, navmeshZ + kMagmaFloorProbeAboveZ, kMagmaFloorSearchDistZ);
            magmaFloorConfirmed = collisionFloor > VMAP_INVALID_HEIGHT_VALUE &&
                fabs(collisionFloor - navmeshZ) <= kMagmaFloorWindowZ;
            magmaFloorGuardFire = ai::KeepNavmeshZOverMagma(dispatchMagmaGuard, magmaFloorLowered,
                true, false, magmaFloorConfirmed);
        }
        if (magmaFloorGuardFire)
        {
            p.z = navmeshZ;
            time_t const now = time(nullptr);
            if (!dispatchMove.magmaLogAt || now - dispatchMove.magmaLogAt >= kMagmaLogSeconds)
            {
                dispatchMove.magmaLogAt = now;
                TB_LOG_DETAIL("TortoiseBots: %s: waypoint kept on the floor over magma at %.1f %.1f %.1f (clamp %.2f)",
                    (bot->GetName().c_str()), p.x, p.y, navmeshZ, clampedZ);
            }
        }
        // The spline sends this z, and the core's clamp put it in the magma:
        // over a thin floor above liquid, UpdateAllowedPositionZ answers
        // liquid level - 2 (GetWaterOrGroundLevel, swim=true), while the
        // navmesh floor the leader walks is 2 yd up (RFC first-bridge deaths
        // 2026-11-14: the follower died at surface - 2). Send the dry navmesh
        // z when it is above the clamp (the floor the leader uses), and
        // refuse the whole move otherwise: never launch a spline into lava.
        bool const magmaMoveSinks = magmaFloorClampedMagma && !stairRestore && !magmaFloorGuardFire;
        if (magmaMoveSinks && dispatchMagmaGuard)
        {
            ai::MagmaMoveProbe move;
            move.navmeshZ = navmeshZ;
            move.moveZ = clampedZ;
            move.moveInMagma = true;
            move.navmeshDry = !magmaFloorNavmeshWet;
            move.navmeshOverrides = move.navmeshDry &&
                navmeshZ - clampedZ > ai::kMagmaDryFloorAboveYd;
            ai::MagmaMoveZPlan const plan = ai::PlanMagmaMoveZ(true, move.moveInMagma,
                move.navmeshDry, move.navmeshZ, move.moveZ);
            if (plan == ai::MagmaMoveZPlan::KeepNavmeshZ)
            {
                p.z = navmeshZ;
                LogMagmaMoveZ(bot, dispatchMove, "clamped waypoint", p.x, p.y, move);
            }
            else
            {
                // A bot already standing in lava walks out: the route's first
                // points are wet because it walks them, and refusing them
                // would trap it there. Only points away from its own spot
                // (the ones it would newly walk into) are refused.
                if (!botMagmaChecked)
                {
                    botMagmaChecked = true;
                    botInMagma = WorldPosition(bot).isInMagma(dispatchTerrain);
                }
                float const dx = p.x - bot->GetPositionX();
                float const dy = p.y - bot->GetPositionY();
                // #1265: a route the route check allowed is walked out by along its leading wet run, however long (was: only the first
                // 3 yd, which refused the rest of a 12 yd way out and left the bot standing in the magma).
                bool const walkingOut = leadingWetTracked
                    ? ai::WalkingOutOfMagma(botInMagma, dryWaypointSeen, i + 1 == pointPath.size())
                    : botInMagma && dx * dx + dy * dy <= kMagmaWalkOutYd * kMagmaWalkOutYd;
                LogMagmaMoveZ(bot, dispatchMove, walkingOut ? "walking out" : "clamped waypoint", p.x, p.y, move);
                if (!walkingOut)
                {
                    WorldPosition const magmaAt(bot->GetMapId(), p.x, p.y, clampedZ);
                    RefuseMagmaMove(bot, dispatchMove, magmaAt, magmaAt, nullptr, "clamped waypoint");
                    // The route is checked whole before any generator exists,
                    // so a refused waypoint launches nothing at all.
                    return false;
                }
            }
        }
        // The leading wet run ends at the first waypoint whose launched z is dry.
        if (leadingWetTracked && botInMagma && !dryWaypointSeen)
            dryWaypointSeen = !WorldPosition(bot->GetMapId(), p.x, p.y, p.z).isInMagma(dispatchTerrain);
    }

    if (!drop && !swimLeg)
        SmoothGroundPathTurns(bot, pointPath);
    bool followDetourReplaced = false;
    if (followLeader && !drop)
    {
        LaunchGuard const guard = [&](Movement::PointsArray const& route)
        {
            auto const& end = route.back();
            return CloudWalkVerdict(clouds, end.x, end.y, end.z) == CloudWalk::Allow && (!launchGuard || launchGuard(route));
        };
        if (auto replacement = FollowDetourReplacement(ai, bot, followLeader, pointPath, allowShortDetour, &guard))
        {
            dispatchMove.setPath(TravelPath());
            if (replacement->empty())
            {
                ai->StopMoving();
                dispatchMove.moveFailReason = MOVE_FAIL_LEAD_UNREACHABLE;
                dispatchMove.BlockFollow(followLeader->GetGUID());
                return false;
            }
            pointPath = std::move(*replacement);
            followDetourReplaced = true;
            fixedSpline = true;
        }
    }
    std::vector<G3D::Vector3> doorPrefix;
    auto* const approach = !swimLeg && ai->RunHoldActive() && getName() == "return to stay position" ? &doorPrefix : nullptr;
    if (ai::RunWalkDoorVetoed(ai, bot, pointPath, getName().c_str(), true, approach))
    {
        dispatchMove.moveFailReason = MOVE_FAIL_HELD_SHUT_DOOR;
        return false;
    }
    bool const approachingDoor = !doorPrefix.empty();
    if (approachingDoor)
    {
        pointPath.swap(doorPrefix);
        drop = false;
    }
    if (recordedRunFollow && (pointPath.front() - botPos.getVector3()).squaredLength() > 0.0f)
    {
        if (!swimLeg)
            dispatchMove.moveFailReason = MOVE_FAIL_TRACK_START;
        return false;
    }
    pointPath.front() = botPos.getVector3();

    bool const lowerFollow = !followLanding && FollowFallbackDrops(ai, bot, dropCheckLeader, pointPath.back().z);
    bool const repairableFollow = following && following == followTarget && getName() == "follow" && !groundFightTarget &&
        !exactRoute && !hazardRewrote && !usedStoredFallback && !walkTrimmed && !approachingDoor && !followDetourReplaced;
    if (approachingDoor || followDetourReplaced)
        groundProof = ai::GroundPathProof::Unchecked;
    else if (walkTrimmed && groundProof == ai::GroundPathProof::Complete)
        groundProof = ai::GroundPathProof::Partial;
    ai::FollowFloorRepair repair;
    bool refusedPrefix = false;
    if (lowerFollow || (groundLeader && !drop && !GroundWalkSupported(bot, groundTrail, 1, pointPath.size(),
            [&](int32 i) { return pointPath[i]; }, {}, groundProof) &&
        !(drop = !approachingDoor && ai::GroundDropRoute(bot, dropTarget, pointPath, followIsland, followIsland)) &&
        !(repair = repairableFollow ? TryFollowFloorPoints(ai, bot, following, groundTrail, pointPath) :
            ai::FollowFloorRepair{})))
    {
        dispatchMove.moveFailReason = MOVE_FAIL_NO_LAND_PATH;
        if (Player* const leader = lowerFollow ? dropCheckLeader : (followLeader ? followLeader : following))
        {
            dispatchMove.BlockFollow(leader->GetGUID(), false,
                lowerFollow ? std::nullopt : std::optional{WorldTimer::getMSTime()});
            auto const failure = NoteUnsupportedFollowWalk(bot, leader, groundTrail, pointPath, "follow-unsupported-walk",
                lowerFollow, groundProof);
            if (following == leader && getName() == "follow" && !groundFightTarget && !exactRoute && !approachingDoor)
                refusedPrefix = TryRefusedFollowPrefix(ai, bot, leader, dispatchMove, pointPath, failure,
                    !lowerFollow && repairableFollow && routeEndFull && navmeshPointCount == path.size() &&
                        dispatchMove.movePathType == PATHFIND_NORMAL &&
                        ai::GroundDropPathReaches(dispatchMove.movePathType, path.back().distance(requested)));
        }
        if (!refusedPrefix)
        {
            NoteGroundFightBlocked(ai, dispatchMove, bot, groundFightTarget, WorldTimer::getMSTime());
            return false;
        }
    }
    if (drop && following && !followRim && !FollowRouteClear(ai, bot, pointPath, following, {}, false, followIsland))
        return false;
    if (following && !drop && (dispatchMove.movePathType & PATHFIND_INCOMPLETE) &&
        !bot->IsInCombat() && !following->IsInCombat() &&
        dispatchMove.gapBlocked == following->GetGUID() && PlayerDungeonGroundLeader(ai, bot) == following &&
        std::fabs(pointPath.back().z - following->GetPositionZ()) > std::fabs(botPos.z - following->GetPositionZ()) + 0.1f)
        return false;
    if (CloudWalkVerdict(clouds, pointPath.back().x, pointPath.back().y, pointPath.back().z) != CloudWalk::Allow)
    {
        dispatchMove.moveFailReason = MOVE_FAIL_GROUND_CLOUD;
        return false;
    }
    if (pointPath.size() >= 2)
    {
        size = 0.0f;
        for (std::size_t i = 1; i < pointPath.size(); ++i)
            size += (pointPath[i] - pointPath[i - 1]).length();
    }

    // dmn-r9c: a support walk's guard reads the route this spline walks, not the point the reach aimed at: on a switchback an
    // earlier waypoint is as close to the patient as the chosen casting point, so a route checked up to that waypoint and then
    // dispatched as a fresh path to the point can still bend through an idle pack. It reads the points the launch gets, after
    // every rewrite (resolved, hazard-rewritten, air-trimmed and height-clamped: a clamp that lowers a waypoint can bring it
    // into an idle unit's reach its unclamped height cleared), behind the bot's own 3D start, whose floor can differ from the
    // first waypoint's. A route too short to read is no walk either (the start alone states where the member stands, nothing
    // about where it goes).
    // TortoiseBots.Run.ChasePathCache: the fallback landing is judged on the point the dispatch actually launches after every
    // rewrite (ClipPath, stored-leg replay, air/shaft trim and the height clamp can move it off the chosen point).
    if (leashFallbackLandingTarget && !ai::StandLeashFallbackLandingAllowed(ai, bot, leashFallbackLandingTarget,
            pointPath.back().x, pointPath.back().y, pointPath.back().z, leashReachYd))
    {
        dispatchMove.moveFailReason = MOVE_FAIL_STAND_LEASH;
        dispatchMove.setPath(TravelPath());
        return false;
    }
    if (walkStartRestored &&
        ai::StandLeashJudgeDestination(ai, bot, leashSource,
            pointPath.back().x, pointPath.back().y, pointPath.back().z, leashOrderedTarget).move != ai::StandLeashMove::Allow)
    {
        dispatchMove.moveFailReason = MOVE_FAIL_STAND_LEASH;
        dispatchMove.setPath(TravelPath());
        return false;
    }
    if (supportWalkRouteGuard)
    {
        std::vector<WorldPosition> walkedRoute;
        walkedRoute.reserve(pointPath.size());
        walkedRoute.push_back(botPos);
        // MoveSplineInit::Launch corrects the first supplied vertex to the mover's position: the spline walks bot ->
        // pointPath[1] -> ..., never the supplied pointPath[0]. Read the launched geometry, not a shortcut it does not walk.
        for (std::size_t i = 1; i < pointPath.size(); ++i)
        {
            G3D::Vector3 const& p = pointPath[i];
            walkedRoute.push_back(WorldPosition(bot->GetMapId(), p.x, p.y, p.z));
        }
        if (leashFallbackLandingTarget && ai::StandPullWalkRouteEntersMineRing(bot, walkedRoute))
        {
            dispatchMove.moveFailReason = MOVE_FAIL_STAND_LEASH;
            dispatchMove.setPath(TravelPath());
            return false;
        }
        if (walkedRoute.size() < 2 ||
            ai::StandLeashRouteVetoed(ai, bot, leashSource, walkedRoute))
        {
            dispatchMove.moveFailReason = MOVE_FAIL_SUPPORT_WALK_PACK;
            dispatchMove.setPath(TravelPath());
            return false;
        }
    }

    // #1265 ledge hold v3 (B.1): a route that starts on the near side of the current row's ledge line and has a later vertex past it
    // is refused whole, in or out of combat (a cut would end over the pit); judged from the member's own spot.
    bool const stepRouteOverLine = ledgeGate == ai::LedgeHoldGate::StepOut &&
        ai::LedgeHoldStepOutRefused(ai, bot, pointPath, true);
    ledgeStepRefused |= stepRouteOverLine;
    bool const sideRoomGate = ai::SideRoomRouteRefused(ai, bot, pointPath);
    if (stepRouteOverLine || sideRoomGate ||
        (ledgeGate == ai::LedgeHoldGate::Route && ai::LedgeHoldRouteRefused(ai, bot, pointPath)))
    {
        dispatchMove.moveFailReason = MOVE_FAIL_STAND_LEASH;
        dispatchMove.setPath(TravelPath());
        return false;
    }

    if (launchGuard && !launchGuard(pointPath))
    {
        dispatchMove.moveFailReason = MOVE_FAIL_SUPPORT_WALK_PACK;
        dispatchMove.setPath(TravelPath());
        return false;
    }
    if (ai::PathCrossesExit(bot, pointPath))
    {
        dispatchMove.moveFailReason = recordedRunFollow && !swimLeg ? MOVE_FAIL_EXIT_TRIGGER : MOVE_FAIL_STAND_LEASH;
        dispatchMove.setPath(TravelPath());
        return false;
    }
    if (runUnstickPointWalk)
    {
        if (pointPath.size() != 2 || WalkStartLeft(bot, pointPath.front()))
            return false;
        auto const& end = pointPath.back();
        uint32 const before = bot->movespline->GetId();
        if (!ai::RunDoorPoint(ai, bot, bot->GetMapId(), end.x, end.y, end.z, false, getName().c_str(),
                MovementWalkRunSpeedSelectionMode::ForceRun, true))
            return false;
        mm.Update(0);
        dispatchLaunched = bot->movespline->GetId() != before && !bot->movespline->Finalized();
        if (recordRunFollowLaunch)
            runFollowLaunch.Record(pointPath, dispatchLaunched ? bot->movespline->Duration() : 0);
        if (dispatchLaunched)
        {
            dispatchMove.splineId = bot->movespline->GetId();
            dispatchMove.splineTravel = dispatchMove.splineWalk = false;
            ai::StandLeashRouteRemember(bot, leashSource);
        }
        return dispatchLaunched;
    }
    if (floorGoal.run && !exactRoute && !swimLeg && ai::WalkFloorRefused(bot, dispatchMove, floorGoal, pointPath))
    {
        dispatchMove.moveFailReason = MOVE_FAIL_WALK_FLOOR;
        return false;
    }
    if (fixedSpline || approachingDoor || groundLeader)
    {
        // A point generator can replace the checked spline with a new path on a speed change.
        if (followLanding && groundLeader)
            mm.Clear();
        else if (groundLeader)
            ai->StopMoving();
        mm.Clear(MOTION_SLOT_DEFAULT);
        mm.MoveIdle();
        mm.Update(0); // Idle initialization calls StopMoving.
        if (groundLeader && !followLanding)
            ai::RestorePlayerGroundWalk(ai);
        // A shifted start can turn a checked descent into a cut across the slope.
        if ((recordedRunFollow || repair || followLanding || refusedPrefix) ?
            (WorldPosition(bot).getVector3() - pointPath.front()).squaredLength() > 0.0f :
            WalkStartLeft(bot, pointPath.front()))
        {
            if (recordedRunFollow && !swimLeg)
                dispatchMove.moveFailReason = MOVE_FAIL_TRACK_STOP;
            return false;
        }
        // The prefix already passed its floor check from the exact start required above.
        if (groundLeader && !followRim && !refusedPrefix &&
            (drop ? !ai::GroundDropLine(bot, dropTarget, pointPath.back(), followIsland) :
            !GroundWalkSupported(bot, groundTrail, 1, pointPath.size(), [&](int32 i) { return pointPath[i]; },
                repair.links, groundProof)))
            return false;
    }
    else
    {
        // Corpse runs track POINT_MOTION_TYPE, and the point generator can resume movement after an interruption.
        auto const speedMode = moveMode == FORCED_MOVEMENT_WALK ? MovementWalkRunSpeedSelectionMode::ForceWalk :
            MovementWalkRunSpeedSelectionMode::ForceRun;
        mm.Add(new DispatchedPathPointGenerator(path.back().GetMapId(), pointPath.back().x, pointPath.back().y,
            pointPath.back().z, speedMode));
    }

    Movement::MoveSplineInit init(bot);
    init.MovebyPath(pointPath);
    init.SetWalk(moveMode == FORCED_MOVEMENT_WALK);
    if (swimLeg)
        init.SetVelocity(TortoiseBots::swim::SplineSpeed(*bot));
    int32 const launchMs = init.Launch();
    if (recordRunFollowLaunch)
        runFollowLaunch.Record(pointPath, launchMs);
    dispatchLaunched = launchMs > 0;
    if ((repair || refusedPrefix) && !dispatchLaunched)
        return false;
    if (launchMs > 0 && bot->movespline)
    {
        RememberFollowFloorRepair(bot, following, dispatchMove, pointPath, repair);
        if (refusedPrefix)
            RememberRefusedFollowPrefix(bot, following, dispatchMove, pointPath.back());
        else if (getName() == "follow" && SameRefusedFollow(bot, dispatchMove, following))
            dispatchMove.refusedFollowWalk = {};
        if (drop)
            dispatchMove.gapDropSpline = bot->movespline->GetId();
        if (followDetourReplaced || (drop && followTarget))
            dispatchMove.directFollowerSplineId = bot->movespline->GetId();
        if (groundTrail)
            dispatchMove.gapTrailSpline = bot->movespline->GetId();
        if (groundLeader)
            dispatchMove.gapRead.Due(bot->movespline->GetId(), WorldTimer::getMSTime());
        dispatchMove.plannedRouteSplineId = bot->movespline->GetId();
        float launchEndX = 0.0f, launchEndY = 0.0f, launchEndZ = 0.0f;
        if (StandLeashSplineEnd(bot, launchEndX, launchEndY, launchEndZ))
        {
            dispatchMove.plannedRouteSplineEnd = WorldPosition(bot->GetMapId(), launchEndX, launchEndY, launchEndZ);
            dispatchMove.plannedRouteSplineEndSet = true;
            dispatchMove.plannedRouteEndFull = routeEndFull && !approachingDoor && !followDetourReplaced && !refusedPrefix;
        }
        if (groundLeader && !drop && groundProof == ai::GroundPathProof::Complete)
            dispatchMove.groundMeshSpline = bot->movespline->GetId();
        if (!drop && CanTryPlayerGroundTrail(ai, bot, dropCheckLeader))
            dispatchMove.groundCheckedSpline = bot->movespline->GetId();
    }
    // dmn-r10: the guarded route is the spline just launched, dispatched unchanged. The point generator left under it re-paths in the core
    // after a speed change or a root; the supervision (StandLeashRouteSupervise, every engine tick) judges any other spline that takes its
    // place with the same guard and stops one that fails it.
    // A hazard step-out is recorded too, with its source: it replaces the guarded walk it interrupts, and the supervision must end the
    // record at once, not judge the escape (Codex r9).
    if (supportWalkRouteGuard ||
        (leashSource == ai::StandLeashSource::Hazard && ai::StandLeashHoldsMember(ai, bot)))
        ai::StandLeashRouteRemember(bot, leashSource);
    dispatchMove.splineId = bot->movespline->GetId();
    // Spline ownership for travel chaining (TravelLegChainDue) belongs to actual travel dispatches only; the
    // splineId stamp itself stays for every module leg (swim-state preservation reads it for all of them).
    // Travel ownership follows the dispatch's origin (the travel site passed by MoveTo2), not the action type:
    // a travel action's support walk is not a travel leg, and a travel leg dispatched through a helper is one.
    dispatchMove.splineTravel = travelDispatch;
    dispatchMove.splineWalk = moveMode == FORCED_MOVEMENT_WALK;
    if (ai::StandPullPlayerOrdered(ai, leashOrderedTarget))
        ai::StandLeashRouteForget(bot);
    if (leashSource == ai::StandLeashSource::Hazard)
        ai::StandLeashRouteExempt(bot);
    // The spline keeps walking server-side; wake the next turn a margin
    // BEFORE this leg ends so the travel action can chain the next leg in
    // the same Execute instead of standing still until a fresh turn.
    float const chainMarginDist = static_cast<float>(TRAVEL_LEG_CHAIN_REMAIN_MS) / 1000.0f * bot->GetSpeed(MOVE_RUN);
    // A travel leg shorter than the margin waits for its whole walk instead of waking at once in the tail window;
    // any other movement keeps the immediate wake it had before chaining existed.
    float const chainWait = size > chainMarginDist ? size - chainMarginDist
        : (travelDispatch ? size : 0.0f);
    WaitForReach(chainWait);
    return true;
}


bool ai::BotLiquidRead(Player* bot, float& level, float& floorZ, bool& hazard, bool combinedStatus)
{
    level = 0.0f;
    floorZ = 0.0f;
    hazard = false;
    Map* const map = bot ? bot->GetMap() : nullptr;
    TerrainInfo const* const terrain = map ? map->GetTerrain() : nullptr;
    if (!terrain)
        return false;
    // The liquid under the bot's own point, read the way the core reads it for the bot's own IsUnderWater (vmap liquid first, then
    // the map grid). The earlier read asked the terrain's water-or-ground level, which answers only where the map GRID is loaded: a
    // dungeon built of models alone (Blackfathom Deeps) has no grid, so it answered "invalid height" with the ground left at 0 and
    // every bot there read as "not in deep water", whatever the core said (live: 38 BreathWatchSeen rows, all deep=0, breath 0 ms).
    LiquidData liquid;
    ZLiquidStatus const status = const_cast<TerrainInfo*>(terrain)->GetLiquidStatus(bot->GetPhaseShift(), terrain->GetId(),
        bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), Optional<map_liquidHeaderTypeFlags>(), &liquid,
        bot->GetCollisionHeight());
    if (combinedStatus ? !(status & ai::kSwimWetStatus) :
        status == LIQUID_MAP_NO_WATER || status == LIQUID_MAP_ABOVE_WATER)
        return false;
    level = liquid.level;
    floorZ = liquid.depth_level;
    // Lava and slime are no water to settle onto (the liquid status bits do not say which liquid it is).
    hazard = liquid.type_flags.HasFlag(map_liquidHeaderTypeFlags::Magma) || liquid.type_flags.HasFlag(map_liquidHeaderTypeFlags::Slime);
    return true;
}

bool ai::DeepWaterUnder(Player* bot, float& level, float& groundZ)
{
    if (!bot || !ai::DungeonRunSwimOn(bot->GetMapId()) || !bot->IsAlive() || bot->GetTransport())
        return false;
    // Only a bot whose cached liquid read says it stands in, under or on water is probed: walking on top of a deep pool is the
    // case the settle exists for, and IsInWater() alone does not report it (WATER_WALK is no IN_WATER bit).
    ZLiquidStatus const liquid = bot->GetLiquidStatus();
    if (!(liquid & (LIQUID_MAP_IN_WATER | LIQUID_MAP_UNDER_WATER | LIQUID_MAP_WATER_WALK)))
        return false;
    bool hazard = false;
    if (!BotLiquidRead(bot, level, groundZ, hazard) || hazard)
        return false;
    return level > groundZ + 0.01f && BotSwimPolicy::IsDeep(level, groundZ, bot->GetCollisionHeight());
}

bool ai::SettleSwimZ(PlayerbotAI* ai, Player* bot, Unit* anchor, float followRange)
{
    if (!ai || !bot || !bot->IsAlive() || bot->GetTransport() || bot->IsInFlight() || bot->IsFlying())
        return false;
    float level = 0.0f, groundZ = 0.0f;
    if (!DeepWaterUnder(bot, level, groundZ))
        return false;
    // In combat only a bot under water whose breath timer runs out is surfaced (a melee chase under an underwater boss would
    // drown otherwise); every other combat tick keeps the fight's own movement. The breath is the core's mirror timer; -1 means
    // it cannot drown (water breathing, dead).
    int32 const breathLeft = bot->GetMirrorTimerLeft(BREATH_TIMER);
    if (!BotSwimPolicy::CombatSettleAllowed(bot->IsInCombat(), bot->IsUnderWater(), breathLeft))
        return false;
    if (sServerFacade.isMoving(bot) || !bot->movespline->Finalized())
        return false;
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
    if (BossMovementOwnedByTactics(ai, bot))
        return false;
#endif
    float const swimZ = BotSwimPolicy::SwimZ(level, bot->GetCollisionHeight());
    float dx = 0.0f, dy = 0.0f, dz = 0.0f;
    if (anchor && anchor != bot)
    {
        dx = anchor->GetPositionX() - bot->GetPositionX();
        dy = anchor->GetPositionY() - bot->GetPositionY();
        dz = anchor->GetPositionZ() - bot->GetPositionZ();
    }
    if (!BotSwimPolicy::ShouldSettle(true, false, bot->GetPositionZ(), swimZ, dx, dy, dz, followRange,
            bot->IsUnderWater()))
        return false;
    // Bounded: three orders in each window, so a bot that cannot surface is not ordered up every tick.
    LastMovement& lastMove = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    uint32 const nowMs = WorldTimer::getMSTime();
    if (!lastMove.swimSettleWindowMs ||
        WorldTimer::getMSTimeDiff(lastMove.swimSettleWindowMs, nowMs) >= BotSwimPolicy::kSettleWindowMs)
    {
        lastMove.swimSettleWindowMs = nowMs;
        lastMove.swimSettleTries = 0;
    }
    if (lastMove.swimSettleTries >= BotSwimPolicy::kSettleTriesPerWindow)
        return false;
    ++lastMove.swimSettleTries;
    if (!ai::RunDoorPoint(ai, bot, 0, bot->GetPositionX(), bot->GetPositionY(), swimZ, false, "settle swim"))
        return false;
    LogMovementReason(ai, bot, "settle swim", "MovePoint", bot->GetMapId(),
        bot->GetPositionX(), bot->GetPositionY(), swimZ);
    return true;
}

bool ai::SurfacingForBreath(PlayerbotAI* ai)
{
    if (!ai || !ai->GetAiObjectContext())
        return false;
    ReclaimBreathWatch* const reclaim = ai->ReclaimBreathForWait();
    LastMovement& lastMove = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    uint32& surfaceSinceMs = reclaim ? reclaim->surfaceSinceMs : lastMove.breathSurfaceSinceMs;
    if (!surfaceSinceMs)
        return false;
    Player* const bot = ai->GetBot();
    // The action that owns the flag does not run while the bot is dead or its move is refused, so a surfacing can outlive the bot
    // or the water. Dropping it here lets the queued orders flow and the run's pending orders fail instead of waiting forever.
    bool const alive = bot && bot->IsAlive();
    bool const inWater = bot && bot->GetLiquidStatus() != LIQUID_MAP_NO_WATER;
    if (BotSwimPolicy::BreathSurfaceStale(alive, inWater, WorldTimer::getMSTime(), surfaceSinceMs))
    {
        surfaceSinceMs = 0;
        return false;
    }
    return true;
}

bool ai::SurfaceForBreath(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !ai->GetAiObjectContext())
        return false;
    ReclaimBreathWatch* const reclaim = ai->ReclaimBreathForWait();
    LastMovement& lastMove = ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    uint32& underwaterSinceMs = reclaim ? reclaim->underwaterSinceMs : lastMove.breathUnderwaterSinceMs;
    uint32& surfaceSinceMs = reclaim ? reclaim->surfaceSinceMs : lastMove.breathSurfaceSinceMs;
    uint32& retrySinceMs = reclaim ? reclaim->retrySinceMs : lastMove.breathRetrySinceMs;
    if (!bot || !bot->IsAlive() || bot->GetTransport() || bot->IsInFlight() || bot->IsFlying() ||
        (!reclaim && !BreathWatchEnabled(bot, surfaceSinceMs != 0)))
    {
        surfaceSinceMs = 0;
        return false;
    }
    if (reclaim && !ai->CanSurfaceForBreath())
        return false;
    float level = 0.0f, groundZ = 0.0f;
    bool haveLevel = !reclaim && DeepWaterUnder(bot, level, groundZ);
    bool const submerged = bot->IsUnderWater();
    if (!reclaim && !haveLevel && !submerged && !surfaceSinceMs)
        return false;
    uint32 const nowMs = WorldTimer::getMSTime();
    int32 const breathLeft = bot->GetMirrorTimerLeft(BREATH_TIMER);
    // A disabled timer from water breathing is not a countdown: the bot cannot drown and keeps its fight or follow (the dead are
    // refused above). Only a disabled timer with no breathing aura is the unknown case the rule waits out.
    if (breathLeft < 0 && bot->HasAuraType(SPELL_AURA_WATER_BREATHING))
    {
        surfaceSinceMs = 0;
        retrySinceMs = 0;
        if (reclaim)
            underwaterSinceMs = 0;
        return false;
    }
    if (!submerged)
    {
        // Surfaced: the head is out of the water. While the bot is still over the pool (ABOVE_WATER), hold it there until the
        // breath is full or the minute is spent; over dry land the surfacing ends.
        if (bot->GetLiquidStatus() == LIQUID_MAP_NO_WATER)
        {
            surfaceSinceMs = 0;
            retrySinceMs = 0;
            if (reclaim)
                underwaterSinceMs = 0;
            return false;
        }
        BotSwimPolicy::BreathWatch const held = BotSwimPolicy::BreathWatchStep(false, breathLeft, nowMs,
            underwaterSinceMs, surfaceSinceMs, retrySinceMs);
        return held == BotSwimPolicy::BreathWatch::Hold;
    }
    BotSwimPolicy::BreathWatch const step = BotSwimPolicy::BreathWatchStep(true, breathLeft, nowMs,
        underwaterSinceMs, surfaceSinceMs, retrySinceMs);
    if (step == BotSwimPolicy::BreathWatch::None || step == BotSwimPolicy::BreathWatch::End)
        return false;
    if (step == BotSwimPolicy::BreathWatch::Surface)
    {
        TB_LOG_DETAIL("TortoiseBots: surface for breath: %s breath %d s", bot->GetName().c_str(),
            breathLeft > 0 ? breathLeft / 1000 : 0);
        // The detail line needs TB_LOG_DETAIL; the bot event row is the one a live run can always read.
        sPlayerbotAIConfig.logEvent(ai, "BreathWatchSurface", "surface",
            "breath=" + std::to_string(breathLeft) + "ms");
    }
    if (reclaim && !bot->movespline->Finalized())
    {
        G3D::Vector3 const end = bot->movespline->FinalDestination();
        if (reclaim->OwnsSwim(end.x, end.y, end.z))
            return true;
    }
    if (reclaim && ai::ExitLatchBlocks(ai, bot))
        return false;
    // The surface to swim to: the deep-water read when it holds, else the bot's own liquid read (a lava or slime pool, or a pool
    // the deep rule refuses), else a point well above the bot (the move ends at the surface).
    if (reclaim)
        haveLevel = DeepWaterUnder(bot, level, groundZ);
    if (!haveLevel)
    {
        float lvl = 0.0f, floorZ = 0.0f;
        bool hazard = false;
        if (BotLiquidRead(bot, lvl, floorZ, hazard) && lvl > bot->GetPositionZ())
        {
            level = lvl;
            haveLevel = true;
        }
    }
    float const surfaceZ = BotSwimPolicy::SurfaceTargetZ(haveLevel, level, bot->GetPositionZ());
    auto* const trail = !reclaim && TortoiseBots::aoe::PlayerLedDungeon(bot) ?
        ai->GetPlayerSwimTrail(ai->GetAiObjectContext()->GetValue<Unit*>("follow target")->Get()) : nullptr;
    // A follower who waits beside the player, swims straight to him or fights has no recorded leg, but still needs the way back down.
    FollowTrailPoint const takeoff{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
    bool const ownMove = trail && trail->swimSpline && trail->swimSpline != bot->movespline->GetId();
    bool const onTrack = trail && trail->swimOnTrail && trail->swimSpline == bot->movespline->GetId();
    // A dive back to the same place that led nowhere is not made again: the next way starts at the surface.
    bool const remember = trail && !trail->breathReturn && (onTrack || !trail->breathReturned ||
        SwimTrailDistanceSq(*trail->breathReturned, takeoff) > 3.0f * 3.0f);
    if (!ai::RunDoorPoint(ai, bot, 0, bot->GetPositionX(), bot->GetPositionY(), surfaceZ, false, "surface for breath"))
        return false;
    if (remember)
    {
        // A fight moved him since his last leg: that leg is no longer his way.
        if (ownMove)
            trail->ResetProgress();
        trail->breathReturn = PlayerSwimTrail::BreathReturn{takeoff};
    }
    if (reclaim)
        reclaim->OrderSwim(bot->GetPositionX(), bot->GetPositionY(), surfaceZ);
    LogMovementReason(ai, bot, "surface for breath", "MovePoint", bot->GetMapId(),
        bot->GetPositionX(), bot->GetPositionY(), surfaceZ);
    return true;
}

Unit* MovementAction::GetMover(Player* bot)
{
    return bot;
}

static constexpr time_t kSwimHandoffLogSeconds = 10;

static void LogSwimHandoff(Player* bot, LastMovement& lastMove, const char* kind, const WorldPosition& endPos, float yd,
    uint32 coreType, size_t routePoints, float routeYd, const std::string& line)
{
    time_t const now = time(nullptr);
    if (lastMove.swimHandoffLogAt && now - lastMove.swimHandoffLogAt < kSwimHandoffLogSeconds)
        return;
    lastMove.swimHandoffLogAt = now;
    TB_LOG_DETAIL("TortoiseBots: %s: swim hand-off (%s) to %.1f %.1f %.1f, %.1f yd (core path 0x%x; own route %u points, "
        "%.1f yd; swim line: %s)", (bot->GetName().c_str()), kind, endPos.getX(), endPos.getY(), endPos.getZ(), yd, coreType,
        static_cast<uint32>(routePoints), routeYd, line.c_str());
}

// The hand-off's refusal line (round 1, Codex + Opus 2026-10-25): a stall the hand-off will not take
// logs why, rate-limited on the same stamp as a taken hand-off, so the run leader can tell a stall
// from a quiet old-style failure. `kind` names the branch that refused ("core path", "core line",
// "swim out"); `reason` names the check ("clipped", "magma", "slime").
static void LogSwimHandoffRefused(Player* bot, LastMovement& lastMove, const char* kind, const char* reason,
    const WorldPosition& endPos, uint32 coreType, size_t routePoints, float routeYd)
{
    time_t const now = time(nullptr);
    if (lastMove.swimHandoffLogAt && now - lastMove.swimHandoffLogAt < kSwimHandoffLogSeconds)
        return;
    lastMove.swimHandoffLogAt = now;
    TB_LOG_DETAIL("TortoiseBots: %s: swim hand-off refused (%s: %s) to %.1f %.1f %.1f (core path 0x%x; own route %u points, "
        "%.1f yd)", (bot->GetName().c_str()), kind, reason, endPos.getX(), endPos.getY(), endPos.getZ(), coreType,
        static_cast<uint32>(routePoints), routeYd);
}

// A hand-off leg run through the SAME ClipPath (hostile/hazard + packHold) as an ordinary route (round
// 1: the hand-off used to run before ClipPath and swim through packs, enemies and hazards). Each 2-point
// segment is clipped on its own: the brief's "2-point line" has no travelled tail, so the window start
// cannot cut it, but an enemy ("ClipPath" melee clip), a hazard or a pack hold on the segment shortens
// it and the hand-off is refused. Returns false when any segment clips.
static bool SwimHandoffLegClear(PlayerbotAI* ai, Unit* mover, bool ignoreEnemyTargets, PackHoldResult* packHold,
    const std::vector<WorldPosition>& leg)
{
    if (leg.size() < 2)
        return false;
    for (size_t i = 1; i < leg.size(); ++i)
    {
        TravelPath clipped;
        clipped.addPath({ leg[i - 1], leg[i] });
        clipped.ClipPath(ai, mover, ignoreEnemyTargets, packHold);
        // Any clip shortens the segment: the walked route would not be the validated line.
        if (clipped.GetPointPath().size() < 2)
            return false;
    }
    return true;
}

// The support walk's idle-pack guard for a hand-off line: the same one DispatchMovement runs on a finished route (the member
// first, then the line). A guarded hand-off that cannot name the route it will swim never launches it.
static bool SwimHandoffSupportWalkVetoed(PlayerbotAI* ai, Player* bot, bool supportWalkRouteGuard,
    std::vector<WorldPosition> const& line, ai::StandLeashSource source)
{
    if (!supportWalkRouteGuard)
        return false;
    // The core replaces the launched spline's first vertex with the swimmer's actual position, so the route read starts at that 3D
    // position and a first waypoint on the same ground spot is that vertex, not a second one: its own height (the swimmer can be
    // above or below it) is never what the first leg walks.
    std::vector<WorldPosition> walkedRoute;
    walkedRoute.reserve(line.size() + 1);
    WorldPosition const botPos(bot);
    walkedRoute.push_back(botPos);
    for (size_t i = 0; i < line.size(); ++i)
        if (i > 0 || !ai::StandLeashHandoffFirstIsStart(botPos.getX(), botPos.getY(), line[i].getX(), line[i].getY()))
            walkedRoute.push_back(line[i]);
    return walkedRoute.size() < 2 || ai::StandLeashRouteVetoed(ai, bot, source, walkedRoute);
}

// SwimPathPolicy.h ChooseSwimHandoff: a bot in water whose own route makes no progress hands the move to the
// core's own swim (0x81 or the mid-water 0x11 shortcut via MovePoint with pathfinding, 0x1 by walking the
// module's spline over the core's clipped points) or swims up and out to a shore point at the waterline.
// Round 1 runs every hand-off route through the SAME ClipPath (hostile/hazard + packHold) as an ordinary route,
// guards the walked 0x1 path (not the chord) against magma, and refuses slime and groundless swim-out ends. The
// cheap gates come first: a route that walks never costs a path query.
MovementAction::SwimHandoffResult MovementAction::SwimHandoff(const WorldPosition& startPos, const WorldPosition& endPos,
    TravelPath& movePath, LastMovement& lastMove, PackHoldResult* packHold, bool ignoreEnemyTargets,
    bool supportWalkRouteGuard, bool playerDungeonDoor)
{
    auto const launchFailed = [&]()
    {
        lastMove.moveFailReason = MOVE_FAIL_DISPATCH_SHORT;
        lastMove.setPath(TravelPath());
        return SwimHandoffResult::Refused;
    };
    if (!(bot->IsInWater() || bot->IsUnderWater() || bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING)))
        return SwimHandoffResult::NotTaken;
    // Round 1 (a): a follow that holds before packs keeps the old behaviour: never hand off.
    if (packHold != nullptr)
        return SwimHandoffResult::NotTaken;
    std::vector<WorldPosition> const route = movePath.GetPointPath();
    ai::SwimHandoffFacts f;
    f.inWater = true;
    f.excluded = ai->IsRealPlayer() || bot->GetTransport() || bot->IsFlying() || bot->IsInFlight() ||
        endPos.GetMapId() != bot->GetMapId();
    // Round 1: a 1-point route far away is not "no progress": its distance is its progress.
    f.routeEndFromBot = route.empty() ? 0.0f : route.back().distance(startPos);
    f.endFromBot = startPos.distance(endPos);
    if (f.excluded || !startPos.CanSearchPathTo(endPos) || !(f.endFromBot > ai::kSwimNoProgressYd) ||
        f.routeEndFromBot > ai::kSwimNoProgressYd)
        return SwimHandoffResult::NotTaken;

    PathGenerator path(bot);
    WorldPosition::ExcludeSteepSlopes(path);
    path.CalculatePath(endPos.getX(), endPos.getY(), endPos.getZ(), false);
    f.coreType = static_cast<uint32>(path.GetPathType());
    G3D::Vector3 const coreEnd = path.GetActualEndPosition();
    Map* const map = bot->GetMap();
    bool const isShortcut0x11 = f.coreType == (ai::kPathTypeNormal | ai::kPathTypeNotUsingPath);
    f.coreLineHitsModel = isShortcut0x11
        ? !MapLineOfSight(map, startPos.getX(), startPos.getY(), startPos.getZ(),
            coreEnd.x, coreEnd.y, coreEnd.z + 0.5f, false)
        : !MapLineOfSight(map, startPos.getX(), startPos.getY(), startPos.getZ(),
            coreEnd.x, coreEnd.y, coreEnd.z, false);
    TerrainInfo const* const terrain = map->GetTerrain();
    LiquidData here{};
    f.swimmableHere = TerrainSwimmable(terrain, startPos.getX(), startPos.getY(), startPos.getZ(), 1.5f, &here);
    f.endSwimmable = TerrainSwimmable(terrain, endPos.getX(), endPos.getY(), endPos.getZ());
    // Custom raid shaft dive (Fix 2): for the mid-water 0x11 shortcut, the end must be in water too.
    // Sampled at +0.5 yd like SwimPathFits' sight test, so the floor under the end is not read as a wall.
    if (f.coreType == (ai::kPathTypeNormal | ai::kPathTypeNotUsingPath))
    {
        LiquidData endData{};
        std::uint32_t const endStatus = TerrainLiquidStatus(terrain, endPos.getX(), endPos.getY(), endPos.getZ() + 0.5f,
            &endData);
        f.endInWater = ai::SwimSampleInWater(endStatus, ClassicLiquidFlags(endData.type_flags));
    }
    f.endGroundYd = std::sqrt(startPos.sqDistance2d(endPos));
    float const surfaceZ = here.level - ai::kSwimOutSurfaceDepthYd;
    f.endFromSurfaceYd = f.swimmableHere ? endPos.getZ() - here.level : 1000.0f;
    // Round 1: the swim-out end must have ground under it (a floor query within 1 yd below it).
    if (f.swimmableHere && !f.endSwimmable)
    {
        float const floorZ = MapHeight(map, endPos.getX(), endPos.getY(), endPos.getZ() + 0.5f);
        f.endHasGround = floorZ > INVALID_HEIGHT && endPos.getZ() - floorZ >= 0.0f && endPos.getZ() - floorZ <= 1.0f;
    }
    else
        f.endHasGround = false;
    f.surfaceLineClear = f.swimmableHere &&
        MapLineOfSight(map, startPos.getX(), startPos.getY(), startPos.getZ() + 0.5f,
            startPos.getX(), startPos.getY(), surfaceZ, true) &&
        MapLineOfSight(map, startPos.getX(), startPos.getY(), surfaceZ,
            endPos.getX(), endPos.getY(), endPos.getZ() + 0.5f, true);
    ai::SwimHandoff const kind = ai::ChooseSwimHandoff(f);
    // Round 1: name the stall the hand-off will not take (the brief's "model on the line, over
    // 100 yd" cases), rate-limited on the hand-off stamp. Anything else silent stays silent: it is
    // the old behaviour (on land, walking, a land line, a partial path), not a stall. Fix 2 covers the
    // 0x11 shortcut too when both ends are in water; a refused 0x11 falls through to the swim-out below.
    bool const swimShortcutWanted = f.coreType == (ai::kPathTypeNormal | ai::kPathTypeUnderwater) ||
        (f.coreType == (ai::kPathTypeNormal | ai::kPathTypeNotUsingPath) && f.swimmableHere && f.endInWater);
    if (kind == ai::SwimHandoff::None)
    {
        if (f.inWater && !f.excluded && f.endFromBot > ai::kSwimNoProgressYd &&
            f.routeEndFromBot <= ai::kSwimNoProgressYd && swimShortcutWanted)
        {
            if (f.coreLineHitsModel)
                LogSwimHandoffRefused(bot, lastMove, "core line", "model on the line", endPos, f.coreType,
                    route.size(), f.routeEndFromBot);
            else if (!(f.endFromBot <= ai::kSwimHandoffMaxLineYd))
                LogSwimHandoffRefused(bot, lastMove, "core line", "over 100 yd", endPos, f.coreType,
                    route.size(), f.routeEndFromBot);
        }
        return SwimHandoffResult::NotTaken;
    }

    // The 0x1 core path, as the module's own spline over the core's points (round 1 (b)/(2)):
    // the core's MovePoint would recompute a different route; the module walks exactly the path
    // it validated. It runs through the SAME ClipPath (hostile/hazard + packHold) as an ordinary
    // route; a cut route is dispatched when 2+ points remain, else the hand-off is refused.
    // path.getPath()[0] is the bot's own spot, so it is kept once, not duplicated (a zero-length
    // first leg would freeze the spline: Launch overwrites legs[0] with the live position).
    std::vector<WorldPosition> coreRoute;
    bool handoffClipped = false;
    if (kind == ai::SwimHandoff::CoreLine && f.coreType == ai::kPathTypeNormal)
    {
        for (G3D::Vector3 const& p : path.GetPath())
        {
            WorldPosition const wp(bot->GetMapId(), p.x, p.y, p.z);
            if (coreRoute.empty() && wp.distance(startPos) < 0.1f)
                continue;
            coreRoute.push_back(wp);
        }
        coreRoute.insert(coreRoute.begin(), startPos);
        if (coreRoute.size() < 2)
            return SwimHandoffResult::NotTaken;
        TravelPath clipped;
        clipped.addPath(coreRoute);
        clipped.ClipPath(ai, bot, ignoreEnemyTargets, packHold);
        std::vector<WorldPosition> const kept = clipped.GetPointPath();
        if (kept.size() < coreRoute.size())
        {
            // ClipPath removes the traversed origin prefix before it cuts the tail: the route is still full-length when its
            // original endpoint survived, even if the origin point alone was removed.
            bool const keptNonEmpty = !kept.empty();
            bool const endpointKept = keptNonEmpty && ai::StandLeashRouteEndKept(keptNonEmpty, kept.back().getX(),
                kept.back().getY(), kept.back().getZ(), coreRoute.back().getX(), coreRoute.back().getY(),
                coreRoute.back().getZ());
            if (!endpointKept)
                handoffClipped = true;
            if (kept.size() < 2)
            {
                // The clip cut the core's route to nothing (an enemy or a hazard near the follower, which starts behind the lead).
                // A member of a bot-led run swims the lead's live line instead, with the swim mode on: the lead is already
                // swimming it, the line is bounded by the hand-off cap and every sample of it must lie in the run's swim water.
                // The line is a straight server spline, so it takes the core line's own checks: it must be in sight, and no
                // hostile's reach or hazard's range may touch it. A blocked or touched line keeps the old clipped refusal,
                // named after the check.
                Player* const lead = RunLeadOf(bot, ai);
                TerrainInfo const* const terrain = map->GetTerrain();
                WorldPosition const leadPos(lead ? lead->GetMapId() : bot->GetMapId(), lead ? lead->GetPositionX() : 0.0f,
                    lead ? lead->GetPositionY() : 0.0f, lead ? lead->GetPositionZ() : 0.0f);
                float const leadYd = lead ? startPos.distance(leadPos) : 0.0f;
                char const* refusal = "clipped";
                if (ai::DungeonRunSwimOn(bot->GetMapId()) && lead && lead->IsAlive() && !lead->IsBeingTeleported() &&
                    !lead->GetTransport() && !lead->IsFlying() && !lead->IsInFlight() && lead->GetMap() == map &&
                    lead->GetInstanceId() == bot->GetInstanceId() &&
                    ai::SwimHandoffLeadRouteAllowed(true, leadYd, RunSwimWaterAt(terrain, startPos.getX(), startPos.getY(), startPos.getZ()),
                        RunSwimWaterAt(terrain, leadPos.getX(), leadPos.getY(), leadPos.getZ())) &&
                    RunSwimLineInWater(terrain, startPos, leadPos))
                {
                    if (!MapLineOfSight(map, startPos.getX(), startPos.getY(), startPos.getZ(), leadPos.getX(),
                            leadPos.getY(), leadPos.getZ(), false))
                        refusal = "clipped (lead line blocked)";
                    else if (RunLeadLineBlocked(ai, bot, ignoreEnemyTargets, startPos, leadPos))
                        refusal = "clipped (lead line clipped)";
                    else
                    {
                        std::vector<WorldPosition> const leadLine{ startPos, leadPos };
                        if (SwimHandoffSupportWalkVetoed(ai, bot, supportWalkRouteGuard, leadLine, leashSource))
                        {
                            lastMove.moveFailReason = MOVE_FAIL_SUPPORT_WALK_PACK;
                            lastMove.setPath(TravelPath());
                            LogSwimHandoffRefused(bot, lastMove, "lead route", "support walk pack", endPos,
                                f.coreType, route.size(), f.routeEndFromBot);
                            return SwimHandoffResult::Refused;
                        }
                        if (leashFallbackLandingTarget &&
                            (ai::StandPullWalkRouteEntersMineRing(bot, leadLine) ||
                             !ai::StandLeashFallbackLandingAllowed(ai, bot, leashFallbackLandingTarget,
                                 leadPos.getX(), leadPos.getY(), leadPos.getZ(), leashReachYd)))
                        {
                            lastMove.moveFailReason = MOVE_FAIL_STAND_LEASH;
                            lastMove.setPath(TravelPath());
                            return SwimHandoffResult::Refused;
                        }
                        std::vector<G3D::Vector3> const pointPath = WorldPosition().toPointsArray(leadLine);
                        if (playerDungeonDoor && ai::PlayerDungeonFollowRouteBlocked(ai, bot, pointPath, leadPos))
                            return SwimHandoffResult::Refused;
                        if (ai::RunWalkDoorVetoed(ai, bot, pointPath, getName().c_str()))
                            return SwimHandoffResult::Refused;
                        bot->GetMotionMaster()->Clear();
                        Movement::MoveSplineInit init(bot);
                        init.MovebyPath(pointPath);
                        init.SetWalk(false);
                        int32 const launchMs = init.Launch();
                        if (launchMs <= 0)
                            return launchFailed();
                        StandLeashRecordHandoffLaunch(bot, lastMove, leadPos, false);
                        if (supportWalkRouteGuard)
                            ai::StandLeashRouteRemember(bot, leashSource);
                        lastMove.setPath(TravelPath());
                        lastMove.movePathType = f.coreType;
                        lastMove.moveFailReason = MOVE_FAIL_NONE;
                        WaitForReach(leadYd);
                        LogSwimHandoff(bot, lastMove, "lead route", endPos, leadYd, f.coreType, route.size(), f.routeEndFromBot, "-");
                        return SwimHandoffResult::Moving;
                    }
                }
                LogSwimHandoffRefused(bot, lastMove, "core path", refusal, endPos, f.coreType, route.size(),
                    f.routeEndFromBot);
                return SwimHandoffResult::Refused;
            }
            coreRoute = kept;
        }
    }

    // The line the bot will take, for the magma/slime guard, the clip check and the spline.
    std::vector<WorldPosition> linePoints{ startPos };
    if (kind == ai::SwimHandoff::CoreLine)
    {
        if (f.coreType == ai::kPathTypeNormal)
            linePoints = coreRoute;
        else
            linePoints.push_back(WorldPosition(bot->GetMapId(), coreEnd.x, coreEnd.y, coreEnd.z));
    }
    else
    {
        if (ai::SwimOutNeedsRise(startPos.getZ(), here.level))
            linePoints.push_back(WorldPosition(bot->GetMapId(), startPos.getX(), startPos.getY(), surfaceZ));
        linePoints.push_back(endPos);
    }
    // Fix 2: the 0x11 shortcut is a straight swim line like 0x81: same ClipPath, and the magma/slime guard below
    // runs for it too.
    bool const swimShortcut = f.coreType == (ai::kPathTypeNormal | ai::kPathTypeUnderwater) || f.coreType ==
        (ai::kPathTypeNormal | ai::kPathTypeNotUsingPath);
    if (kind == ai::SwimHandoff::SwimOut || swimShortcut)
    {
        if (!SwimHandoffLegClear(ai, bot, ignoreEnemyTargets, packHold, linePoints))
        {
            LogSwimHandoffRefused(bot, lastMove,
                kind == ai::SwimHandoff::CoreLine ? "core line" : "swim out", "clipped", endPos, f.coreType,
                route.size(), f.routeEndFromBot);
            return SwimHandoffResult::Refused;
        }
    }
    // Round 3 (Codex HIGH 2026-10-25): CutPathBeforeMagma spends one
    // route-wide budget of kMagmaMaxInteriorSamples interior samples (~96
    // yd); past it later legs are checked only at their endpoints, so
    // slime/magma between two safe late waypoints is missed. A hand-off route
    // longer than the budget covers at full density is refused instead (the
    // bot keeps the old behaviour); other callers keep the shared budget.
    std::vector<ai::MagmaPoint> guardRoute;
    guardRoute.reserve(linePoints.size());
    for (WorldPosition const& p : linePoints)
    {
        ai::MagmaPoint m;
        m.x = p.getX();
        m.y = p.getY();
        m.z = p.getZ();
        guardRoute.push_back(m);
    }
    if (ai::MagmaGuardApplies(map->IsDungeon()) && ai::MagmaRouteTooLongToCheck(guardRoute))
    {
        LogSwimHandoffRefused(bot, lastMove,
            kind == ai::SwimHandoff::CoreLine ? "core line" : "swim out", "route too long to check", endPos,
            f.coreType, route.size(), f.routeEndFromBot);
        return SwimHandoffResult::Refused;
    }
    TravelPath line;
    line.addPath(linePoints);
    WorldPosition hazardAt;
    // Round 2: ONE sampled liquid-hazard guard for magma AND slime (Codex HIGH
    // 2026-10-25): the old waypoint-only slime loop checked only the route's
    // points, so a leg between two safe points could cross a slime pool. Now
    // the hand-off routes (0x81, 0x1, swim-out) sample every leg for slime
    // exactly as for magma (same CutPathBeforeMagma spacing and traversal);
    // slime off would be the old missed crossing.
    bool hazardIsSlime = false;
    if (ai::MagmaGuardApplies(map->IsDungeon()) &&
        RouteEntersLiquidHazard(bot, startPos, line, hazardAt, true, hazardIsSlime))
    {
        if (hazardIsSlime)
        {
            lastMove.setPath(TravelPath());
            lastMove.moveFailReason = MOVE_FAIL_MAGMA;
            LogSwimHandoffRefused(bot, lastMove,
                kind == ai::SwimHandoff::CoreLine ? "core line" : "swim out", "slime", endPos, f.coreType,
                route.size(), f.routeEndFromBot);
        }
        else
        {
            lastMove.setPath(TravelPath());
            RefuseMagmaMove(bot, lastMove, endPos, hazardAt, &startPos, "swim");
            LogSwimHandoffRefused(bot, lastMove,
                kind == ai::SwimHandoff::CoreLine ? "core line" : "swim out", "magma", endPos, f.coreType,
                route.size(), f.routeEndFromBot);
        }
        return SwimHandoffResult::Refused;
    }

    // dmn-r9c: every route a support walk's hand-off launches passes the same idle-pack guard as a dispatch: the module spline
    // over the validated points and the swim-out line are the routes it swims. The core's own re-path (0x81/0x11 MovePoint) has
    // no route to check, so it takes the unstated-route rule every unstated move takes: refused only while an idle pack stands
    // in the member's read. An empty read is nothing to wake, and refusing it would strand a leashed healer in the water for the
    // rest of the fight; the spline the core launches is recorded below and supervised like any other.
    if (kind == ai::SwimHandoff::CoreLine && f.coreType != ai::kPathTypeNormal)
    {
        // The core's own re-path hand-off (0x81/0x11 MovePoint) has no route list to ask the door veto on.
        if (supportWalkRouteGuard && ai::StandLeashRouteUnstated(ai, bot, leashSource))
        {
            lastMove.moveFailReason = MOVE_FAIL_SUPPORT_WALK_PACK;
            lastMove.setPath(TravelPath());
            LogSwimHandoffRefused(bot, lastMove, "core line", "support walk route not checked", endPos, f.coreType,
                route.size(), f.routeEndFromBot);
            return SwimHandoffResult::Refused;
        }
    }
    else if (SwimHandoffSupportWalkVetoed(ai, bot, supportWalkRouteGuard, linePoints, leashSource))
    {
        lastMove.moveFailReason = MOVE_FAIL_SUPPORT_WALK_PACK;
        lastMove.setPath(TravelPath());
        LogSwimHandoffRefused(bot, lastMove, kind == ai::SwimHandoff::CoreLine ? "core line" : "swim out",
            "support walk pack", endPos, f.coreType, route.size(), f.routeEndFromBot);
        return SwimHandoffResult::Refused;
    }

    // TortoiseBots.Run.ChasePathCache: the fallback landing is judged on the point the swim hand-off launches, and a
    // launched line's mines are judged on the points it swims, not only on a fresh path to its endpoint.
    // A core re-path could take a different line after the door check.
    bool const splineCoreLine = kind == ai::SwimHandoff::CoreLine &&
        (f.coreType == ai::kPathTypeNormal || playerDungeonDoor);
    bool const lineLaunched = kind == ai::SwimHandoff::SwimOut || splineCoreLine;
    WorldPosition const fallbackEnd = lineLaunched ? linePoints.back() : endPos;
    if (playerDungeonDoor &&
        ai::PlayerDungeonFollowRouteBlocked(ai, bot, WorldPosition().toPointsArray(linePoints), fallbackEnd))
        return SwimHandoffResult::Refused;
    if (leashFallbackLandingTarget &&
        ((lineLaunched && ai::StandPullWalkRouteEntersMineRing(bot, linePoints)) ||
         !ai::StandLeashFallbackLandingAllowed(ai, bot, leashFallbackLandingTarget,
             fallbackEnd.getX(), fallbackEnd.getY(), fallbackEnd.getZ(), leashReachYd)))
    {
        lastMove.moveFailReason = MOVE_FAIL_STAND_LEASH;
        lastMove.setPath(TravelPath());
        return SwimHandoffResult::Refused;
    }
    // The taken line only: a 0x11 that fell to SwimOut logs the swim-out line, never the refused shortcut.
    std::string const why = kind == ai::SwimHandoff::CoreLine && swimShortcut
        ? WorldPosition::SwimLineWhy({ startPos, linePoints.back() }, bot) : std::string("-");
    MotionMaster& mm = *bot->GetMotionMaster();
    mm.Clear();
    float length = 0.0f;
    if (splineCoreLine)
    {
        std::vector<G3D::Vector3> pointPath = WorldPosition().toPointsArray(linePoints);
        length = WorldPosition().GetPathLength(linePoints);
        if (ai::RunWalkDoorVetoed(ai, bot, pointPath, getName().c_str()))
            return SwimHandoffResult::Refused;
        Movement::MoveSplineInit init(bot);
        init.MovebyPath(pointPath);
        init.SetWalk(false);
        int32 const launchMs = init.Launch();
        if (launchMs <= 0)
            return launchFailed();
        StandLeashRecordHandoffLaunch(bot, lastMove, linePoints.back(), !handoffClipped);
    }
    else if (kind == ai::SwimHandoff::CoreLine)
    {
        uint32 const splineBefore = bot->movespline->GetId();
        if (!ai::RunDoorPoint(ai, bot, endPos.GetMapId(), endPos.getX(), endPos.getY(), endPos.getZ(),
                true, getName().c_str(), MovementWalkRunSpeedSelectionMode::ForceRun, true))
            return SwimHandoffResult::Refused;
        if (bot->movespline->GetId() == splineBefore || bot->movespline->Finalized())
            return launchFailed();
        StandLeashRecordHandoffLaunch(bot, lastMove, endPos, !handoffClipped);
        length = !path.GetPath().empty() ? path.GetPathLength() : f.endFromBot;
    }
    else
    {
        Movement::PointsArray points;
        for (WorldPosition& p : linePoints)
            points.push_back(p.getVector3());
        for (size_t i = 1; i < points.size(); ++i)
            length += (points[i] - points[i - 1]).length();
        if (ai::RunWalkDoorVetoed(ai, bot, points, getName().c_str()))
            return SwimHandoffResult::Refused;
        Movement::MoveSplineInit init(bot);
        init.MovebyPath(points);
        init.SetWalk(false);
        int32 const launchMs = init.Launch();
        if (launchMs <= 0)
            return launchFailed();
        StandLeashRecordHandoffLaunch(bot, lastMove, linePoints.back(), !handoffClipped);
    }
    if (supportWalkRouteGuard)
        ai::StandLeashRouteRemember(bot, leashSource); // the guarded hand-off's spline is its checked route (a core re-path with an idle pack in the read was refused above)
    if (leashSource == ai::StandLeashSource::Hazard)
        ai::StandLeashRouteExempt(bot);
    lastMove.setPath(TravelPath()); // not reused: the next try asks again
    lastMove.movePathType = f.coreType;
    lastMove.moveFailReason = MOVE_FAIL_NONE;
    WaitForReach(length);
    LogSwimHandoff(bot, lastMove, kind == ai::SwimHandoff::CoreLine ? "core line" : "swim out", endPos, length,
        f.coreType, route.size(), f.routeEndFromBot, why);
    return SwimHandoffResult::Moving;
}

std::vector<AoeHazardCircle> const* MovementAction::CloudsForWalk()
{
    if (IsReaction() || leashSource == StandLeashSource::Hazard || bot->IsFlying() || bot->IsInFlight() ||
        bot->GetTransport() || !bot->GetMap())
        return nullptr;
    // A run's come order uses the stay walk until the member reaches the ordered point.
    if (ai->RunHoldActive() && getName() == "return to stay position" &&
        !AI_VALUE(LastMovement&, "last movement").stayWalk.reached)
        return nullptr;

    return GroundWalkClouds(ai, bot);
}

Unit* MovementAction::CloudWalkMeleeTarget()
{
    if (ai->IsRanged(bot))
        return nullptr;
    Unit* const target = AI_VALUE(Unit*, "current target");
    return target && target->IsInWorld() && target->IsAlive() && target->GetMap() == bot->GetMap() &&
        bot->IsHostileTo(target) ? target : nullptr;
}

CloudWalk MovementAction::CloudWalkVerdict(std::vector<AoeHazardCircle> const* clouds,
    float x, float y, float z, Unit* target)
{
    if (!clouds)
        return CloudWalk::Allow;
    AoePoint const from{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
    AoePoint const to{x, y, z};
    bool const entersCorpseCloud = CorpseCloudWalkEnters(*clouds, from, to) && !LeaveBossMoves(ai, bot);
    if (!entersCorpseCloud && !CloudWalkEnters(true, *clouds, from, to))
        return CloudWalk::Allow;
    bool const tankFighting = bot->IsInCombat() && PlayerbotAI::IsTank(bot);
    bool const reaching = target || leashSource == StandLeashSource::HostileReach ||
        getName() == "set behind" || getName() == "rear flank";
    if (entersCorpseCloud)
    {
        Unit* const melee = reaching && !PlayerbotAI::IsHeal(bot, true) ? CloudWalkMeleeTarget() : nullptr;
        return melee && (!target || target == melee) ? CloudWalk::FindMeleePoint : CloudWalk::Refuse;
    }
    Unit* const melee = reaching && !tankFighting ? CloudWalkMeleeTarget() : nullptr;
    if (melee && (!target || target == melee))
        return CloudWalkFor(true, tankFighting, *clouds,
            {melee->GetPositionX(), melee->GetPositionY(), melee->GetPositionZ()}, bot->GetMeleeRange(melee));
    return CloudWalkFor(true, tankFighting, *clouds, {}, 0.0f);
}

std::vector<WorldPosition> MovementAction::FindCloudFollowRoute(std::vector<AoeHazardCircle> const& clouds,
    Unit* target, WorldPosition const& destination)
{
    if (!target->IsInWorld() || !target->IsAlive() || target->GetMap() != bot->GetMap())
        return {};

    AoePoint const leader{target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()};
    float const reach = ai->IsRanged(bot) ? ai->GetRange("spell") : bot->GetMeleeRange(target);
    auto const usable = [&](AoePoint const& spot)
    {
        return CloudFollowInReachAndSight(spot, leader, reach, [&](AoePoint const& point)
        {
            return target->IsWithinLOS(point.x, point.y, point.z + bot->GetCollisionHeight(), LINEOFSIGHT_ALL_CHECKS);
        });
    };
    AoePoint const from{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
    if (!LandingInsideHazard(clouds, from.x, from.y, from.z, true) && usable(from))
        return {};

    auto route = destination.getPathStepFrom(WorldPosition(bot), bot);
    for (std::size_t i = 1; i < route.size(); ++i)
    {
        WorldPosition const& a = route[i - 1];
        WorldPosition const& b = route[i];
        auto spot = CloudFollowStopOnSegment(clouds, {a.getX(), a.getY(), a.getZ()},
            {b.getX(), b.getY(), b.getZ()}, usable);
        if (spot)
        {
            WorldPosition const stop(bot->GetMapId(), spot->x, spot->y, spot->z);
            route.resize(i);
            if (route.back().distance(stop) > 0.0f)
                route.push_back(stop);
            break;
        }
    }
    if (route.size() < 2)
        route.clear();
    return route;
}

bool MovementAction::MoveTo2(const WorldPosition& endPosRequested, bool idle, bool react, bool noPath,
    bool ignoreEnemyTargets, PackHoldResult* packHold, const char* castCancelSite,
    std::vector<WorldPosition> const* exactRoute, bool supportWalkRouteGuard, bool keepWalkStart, Unit* followTarget,
    bool fixedSpline, bool swimLeg, bool meshHoleChecked, bool recordedRunFollow)
{
    if (TortoiseBots::bg::BgObjectiveWalkHolds(bot))
        return true;

    if (!trackedShoreDispatch && leashSource != ai::StandLeashSource::Hazard && !LeavesDamagingLiquid() &&
        ai->KeepTrackedShore())
        return true;
    if (groundFightTarget && PlayerDungeonGroundLeader(ai, bot) &&
        ai::GroundFightApproachBlocked(ai, groundFightTarget, true))
        return false;

    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
    // The healer's walk to raise somebody is checked at launch like a follow walk, and stopped when a door shuts on it.
    bool const followWalk = getName() == "follow" || getName() == "formation station" ||
        (castCancelSite && (std::strcmp(castCancelSite, "move_follow") == 0 ||
            std::strcmp(castCancelSite, "move_raise") == 0));
    if (followWalk && (TransportOfCompat(bot) || ai->GetFollowShipLanding().first) &&
        FollowOnTransport(followTarget ? followTarget : AI_VALUE(Unit*, "follow target")))
        return true;
    // A walk up to an enemy (a reach, a pull, a walk into sight, the tank's rescue) is checked the same way; a heal walk is
    // a support walk.
    bool const enemyWalk = castCancelSite && (std::strcmp(castCancelSite, "move_reach") == 0 ||
        std::strcmp(castCancelSite, "tank assist") == 0) && leashSource != ai::StandLeashSource::SupportWalk;
    bool const checkedWalk = followWalk || enemyWalk;
    auto const noteFollowSpline = [&] {
        if (checkedWalk && bot->movespline)
            lastMove.playerDungeonDoors.splineId = bot->movespline->GetId();
    };
    bool const playerDungeonDoor = checkedWalk && endPosRequested.GetMapId() == bot->GetMapId() &&
        ai::PlayerDungeonHasShutDoor(ai, bot);
    bool playerDoorBlocked = false;
    struct RestoreGuard
    {
        LaunchGuard& active;
        bool restore;
        LaunchGuard previous;
        ~RestoreGuard()
        {
            if (restore)
                active = std::move(previous);
        }
    } guard{launchGuard, playerDungeonDoor, playerDungeonDoor ? std::move(launchGuard) : LaunchGuard{}};
    if (playerDungeonDoor)
    {
        launchGuard = [&](std::vector<G3D::Vector3> const& points) {
            playerDoorBlocked = ai::PlayerDungeonFollowRouteBlocked(ai, bot, points, endPosRequested);
            return !playerDoorBlocked && (!guard.previous || guard.previous(points));
        };
    }
    // TortoiseBots.Run.FollowShutDoorWaitSec: only a "move_follow" point walk is a follow walk for the periodic check.
    lastMove.followShutDoor.pointSplineId = 0;
    lastMove.plannedRouteEndSet = false;
    lastMove.plannedRouteEndFull = false;
    lastMove.plannedRouteSplineId = 0;
    lastMove.plannedRouteSplineEnd = WorldPosition();
    lastMove.plannedRouteSplineEndSet = false;
    // A new try: its own fail reason and path type only (the FAILED line's note).
    ++lastMove.moveTries;
    lastMove.moveFailReason = MOVE_FAIL_NONE;
    lastMove.movePathType = 0;
    lastMove.routePending = false;
    if (TortoiseBots::PathCapture::noteRequests.load(std::memory_order_relaxed))
    {
        lastMove.requestedEnd = endPosRequested;
        lastMove.requestedTry = lastMove.moveTries;
        lastMove.requestedSplineId = 0;
    }
    // #1265: the way out of a damaging liquid is under way: no other move replaces or turns it (the exit's own move passes).
    if (ai::ExitLatchBlocks(ai, bot))
    {
        lastMove.moveFailReason = MOVE_FAIL_EXIT_LATCH;
        return false;
    }

    WorldPosition endPos(endPosRequested);
    if (!endPos.isValid())
    {
        lastMove.moveFailReason = MOVE_FAIL_INVALID_DEST;
        return false;
    }
    if (!meshHoleChecked && !swimLeg && bot->GetMapId() == mesh::kShadowfangKeep)
    {
        bool redirected = false;
        if (auto const result = PrepareMeshHoleWalk(ai, bot, endPos, getName().c_str(), redirected,
                launchGuard ? &launchGuard : nullptr, bot->HasUnitMovementFlag(MOVEMENTFLAG_WALKING),
                nullptr, 0.0f, 0.0f, {}, !followTarget))
            return *result;
        if (redirected)
        {
            if (getName() == "return to pull position")
                lastMove.meshHolePullExit = mesh::Point{endPos.getX(), endPos.getY(), endPos.getZ()};
            exactRoute = nullptr;
            noPath = false;
        }
    }

    // dmn-r10: the ONE stand-leash policy (StandPullLeashPolicy.h StandLeashJudgeMove) is asked here, the funnel every point move, flee,
    // follow and support walk goes through with the action's leashSource. A mine step-out is a hazard step.
    // Held: the move is not made. ToEdge: a normal walk is redirected, but a scored route would lose its checked landing.
    // The route guard rides the move's dispatch whatever its caller asked for.
    bool const playerOrdered = ai::StandPullPlayerOrdered(ai, leashOrderedTarget);
    if (leashSource != ai::StandLeashSource::Hazard && endPos.GetMapId() == bot->GetMapId())
    {
        ai::StandLeashMoveVerdict const leashVerdict = ai::StandLeashJudgeDestination(ai, bot, leashSource,
            endPos.getX(), endPos.getY(), endPos.getZ(), leashOrderedTarget);
        if (leashVerdict.move == ai::StandLeashMove::Hold ||
            (exactRoute && leashVerdict.move == ai::StandLeashMove::ToEdge))
        {
            lastMove.moveFailReason = MOVE_FAIL_STAND_LEASH;
            return false;
        }
        if (leashVerdict.move == ai::StandLeashMove::ToEdge)
            endPos = WorldPosition(endPos.GetMapId(), leashVerdict.x, leashVerdict.y, leashVerdict.z);
    }
    if (playerOrdered)
        supportWalkRouteGuard = false;
    else
        supportWalkRouteGuard = supportWalkRouteGuard || ai::StandLeashRouteGuardOn(ai, bot, leashSource);

    // A bound run's bot never leaves the plan's map by its own move (pip S2
    // Deadmines 2026-10-26: a player's ghost outside made the follow ping-pong
    // through the portal). The cheap map compare comes first, so the run lookup
    // runs only for a cross-map destination.
    if (endPos.GetMapId() != bot->GetMapId() &&
        ai::BoundRunRefusesMapChange(bot->GetMapId(), endPos.GetMapId(), TortoiseBots::BotCommands::BoundRunPlanMap(bot)))
    {
        // A walk already headed off the map (built before the run bound it) is dropped too.
        if (!lastMove.lastPath.empty() && lastMove.lastPath.GetBack().GetMapId() != bot->GetMapId())
        {
            lastMove.clear();
            ai->StopMoving();
        }
        lastMove.moveFailReason = MOVE_FAIL_BOUND_RUN_MAP;
        return false;
    }

    UpdateMovementState();

    // A walk that may still be refused leaves the cast it found alone until it has launched: a guarded support walk, and a step out
    // of a ground effect or a mine on a row with a ledge line (the dispatch may refuse its rewritten path).
    ai::LedgeHoldGate const castGate = ai::LedgeHoldGateFor(false, leashSource == ai::StandLeashSource::Hazard,
        LeavesDamagingLiquid(), leashSource == ai::StandLeashSource::Blink, playerOrdered);
    bool const ledgeStep = castGate == ai::LedgeHoldGate::StepOut &&
        ai::LedgeHoldDefersCastCut(castGate, ai::LedgeHoldStepOutArmed(ai, bot));
    // The exit's own move ignores the run's return hold: a bot held for a revive or a summon may still leave magma (#1265).
    if (!ai->CanMove(lastMove.exitLatch.own, WalkPurpose()))
    {
        lastMove.moveFailReason = MOVE_FAIL_CANT_MOVE;
        return false;
    }

    int const floorMode = TortoiseBots::DungeonRun::Tuning().walkFloorCheck;
    WalkFloorGoal floorGoal;
    if (floorMode && !react && !noPath && !exactRoute && !swimLeg && !playerOrdered && !LeavesDamagingLiquid() &&
        !IsPartyRaiseWalk() && endPos.GetMapId() == bot->GetMapId() &&
        (leashSource == StandLeashSource::Follow || (ai->RunHoldActive() && getName() == "return to stay position")))
    {
        floorGoal = {ai::WalkFloorRun(floorMode, bot), 0,
            {endPosRequested.getX(), endPosRequested.getY(), endPosRequested.getZ()}};
        if (floorMode == 2 && ai::WalkFloorWaiting(lastMove.walkFloorHold, floorGoal, WorldTimer::getMSTime()))
        {
            lastMove.moveFailReason = MOVE_FAIL_WALK_FLOOR;
            return false;
        }
    }

    bool const checkClouds = !react && (!exactRoute || swimLeg || trackedShoreDispatch || runUnstickPointWalk) &&
        endPos.GetMapId() == bot->GetMapId();
    auto const* clouds = checkClouds ? CloudsForWalk() : nullptr;
    bool const castCutWaits = supportWalkRouteGuard || ledgeStep || static_cast<bool>(launchGuard) || clouds || swimLeg;
    CloudWalk const cloudWalk = CloudWalkVerdict(clouds, endPos.getX(), endPos.getY(), endPos.getZ());
    std::vector<WorldPosition> cloudRoute;
    uint32 cloudPathType = 0;
    if (cloudWalk == CloudWalk::Refuse && followTarget)
    {
        cloudRoute = FindCloudFollowRoute(*clouds, followTarget, endPos);
        if (!cloudRoute.empty())
        {
            endPos = cloudRoute.back();
            cloudPathType = WorldPosition::LastPathStepType();
        }
    }
    else if (cloudWalk == CloudWalk::FindMeleePoint && !swimLeg)
    {
        Unit* const target = CloudWalkMeleeTarget();
        if (!target)
        {
            lastMove.moveFailReason = MOVE_FAIL_GROUND_CLOUD;
            return false;
        }
        AoePoint const centre{target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()};
        float const reach = bot->GetMeleeRange(target);
        bool const flank = getName() == "set behind" || getName() == "rear flank";
        if (flank && bot->IsWithinMeleeRange(target) && bot->IsWithinLOSInMap(target) &&
            !LandingInsideHazard(*clouds, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), true))
        {
            lastMove.moveFailReason = MOVE_FAIL_GROUND_CLOUD;
            return false;
        }
        FindCloudMeleePoint(*clouds, centre, {endPos.getX(), endPos.getY(), endPos.getZ()}, reach,
            [&](AoePoint const& point)
            {
                float floor = point.z;
                if (!SameLevelFloorHeight(bot->GetMap(), point.x, point.y, point.z, floor))
                    return false;
                WorldPosition const candidate(bot->GetMapId(), point.x, point.y, floor);
                auto route = candidate.getPathStepFrom(WorldPosition(bot), bot, true);
                if (route.size() < 2)
                    return false;
                WorldPosition const& end = route.back();
                if (end.distance(WorldPosition(target)) >= reach ||
                    LandingInsideHazard(*clouds, end.getX(), end.getY(), end.getZ(), true) ||
                    !target->IsWithinLOS(end.getX(), end.getY(), end.getZ() + bot->GetCollisionHeight(),
                        LINEOFSIGHT_ALL_CHECKS) ||
                    !ai::FightTetherAllowsPoint(ai, bot, end.getX(), end.getY(), end.getZ()) ||
                    ai::StandLeashJudgeDestination(ai, bot, leashSource, end.getX(), end.getY(), end.getZ(),
                        leashOrderedTarget).move != ai::StandLeashMove::Allow)
                    return false;
                endPos = end;
                cloudPathType = WorldPosition::LastPathStepType();
                cloudRoute = std::move(route);
                return true;
            });
    }
    if (cloudWalk != CloudWalk::Allow && cloudRoute.empty())
    {
        lastMove.moveFailReason = MOVE_FAIL_GROUND_CLOUD;
        return false;
    }

    if (lastMove.shaftRefusal.set && followTarget)
        ai::GroundFollowCatchUpNeeded(ai, bot, followTarget);
    bool const groundFollow = followTarget && lastMove.groundFollowStall.ground;
    uint32 const shaftRetryMs = groundFollow ? ai::kDungeonFollowWalkIntervalMs : ai::kShaftRefusalMs;
    // The recorded walk can reach the same spot by a different route. Dispatch checks that route for shafts.
    bool const recheckRecordedRoute = followWalk && ((lastMove.followRefusal.sinceMs && launchGuard) ||
        (recordedRunFollow && exactRoute && exactRoute->size() >= 2));
    if (!recheckRecordedRoute && ai::ShaftRefusalActive(lastMove.shaftRefusal, endPos.GetMapId(),
            endPos.getX(), endPos.getY(), endPos.getZ(), bot->GetPositionX(), bot->GetPositionY(),
            bot->GetPositionZ(), WorldTimer::getMSTime(), shaftRetryMs))
    {
        lastMove.moveFailReason = MOVE_FAIL_INVALID_DEST;
        return false;
    }

    // Magma guard (MagmaHazardPolicy.h, RFC r3-19z20): on an instance map no
    // move ends in magma and no route walks into it (a bot already in magma
    // may walk out). The refusal memory is checked first: a destination
    // refused in the last kMagmaRefusalSeconds costs no terrain query.
    bool const magmaGuard = ai::MagmaGuardApplies(bot->GetMap()->IsDungeon());
    // The foot trail checked every segment at the height it will walk. The floor clamp can probe a pool below it.
    bool const recordedFootTrack = recordedRunFollow && !swimLeg && exactRoute && exactRoute->size() >= 2;
    if (magmaGuard && !recordedFootTrack)
    {
        if (ai::MagmaRefusalActive(lastMove.magmaRefusal, endPos.GetMapId(), endPos.getX(), endPos.getY(), endPos.getZ(),
                bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), static_cast<std::int64_t>(time(nullptr))))
        {
            lastMove.moveFailReason = MOVE_FAIL_MAGMA;
            return false;
        }
        ai::MagmaMoveProbe const endMove = ai::MagmaAtMoveZ(bot, endPos.getX(), endPos.getY(), endPos.getZ());
        if (endMove.moveInMagma)
        {
            NoteMagmaSeenOnMap(endPos.GetMapId());
            // A dry navmesh z above the clamp is the floor the module sends
            // instead (DispatchMovement); only a clamp the navmesh cannot
            // rescue refuses the destination.
            if (ai::PlanMagmaMoveZ(true, endMove.moveInMagma, endMove.navmeshDry, endMove.navmeshZ,
                    endMove.moveZ) == ai::MagmaMoveZPlan::Refuse)
            {
                WorldPosition const magmaAt(endPos.GetMapId(), endPos.getX(), endPos.getY(), endMove.moveZ);
                LogMagmaMoveZ(bot, lastMove, "end point", endPos.getX(), endPos.getY(), endMove);
                RefuseMagmaMove(bot, lastMove, endPos, magmaAt, nullptr, "end point");
                return false;
            }
            LogMagmaMoveZ(bot, lastMove, "end point", endPos.getX(), endPos.getY(), endMove);
        }
    }

    Unit* mover = GetMover(bot);

    bool detailedMove = ai->AllowActivity(DETAILED_MOVE_ACTIVITY, true);
    if (!swimLeg && !detailedMove && lastMove.nextTeleport)
    {
        time_t now = time(0);
        if (lastMove.nextTeleport > now)
        {
            SetDuration((lastMove.nextTeleport - now) * 1000);
            return true;
        }
    }
    else
        lastMove.nextTeleport = 0;

    WorldPosition startPos(bot);
    float totalDistance = startPos.distance(endPos);
    float maxDistChange = totalDistance * 0.1f;

    if (totalDistance < sPlayerbotAIConfig.targetPosRecalcDistance)
    {
        if (!lastMove.lastPath.empty() && lastMove.lastPath.GetBack().distance(endPos) <= totalDistance)
            lastMove.clear();

        if (mover == bot)
            ai->StopMoving();
        else
            mover->StopMoving();

        lastMove.moveFailReason = MOVE_FAIL_ARRIVED;
        return false;
    }

    WorldPosition flyMovePosition;
    if (!fixedSpline && !playerDungeonDoor && FlyDirect(startPos, endPos, flyMovePosition, lastMove.lastPath))
        return true;


    bool isWalking = false;

    // A caller that scored this very route (the mine step-out checks the path
    // it will walk) hands it in: the resolver below would answer with a cached
    // last path to a nearby landing, and the shortcut, the clip and the hazard
    // rewrite can all bend or cut the route back into what it was cleared of.
    bool const exactPath = exactRoute && exactRoute->size() >= 2;
    // #1265: HoldUnreachableLead. While the run's lead fights, and for a while after a fight that refused the walk (the run's own gather
    // then finds the member standing), the wrong way round to him is not walked. A refusal just read is not searched again.
    bool const orderedNow = playerOrdered || (lastMove.playerOrderMs != 0 &&
        static_cast<uint32>(WorldTimer::getMSTime() - lastMove.playerOrderMs) < ai::kLeaveMagmaPlayerOrderMs);
    std::string const action = getName();
    if (!orderedNow && !(swimLeg && recordedRunFollow) &&
        (action == "follow" || action == "reach leader" || action == "move_follow" ||
            (castCancelSite && std::strcmp(castCancelSite, "move_follow") == 0)) && ai::LeadWayWaitBeforeWalk(ai, bot))
    {
        lastMove.moveFailReason = MOVE_FAIL_LEAD_UNREACHABLE;
        return false;
    }
    std::uint32_t const holdNowMs = WorldTimer::getMSTime();
    Player* const heldBy = exactPath || orderedNow ? nullptr : LeadHoldingWalk(bot, ai, getName(), lastMove.leadRoute, holdNowMs);
    if (heldBy && ai::LeadRouteRefusedAgain(lastMove.leadRoute, bot->GetMapId(), LeadRoutePointOf(heldBy), LeadRoutePointOf(bot), holdNowMs))
    {
        if (heldBy->IsInCombat())
            lastMove.leadRoute.fightMs = holdNowMs;
        lastMove.moveFailReason = MOVE_FAIL_LEAD_UNREACHABLE;
        return false;
    }
    WorldPosition::LastPathStepType() = 0;
    TravelPath movePath;
    if (exactPath)
        movePath.addPath(*exactRoute);
    else if (!cloudRoute.empty())
    {
        movePath.addPath(cloudRoute);
        lastMove.movePathType = cloudPathType;
    }
    else
    {
        bool routePending = false;
        movePath = ResolveMovePath(startPos, endPos, mover, lastMove, routePending);
        lastMove.routePending = routePending;
        if (routePending)
        {
            // The long route is being searched off the world thread; the bot keeps what it is doing (a walk in progress
            // goes on), asks again on its next turn, and nothing failed.
            SetDuration(sPlayerbotAIConfig.reactDelay);
            return true;
        }
        lastMove.movePathType = WorldPosition::LastPathStepType();
    }

    bool leadTrackPath = recordedRunFollow && exactPath;
    std::optional<TravelPath> shortenedDoorPath;
    if (!exactPath && !noPath && startPos.GetMapId() == endPos.GetMapId() &&
        (getName() == "follow" || getName() == "reach leader") && ai::RunWalkDoorGate(ai, bot) &&
        TortoiseBots::BotCommands::RunNearGates(bot) && !movePath.empty())
    {
        if (cloudRoute.empty())
        {
            shortenedDoorPath = movePath;
            shortenedDoorPath->makeShortCut(startPos, sPlayerbotAIConfig.reactDistance, bot);
        }
        TravelPath& remaining = shortenedDoorPath ? *shortenedDoorPath : movePath;
        std::vector<WorldPosition> track;
        auto const choice = ai::RunFollowDoorWalk(ai, bot, remaining.GetPointPath(), getName().c_str(), track);
        if (choice == TortoiseBots::DoorVeto::FollowWalk::Refuse)
        {
            lastMove.moveFailReason = MOVE_FAIL_HELD_SHUT_DOOR;
            return false;
        }
        if (choice == TortoiseBots::DoorVeto::FollowWalk::TakeTrack)
        {
            movePath = TravelPath();
            movePath.addPath(track);
            leadTrackPath = true;
        }
    }

    if (heldBy && RouteLeadsAwayFrom(bot, heldBy, movePath, endPos))
    {
        ai::LeadRouteRefuse(lastMove.leadRoute, bot->GetMapId(), LeadRoutePointOf(heldBy), LeadRoutePointOf(bot), heldBy->IsInCombat(), holdNowMs);
        lastMove.setPath(TravelPath()); // not reused: the next search reads the route afresh
        ai->StopMoving();
        lastMove.moveFailReason = MOVE_FAIL_LEAD_UNREACHABLE;
        return false;
    }
    if (heldBy)
        lastMove.leadRoute = {}; // a good way: the hold is over

    lastMove.setPath(movePath);

    // A bot in water whose own route goes nowhere: the core's swim (SwimHandoff). Round 1: the
    // follow's packHold reaches the hand-off (a hold never hands off); the hand-off clips its own
    // route with the same ClipPath instead of running before it. Never for an exact route: the
    // hand-off would replace the scored path.
    if (!exactPath)
    {
        switch (SwimHandoff(startPos, endPos, movePath, lastMove, packHold, ignoreEnemyTargets,
            supportWalkRouteGuard, playerDungeonDoor))
        {
            case SwimHandoffResult::Moving:
                noteFollowSpline();
                if (playerOrdered)
                    ai::StandLeashRouteForget(bot);
                LogMovementReason(ai, bot, getName().c_str(), "MoveTo", endPos.GetMapId(),
                    endPos.getX(), endPos.getY(), endPos.getZ());
                return true;
            case SwimHandoffResult::Refused: return false;
            case SwimHandoffResult::NotTaken: break;
        }
    }

    if (movePath.empty())
    {
        bool const doorHeld = startPos.GetMapId() == endPos.GetMapId() &&
            ai::OwnStepShutDoorVetoed(ai, bot, {startPos, endPos}, getName().c_str());
        lastMove.moveFailReason = doorHeld ? MOVE_FAIL_HELD_SHUT_DOOR : MOVE_FAIL_EMPTY_ROUTE;
        return false;
    }


    if (!leadTrackPath && shortenedDoorPath)
        movePath = std::move(*shortenedDoorPath);
    else if (!exactPath && !leadTrackPath && cloudRoute.empty() && !bot->GetTransport())
        movePath.makeShortCut(startPos, sPlayerbotAIConfig.reactDistance, bot);

    if (!exactPath && !noPath && !leadTrackPath && followWalk && followTarget && !packHold &&
        startPos.GetMapId() == endPos.GetMapId() &&
        cloudRoute.empty() && !supportWalkRouteGuard && movePath.getPath().size() >= 2 && InSwimmableWater(bot, true))
        if (auto const swim = PlayerSwimShortcut(followTarget, startPos, movePath.GetPointPath(), castCancelSite))
            return *swim;

    if (movePath.empty())
    {
        lastMove.setPath(movePath);
        // The collapsed route goes nowhere: in water the core's swim may (SwimHandoff).
        switch (SwimHandoff(startPos, endPos, movePath, lastMove, packHold, ignoreEnemyTargets,
            supportWalkRouteGuard, playerDungeonDoor))
        {
            case SwimHandoffResult::Moving:
                noteFollowSpline();
                if (playerOrdered)
                    ai::StandLeashRouteForget(bot);
                LogMovementReason(ai, bot, getName().c_str(), "MoveTo", endPos.GetMapId(),
                    endPos.getX(), endPos.getY(), endPos.getZ());
                return true;
            case SwimHandoffResult::Refused: return false;
            case SwimHandoffResult::NotTaken: break;
        }
        // No route and no swim: the caller counts the failure instead of
        // decaying its budget on a phantom success. Stamped shortcut-empty
        // (the reason made for this site), not empty-path: the route existed
        // until makeShortCut cleared it.
        lastMove.moveFailReason = MOVE_FAIL_SHORTCUT_EMPTY;
        return false;
    }


    TravelNodePathType pathType = TravelNodePathType::none;
    uint32 entry = 0;
    WorldPosition telePosition;
    bool specialMovement = movePath.UpcommingSpecialMovement(startPos, sPlayerbotAIConfig.reactDistance,bot->GetTransport());

    if (specialMovement)
    {
        bool specialOk = HandleSpecialMovement(movePath);
        if (!specialOk)
            lastMove.moveFailReason = MOVE_FAIL_SPECIAL;
        else if (playerOrdered)
            ai::StandLeashRouteForget(bot);
        return specialOk;
    }

    if (bot->GetTransport()) //Transports needed to be handled before now.
    {
        lastMove.moveFailReason = MOVE_FAIL_TRANSPORT;
        return false;
    }

    if (!movePath.empty())
    {
        lastMove.moveEvent = ai->GetLastEvent();
        lastMove.setPath(movePath);
        // Record the full route end before ClipPath shortens the walked leg (or DispatchMovement trims it).
        lastMove.plannedRouteEnd = movePath.GetBack();
        lastMove.plannedRouteEndSet = true;
    }

    std::size_t const pathSizeBeforeClip = movePath.getPath().size();
    if (!exactPath)
        movePath.ClipPath(ai, mover, ignoreEnemyTargets, packHold, creatureEscape);

    if (!cloudRoute.empty() && movePath.getPath().size() < 2)
    {
        lastMove.setPath(TravelPath());
        lastMove.moveFailReason = MOVE_FAIL_CLIPPED_EMPTY;
        return false;
    }

    bool const walkStartRestored = keepWalkStart && supportWalkRouteGuard && pathSizeBeforeClip == 2 && movePath.getPath().size() == 1;
    if (walkStartRestored)
        movePath.getPath().insert(movePath.getPath().begin(), PathNodePoint{startPos, PathNodeType::NODE_PATH, 0});

    WorldPosition magmaAt;
    if (magmaGuard && !recordedFootTrack && !movePath.empty() && RouteEntersMagma(bot, startPos, movePath, magmaAt))
    {
        lastMove.setPath(TravelPath()); // not reused by the next call: the whole move is refused
        RefuseMagmaMove(bot, lastMove, endPos, magmaAt, &startPos, "route");
        return false;
    }

    // #1265: a resting place (three turn-backs) takes no MoveTo either, on any map. A player's order and the exit's own walk pass.
    if (!movePath.empty() && !orderedNow && !lastMove.exitLatch.own && lastMove.magmaTurnBacks.Resting(WorldTimer::getMSTime()))
    {
        std::vector<ai::MagmaPoint> route;
        route.reserve(movePath.getPath().size());
        for (PathNodePoint const& p : movePath.getPath())
        {
            ai::MagmaPoint m;
            m.x = p.point.getX();
            m.y = p.point.getY();
            m.z = p.point.getZ();
            route.push_back(m);
        }
        if (MagmaRouteResting(route))
        {
            lastMove.setPath(TravelPath());
            lastMove.moveFailReason = MOVE_FAIL_MAGMA;
            return false;
        }
    }

    if(ai->HasStrategy("debug move", BotState::BOT_STATE_NON_COMBAT))
    {
        for (auto& p : movePath.GetPath())
        {
            Creature* wpCreature = bot->SummonCreature(2334, p.point.getX(), p.point.getY(), p.point.getZ(), 0, TEMPSUMMON_TIMED_DESPAWN, Milliseconds(10000));
            if (!wpCreature)
                continue;
            ai->AddAura(wpCreature, 246);
            if (p.point == movePath.GetBack())
                ai->AddAura(wpCreature, 1130);
        }
    }

    if (movePath.empty())
    {
        lastMove.moveFailReason = MOVE_FAIL_CLIPPED_EMPTY;
        return false;
    }

    if (!swimLeg && movePath.GetFront().GetMapId() == endPos.GetMapId() && !recordedRunFollow && !endPos.isUnderWater())
    {
        for (auto& p : movePath.GetPath())
        {
            if (p.point.isUnderWater())
            {
                p.point.setAtWaterSurface();
            }
        }
    }

    WorldPosition const& landing = movePath.GetBack();
    if (CloudWalkVerdict(clouds, landing.getX(), landing.getY(), landing.getZ()) != CloudWalk::Allow)
    {
        lastMove.moveFailReason = MOVE_FAIL_GROUND_CLOUD;
        lastMove.setPath(TravelPath());
        return false;
    }

    if (!react)
    {
        float fullPathDist = startPos.GetPathLength(movePath.GetPointPath());
        float waitDist = (totalDistance > sPlayerbotAIConfig.reactDistance) ? fullPathDist - 10.0f : fullPathDist;
        WaitForReach(waitDist);
    }

    if (bot == mover)
    {
        bot->SetEmoteState(EMOTE_ONESHOT_NONE);
        if (bot->GetStandState() != UNIT_STAND_STATE_STAND)
            bot->SetStandState(UNIT_STAND_STATE_STAND);

        // dmn-r10 (Codex r10): a guarded walk may still be refused (the idle-pack route rule in the dispatch), and a refused walk leaves the
        // cast it found alone: the guarded walk's interrupt waits for its launch (below, after DispatchMovement).
        if (!castCutWaits && bot->IsNonMeleeSpellCast(true, false, true))
        {
            // An unnamed walk still names itself: the choke point's `ai` label is left for interrupts that come from
            // outside a walk, so a caller that passes no site is not an anonymous row.
            char const* const site = castCancelSite ? castCancelSite : "move_to";
            ai->InterruptSpell(false, site, castCancelSite ? std::sqrt(startPos.sqDistance2d(endPos)) : 0.0f);
            ai->InterruptMoveBreakingChannel(site, castCancelSite ? std::sqrt(startPos.sqDistance2d(endPos)) : 0.0f);
        }
    }

    // A guarded support walk never stands in for itself with a hop: the naive teleport skips every segment the guard read.
    TravelTarget* tbTarget = AI_VALUE(TravelTarget*, "travel target");
    bool const suppressShortcutTeleport = tbTarget && ai::TbTravelSuppressesShortcutTeleport(tbTarget->IsTbPinned());
    if (totalDistance > sPlayerbotAIConfig.reactDistance && !detailedMove && !supportWalkRouteGuard &&
        !launchGuard && !suppressShortcutTeleport && !swimLeg && !recordedRunFollow)
    {
        WorldPosition teleportPosition = movePath.GetBack();
        // Only skip the walk animation via a hard teleport if nobody is
        // watching from either end -- checking just the destination let a
        // bot teleport away in full view of a player standing at its
        // current position, which reads as the bot "zooming" instantly to
        // its new spot instead of walking there.
        // Same-map only: this hop stands in for a walk. A path point stamped
        // with another map id (live 2026-10-03: a level-2 Valley of Trials bot
        // landed on map 0 at its own x,y, in the Hinterlands) must never turn
        // into a cross-continent teleport.
        float teleAirSurface = INVALID_HEIGHT;
        if (teleportPosition.GetMapId() == bot->GetMapId() &&
            !DispatchPointAirborne(bot, teleportPosition, teleAirSurface) &&
            !ai->HasPlayerNearby(teleportPosition) && !ai->HasPlayerNearby(startPos) &&
            (!ai::RunWalkDoorGate(ai, bot, getName().c_str()) || !TortoiseBots::run::BotRunNearGates(bot, true) ||
                (!ai::RunWalkDoorVetoed(ai, bot, startPos.toPointsArray(movePath.GetPointPath()),
                    getName().c_str(), false) &&
                    !ai::RunWalkDoorVetoed(ai, bot, {startPos.getVector3(), teleportPosition.getVector3()},
                        getName().c_str(), false))))
        {
            time_t now = time(0);
            lastMove.nextTeleport = now + (time_t)MoveDelay(startPos.distance(teleportPosition));
            bool const teleported = bot->TeleportTo(teleportPosition.GetMapId(),
                teleportPosition.getX(),
                teleportPosition.getY(),
                teleportPosition.getZ(),
                startPos.GetAngleTo(teleportPosition));
            if (teleported && playerOrdered)
                ai::StandLeashRouteForget(bot);
            return teleported;
        }
    }

    bool masterWalking = false;
    if (sPlayerbotAIConfig.walkDistance)
    {
        if (Unit* master = ai->GetMaster())
        {
            if (sServerFacade.IsFriendlyTo(bot, master) && master->m_movementInfo.HasMovementFlag(MOVEMENTFLAG_WALKING) && sServerFacade.GetDistance2d(bot, master) < sPlayerbotAIConfig.walkDistance
                && ai->GetState() != BotState::BOT_STATE_COMBAT)
            {
                masterWalking = true;
            }
        }
    }

    bool generatePath = !noPath && !bot->IsFlying() && !bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING) && !bot->IsInWater() && !sServerFacade.IsUnderwater(bot);



    // DEBUG: Check for Ironforge AH roof climbing bug
    // IF Auction House is at approx -4900, -950, 500 (Military Ward)
    const float IF_AH_X = -4900.0f;
    const float IF_AH_Y = -950.0f;
    const float IF_AH_Z = 500.0f;
    const float IF_AH_MAP = 0.0f;  // Eastern Kingdoms
    const float CHECK_RADIUS = 150.0f;

    if (bot->GetMapId() == (uint32)IF_AH_MAP &&
        startPos.sqDistance2d(WorldPosition(0, IF_AH_X, IF_AH_Y, 0)) < CHECK_RADIUS * CHECK_RADIUS &&
        !movePath.empty())
    {
        // Calculate total XY distance and total Z change in path
        float totalXY = 0.0f;
        float totalZ = 0.0f;
        float maxZDelta = 0.0f;
        WorldPosition prevPos = startPos;

        for (const auto& point : movePath.GetPointPath())
        {
            float dXY = sqrtf(prevPos.sqDistance2d(WorldPosition(0, point.x, point.y, 0)));
            float dZ = fabs(point.z - prevPos.z);
            totalXY += dXY;
            totalZ += dZ;
            if (dZ > maxZDelta) maxZDelta = dZ;
            prevPos = point;
        }

        // Check if Z change is abnormally large compared to XY (climbing through roof)
        // Normal walking should have Z/X ratio < 0.5, roof climbing can be > 2.0
        bool isAbnormalClimb = (totalZ > 5.0f && totalXY > 0.1f && totalZ / totalXY > 1.5f) || maxZDelta > 50.0f;

        if (isAbnormalClimb)
        {
            bool isFromLastPath = (!lastMove.lastPath.empty() && lastMove.lastPath.GetPointPath().size() == movePath.GetPointPath().size());

            sLog.outError("[BOT PATH BUG] %s near IF AH - abnormal upward path detected!", (bot->GetName().c_str()));
            sLog.outError("[BOT PATH BUG] Bot pos: %.1f,%.1f,%.1f (map %d). Target: %.1f,%.1f,%.1f",
                bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), bot->GetMapId(),
                movePath.GetBack().x, movePath.GetBack().y, movePath.GetBack().z);
            sLog.outError("[BOT PATH BUG] Path stats: %u points, XY=%.1f, Z_total=%.1f, maxZ_delta=%.1f, ratio=%.2f",
                (uint32)movePath.GetPointPath().size(), totalXY, totalZ, maxZDelta, totalXY > 0 ? totalZ/totalXY : 0);
            sLog.outError("[BOT PATH BUG] Route type: %s (lastPath empty: %s, detailedMove: %s)",
                isFromLastPath ? "REUSED from lastPath" : "FRESH route",
                lastMove.lastPath.empty() ? "yes" : "no",
                detailedMove ? "yes" : "no");

            // Log first few path points
            char pathBuf[512];
            snprintf(pathBuf, sizeof(pathBuf), "[BOT PATH BUG] Path points: ");
            int logCount = std::min((int)movePath.GetPointPath().size(), 5);
            for (int i = 0; i < logCount; i++)
            {
                const auto& p = movePath.GetPointPath()[i];
                char pointBuf[64];
                snprintf(pointBuf, sizeof(pointBuf), "[#%d: %.1f,%.1f,%.1f] ", i, p.x, p.y, p.z);
                strncat(pathBuf, pointBuf, sizeof(pathBuf) - strlen(pathBuf) - 1);
            }
            sLog.outError("%s", pathBuf);
        }
    }
    // END DEBUG

    // The clipped route can end one step short of the destination: a single point
    // while already inside the recalc gate is the same arrival the gate above
    // reports, so stamp it arrived (DispatchMovement would reject the one-point
    // path). Anything further out keeps moving: DispatchMovement walks it as a
    // plain MovePoint.
    if (!movePath.empty() && movePath.GetPointPath().size() < 2 &&
        totalDistance < sPlayerbotAIConfig.targetPosRecalcDistance)
    {
        if (!lastMove.lastPath.empty() && lastMove.lastPath.GetBack().distance(endPos) <= totalDistance)
            lastMove.clear();

        if (mover == bot)
            ai->StopMoving();
        else
            mover->StopMoving();

        lastMove.moveFailReason = MOVE_FAIL_ARRIVED;
        return false;
    }

    bool const prevShaftSet = lastMove.shaftRefusal.set;
    uint32 const prevShaftSinceMs = lastMove.shaftRefusal.sinceMs;
    bool const travelDispatch = castCancelSite && std::strcmp(castCancelSite, "move_travel") == 0;
    bool const ordinaryFollow = followWalk && !exactPath && !swimLeg && !leadTrackPath && !playerOrdered &&
        !(packHold && packHold->hold) &&
        !(castCancelSite && std::strcmp(castCancelSite, "move_raise") == 0);
    Player* const followLeader = ordinaryFollow ? ai::GroundFollowLeader(ai, bot, followTarget) : nullptr;
    bool const allowShortDetour = followLeader && totalDistance <= FollowDetourSpotLimit(bot);
    bool const readDetour = (allowShortDetour || CanReadFollowTrail(bot, followLeader)) &&
        CanJudgeFollowDetour(ai, bot, followLeader);
    if (!DispatchMovement(movePath, endPos, generatePath, masterWalking, exactPath, supportWalkRouteGuard,
            travelDispatch, walkStartRestored, clouds, leadTrackPath, fixedSpline || playerDungeonDoor, swimLeg,
            readDetour ? followLeader : nullptr, followTarget, allowShortDetour, floorGoal))
    {
        if (playerDoorBlocked)
            lastMove.moveFailReason = MOVE_FAIL_HELD_SHUT_DOOR;
        // DispatchMovement stamps its own site (dispatch-short / hazard-short).
        // If it refused at a shaft, index the refusal by the requested endPos
        // so MoveTo2 backs off even when ClipPath shortened movePath.
        if (lastMove.shaftRefusal.set && (!prevShaftSet || lastMove.shaftRefusal.sinceMs != prevShaftSinceMs))
        {
            lastMove.shaftRefusal = ai::ShaftRefusalFor(endPos.GetMapId(), endPos.getX(), endPos.getY(), endPos.getZ(),
                startPos.getX(), startPos.getY(), startPos.getZ(), lastMove.shaftRefusal.sinceMs);
        }
        lastMove.setPath(TravelPath());
        // A dispatch-short with a NOPATH route feeds the navmesh-island clock (flag-gated inside).
        if (!fixedSpline && !(followWalk && ai::GroundFollowLeader(ai, bot, followTarget)))
            TryPlaceUnstick(lastMove);
        return false; // nowhere to go: let the caller retry later or drop the target
    }

    // A path that collapsed to the mover's own spot is dropped by the core (Launch() returns 0): a ledge row's step out is then no
    // step, so the search may take another landing; no walk that waits with its cast break breaks one for it.
    if (!dispatchLaunched &&
        (swimLeg || ledgeStep || launchGuard || (PacesGroundReach() && GroundReachOnFoot(ai, groundFightTarget))))
    {
        lastMove.moveFailReason = MOVE_FAIL_DISPATCH_SHORT;
        lastMove.setPath(TravelPath());
        return false;
    }

    if (dispatchLaunched && (followLeader || (followTarget && lastMove.gapBlocked == followTarget->GetGUID())) &&
        lastMove.refusedFollowWalk.prefixSpline != bot->movespline->GetId())
        lastMove.ClearFollowRefusal();
    if (dispatchLaunched && (playerOrdered || leashSource == ai::StandLeashSource::Hazard))
        lastMove.formationStand.placed = lastMove.formationStand.steppedAside = false;

    if (castCutWaits && dispatchLaunched && bot == mover && bot->IsNonMeleeSpellCast(true, false, true))
    {
        char const* const site = castCancelSite ? castCancelSite : "move_to";
        ai->InterruptSpell(false, site, castCancelSite ? std::sqrt(startPos.sqDistance2d(endPos)) : 0.0f);
        ai->InterruptMoveBreakingChannel(site, castCancelSite ? std::sqrt(startPos.sqDistance2d(endPos)) : 0.0f);
    }

    lastMove.moveFailReason = MOVE_FAIL_NONE;
    // A launched move ends any NOPATH streak.
    if (sPlayerbotAIConfig.dungeonRunPlaceUnstick)
        ai::PlaceUnstickOnMoveResult(lastMove.placeUnstick, WorldTimer::getMSTime(), true, MOVE_FAIL_NONE, 0,
            ai::PlaceUnstickSpot());

    if (TortoiseBots::PathCapture::noteRequests.load(std::memory_order_relaxed))
        lastMove.requestedSplineId = dispatchLaunched ? lastMove.splineId : 0;

    if (!idle)
        ClearIdleState();

    LogMovementReason(ai, bot, getName().c_str(), "MoveTo", endPos.GetMapId(),
        endPos.getX(), endPos.getY(), endPos.getZ());
    if (castCancelSite && std::strcmp(castCancelSite, "move_follow") == 0 && bot == mover && bot->movespline)
        lastMove.followShutDoor.pointSplineId = bot->movespline->GetId();
    if (dispatchLaunched && bot == mover)
        noteFollowSpline();
    return true;
}

static_assert(ai::kPlaceUnstickFailDispatchShort == MOVE_FAIL_DISPATCH_SHORT, "PlaceUnstickPolicy.h mirrors MOVE_FAIL_DISPATCH_SHORT");
static_assert(ai::kPlaceUnstickPathNoPath == ai::TRAVEL_PATHFIND_NOPATH, "PlaceUnstickPolicy.h mirrors PATHFIND_NOPATH");

// Where the bot stands, for the navmesh-island clock.
static ai::PlaceUnstickSpot PlaceUnstickSpotOf(Player* bot)
{
    ai::PlaceUnstickSpot at;
    Map* map = bot->GetMap();
    at.inInstance = map && map->IsDungeon();
    at.mapId = bot->GetMapId();
    at.instanceId = bot->GetInstanceId();
    at.x = bot->GetPositionX();
    at.y = bot->GetPositionY();
    at.z = bot->GetPositionZ();
    return at;
}

// The core's player nearest-poly pick: the travel generator's box and 3 yd ceiling (TravelNode.cpp's FindTravelWalkPath
// mirrors the same query), so a bridge or roof overhead is not taken for the floor.
static dtPolyRef PlaceUnstickWalkPoly(dtNavMeshQuery const* query, dtQueryFilter const& filter, float const* pointYZX,
    float* nearestYZX)
{
    float const extents[VERTEX_SIZE] = {5.0f, 10.0f, 5.0f};
    dtPolyRef poly = INVALID_POLYREF;
    if (dtStatusFailed(query->findNearestPoly(pointYZX, extents, &filter, &poly, nearestYZX)) || !poly)
        return INVALID_POLYREF;
    if (!ai::TravelGenPolySnapAllowed(pointYZX[1], nearestYZX[1]))
        return INVALID_POLYREF;
    return poly;
}

// The enclosure test (PlaceUnstickRegionEnclosed): the polygons connected to startRef inside a
// kPlaceUnstickRegionRadiusYd circle around (fx, fy, fz), at most kPlaceUnstickRegionCap of them. Detour
// flags a full result buffer or node pool in the status: that is a truncated answer.
static bool PlaceUnstickRegionAround(dtNavMeshQuery const* query, dtQueryFilter const& filter, dtPolyRef startRef,
    float const* centerYZX)
{
    dtNavMesh const* const mesh = query->getAttachedNavMesh();
    dtPolyRef polys[ai::kPlaceUnstickRegionCap];
    int polyCount = 0;
    dtStatus const status = query->findPolysAroundCircle(startRef, centerYZX, ai::kPlaceUnstickRegionRadiusYd, &filter,
        polys, nullptr, nullptr, &polyCount, ai::kPlaceUnstickRegionCap);
    bool const queryOk = !dtStatusFailed(status) && polyCount > 0 && mesh;
    bool const truncated = dtStatusDetail(status, DT_BUFFER_TOO_SMALL) || dtStatusDetail(status, DT_OUT_OF_NODES);
    float maxVertexYd = 0.0f;
    for (int i = 0; queryOk && i < polyCount; ++i)
    {
        dtMeshTile const* tile = nullptr;
        dtPoly const* poly = nullptr;
        if (dtStatusFailed(mesh->getTileAndPolyByRef(polys[i], &tile, &poly)) || !tile || !poly)
            return false;
        for (unsigned int k = 0; k < poly->vertCount; ++k)
        {
            // Detour's vertices are Y, Z, X; the 2D distance is the one Detour's circle test uses.
            float const* v = &tile->verts[poly->verts[k] * 3];
            float const dy = v[0] - centerYZX[0];
            float const dx = v[2] - centerYZX[2];
            maxVertexYd = std::max(maxVertexYd, std::sqrt(dx * dx + dy * dy));
        }
    }
    return ai::PlaceUnstickRegionEnclosed(queryOk, truncated, maxVertexYd);
}

// The isolation query (PlaceUnstickStartIsolated): one navmesh path from (fx, fy, fz) to the master, with the
// core's player areas (flat and steep ground, water, magma/slime and road, PathGenerator::CreateFilter) and the
// enclosure test of the start's region. The core's NOPATH does not say which end failed; this does, and it
// reports how far the path gets from the bot. Used for the bot and, when it is not beside the island, for its pet.
static bool ProbePlaceUnstickIsolated(uint32 mapId, uint32 instanceId, float fx, float fy, float fz, Player* master)
{
    // The travel generator's query holder: the thread flag, the shared tile lock for the whole search and the
    // calling thread's own query (the shared per-instance query is not thread-safe).
    tbhost::travel::NavMeshQueryScope navMesh(mapId, instanceId);
    if (!navMesh.Ready())
        return false;

    dtNavMeshQuery const* const query = navMesh.Query();
    dtQueryFilter filter;
    filter.setIncludeFlags(NAV_GROUND | NAV_GROUND_STEEP | NAV_WATER | NAV_MAGMA_SLIME | NAV_ROAD);
    filter.setExcludeFlags(0);
    // Detour's coordinates are Y, Z, X.
    float const start[VERTEX_SIZE] = {fy, fz, fx};
    float const end[VERTEX_SIZE] = {master->GetPositionY(), master->GetPositionZ(), master->GetPositionX()};
    float startNearest[VERTEX_SIZE] = {0.0f, 0.0f, 0.0f};
    float endNearest[VERTEX_SIZE] = {0.0f, 0.0f, 0.0f};
    dtPolyRef const startRef = PlaceUnstickWalkPoly(query, filter, start, startNearest);
    if (startRef == INVALID_POLYREF)
        return ai::PlaceUnstickStartIsolated(true, false, false, false, 0.0f, false);
    dtPolyRef const endRef = PlaceUnstickWalkPoly(query, filter, end, endNearest);
    if (endRef == INVALID_POLYREF)
        return ai::PlaceUnstickStartIsolated(true, true, false, false, 0.0f, false);
    dtPolyRef polys[256];
    int polyCount = 0;
    if (dtStatusFailed(query->findPath(startRef, endRef, startNearest, endNearest, &filter, polys, &polyCount, 256)) ||
        polyCount < 1)
        return ai::PlaceUnstickStartIsolated(false, true, true, false, 0.0f, false);
    bool const reachedEnd = polys[polyCount - 1] == endRef;
    if (reachedEnd)
        return ai::PlaceUnstickStartIsolated(true, true, true, true, 0.0f, false);
    float straight[64 * VERTEX_SIZE];
    int straightCount = 0;
    if (dtStatusFailed(query->findStraightPath(startNearest, endNearest, polys, polyCount, straight, nullptr, nullptr,
            &straightCount, 64)) || straightCount < 1)
        return ai::PlaceUnstickStartIsolated(false, true, true, reachedEnd, 0.0f, false);
    // The farthest point the path reaches (its last corner), from the start.
    float const reachX = straight[(straightCount - 1) * VERTEX_SIZE + 2];
    float const reachY = straight[(straightCount - 1) * VERTEX_SIZE];
    float const reachZ = straight[(straightCount - 1) * VERTEX_SIZE + 1];
    float const reachYd = ai::PlaceUnstickDist(fx, fy, fz, reachX, reachY, reachZ);
    // The enclosure test only for a partial path that got past the 2 yd rule (bounded: one capped search).
    bool const regionEnclosed = reachYd > ai::kPlaceUnstickReachYd && PlaceUnstickRegionAround(query, filter, startRef, start);
    return ai::PlaceUnstickStartIsolated(true, true, true, reachedEnd, reachYd, regionEnclosed);
}

// Where the navmesh-island unstick puts the bot (issue #982). The summon's helper (SummonAction::FindSpotBeside) is a link stand-in on
// ForeverCore that always answers "no spot" (SliceLinkStubs.cpp), so the teleport never fired. Same spot as the follow catch-up
// (PlayerbotAI::UpdateOwnerSteps): the core's own near point behind the master, used only when it passes OwnerBesideSpotSane (floor within
// 2 yd, line of sight, level within 6 yd of him), is out of liquid and within the flat near-point bound of him; otherwise the master's own
// spot under the same checks; otherwise nothing, and the bot stays where it is.
bool MovementAction::PlaceUnstickLandingSpot(Player* master, float& x, float& y, float& z)
{
    Map* const map = bot->GetMap();
    TerrainInfo const* const terrain = map ? map->GetTerrain() : nullptr;
    if (!terrain)
        return false;
    float const mx = master->GetPositionX(), my = master->GetPositionY(), mz = master->GetPositionZ();
    // The core's near point is this far from him plus both combat reaches (GetNearPoint2D), flat: the bound is flat too.
    float const nearPointYd = std::min(ai->GetRange("follow"), 5.0f);
    float const maxFlatYd = PlaceUnstickLandMaxFlatYd(nearPointYd, master->GetCombatReach(), bot->GetCombatReach());
    auto const landingOk = [&](float px, float py, float pz)
    {
        float const floorZ = map->GetHeight(PhasingHandler::GetEmptyPhaseShift(), px, py, pz + 2.0f);
        bool const inSight = master->IsWithinLOS(px, py, pz, LINEOFSIGHT_ALL_CHECKS);
        bool const sane = OwnerBesideSpotSane(mz, pz, floorZ > INVALID_HEIGHT, floorZ, inSight);
        ZLiquidStatus const liquid = TerrainLiquidStatus(terrain, px, py, pz);
        bool const inLiquid = liquid == LIQUID_MAP_IN_WATER || liquid == LIQUID_MAP_UNDER_WATER || liquid == LIQUID_MAP_WATER_WALK;
        return PlaceUnstickLandingOk(sane, inLiquid, PlaceUnstickFlatDist(mx, my, px, py), maxFlatYd);
    };
    float nx = mx, ny = my, nz = mz;
    GetNearPointCompat(master, bot, nx, ny, nz, 0.0f, nearPointYd, master->GetOrientation() + float(M_PI));
    bool const besideOk = landingOk(nx, ny, nz);
    switch (PlaceUnstickChooseLanding(besideOk, !besideOk && landingOk(mx, my, mz)))
    {
        case PlaceUnstickLanding::Beside:
            x = nx, y = ny, z = nz;
            return true;
        case PlaceUnstickLanding::MasterSpot:
            x = mx, y = my, z = mz;
            return true;
        default:
            return false;
    }
}

// The navmesh-island unstick (walk 55 FROZEN-REPRO): a bot on a piece of navmesh with no path
// off it fails every move as dispatch-short with path type NOPATH and never moves again. After
// 10 s of that, in a dungeon or raid, with the start proven cut off, it is teleported beside its
// master: the spot PlaceUnstickLandingSpot picks, its own teleport that keeps combat
// and the pet, no whisper. The decision is PlaceUnstickPolicy.h.
bool MovementAction::TryPlaceUnstick(LastMovement& lastMove)
{
    if (!sPlayerbotAIConfig.dungeonRunPlaceUnstick)
        return false;

    uint32 const nowMs = WorldTimer::getMSTime();
    ai::PlaceUnstickState& state = lastMove.placeUnstick;
    ai::PlaceUnstickSpot const at = PlaceUnstickSpotOf(bot);
    ai::PlaceUnstickOnMoveResult(state, nowMs, false, lastMove.moveFailReason, lastMove.movePathType, at);
    if (!ai::PlaceUnstickCountsFail(lastMove.moveFailReason, lastMove.movePathType))
        return false;

    // Cheap exits before any lookup: the clock must have run its 10 s first.
    uint32 const streakMs = ai::PlaceUnstickStreakMs(state, nowMs);
    if (streakMs < ai::kPlaceUnstickStreakMs)
        return false;

    Map* map = bot->GetMap();
    if (!map || !bot->IsInWorld() || bot->IsBeingTeleported() || bot->GetTransport() || bot->IsInFlight())
        return false;

    // Its master: a live bot-led run's lead for a member, and nobody for the lead itself: the `.tb master` commander is never
    // the rescue's landing spot. Otherwise the player or bot it answers to, else the group's master.
    Player* master = ai->GetMaster();
    ObjectGuid const runLead = TortoiseBots::BotCommands::BotLedRunLead(bot);
    if (!runLead.IsEmpty())
    {
        master = nullptr;
        if (runLead != bot->GetGUID())
            if (Unit* lead = ai->GetUnit(runLead); lead && lead->IsPlayer())
                master = static_cast<Player*>(lead);
    }
    else if (!master || master == bot)
        master = ai->GetGroupMaster();
    bool const hasMaster = master && master != bot && master->IsInWorld() && !master->IsBeingTeleported() &&
        master->GetMapId() == bot->GetMapId() && master->GetInstanceId() == bot->GetInstanceId() &&
        sServerFacade.IsAlive(master);

    Unit* target = AI_VALUE(Unit*, "current target");
    bool const liveTarget = target && target->IsInWorld() && target->GetMapId() == bot->GetMapId() &&
        sServerFacade.IsAlive(target);

    ai::PlaceUnstickInputs in;
    in.flagOn = true;
    in.inInstance = map->IsDungeon();
    // Only for a bot of a dungeon run (a bot-led run, paused included, or a running player-led one): any other party in a dungeon or raid
    // is never moved by this key.
    in.inDungeonRun = !runLead.IsEmpty() || TortoiseBots::BotCommands::IsInRunningDungeonRun(bot);
    in.inBattleground = bot->InBattleground() || map->IsBattleground();
    in.hasMaster = hasMaster;
    in.masterInCombat = hasMaster && master->IsInCombat();
    in.masterYd = hasMaster ? bot->GetDistance(master) : 0.0f;
    in.masterOnTransport = hasMaster && master->GetTransport() != nullptr;
    // The misuse cap: the summon command's own bound (SummonAction::Execute), or a commander-bound group.
    in.masterInSight = hasMaster && in.masterYd <= sPlayerbotAIConfig.sightDistance;
    in.runCommanded = TortoiseBots::BotCommands::IsInCommandedGroup(bot);
    in.botAlive = sServerFacade.IsAlive(bot);
    in.botCharmed = !bot->GetCharmerGUID().IsEmpty();
    in.botCharming = ai::PlaceUnstickBotPossessing(bot->GetUnitBeingMoved() == bot);
    in.botCasting = bot->IsNonMeleeSpellCast(true);
    in.masterFightNearBot = ai::PlaceUnstickIsFight(hasMaster && master->IsInCombat(), liveTarget,
        liveTarget ? bot->GetDistance(target) : 0.0f);
    in.streakMs = streakMs;
    in.teleportedBefore = state.teleported;
    in.sinceTeleportMs = nowMs - state.lastTeleportMs;

    // Every cheap gate first (isolation assumed); the navmesh query runs only when they all pass.
    in.startIsolated = true;
    if (ai::PlaceUnstickDecide(in) != ai::PlaceUnstickVerdict::Teleport)
        return false;
    in.startIsolated = ProbePlaceUnstickIsolated(bot->GetMapId(), bot->GetInstanceId(), bot->GetPositionX(),
        bot->GetPositionY(), bot->GetPositionZ(), master);
    if (ai::PlaceUnstickDecide(in) != ai::PlaceUnstickVerdict::Teleport)
    {
        // Connected (a destination off the mesh, not an island): ask again after another 10 s.
        ai::PlaceUnstickRestartStreak(state, nowMs);
        return false;
    }

    float x = 0.0f, y = 0.0f, z = 0.0f;
    if (!PlaceUnstickLandingSpot(master, x, y, z))
    {
        ai::PlaceUnstickStamp(state, nowMs);
        return false;
    }

    ai::PlaceUnstickStamp(state, nowMs);
    float const islandX = at.x, islandY = at.y, islandZ = at.z;
    // The pet goes along only when it is stuck too: beside the island start, or cut off itself
    // (the same probe from its spot, run only for a live pet farther out).
    Pet* const pet = bot->GetPet();
    bool const petLive = pet && pet->IsInWorld() && sServerFacade.IsAlive(pet) && pet->GetMapId() == bot->GetMapId();
    float const petFromIslandYd = petLive
        ? ai::PlaceUnstickDist(pet->GetPositionX(), pet->GetPositionY(), pet->GetPositionZ(), islandX, islandY, islandZ) : 0.0f;
    bool const petIsolated = petLive && petFromIslandYd > ai::kPlaceUnstickPetNearYd &&
        ProbePlaceUnstickIsolated(pet->GetMapId(), pet->GetInstanceId(), pet->GetPositionX(), pet->GetPositionY(),
            pet->GetPositionZ(), master);
    bool const movePet = ai::PlaceUnstickMovesPet(petLive, petFromIslandYd, petIsolated);

    bot->GetMotionMaster()->Clear();
    // A rescue, not a fight change: the core's same-map teleport drops combat (CombatStop) and
    // the pet unless told not to.
    bool const moved = bot->TeleportTo(bot->GetMapId(), x, y, z, bot->GetOrientation(),
        TELE_TO_NOT_LEAVE_COMBAT | TELE_TO_NOT_UNSUMMON_PET);

    if (moved)
    {
        TortoiseBots::BotCommands::NoteRunBotMoved(bot, "place-unstick", islandX, islandY, islandZ, x, y, z,
            "no navmesh path off the piece it stands on");
        if (movePet)
            pet->NearTeleportTo(x, y, z, pet->GetOrientation());
        // A stay or guard point on the island would walk the bot straight back: clear only that one.
        for (char const* anchor : {"stay", "guard"})
        {
            PositionEntry pos = AI_VALUE2(PositionEntry, "pos", anchor);
            if (ai::PlaceUnstickClearsAnchor(pos.isSet(), pos.mapId == bot->GetMapId(),
                    ai::PlaceUnstickDist(pos.x, pos.y, pos.z, islandX, islandY, islandZ)))
                RESET_AI_VALUE2(PositionEntry, "pos", anchor);
        }
    }

    // One row per attempt (the 30 s cooldown is the throttle); no whisper.
    std::ostringstream row;
    row << "reason=nopath_island secs=" << (state.lastStreakMs / 1000) << " master_yd=" << static_cast<int>(in.masterYd)
        << " result=" << (moved ? "teleported" : "refused");
    sPlayerbotAIConfig.logEvent(ai, "BotUnstick", master->GetName(), row.str());
    sLog.outDetail("BotUnstick %s reason=nopath_island secs=%u master_yd=%d result=%s",
        (bot->GetName().c_str()), state.lastStreakMs / 1000, static_cast<int>(in.masterYd), moved ? "teleported" : "refused");

    if (moved)
        lastMove.clear();
    return moved;
}

bool MovementAction::MoveTo(uint32 mapId, float x, float y, float z, bool idle, bool react, bool noPath, bool ignoreEnemyTargets, const char* castCancelSite, bool supportWalkRouteGuard, bool keepWalkStart)
{
    if (leashSource == ai::StandLeashSource::Flee && mapId == bot->GetMapId() &&
        mesh::FindHole(mapId, {x, y, z}) && MeshHoleRun(bot))
    {
        fleeMeshHoleRefused = true;
        return false;
    }

    // A free bot sitting at its campfire stays there: only the camp's own end (its time, combat, the fire going out) stands it up.
    if (ai->GetCampState().phase == PlayerbotAI::CampPhase::Camping)
        return false;
    TortoiseBots::perfguard::ScopedStep perfWork("movement");
    AI_VALUE(LastMovement&, "last movement").plannedRouteEndSet = false;
    AI_VALUE(LastMovement&, "last movement").plannedRouteEndFull = false;
    AI_VALUE(LastMovement&, "last movement").plannedRouteSplineId = 0;
    AI_VALUE(LastMovement&, "last movement").plannedRouteSplineEnd = WorldPosition();
    AI_VALUE(LastMovement&, "last movement").plannedRouteSplineEndSet = false;
    // A point on the other level of a lift place (the Undercity floor under the Ruins, a mesa
    // top) is reached by lift, whatever moves the bot there (rpg, grind, loot, travel): a plain
    // walk followed the mesh down the shaft. The lift's own walk to its stop stays on one level.
    static thread_local bool inLiftDetour = false;
    if (!inLiftDetour && !bot->GetTransport() && mapId == bot->GetMapId())
    {
        inLiftDetour = true;
        bool const lifted = MoveToTravelTargetAction::RideLiftToward(ai, WorldPosition(mapId, x, y, z));
        inLiftDetour = false;
        if (lifted)
            return true;
    }
    WorldPosition endPos(mapId, x, y, z);
    if (endPos.isValid() && mapId == bot->GetMapId())
    {
        float const totalDistance = WorldPosition(bot).distance(endPos);
        bool const isTravelSite = castCancelSite && std::strcmp(castCancelSite, "move_travel") == 0;
        bool const exactSite = (castCancelSite != nullptr && !isTravelSite) || (isTravelSite && totalDistance < 100.0f);
        Map const* map = bot->FindMap();
        if (ai::ShouldOffsetWalkTarget(map && map->Instanceable(), false, exactSite, totalDistance, sPlayerbotAIConfig.walkTargetOffset))
        {
            float dx = 0.0f, dy = 0.0f;
            ai::ComputeWalkTargetOffset(bot->GetGUID().GetCounter(), x, y, sPlayerbotAIConfig.walkTargetOffset, dx, dy);
            WorldPosition candidate(mapId, x + dx, y + dy, z);
            if (candidate.isMmapLoaded(bot->GetInstanceId()) &&
                candidate.ClosestCorrectPoint(sPlayerbotAIConfig.walkTargetOffset, sPlayerbotAIConfig.walkTargetOffset, bot->GetInstanceId()) &&
                std::fabs(candidate.getZ() - z) <= sPlayerbotAIConfig.walkTargetOffset)
            {
                endPos = candidate;
            }
        }
    }
    return MoveTo2(endPos, idle, react, noPath, ignoreEnemyTargets, nullptr, castCancelSite, nullptr, supportWalkRouteGuard, keepWalkStart);
}


bool MovementAction::MoveTo(Unit* target, float distance, const char* castCancelSite)
{
    if (ai->GetCampState().phase == PlayerbotAI::CampPhase::Camping)
        return false;
    LastMovement& unitMove = AI_VALUE(LastMovement&, "last movement");
    ++unitMove.moveTries;
    unitMove.moveFailReason = MOVE_FAIL_NONE;

    if (!target || !target->IsInWorld())
    {
        //ai->TellError("Seems I am stuck");
        unitMove.moveFailReason = MOVE_FAIL_BAD_UNIT_TARGET;
        return false;
    }

    float bx = bot->GetPositionX(), by = bot->GetPositionY(), bz = bot->GetPositionZ();
    float tx = target->GetPositionX(), ty = target->GetPositionY(), tz = target->GetPositionZ();

    if (sServerFacade.IsHostileTo(bot, target))
    {
        Stance* stance = AI_VALUE(Stance*, "stance");
        WorldPosition loc = stance->GetLocation();
        if (Formation::IsNullLocation(loc) || loc.mapId == -1)
        {
            //ai->TellError("Nowhere to move");
            unitMove.moveFailReason = MOVE_FAIL_NO_FORMATION;
            return false;
        }

        tx = loc.x;
        ty = loc.y;
        tz = loc.z;
    }

    float distanceToTarget = sServerFacade.GetDistance2d(bot, tx, ty);
    if (sServerFacade.IsDistanceGreaterThan(distanceToTarget, sPlayerbotAIConfig.targetPosRecalcDistance))
    {
        /*
        float angle = bot->GetAngle(tx, ty);
        float needToGo = distanceToTarget - distance;

        float maxDistance = ai->GetRange("spell");
        if (needToGo > 0 && needToGo > maxDistance)
            needToGo = maxDistance;
        else if (needToGo < 0 && needToGo < -maxDistance)
            needToGo = -maxDistance;

        float dx = cos(angle) * needToGo + bx;
        float dy = sin(angle) * needToGo + by;
        float dz = bz + (tz - bz) * needToGo / distanceToTarget;
        */

        float dx = tx;
        float dy = ty;
        float dz = tz;
        return MoveTo(target->GetMapId(), dx, dy, dz, false, false, false, false, castCancelSite);
    }

    return true;
}

float MovementAction::GetFollowAngle()
{
    Player* master = GetMaster();
    Group* group = master ? master->GetGroup() : bot->GetGroup();
    if (!group || group->GetMembersCount() == 1)
        return 0.0f;

    int index = 1;
    for (Player* member : LiveGroupMembers(group))
    {
        if( member == master)
            continue;

        if( member == bot)
            return 2 * M_PI / (group->GetMembersCount() -1) * index;

        index++;
    }
    return 0;
}

float MovementAction::GetBehindChaseAngle() const
{
    if (Group* group = bot->GetGroup())
    {
        auto const& slots = group->GetMemberSlots();
        std::size_t index = 0;
        for (Group::MemberSlot const& slot : slots)
        {
            if (slot.guid == bot->GetGUID())
                return ai::BehindChaseAngle(index, slots.size());
            ++index;
        }
    }
    return ai::BehindChaseAngle(0, 1);
}

bool MovementAction::IsMovingAllowed(Unit* target)
{
    if (!target)
        return false;

    if (bot->GetMapId() != target->GetMapId())
        return false;

    float distance = sServerFacade.GetDistance2d(bot, target);
    if (!bot->InBattleground() && distance > sPlayerbotAIConfig.reactDistance)
        return false;

    return ai->CanMove();
}

bool MovementAction::IsMovingAllowed(uint32 mapId, float x, float y, float z)
{
    float distance = bot->GetDistance(x, y, z);
    if (!bot->InBattleground() && distance > sPlayerbotAIConfig.reactDistance)
        return false;

    return ai->CanMove();
}

bool MovementAction::Follow(Unit* target, float distance)
{
    if (!distance)
        distance = ai->GetRange("follow");
    return Follow(target, distance, GetFollowAngle());
}

void MovementAction::UpdateMovementState()
{
    TortoiseBots::swim::Update(bot);
    bot->UpdateSpeed(MOVE_SWIM);
}

bool ai::InWaterForApproach(Unit* unit)
{
    if (!unit || !unit->IsInWorld() || unit->GetTransport() || unit->IsFlying() || unit->IsInFlight())
        return false;
    if (unit->IsInWater() || unit->IsUnderWater())
        return true;
    if (Player* const player = unit->ToPlayer(); player && player->GetLiquidStatus() == LIQUID_MAP_NO_WATER)
        return false;
    Map const* const map = unit->FindMap();
    TerrainInfo const* const terrain = map ? map->GetTerrain() : nullptr;
    return terrain && SwimApproachWaterAt(terrain, unit->GetPositionX(), unit->GetPositionY(),
        unit->GetPositionZ(), unit->GetCollisionHeight());
}

bool ai::InSwimmableWater(Unit* unit, bool allowAboveSurface)
{
    if (!unit || !unit->IsInWorld() || unit->GetTransport() || unit->IsFlying() || unit->IsInFlight())
        return false;
    Map const* const map = unit->FindMap();
    TerrainInfo const* const terrain = map ? map->GetTerrain() : nullptr;
    return terrain && SwimApproachWaterAt(terrain, unit->GetPositionX(), unit->GetPositionY(),
        unit->GetPositionZ(), unit->GetCollisionHeight(), allowAboveSurface, true);
}

bool ai::PlayerSwimInLiquid(Unit* player)
{
    Player* const swimmer = player ? player->ToPlayer() : nullptr;
    if (!swimmer)
        return false;
    auto const status = swimmer->GetLiquidStatus();
    return (status & (LIQUID_MAP_IN_WATER | LIQUID_MAP_UNDER_WATER)) != 0 ||
        ((status & LIQUID_MAP_WATER_WALK) && swimmer->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING));
}

bool MovementAction::WaterMovementLive(Unit* target, bool following)
{
    if (!target || bot->IsStopped() || !bot->movespline->Initialized() || bot->movespline->Finalized())
        return false;
    uint32 const splineId = bot->movespline->GetId();
    if (splineId == waterMovementSplineId && target->GetGUID() == waterMovementTarget)
        return true;
    if (following && splineId != 0 && splineId == AI_VALUE(LastMovement&, "last movement").directFollowerSplineId)
        return true;
    auto const motion = bot->GetMotionMaster()->GetCurrentMovementGeneratorType();
    return motion == (following ? FOLLOW_MOTION_TYPE : CHASE_MOTION_TYPE) && sServerFacade.GetChaseTarget(bot) == target;
}

bool MovementAction::WaterMovementResult(bool moved, uint32 splineBefore, Unit* target, bool following)
{
    if (!moved || !bot->movespline->Initialized() || bot->movespline->Finalized())
        return false;
    uint32 const splineId = bot->movespline->GetId();
    if (splineId == splineBefore)
        return WaterMovementLive(target, following);
    waterMovementSplineId = splineId;
    waterMovementTarget = target ? target->GetGUID() : ObjectGuid();
    return true;
}

bool PlayerbotAI::PlayerDungeonSwimFollow(Unit* target)
{
    Map const* const map = bot->FindMap();
    Player* const player = target ? target->ToPlayer() : nullptr;
    return player && player != bot && map && map->IsDungeon() && !map->IsRaid() &&
        player->IsInWorld() && IsSafe(player) &&
        player->FindMap() == map && IsRealPlayer(player) && sServerFacade.IsFriendlyTo(bot, player) &&
        bot->IsAlive() && player->IsAlive() &&
        !bot->IsInCombat() && !IsStateActive(BotState::BOT_STATE_COMBAT) &&
        !bot->GetTransport() && !player->GetTransport() && !bot->GetVehicle() && !player->GetVehicle() &&
        !bot->IsBeingTeleported() && !player->IsBeingTeleported() &&
        !bot->IsFlying() && !player->IsFlying() && !bot->IsInFlight() && !player->IsInFlight() &&
        OwnerFollowRoleAllowed(TortoiseBots::run::RunRoleOf(bot));
}

std::optional<bool> MovementAction::PlayerSwimShortcut(Unit* target, WorldPosition const& start,
    std::vector<WorldPosition> const& path, char const* site, float stopYd)
{
    if (path.size() < 2 || !ai->PlayerDungeonSwimFollow(target) || !InSwimmableWater(bot, true) ||
        !ai->CanMove() || ai::ExitLatchBlocks(ai, bot) || SurfacingForBreath(ai))
        return std::nullopt;

    WorldPosition const goal(target);
    float const distance = start.distance(goal);
    float const cap = std::min(sPlayerbotAIConfig.reactDistance, kSwimMaxLineYd);
    if (distance <= stopYd || distance > cap ||
        start.distance(path.front()) + start.GetPathLength(path) <= kPlayerFollowSwimPathRatio * distance)
        return std::nullopt;

    bool const toShore = !InSwimmableWater(target, true);
    if (toShore)
    {
        float level = 0.0f, floor = 0.0f;
        bool hazard = false;
        if (distance > kUnderwaterShortcutMaxStraightYd || target->ToPlayer()->IsFalling() || InWaterForApproach(target) ||
            !BotLiquidRead(bot, level, floor, hazard) || hazard || !UnderwaterEdgeInBand(goal.z, level))
            return std::nullopt;
    }
    if (!SwimLegClear(start, goal, true, true, false, toShore) ||
        ai::PlayerDungeonShutDoorOnWay(ai, bot, {start, goal}, target))
        return std::nullopt;

    float const fraction = toShore ? 1.0f : SwimApproachFraction(distance, stopYd, cap);
    WorldPosition const end(start.GetMapId(), start.x + (goal.x - start.x) * fraction,
        start.y + (goal.y - start.y) * fraction, start.z + (goal.z - start.z) * fraction);
    if (start.distance(end) < sPlayerbotAIConfig.targetPosRecalcDistance)
        return std::nullopt;

    uint32 const before = bot->movespline->GetId();
    std::vector<WorldPosition> const leg{start, end};
    LeashSourceScope const leashScope(*this, StandLeashSource::Follow);
    bool const moved = MoveTo2(end, false, false, true, false, nullptr, site, &leg, false, false, nullptr, true, true);
    if (bot->movespline->GetId() == before || !WaterMovementResult(moved, before, target, true))
        return false;

    SetDuration(sPlayerbotAIConfig.reactDelay);
    ai::NoteFollowPlace(bot, target, end.x, end.y, end.z, "follow-swim");
    return true;
}

std::optional<bool> MovementAction::TrySwimApproach(Unit* target, float stopYd, char const* site, bool following,
    std::function<bool(WorldPosition const&)> const& clear, bool preferDirect)
{
    if (!ai->IsSafe(target) || target == bot || !bot->FindMap() || target->FindMap() != bot->FindMap() ||
        bot->GetTransport() || target->GetTransport() || bot->IsInFlight() || target->IsInFlight() ||
        bot->IsFlying() || target->IsFlying())
        return std::nullopt;
    if (!InWaterForApproach(bot) || !InWaterForApproach(target))
        return std::nullopt;

    Map const* const map = bot->GetMap();
    TerrainInfo const* const terrain = map->GetTerrain();
    WorldPosition const start(bot), goal(target);
    float const bodyHeight = bot->GetCollisionHeight();
    auto const waterAt = [&](float x, float y, float z) { return SwimApproachWaterAt(terrain, x, y, z, bodyHeight); };
    if (!terrain || !waterAt(start.getX(), start.getY(), start.getZ()) ||
        !waterAt(goal.getX(), goal.getY(), goal.getZ()))
        return std::nullopt;

    if (SurfacingForBreath(ai) || !ai->CanMove() || ai::ExitLatchBlocks(ai, bot))
        return false;
    if (WaterMovementLive(target, following))
        return true;

    if (!preferDirect)
    {
        auto const path = goal.getPathStepFrom(start, bot, true);
        bool const complete = WorldPosition::LastPathStepType() == kPathTypeNormal &&
            path.size() >= 2 && goal.isPathTo(path, 2.0f, 3.0f);
        if (following && !clear)
            if (auto const swim = PlayerSwimShortcut(target, start, path, site, stopYd))
                return *swim;
        if (complete)
            return std::nullopt;
    }

    float const distance = start.distance(goal);
    float const maxLeg = std::min(sPlayerbotAIConfig.reactDistance, kSwimMaxLineYd);
    auto const pointAt = [&](float fraction)
    {
        return WorldPosition(start.GetMapId(), start.getX() + (goal.getX() - start.getX()) * fraction,
            start.getY() + (goal.getY() - start.getY()) * fraction,
            start.getZ() + (goal.getZ() - start.getZ()) * fraction);
    };
    auto const seesTarget = [&](WorldPosition const& point)
    {
        return MapLineOfSight(map, point.getX(), point.getY(), point.getZ() + bodyHeight,
            goal.getX(), goal.getY(), goal.getZ() + target->GetCollisionHeight());
    };
    WorldPosition end = pointAt(SwimApproachFraction(distance, stopYd, maxLeg));
    if (!following && end.distance(goal) <= stopYd + 0.05f && !seesTarget(end))
        end = pointAt(SwimApproachFraction(distance, 0.0f, maxLeg));
    if (start.distance(end) < sPlayerbotAIConfig.targetPosRecalcDistance || (clear && !clear(end)) ||
        (!sServerFacade.IsFriendlyTo(bot, target) && !FightTetherAllowsPoint(ai, bot, end.getX(), end.getY(), end.getZ())))
        return false;

    return TrySwimLeg(end, site, true);
}

static bool SwimSightAtHeight(Player* bot, Map const* map, WorldPosition const& start, WorldPosition const& end,
    float height)
{
    float const startSightZ = start.getZ() + height;
    float const endSightZ = end.getZ() + height;
    return MapLineOfSight(map, start.getX(), start.getY(), startSightZ, end.getX(), end.getY(), endSightZ) &&
        map->isInLineOfSight(bot->GetPhaseShift(), start.x, start.y, startSightZ, end.x, end.y, endSightZ,
            LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing);
}

static bool SwimStepSightClear(Player* bot, WorldPosition const& spot, WorldPosition const& leader)
{
    Map const* const map = bot->GetMap();
    auto const sees = [&](WorldPosition const& to) {
        return SwimSightAtHeight(bot, map, spot, to, 0.5f) &&
            SwimSightAtHeight(bot, map, spot, to, bot->GetCollisionHeight());
    };
    return sees(WorldPosition(bot)) && sees(leader);
}

bool MovementAction::SwimLegClear(WorldPosition const& start, WorldPosition const& end, bool allowAboveSurface,
    bool playerSwim, bool fromShore, bool toShore, bool recorded, char const** refusal, bool joining)
{
    auto const refuse = [&](char const* reason)
    {
        if (refusal)
            *refusal = reason;
        return false;
    };
    Map* const map = bot->FindMap();
    TerrainInfo const* const terrain = map ? map->GetTerrain() : nullptr;
    float const lengthSq = start.sqDistance(end);
    if (!terrain || end.GetMapId() != bot->GetMapId() || !end.isValid() || lengthSq > kSwimMaxLineYd * kSwimMaxLineYd)
        return refuse("swim-leg-refused: length or map");

    bool const phased = playerSwim && TortoiseBots::aoe::PlayerLedDungeon(bot);
    float const bodyHeight = bot->GetCollisionHeight();
    auto const sees = [&](float height) { return SwimSightAtHeight(bot, map, start, end, height); };
    // At the surface a full-height ray can run into rock above the water.
    bool const trackSight = joining || (phased && recorded);
    if (lengthSq > 0.0f && (trackSight ? !sees(0.5f) && !sees(bodyHeight * 0.5f) && !sees(bodyHeight) :
        recorded ? !sees(0.5f) && !sees(bodyHeight) :
        !sees(0.5f) || (playerSwim && !sees(bodyHeight))))
        return refuse("swim-leg-refused: sight");
    auto const waterAt = [&](float x, float y, float z)
    {
        return SwimApproachWaterAt(terrain, x, y, z, bodyHeight, allowAboveSurface, playerSwim, phased ? bot : nullptr);
    };
    auto const shoreAt = [&](float x, float y, float z)
    {
        LiquidData liquid{};
        auto const status = phased ? map->GetLiquidStatus(bot->GetPhaseShift(), x, y, z + 0.5f, {}, &liquid) :
            TerrainLiquidStatus(terrain, x, y, z + 0.5f, &liquid);
        bool const hasLiquid = phased ? (status & kSwimLiquidStatus) != 0 : status != LIQUID_MAP_NO_WATER;
        if (hasLiquid &&
            (toShore || recorded ? !RunSwimWaterOfData(liquid) :
                (ClassicLiquidFlags(liquid.type_flags) & (kLiquidTypeMagma | kLiquidTypeSlime)) != 0))
            return ShoreSample::Refuse;
        return (recorded ? hasLiquid && z <= liquid.level : waterAt(x, y, z)) ? ShoreSample::Water : ShoreSample::Dry;
    };
    auto const liquidAt = [&](float x, float y, float z, uint32, uint32& flags)
    {
        flags = kLiquidTypeWater;
        return (recorded ? shoreAt(x, y, z) == ShoreSample::Water : waterAt(x, y, z)) ? kLiquidInWater : kLiquidNoWater;
    };
    toShore |= phased && recorded && shoreAt(end.x, end.y, end.z) == ShoreSample::Dry &&
        std::fabs(end.z - GroundCrossingFloor(bot, end.x, end.y, end.z)) <= 0.5f;
    bool const shoreEntry = fromShore && (!joining || end.z <= start.z);
    bool const wetLine = toShore ? ShoreSwimLine(end, start, shoreAt, kUnderwaterShortcutMaxStraightYd) :
        shoreEntry ? ShoreSwimLine(start, end, shoreAt, phased ? kSwimMaxLineYd : kShoreSwimMaxLineYd) :
        SwimLineInWater(start.getX(), start.getY(), start.getZ(), end.getX(), end.getY(), end.getZ(), liquidAt);
    if (!wetLine)
        return refuse("swim-leg-refused: liquid");
    if (RunLeadLineBlocked(ai, bot, recorded, start, end))
        return refuse("swim-leg-refused: hazard or enemy");
    return true;
}

static bool TrackedShoreLineClear(PlayerbotAI* ai, Player* bot, WorldPosition const& from, WorldPosition const& to)
{
    auto const sees = [&](float h)
    {
        return bot->GetMap()->isInLineOfSight(bot->GetPhaseShift(), from.x, from.y, from.z + h, to.x, to.y, to.z + h,
            LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing);
    };
    return sees(0.5f) && sees(bot->GetCollisionHeight()) && !RunLeadLineBlocked(ai, bot, false, from, to);
}

bool MovementAction::TryPlayerSwimEntry(Unit* target, std::size_t firstWaypoint)
{
    if (!ai->PlayerDungeonSwimFollow(target) || SurfacingForBreath(ai) || !bot->movespline->Finalized() ||
        bot->IsFalling() || ai->IsJumping() || ai->HasStrategy("stay", ai->GetState()))
        return false;
    auto& movement = AI_VALUE(LastMovement&, "last movement");
    WorldPosition const start(bot), goal(target);
    float level, floor, targetLevel, targetFloor;
    bool hazard;
    bool const playerLedDungeon = TortoiseBots::aoe::PlayerLedDungeon(bot);
    auto* const trail = ai->GetPlayerSwimTrail(target);
    bool const wetTarget = !playerLedDungeon || PlayerSwimInLiquid(target);
    bool const wading = BotLiquidRead(bot, level, floor, hazard, playerLedDungeon) &&
        (!playerLedDungeon || !trail || start.z <= level || hazard);
    float const height = bot->GetCollisionHeight();
    if (!GroundFollowOnFoot(bot, wading) || (wading ? hazard || BotSwimPolicy::IsDeep(level, floor, height) ||
        std::fabs(start.z - floor) > 0.5f : InSwimmableWater(bot, true)) ||
        (playerLedDungeon ? !trail && !wetTarget :
            !InWaterForApproach(target) && !InSwimmableWater(target)))
        return false;
    bool const targetLiquid = BotLiquidRead(target->ToPlayer(), targetLevel, targetFloor, hazard, playerLedDungeon);
    if ((targetLiquid ? hazard : !playerLedDungeon) ||
        (playerLedDungeon &&
            (!targetLiquid || !BotSwimPolicy::IsDeep(targetLevel, targetFloor, target->GetCollisionHeight())) &&
            start.distance(goal) <= ai->GetRange("follow") + bot->GetCombatReach() + target->GetCombatReach() &&
            bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS)))
    {
        if (trail && !targetLiquid)
            trail->ResetProgress();
        return false;
    }
    char const* refusal = "swim-entry-refused: no safe water in range";
    WorldPosition refusalPoint = goal;
    auto const* refusedSample = trail && firstWaypoint > trail->Begin() && firstWaypoint <= trail->end ?
        &trail->At(firstWaypoint - 1) : nullptr;
    bool const hasDryWaypoint = trail && trail->swimWaypoint && !trail->At(*trail->swimWaypoint).wet;
    auto const firstJoin = hasDryWaypoint ? *trail->swimWaypoint : 0;
    auto const launch = [&](std::vector<WorldPosition> const& leg, bool dive, bool trackedWalk = false, bool mixed = false)
    {
        auto const& end = leg.back();
        char const* blocked = WalkCloudLandingRefused(ai, bot, end.getVector3()) ? "follow-mixed-track refused: hazard" :
            ai::PlayerDungeonShutDoorOnWay(ai, bot, leg, target) ? "follow-mixed-track refused: door" :
            ai::PathCrossesExit(bot, start.toPointsArray(leg)) ? "follow-mixed-track refused: exit" : nullptr;
        if (blocked)
        {
            refusal = mixed ? blocked : "swim-entry-refused: hazard, door or exit";
            return false;
        }
        if (playerLedDungeon)
        {
            PackHoldResult pack;
            TravelPath(leg).ClipBeforePack(ai, bot, false, pack, true);
            if (pack.hold)
            {
                refusal = mixed ? "follow-mixed-track refused: idle pack" : "swim-entry-refused: hazard, door or exit";
                return false;
            }
        }
        LeashSourceScope const leashScope(*this, StandLeashSource::Follow);
        uint32 const before = bot->movespline->GetId();
        refusal = mixed ? "follow-mixed-track refused: movement" : "swim-entry-refused: movement";
        bool const moved = WaterMovementResult(MoveTo2(end, false, false, true, false, nullptr, "move_follow", &leg,
            false, false, target, true, dive, false, trackedWalk), before, target, true);
        if (moved && dive && !wading)
            movement.gapDropSpline = bot->movespline->GetId();
        if (moved && dive && hasDryWaypoint)
        {
            auto nextWet = *trail->swimWaypoint + 1;
            while (nextWet < trail->end && !trail->At(nextWet).wet)
                ++nextWet;
            if (nextWet < trail->end)
            {
                trail->swimWaypoint = nextWet;
                trail->swimJoin.reset();
                trail->swimOnTrail = false;
            }
        }
        return moved;
    };
    auto const enter = [&](WorldPosition const& aim, bool exact, bool joining = false)
    {
        std::vector<WorldPosition> leg{start};
        float const distance = std::sqrt(start.sqDistance2d(aim));
        if (exact && (distance > 6.0f || start.z - aim.z > kPlayerSwimDryEntryDropYd))
            return false;
        bool dive = false;
        for (float step = exact ? 0.0f : wading ? 1.0f : 2.0f; step <= 6.0f; step += exact ? 7.0f : 1.0f)
        {
            WorldPosition end = exact ? aim : start + (aim - start) * SwimApproachFraction(distance, 0.0f, step - 0.01f);
            float const ground = leg.size() == 1 ? floor : leg.back().z;
            LiquidData water{};
            auto const status = bot->GetMap()->GetLiquidStatus(bot->GetPhaseShift(), end.x, end.y,
                wading ? ground : start.z, {}, &water);
            bool const deep = BotSwimPolicy::IsDeep(water.level, water.depth_level, height);
            if (joining && !deep)
                return false;
            bool const hasLiquid = playerLedDungeon ? (status & kSwimLiquidStatus) != 0 : status != LIQUID_MAP_NO_WATER;
            if (!hasLiquid || !RunSwimWaterOfData(water) || !PlayerSwimEntryAllowed(
                start.sqDistance2d(end), deep ? start.z : ground, water.level, water.depth_level,
                height, ClassicLiquidFlags(water.type_flags), true, wading))
            {
                if (wading)
                    return false;
                continue;
            }
            end.z = !deep ? water.depth_level : wading && !joining ? std::min(start.z, water.level) :
                std::clamp(exact ? aim.z : water.level,
                    std::max(start.z - kPlayerSwimDryEntryDropYd, water.depth_level), water.level);
            if (deep)
            {
                refusal = "swim-entry-refused: line";
                if (SwimLegClear(start, end, false, true, true, false, false, nullptr, joining))
                    leg = {start, end};
                else
                {
                    WorldPosition const up(start.GetMapId(), start.x, start.y, start.z + 1.6f);
                    WorldPosition const across(start.GetMapId(), end.x, end.y, up.z);
                    if (wading || !TrackedShoreLineClear(ai, bot, start, up) ||
                        !TrackedShoreLineClear(ai, bot, up, across) || !TrackedShoreLineClear(ai, bot, across, end))
                        continue;
                    leg = {start, up, across, end};
                }
                dive = true;
                break;
            }
            if (!wading)
                continue;
            if (start.getPathLength(leg) + leg.back().distance(end) > 6.0f ||
                !TrackedShoreLineClear(ai, bot, leg.back(), end))
                break;
            leg.push_back(end);
            if (step - 0.01f >= distance)
                break;
        }
        return leg.size() >= 2 && launch(leg, dive);
    };
    auto const join = [&](bool exact, float radius = 0.0f)
    {
        unsigned probes = 0;
        std::size_t index = 0;
        auto const* point = trail ? trail->Waypoint({start.x, start.y, start.z}, 0.0f, [&](auto const& p) {
            return &p != refusedSample && p.wet && trail->reached != p.ms && (exact || probes++ < 4) &&
                enter(WorldPosition(start.GetMapId(), p.x, p.y, p.z), exact, radius > 0);
        }, nullptr, &index, radius, firstJoin) : nullptr;
        if (point && radius)
        {
            trail->swimWaypoint = index;
            trail->swimJoin.reset();
            trail->swimOnTrail = false;
        }
        return point != nullptr;
    };
    auto const walkRoute = [&](std::vector<WorldPosition> route, bool complete)
    {
        route.front() = start;
        if (complete && !GroundWalkSupported(bot, nullptr, 1, route.size(),
                [&](int32 i) { return route[i].getVector3(); }, {}, GroundPathProof::Complete))
            return false;
        bool wades = wading;
        auto const blocked = [&](auto const& a, auto const& b) { return !TrackedShoreLineClear(ai, bot, a, b); };
        auto const unsafe = [&](float x, float y, float z) {
            float const ground = complete ? z : bot->GetMap()->GetHeight(bot->GetPhaseShift(), x, y, z + 0.5f, true, 2.0f);
            if (ground <= INVALID_HEIGHT || std::fabs(z - ground) > 0.5f)
                return true;
            LiquidData water{};
            auto const status = bot->GetMap()->GetLiquidStatus(bot->GetPhaseShift(), x, y, std::min(z, ground), {}, &water);
            if (status == LIQUID_MAP_NO_WATER || std::min(z, ground) > water.level)
                return false;
            wades = true;
            return !RunSwimWaterOfData(water) || !SwimSampleInWater(kLiquidInWater, ClassicLiquidFlags(water.type_flags)) ||
                BotSwimPolicy::IsDeep(water.level, water.depth_level, height);
        };
        return std::adjacent_find(route.begin(), route.end(), blocked) == route.end() &&
            !TortoiseBots::run::liquid::PathRefused(route, route.size(), unsafe) && (complete || wades) &&
            launch(route, false, true);
    };
    auto const walk = [&](WorldPosition const& end, char const* reason = "follow-mixed-track")
    {
        auto route = end.getPathStepFrom(start, bot, true);
        bool const walked = (WorldPosition::LastPathStepType() == kPathTypeNormal && route.size() >= 2 &&
            route.front().distance(start) <= 0.5f && route.back().distance(end) <= 0.5f &&
            walkRoute(std::move(route), true)) || walkRoute({start, end}, false);
        if (walked)
            ai::NoteFollowPlace(bot, target, end.x, end.y, end.z, reason);
        return walked;
    };
    auto const tryEntry = [&]
    {
        return wetTarget && (playerLedDungeon ?
            (join(true, kPlayerSwimJoinYd) || (!wading && join(true)) || join(false) ||
                (!wading && enter(goal, true)) || enter(goal, false)) :
            ((!wading && (join(true) || enter(goal, true))) || join(false) || enter(goal, false)));
    };
    bool entriesLeft = false;
    auto const laterEntry = [&](bool onTrack, bool onlyIfPassed = false)
    {
        if (!wetTarget || trail->breathReturn || trail->swimJoin)
            return false;
        auto firstWet = trail->Begin();
        for (; firstWet < trail->end; ++firstWet)
            if (auto const& p = trail->At(firstWet); p.wet && trail->NotBehind(p.ms) && trail->reached != p.ms)
                break;
        if (firstWet == trail->end)
            return false;
        float const firstGap = std::sqrt(SwimTrailDistanceSq({start.x, start.y, start.z}, trail->At(firstWet)));
        for (auto i = trail->end; i > firstWet + 1; --i)
        {
            auto const& p = trail->At(i - 1);
            WorldPosition const end(start.GetMapId(), p.x, p.y, p.z);
            float const gap = start.sqDistance(end);
            if (&p != refusedSample && trail->NotBehind(p.ms) && trail->reached != p.ms &&
                gap > kTrailArriveYd * kTrailArriveYd && gap <= 8.0f * 8.0f &&
                (!onlyIfPassed || std::sqrt(gap) + 3.0f < firstGap) &&
                (walk(end) || (!onTrack && p.wet && enter(end, true, true))))
            {
                trail->swimWaypoint = i - 1;
                trail->swimOnTrail = false;
                return true;
            }
        }
        return false;
    };
    auto const mixedTrack = [&]
    {
        if (!trail->Last() || !ai->CanMove() || ai::ExitLatchBlocks(ai, bot) || ai->HasStrategy("guard", ai->GetState()) ||
            ai::StandLeashHoldsMember(ai, bot) || ai->LiquidEscapeRunning())
            return tryEntry();
        constexpr float arrivalSq = kTrailArriveYd * kTrailArriveYd;
        if (trail->HasPendingWet())
        {
            if (!wading)
                trail->AdvanceReached({start.x, start.y, start.z}, arrivalSq, *trail->lastWet + 1);
            if (!wetTarget && walk(goal, "follow"))
                return true;
        }
        uint32 const now = WorldTimer::getMSTime();
        auto const first = trail->Begin();
        struct TrackPoint : WorldPosition
        {
            TrackPoint(WorldPosition const& p, bool isWet, uint32 time) : WorldPosition(p), wet(isWet), ms(time) {}
            bool wet;
            uint32 ms;
        };
        std::vector<TrackPoint> candidates;
        auto const offer = [&](auto const& p, bool wet) {
            if (trail->NotBehind(p.ms))
                candidates.emplace_back(WorldPosition(start.GetMapId(), p.x, p.y, p.z), wet, p.ms);
        };
        if (auto const* owner = FollowWalkTrail(ai, bot, target->ToPlayer()))
            for (auto const& p : owner->steps)
                if (!p.jump && now - p.ms <= kTrailKeepMs && int32(p.ms - trail->At(first).ms) < 0)
                    offer(p, false);
        for (auto i = first; i < trail->end; ++i)
            if (&trail->At(i) != refusedSample)
                offer(trail->At(i), trail->At(i).wet);
        auto const nearer = [&](auto const& a, auto const& b) { return start.sqDistance(a) < start.sqDistance(b); };
        auto const nearest = std::min_element(candidates.rbegin(), candidates.rend(), nearer);
        Map* const map = bot->GetMap();
        auto const& phase = bot->GetPhaseShift();
        bool onTrack = nearest != candidates.rend() && start.sqDistance(*nearest) <= arrivalSq;
        if (!onTrack && nearest != candidates.rend() && nearest.base() != candidates.end())
        {
            auto const& next = *nearest.base();
            LiquidData liquid{};
            onTrack = SwimTrailContains(start.sqDistance(*nearest), start.sqDistance(next), nearest->sqDistance(next),
                arrivalSq) && (map->GetLiquidStatus(phase, start.x, start.y, start.z, {}, &liquid) & kSwimLiquidStatus);
        }
        bool const entryAhead = onTrack && nearest->wet && !wading && trail->reached != nearest->ms;
        if (onTrack && !entryAhead)
            trail->reached = nearest->ms;
        onTrack |= nearest != candidates.rend() && trail->reached == nearest->ms && start.sqDistance(*nearest) <= 9.0f;
        if (laterEntry(onTrack, true))
            return true;
        entriesLeft = onTrack && !trail->breathReturn && !trail->swimJoin;
        if (!entriesLeft)
        {
            if (tryEntry())
                return true;
            if (!trail->reached)
                std::stable_sort(candidates.begin(), candidates.end(), [&](auto const& a, auto const& b) {
                    return start.sqDistance(a) <= 9.0f && start.sqDistance(b) <= 9.0f ?
                        int32(a.ms - b.ms) > 0 : nearer(a, b);
                });
            return std::any_of(candidates.begin(), candidates.end(), [&](auto const& p) {
                return trail->reached != p.ms && walk(p);
            });
        }
        refusalPoint = *nearest;
        refusal = "follow-mixed-track refused: no later point in range";
        WorldPosition const& anchor = entryAhead ? start : *nearest;
        for (auto point = nearest.base() - (entryAhead ? 1 : 0); point != candidates.end(); ++point)
        {
            WorldPosition const& end = *point;
            if (start.distance(end) > std::min(sPlayerbotAIConfig.reactDistance, kSwimMaxLineYd))
                continue;
            refusalPoint = end;
            refusal = "follow-mixed-track refused: sight";
            if (!map->isInLineOfSight(phase, start.x, start.y, start.z + 0.5f, end.x, end.y, end.z + 0.5f,
                    LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing))
            {
                ai::NoteFollowPlace(bot, target, end.x, end.y, end.z, refusal);
                continue;
            }
            bool deep = false;
            // The bot can stand higher than the recorded line on the walking mesh.
            float const lengthSq = anchor.sqDistance2d(end);
            float const fraction = lengthSq == 0.0f ? 0.0f : std::clamp(
                (start.sqDistance2d(anchor) + lengthSq - start.sqDistance2d(end)) / (2.0f * lengthSq), 0.0f, 1.0f);
            float const trackZ = anchor.z + (end.z - anchor.z) * fraction;
            refusal = "follow-mixed-track refused: liquid";
            auto const unsafe = [&](float x, float y, float z)
            {
                LiquidData water{};
                auto const status = map->GetLiquidStatus(bot->GetPhaseShift(), x, y, z, {}, &water);
                deep |= (status & kSwimLiquidStatus) && BotSwimPolicy::IsDeep(water.level, water.depth_level, height);
                if (!(status & kSwimLiquidStatus) && map->GetHeight(phase, x, y, z + 0.5f, true, 2.5f) <= INVALID_HEIGHT)
                {
                    refusal = "follow-mixed-track refused: floor";
                    return true;
                }
                return (status & kSwimLiquidStatus) && !RunSwimWaterOfData(water);
            };
            if (TortoiseBots::run::liquid::SegmentRefused(start.x, start.y, trackZ, end.x, end.y, end.z, unsafe))
                return false;
            // Never a walk over deep water: only a piece that ends where the player swam is swum.
            if (deep && !point->wet)
            {
                refusal = "follow-mixed-track refused: deep water beside the track";
                return false;
            }
            bool const swim = deep;
            refusal = "follow-mixed-track refused: hazard";
            if (RunLeadLineBlocked(ai, bot, false, start, end) || !launch({start, end}, swim, !swim, true))
                return false;
            ai::NoteFollowPlace(bot, target, end.x, end.y, end.z, "follow-mixed-track");
            return true;
        }
        return false;
    };
    bool entered = playerLedDungeon && trail ? mixedTrack() : tryEntry();
    if (!entered && entriesLeft)
    {
        // The recorded way is refused here: the older ways into the water still count, and the note names the recorded point.
        auto const why = refusal;
        entered = tryEntry();
        if (!entered)
            entered = laterEntry(true);
        refusal = why;
    }
    if (!entered)
    {
        ai::NoteFollowPlace(bot, target, refusalPoint.x, refusalPoint.y, refusalPoint.z, refusal);
        return false;
    }
    movement.directFollowerSplineId = bot->movespline->GetId();
    if (trail)
    {
        trail->swimSpline = movement.directFollowerSplineId;
        trail->directSwimStart.reset();
        if (playerLedDungeon)
            trail->failedSince.reset();
    }
    SetDuration(sPlayerbotAIConfig.reactDelay);
    return true;
}

bool MovementAction::LaunchTrackedShore(Player* guide, TrackedShoreExit const& track, char const*& why)
{
    Map* const map = bot->GetMap();
    uint32 const mapId = bot->GetMapId();
    WorldPosition const start(bot);
    auto const& wet = *track.lastWet;
    auto const& dry = *track.firstDry;
    LiquidData water{};
    float level = 0.0f, floor = 0.0f;
    bool hazard = false;
    why = "shore refused: no water or no ground";
    if (!map->GetTerrain() || (BotLiquidRead(bot, level, floor, hazard) && hazard) ||
        map->GetLiquidStatus(bot->GetPhaseShift(), wet.x, wet.y, wet.z, {}, &water) == LIQUID_MAP_NO_WATER ||
        !RunSwimWaterOfData(water) || !SameLevelFloorHeight(map, dry.x, dry.y, dry.z, floor, 1.0f))
        return false;

    why = "shore refused: the shore is under water";
    WorldPosition const edge(mapId, dry.x, dry.y, floor);
    LiquidData landing{};
    if (map->GetLiquidStatus(bot->GetPhaseShift(), edge.x, edge.y, edge.z, {}, &landing) != LIQUID_MAP_NO_WATER &&
        landing.level > edge.z)
        return false;
    WorldPosition const surface(mapId, wet.x, wet.y, BotSwimPolicy::SurfaceTargetZ(true, water.level, start.z));
    std::vector<WorldPosition> route{start};
    if (wet.z >= start.z && start.distance(WorldPosition(mapId, wet.x, wet.y, wet.z)) > 0.05f)
        route.emplace_back(mapId, wet.x, wet.y, wet.z);
    if (route.back().distance(surface) > 0.05f)
        route.push_back(surface);
    if (track.overWater && track.overWater->z >= surface.z)
        route.emplace_back(mapId, track.overWater->x, track.overWater->y, track.overWater->z);
    route.push_back(edge);
    if (auto const* trail = TortoiseBots::aoe::PlayerLedDungeon(bot) ? ai->GetPlayerSwimTrail(guide, true) : nullptr;
        trail && trail->directSwimStart && bot->movespline->Finalized() && trail->swimSpline == bot->movespline->GetId() &&
        SwimLegClear(start, edge, true, true, false, true) && !ai::PlayerDungeonShutDoorOnWay(ai, bot, {start, edge}, guide))
    {
        TravelPath direct(std::vector<WorldPosition>{start, edge});
        std::vector<ai::StandPullIdlePack> packs;
        ai::CollisionIdlePacksRead(ai, bot, packs);
        Movement::PointsArray recordedWay;
        for (auto const& p : route)
            recordedWay.push_back(p.getVector3());
        // The recorded way only wins over a line past a sleeping pack when it stays clear of the pack itself.
        if (WorldPosition hazardAt; !RouteEntersLiquidHazard(bot, start, direct, hazardAt, true, hazard) &&
            (!FollowWalkWakesIdlePack(bot, Movement::PointsArray{start.getVector3(), edge.getVector3()}, packs) ||
                FollowWalkWakesIdlePack(bot, recordedWay, packs)))
            route = {start, edge};
    }

    why = "shore refused: long or a shut door";
    if (start.GetPathLength(route) > 70.0f || ai::PlayerDungeonShutDoorOnWay(ai, bot, route, guide))
        return false;
    static char const* const legs[] = {"shore refused: no line on leg 1", "shore refused: no line on leg 2",
        "shore refused: no line on leg 3", "shore refused: no line on leg 4"};
    for (std::size_t i = 1; i < route.size(); ++i)
    {
        why = legs[std::min<std::size_t>(i, 4) - 1];
        if (!TrackedShoreLineClear(ai, bot, route[i - 1], route[i]))
            return false;
    }
    TravelPath line;
    line.addPath(route);
    why = "shore refused: a hazard";
    WorldPosition hazardAt;
    if (RouteEntersLiquidHazard(bot, start, line, hazardAt, true, hazard))
        return false;

    why = "shore refused: the walk did not start";
    uint32 const before = bot->movespline->GetId();
    trackedShoreDispatch = true;
    bool const moved = MoveTo2(edge, false, false, true, false, nullptr, "move_follow", &route,
        false, false, nullptr, true, true);
    trackedShoreDispatch = false;
    if (!moved || bot->movespline->Finalized() || bot->movespline->GetId() == before)
        return false;
    why = nullptr;
    ai::NoteFollowPlace(bot, guide, edge.x, edge.y, edge.z, "follow tracked shore");
    return true;
}

bool MovementAction::LaunchTrackedDive(Player* guide, TrackedShoreEntry const& track, bool early, bool& approaching,
    char const*& why)
{
    Map* const map = bot->GetMap();
    TerrainInfo const* const terrain = map->GetTerrain();
    uint32 const mapId = bot->GetMapId();
    WorldPosition const start(bot), goal(guide);
    auto const& dry = *track.lastDry;
    auto const& wet = *track.firstWet;
    float const height = bot->GetCollisionHeight();
    float const straight = start.distance(goal);
    why = "dive refused: different area";
    if (!bot->InSamePhase(guide) || bot->GetAreaId() != guide->GetAreaId())
        return false;
    why = "dive refused: far";
    if (straight > std::min(sPlayerbotAIConfig.reactDistance, kSwimMaxLineYd))
        return false;

    float floor = 0.0f;
    why = "dive refused: no dry edge";
    if (!terrain || !SameLevelFloorHeight(map, dry.x, dry.y, dry.z, floor, 1.0f))
        return false;
    WorldPosition const edge(mapId, dry.x, dry.y, floor);
    LiquidData water{}, atGoal{};
    why = "dive refused: no water";
    if (map->GetLiquidStatus(bot->GetPhaseShift(), wet.x, wet.y, wet.z, {}, &water) == LIQUID_MAP_NO_WATER ||
        map->GetLiquidStatus(bot->GetPhaseShift(), goal.x, goal.y, goal.z, {}, &atGoal) == LIQUID_MAP_NO_WATER ||
        goal.z > atGoal.level)
        return false;
    why = "dive refused: liquid hazard";
    if (!RunSwimWaterOfData(water) || !RunSwimWaterOfData(atGoal))
        return false;
    why = "dive refused: shallow water";
    if (!BotSwimPolicy::IsDeep(water.level, water.depth_level, height) ||
        !BotSwimPolicy::IsDeep(atGoal.level, atGoal.depth_level, height))
        return false;
    why = "dive refused: unsafe drop";
    if (!TrackedShoreEntry::SafeDrop(edge.z, water.level))
        return false;
    LiquidData atEdge{};
    why = "dive refused: edge under water";
    if (map->GetLiquidStatus(bot->GetPhaseShift(), edge.x, edge.y, edge.z, {}, &atEdge) != LIQUID_MAP_NO_WATER &&
        atEdge.level > edge.z)
        return false;

    if (!early)
    {
        auto const usual = goal.getPathStepFrom(start, bot, true);
        why = "dive refused: ordinary route is short";
        if (WorldPosition::LastPathStepType() == kPathTypeNormal && usual.size() >= 2 &&
            goal.isPathTo(usual, 2.0f, 3.0f) &&
            start.distance(usual.front()) + start.GetPathLength(usual) <= kPlayerFollowSwimPathRatio * straight)
            return false;
    }

    float const distanceToEdge = start.distance(edge);
    bool const clearLandLine = distanceToEdge <= 0.05f || TrackedShoreLineClear(ai, bot, start, edge);
    approaching = !clearLandLine || (early && !track.PastEdge({goal.x, goal.y, goal.z}));
    why = nullptr;
    if (approaching && clearLandLine && distanceToEdge <= 0.5f)
        return false;
    std::vector<WorldPosition> route{start};
    if (!clearLandLine || distanceToEdge > 0.5f)
    {
        auto const walk = edge.getPathStepFrom(start, bot, true);
        why = "dive refused: no walk to the edge";
        if (WorldPosition::LastPathStepType() != kPathTypeNormal || walk.size() < 2 || !edge.isPathTo(walk, 1.0f, 1.0f))
            return false;
        for (WorldPosition const& point : walk)
            if (route.back().distance(point) > 0.05f)
                route.push_back(point);
    }
    if (route.back().distance(edge) > 0.05f)
        route.push_back(edge);
    why = "dive refused: long walk to the edge";
    if (approaching && !TrackedShoreEntry::WalkLengthAllowed(start.GetPathLength(route)))
        return false;
    TravelPath land;
    land.addPath(route);
    WorldPosition hazardAt;
    bool slime = false;
    why = "dive refused: liquid hazard on the walk";
    if (RouteEntersLiquidHazard(bot, start, land, hazardAt, true, slime))
        return false;
    auto const landPoints = start.toPointsArray(route);
    why = "dive refused: idle pack";
    if (ai::HealSightWalkWakes(ai, bot, edge, &landPoints))
        return false;

    WorldPosition const surface(mapId, wet.x, wet.y, BotSwimPolicy::SwimZ(water.level, height));
    std::size_t const entry = route.size();
    if (!approaching)
    {
        route.push_back(surface);
        if (surface.distance(goal) > 0.05f)
            route.push_back(goal);
    }
    why = "dive refused: long route";
    if (start.GetPathLength(route) > 70.0f)
        return false;
    why = "dive refused: shut door";
    if (ai::PlayerDungeonShutDoorOnWay(ai, bot, route, guide))
        return false;
    if (!approaching)
    {
        why = "dive refused: blocked walk or entry";
        for (std::size_t i = 1; i <= entry; ++i)
            if (route[i - 1].distance(route[i]) > 0.05f && !TrackedShoreLineClear(ai, bot, route[i - 1], route[i]))
                return false;
        why = "dive refused: unsafe water entry";
        if (!ShoreSwimLine(edge, surface, [&](float x, float y, float z)
        {
            LiquidData liquid{};
            if (TerrainLiquidStatus(terrain, x, y, z, &liquid) == LIQUID_MAP_NO_WATER || z > liquid.level)
                return ShoreSample::Dry;
            if (!RunSwimWaterOfData(liquid))
                return ShoreSample::Refuse;
            return BotSwimPolicy::IsDeep(liquid.level, liquid.depth_level, height) ? ShoreSample::Water : ShoreSample::Dry;
        }))
            return false;
        why = "dive refused: blocked swim";
        if (!SwimLegClear(surface, goal, false, true))
            return false;
    }
    why = "dive refused: the move did not start";
    uint32 const before = bot->movespline->GetId();
    LeashSourceScope const leashScope(*this, StandLeashSource::Follow);
    trackedShoreDispatch = true;
    bool const moved = MoveTo2(approaching ? edge : goal, false, false, true, false, nullptr, "move_follow", &route,
        false, false, nullptr, true, !approaching);
    trackedShoreDispatch = false;
    if (!moved || bot->movespline->Finalized() || bot->movespline->GetId() == before)
        return false;
    why = nullptr;
    if (approaching)
    {
        ai::NoteFollowPlace(bot, guide, edge.x, edge.y, edge.z, "walk to dive edge");
        return true;
    }
    // The drop was checked above and ends in deep water: the walkway guard must not brake it at the edge.
    AI_VALUE(LastMovement&, "last movement").gapDropSpline = bot->movespline->GetId();
    ai::NoteFollowPlace(bot, guide, edge.x, edge.y, edge.z, "follow tracked dive");
    return true;
}

std::optional<bool> MovementAction::TrySwimLeg(WorldPosition const& end, char const* site, bool allowAboveSurface,
    bool playerSwim, bool fromShore, bool recorded, bool joining)
{
    if (!recorded && !fromShore && !(playerSwim ? InSwimmableWater(bot, allowAboveSurface) ||
        (TortoiseBots::aoe::PlayerLedDungeon(bot) && PlayerSwimInLiquid(bot)) : InWaterForApproach(bot)))
        return std::nullopt;
    if (SurfacingForBreath(ai) || !ai->CanMove() || ai::ExitLatchBlocks(ai, bot))
        return false;

    WorldPosition const start(bot);
    if (start.distance(end) < sPlayerbotAIConfig.targetPosRecalcDistance)
        return false;
    if (!SwimLegClear(start, end, allowAboveSurface, playerSwim, fromShore, false, recorded, nullptr, joining))
        return std::nullopt;

    std::vector<WorldPosition> const leg{start, end};
    bool const moved = MoveTo2(end, false, false, true, false, nullptr, site, &leg, false, false, nullptr, true, true);
    SetDuration(sPlayerbotAIConfig.reactDelay);
    return moved;
}

bool MovementAction::SwimStalledRunFollow(Unit* target, bool probeOnly)
{
    Map* const map = bot->FindMap();
    if (!target || target == bot || !map || !map->IsNonRaidDungeon() || map != target->FindMap() ||
        target->IsUnderWater() || !target->IsAlive() || !bot->IsAlive())
        return false;
    ai::RunSwimFollowWatch* watch = nullptr;
    auto const* trail = TortoiseBots::run::BotRunStalledSwimTrail(bot, target, watch);
    if (!watch)
        return false;
    bool const live = watch->spline == bot->movespline->GetId() && !bot->movespline->Finalized();
    bool const fighting = !trail || bot->IsInCombat() || target->IsInCombat() ||
        ai->IsStateActive(BotState::BOT_STATE_COMBAT);
    if (live)
    {
        if (fighting && !probeOnly)
            ai->StopMoving();
        return !fighting;
    }

    uint32 const now = GameTime::GetGameTimeMS();
    if (!watch->Ready(now, fighting) || !ai::RunSwimTrailFresh(*trail, now) || !ai::InSwimmableWater(bot, true) ||
        (!watch->surfaced && !bot->IsInWater() && !bot->IsUnderWater()) ||
        ai->HasStrategy("stay", ai->GetState()) || ai::ExitLatchBlocks(ai, bot) || !ai->CanMove() ||
        ai->IsJumping() || SurfacingForBreath(ai) || ai::StandLeashHoldsMember(ai, bot))
        return false;
    if (probeOnly)
        return true;

    watch->lastAttempt = now;
    if (!watch->firstAttempt)
        watch->firstAttempt = now;
    WorldPosition const start(bot);
    auto const points = ai::RunSwimFollowRoute(*trail, now, {start.x, start.y, start.z},
        [&](ai::FollowTrailPoint const& point)
        {
            WorldPosition const join(start.GetMapId(), point.x, point.y, point.z);
            return SwimLegClear(start, join, true, true, false, join.z > start.z);
        });
    std::vector<WorldPosition> route{start};
    bool const surface = points.empty();
    if (surface)
    {
        float level = 0.0f, floor = 0.0f;
        bool hazard = false;
        if (watch->surfaced || !ai::BotLiquidRead(bot, level, floor, hazard) || hazard || start.z >= level)
            return false;
        WorldPosition const rise(start.GetMapId(), start.x, start.y, level);
        if (!SwimLegClear(start, rise, true, true, false, true))
            return false;
        route.push_back(rise);
    }
    else
        for (auto const& point : points)
        {
            WorldPosition const next(start.GetMapId(), point.x, point.y, point.z);
            if (route.back().distance(next) > 0.05f)
            {
                if (route.size() > 1 && !TrackedShoreLineClear(ai, bot, route.back(), next))
                    return false;
                route.push_back(next);
            }
        }

    float const length = start.GetPathLength(route);
    if (route.size() < 2 || length + watch->usedYd > ai::kRunSwimFollowYd ||
        ai::RunFollowTrailCrossesShutDoor(bot, route))
        return false;
    TravelPath swimPath;
    swimPath.addPath(route);
    PackHoldResult pack;
    swimPath.ClipBeforePack(ai, bot, false, pack, true);
    if (pack.hold)
        return false;
    WorldPosition const& end = route.back();
    uint32 const before = bot->movespline->GetId();
    LeashSourceScope const leashScope(*this, StandLeashSource::Follow);
    bool const moved = MoveTo2(end, false, false, true, false, nullptr, "move_follow",
        &route, false, false, nullptr, true, true, false, true);
    if (bot->movespline->GetId() == before || !WaterMovementResult(moved, before, target, true))
        return false;

    watch->spline = bot->movespline->GetId();
    watch->usedYd += length;
    watch->surfaced = surface;
    watch->replayed = !surface;
    ai::NoteFollowPlace(bot, target, end.x, end.y, end.z, "follow-run-swim-track");
    return true;
}

// Where the core's follow generator paths to (FollowMovementGenerator::Update): the member's current bearing when it already stands
// within the requested angle's tolerance, else the nearer bound, at the target's near point (both combat reaches + `distance`). The
// leash's idle-pack gate asks the route to THIS point: a follow's destination is a formation slot, not the target's own position.
static void StandLeashFollowDestination(WorldObject* target, Player* bot, float distance, float angle, float& x, float& y, float& z)
{
    ChaseAngle const chaseAngle(angle);
    float const curAngle = target->GetRelativeAngle(bot);
    float tAngle = curAngle;
    if (!chaseAngle.IsAngleOkay(curAngle))
    {
        float const diffUpper = Position::NormalizeOrientation(curAngle - chaseAngle.UpperBound());
        float const diffLower = Position::NormalizeOrientation(chaseAngle.LowerBound() - curAngle);
        tAngle = diffUpper < diffLower ? chaseAngle.UpperBound() : chaseAngle.LowerBound();
    }
    target->GetNearPoint(bot, x, y, z, distance, target->ToAbsoluteAngle(tAngle));
}

bool MovementAction::CorrectRunFollowGoal(Unit* target, float& x, float& y, float& z) const
{
    if (!target || target == bot || !std::isfinite(z) || ai::PreserveGroundedFollowHeight(target->GetPositionZ(), z) == z ||
        !target->IsInWorld() || !target->IsPlayer() || target->IsFalling() || !ai::GroundFollowOnFoot(target->ToPlayer()) ||
        bot->IsFalling() || !ai::GroundFollowOnFoot(bot) ||
        bot->GetMap() != target->FindMap() || !bot->GetMap()->IsNonRaidDungeon() ||
        target->GetGUID() != TortoiseBots::BotCommands::BotLedRunLead(bot) || !TortoiseBots::run::BotInRunningRun(bot))
        return false;
    x = target->GetPositionX();
    y = target->GetPositionY();
    z = target->GetPositionZ();
    return true;
}

bool MovementAction::RetryRunFollowAfterMagma(Unit* target, WorldPosition const& refusedGoal)
{
    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
    if (lastMove.moveFailReason != MOVE_FAIL_MAGMA)
        return false;
    Player* const leader = target ? target->ToPlayer() : nullptr;
    if (!leader || !leader->IsInWorld() || bot->GetMap() != leader->FindMap() || !bot->GetMap()->IsNonRaidDungeon() ||
        leader->GetGUID() != TortoiseBots::BotCommands::BotLedRunLead(bot) || !TortoiseBots::run::BotInRunningRun(bot) ||
        !ai::GroundFollowOnFoot(bot) || !ai::GroundFollowOnFoot(leader) || leader->IsFalling() ||
        ai::StandLeashHoldsMember(ai, bot))
        return false;

    WorldPosition const lead(leader);
    if (lead.distance(refusedGoal) <= sPlayerbotAIConfig.targetPosRecalcDistance ||
        ai::FormationWalkRefused(ai, bot, lead.x, lead.y, lead.z))
        return false;

    // A nearby goal can reuse the refused slot's cached path.
    lastMove.setPath(TravelPath());
    LeashSourceScope const leashScope(*this, ai::StandLeashSource::Follow);
    uint32 const before = bot->movespline->GetId();
    if (!MoveTo2(lead, false, false, false, false, nullptr, "move_follow", nullptr, true, false, leader, true) ||
        bot->movespline->GetId() == before || bot->movespline->Finalized())
        return false;
    lastMove.directFollowerSplineId = bot->movespline->GetId();
    ai::NoteFollowPlace(bot, leader, lead.x, lead.y, lead.z, "follow-rescue-lead");
    return true;
}

bool ai::RunFollowRequiresFoot(PlayerbotAI* ai, Player* bot, Unit* target)
{
    Map const* const map = bot->FindMap();
    if (!map || !map->IsNonRaidDungeon() || !ai::GroundFollowOnFoot(bot) || bot->IsFalling() || ai->IsJumping() ||
        bot->IsInCombat() || ai->IsStateActive(BotState::BOT_STATE_COMBAT))
        return false;
    auto const* trail = TortoiseBots::run::BotRunStalledFollowTrail(bot);
    if (!trail || !trail->botsOnly || trail->samples.size() < 2 ||
        ai->HasStrategy("stay", ai->GetState()) || !ai->HasStrategy("follow", ai->GetState()))
        return false;
    auto* const context = ai->GetAiObjectContext();
    if (!context)
        return false;
    if (!target)
        target = AI_VALUE(Unit*, "follow target");
    if (!target || target == bot || !target->IsInWorld() || !target->IsAlive() || target->FindMap() != map ||
        target->GetGUID() != TortoiseBots::BotCommands::BotLedRunLead(bot) ||
        ai::FollowWithinDeadZone(bot->GetDistance(target), ai->GetRange("follow") + ai::kDungeonFollowStallSlackYd) ||
        ai::ExitLatchBlocks(ai, bot) || ai::StandLeashHoldsMember(ai, bot))
        return false;
    if (ai->RunFollowSplineRunning())
        return true;

    auto* const follow = dynamic_cast<FollowAction*>(context->GetAction("follow"));
    bool const stalled = follow && follow->RunTrackStalled(target);
    bool const standing = bot->GetStandState() == UNIT_STAND_STATE_STAND &&
        (!bot->movespline || bot->movespline->Finalized());
    WorldPosition const start(bot);
    if (ai::RunFollowRequiresFoot(*trail, GameTime::GetGameTimeMS(), {start.x, start.y, start.z}, stalled, standing,
            [&](ai::ApproachPoint const&) { return RunFollowFloorSupported(bot, start); }))
        return true;
    return (stalled || standing) && follow && follow->WalkStalledRunFollow(target, true).value_or(false);
}

bool ai::RunFollowDefersMeal(PlayerbotAI* ai, Player* bot)
{
    auto* const context = ai->GetAiObjectContext();
    if (!context)
        return false;

    Map const* const map = bot->FindMap();
    if (!map || !map->IsNonRaidDungeon() || !ai::GroundFollowOnFoot(bot) ||
        bot->IsMounted() || bot->IsFalling() || ai->IsJumping() ||
        (bot->movespline && !bot->movespline->Finalized()) ||
        bot->GetStandState() != UNIT_STAND_STATE_STAND || !ai->CanMove() ||
        ai->HasStrategy("stay", ai->GetState()) || !ai->HasStrategy("follow", ai->GetState()))
        return false;
    auto const* trail = TortoiseBots::run::BotRunStalledFollowTrail(bot);
    if (!trail || trail->samples.size() < 2)
        return false;
    Unit const* const lead = AI_VALUE(Unit*, "follow target");
    if (!lead || lead->FindMap() != map ||
        lead->GetGUID() != TortoiseBots::BotCommands::BotLedRunLead(bot) ||
        bot->GetPositionZ() - lead->GetPositionZ() <= ai::kGroundFollowHeightYd ||
        ai::FollowWithinDeadZone(bot->GetDistance(lead), ai->GetRange("follow") + ai::kDungeonFollowStallSlackYd))
        return false;

    WorldPosition const start(bot);
    uint32 const now = GameTime::GetGameTimeMS();
    auto& delay = AI_VALUE(LastMovement&, "last movement").runFollowMealDelay;
    bool const sameSpot = delay.instance == bot->GetInstanceId() &&
        delay.spot.distance(start) <= ai::kDungeonFollowStallMoveYd;
    if (sameSpot && now - delay.since >= ai::kDungeonFollowWalkMaxIntervalMs)
        return false;
    if (!ai::FindRunFollowJoin(*trail, now, {start.x, start.y, start.z}) || RunFollowFloorSupported(bot, start) ||
        ai::ExitLatchBlocks(ai, bot) || ai::StandLeashHoldsMember(ai, bot))
        return false;

    // A meal started on this slope can keep the stall watch asleep after the bot stops.
    if (!sameSpot)
        delay = {bot->GetInstanceId(), now, start};
    return true;
}

static bool RunFollowDropClear(Player* bot, ai::ApproachPoint const& from, ai::ApproachPoint const& to)
{
    Map* const map = bot->GetMap();
    auto const& phase = bot->GetPhaseShift();
    G3D::Vector3 door;
    if (map->FindClosedDoorOnSegment(phase, {from.x, from.y, from.z + 1.0f}, {to.x, to.y, to.z + 1.0f}, door))
        return false;
    auto const sight = [&](float endHeight, LineOfSightChecks checks)
    {
        return map->isInLineOfSight(phase, from.x, from.y, from.z + 1.0f,
            to.x, to.y, to.z + endHeight, checks, VMAP::ModelIgnoreFlags::Nothing);
    };
    // The lead's feet can lie in the slope model, so the lower ray may end inside it while the way down is open.
    return sight(1.0f, LINEOFSIGHT_CHECK_GOBJECT) &&
        TortoiseBots::DungeonRun::RunFollowJoinSightAllows(sight(1.0f, LINEOFSIGHT_CHECK_VMAP),
            sight(3.0f, LINEOFSIGHT_CHECK_VMAP));
}

std::optional<bool> MovementAction::WalkStalledRunFollow(Unit* target, bool probeOnly)
{
    Map* const map = bot->GetMap();
    if (!target || !target->IsInWorld() || !map || map != target->FindMap() || !map->IsNonRaidDungeon() ||
        target->GetGUID() != TortoiseBots::BotCommands::BotLedRunLead(bot))
        return std::nullopt;
    auto const refuse = [&](char const* check, uint32 moveFailure = 0,
        ai::RunFollowRouteFailure const* failure = nullptr) -> std::optional<bool>
    {
        if (probeOnly || !sPlayerbotAIConfig.runTrace)
            return std::nullopt;
        auto& trace = TortoiseBots::RunTraceService::Instance();
        if (!trace.Active())
            return std::nullopt;
        auto const* trail = TortoiseBots::run::BotRunStalledFollowTrail(bot);
        uint32 const now = GameTime::GetGameTimeMS();
        if (!trail || trail->samples.empty() || !ai::RunFollowSampleFresh(now, trail->samples.back()))
            return std::nullopt;
        ai::ApproachPoint const here{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
        std::string details;
        if (moveFailure)
            check = ai::MoveFailReasonName(moveFailure);
        else if (failure && std::string_view(check) == "link")
        {
            using TortoiseBots::RunTrace::FixedStr;
            details = std::string(check) + " from-z " + FixedStr(failure->fromZ, 1) +
                " to-z " + FixedStr(failure->toZ, 1) + " gap-yd " + FixedStr(failure->gapYd, 1) +
                " gap-ms " + std::to_string(failure->gapMs);
            check = details.c_str();
        }
        trace.NoteFollowPlace(bot, target, here.x, here.y, here.z, TortoiseBots::RunTrace::kRunTrackRefused, check);
        return std::nullopt;
    };
    if (!ai::GroundFollowOnFoot(bot) || (!probeOnly && bot->IsMounted()))
        return refuse("foot");
    if (bot->IsFalling())
        return refuse("falling");
    if (ai->IsJumping())
        return refuse("jumping");
    if (ai::ExitLatchBlocks(ai, bot))
        return refuse("exit-latch");
    if (ai::StandLeashHoldsMember(ai, bot))
        return refuse("stand-leash");
    auto const* trail = TortoiseBots::run::BotRunStalledFollowTrail(bot);
    if (!trail || trail->samples.empty())
        return std::nullopt;
    if (trail->samples.size() < 2)
        return refuse("trail-short");

    uint32 const now = GameTime::GetGameTimeMS();
    WorldPosition const start(bot), lead(target);
    ai::ApproachPoint const startPoint{start.x, start.y, start.z};
    auto const position = [&](ai::ApproachPoint const& p) { return WorldPosition(start.GetMapId(), p.x, p.y, p.z); };
    bool const supported = RunFollowFloorSupported(bot, start);
    if (probeOnly && supported)
        return std::nullopt;
    auto const floor = [&](ai::ApproachPoint const& p)
    {
        if (p.x == start.x && p.y == start.y && p.z == start.z)
            return supported;
        return RunFollowFloorSupported(bot, position(p));
    };
    auto const reaches = [&](WorldPosition const& goal)
    {
        PathGenerator path(bot);
        WorldPosition::ExcludeSteepSlopes(path);
        if (!path.CalculatePath(goal.x, goal.y, goal.z, false))
            return false;
        auto const type = path.GetPathType();
        auto const& points = path.GetPath();
        return (type & PATHFIND_NORMAL) && !(type & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE | PATHFIND_SHORTCUT |
            PATHFIND_NOT_USING_PATH | PATHFIND_FARFROMPOLY_START | PATHFIND_FARFROMPOLY_END)) && points.size() >= 2 &&
            (points.front() - start.getVector3()).length() <= 1.5f &&
            (points.back() - goal.getVector3()).length() <= 1.5f;
    };
    if (supported && reaches(lead))
        return refuse("normal-path");

    auto const* clouds = CloudsForWalk();
    char const* blocked = nullptr;
    auto const safePoint = [&](ai::ApproachPoint const& p)
    {
        bool const refusedLiquid = trail->botsOnly ? ai::RunFollowLiquidAt(*bot, p) == ai::RunFollowLiquid::Refused :
            LeaveLiquidNearAt(map->GetTerrain(), p.x, p.y, p.z, true);
        if (refusedLiquid)
            blocked = "liquid";
        else if (ai::SpotInExitTrigger(bot, map, p.x, p.y, p.z))
            blocked = "exit";
        else if (IsHazardNearPosition(position(p)) || CloudWalkVerdict(clouds, p.x, p.y, p.z) != CloudWalk::Allow)
            blocked = "cloud";
        return !blocked;
    };
    auto const clearJoin = [&](ai::ApproachPoint const& from, ai::ApproachPoint const& to)
    {
        if (std::fabs(from.z - to.z) <= 2.5f)
        {
            if (!map->isInLineOfSight(bot->GetPhaseShift(), from.x, from.y, from.z + 1.0f, to.x, to.y, to.z + 1.0f,
                    LINEOFSIGHT_CHECK_GOBJECT, VMAP::ModelIgnoreFlags::Nothing))
            {
                blocked = "join-object";
                return false;
            }
            auto const staticSight = [&](float height)
            {
                return map->isInLineOfSight(bot->GetPhaseShift(), from.x, from.y, from.z + height, to.x, to.y, to.z + height,
                    LINEOFSIGHT_CHECK_VMAP, VMAP::ModelIgnoreFlags::Nothing);
            };
            // The lower ray can cut into the slope beside the recorded track.
            bool const lowClear = staticSight(1.0f);
            bool const highClear = !lowClear && staticSight(3.0f);
            if (TortoiseBots::DungeonRun::RunFollowJoinSightAllows(lowClear, highClear))
                return true;
            blocked = "join-wall";
        }
        else
            blocked = "join-height";
        return false;
    };
    auto const clearDrop = [&](ai::ApproachPoint const& from, ai::ApproachPoint const& to)
    {
        return RunFollowDropClear(bot, from, to);
    };
    ai::RunFollowRouteFailure failure;
    auto const points = ai::RunFollowGroundRoute(
        *trail, now, startPoint, {lead.x, lead.y, lead.z}, safePoint, clearJoin, floor, &failure, &clearDrop);
    if (points.empty())
        return refuse(blocked ? blocked : failure.reason, 0, &failure);

    std::vector<WorldPosition> route;
    route.reserve(points.size());
    for (auto const& p : points)
        route.push_back(position(p));
    if (route.back().distance(lead) + sPlayerbotAIConfig.targetPosRecalcDistance >= start.distance(lead))
        return refuse("progress");
    if (ai::RunFollowTrailCrossesShutDoor(bot, route))
        return refuse("door");
    if (probeOnly)
        return true;

    LeashSourceScope const leashScope(*this, ai::StandLeashSource::Follow);
    uint32 const before = bot->movespline->GetId();
    auto& movement = AI_VALUE(LastMovement&, "last movement");
    if (!MoveTo2(route.back(), false, false, false, false, nullptr, "move_follow",
            &route, true, false, target, true, false, true, true))
        return refuse("move", movement.moveFailReason);
    if (bot->movespline->Finalized())
        return refuse("spline-finalized");
    if (bot->movespline->GetId() == before)
        return refuse("same-spline");
    movement.directFollowerSplineId = movement.runFollowSplineId = bot->movespline->GetId();
    ai::NoteFollowPlace(bot, target, route.back().x, route.back().y, route.back().z, "follow-run-track");
    return true;
}

bool MovementAction::GuardedFollow(Unit* target, float distance, float angle)
{
    if ((TransportOfCompat(bot) || ai->GetFollowShipLanding().first) && FollowOnTransport(target))
        return true;
    auto& movement = AI_VALUE(LastMovement&, "last movement");
    int const floorMode = TortoiseBots::DungeonRun::Tuning().walkFloorCheck;
    if (floorMode == 2 &&
        ai::WalkFloorWaiting(movement.walkFloorHold, ai::WalkFloorFollowGoal(floorMode, bot, target),
            WorldTimer::getMSTime()))
        return true;
    if (GroundFloorMissing(ai, bot))
        return false;
    if (target && GroundWalkLeader(ai, bot) && ai::GroundCoreStartBlocked(bot))
    {
        auto const motion = bot->GetMotionMaster()->GetCurrentMovementGeneratorType();
        if (motion == FOLLOW_MOTION_TYPE || motion == CHASE_MOTION_TYPE)
            ai->StopMoving();
        return TryFollowFromOffMesh(target);
    }
    if (target && movement.gapBlocked.IsEmpty() && movement.gapBlockedFollow == target->GetGUID() &&
        movement.gapBlockedInstanceId == bot->GetInstanceId() &&
        WorldTimer::getMSTime() - movement.gapBlockedMs < ai::kGroundFightRetryMs && GroundWalkLeader(ai, bot))
        return false;
    if (target && ai->KeepTrackedShore())
        return true;
    if (Player* const leader = target ? ai::DungeonFormationLeader(ai, bot, target) : nullptr)
    {
        WorldPosition spot(target);
        StandLeashFollowDestination(target, bot, distance, angle, spot.x, spot.y, spot.z);
        bot->UpdateAllowedPositionZ(spot.x, spot.y, spot.z);
        bool const betweenFights = !bot->IsInCombat() && !leader->IsInCombat();
        bool const refused = betweenFights && (movement.gapBlocked == leader->GetGUID() ||
            (movement.formationStation.trackRefused && movement.formationStation.slotRead == FormationSlotRead::NoSpot));
        if (betweenFights || !ai::FormationStationSameFloor(leader->GetPositionZ(), spot.z) ||
            ai::FormationFollowNeedsFloorProof(leader->GetPositionX(), leader->GetPositionY(),
                leader->GetPositionZ(), spot.x, spot.y, spot.z))
        {
            auto read = ai::FormationSlotRead::Clear;
            auto savedGuard = std::move(launchGuard);
            launchGuard = [&](Movement::PointsArray const& points) {
                if (points.empty())
                    return false;
                auto const& end = points.back();
                WorldPosition landing(bot->GetMapId(), end.x, end.y, end.z);
                read = ai::PlayerDungeonFormationSpot(ai, bot, target, landing, true);
                return read == ai::FormationSlotRead::Clear && (!savedGuard || savedGuard(points));
            };
            if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
                ai->StopMoving(!refused);
            auto const walk = [&](WorldPosition const& end, Unit* followed) {
                return MoveTo2(end, false, false, false, false, nullptr, "move_follow", nullptr, false, false, followed);
            };
            bool const moved = walk(refused ? WorldPosition(leader) : spot, target) ||
                (!refused && read == ai::FormationSlotRead::Replaced && walk(WorldPosition(leader), leader));
            if (read == ai::FormationSlotRead::Waiting)
                movement.moveFailReason = MOVE_FAIL_NONE;
            launchGuard = std::move(savedGuard);
            return moved;
        }
    }
    if (target && target->GetMap() == bot->GetMap() && ai::PlayerDungeonHasShutDoor(ai, bot))
    {
        WorldPosition spot(target);
        if (distance > 0.0f)
            StandLeashFollowDestination(target, bot, distance, angle, spot.x, spot.y, spot.z);
        auto const read = ai::PlayerDungeonFollowSpot(ai, bot, spot, false);
        if (read == ai::FormationSlotRead::NoSpot || read == ai::FormationSlotRead::Waiting)
        {
            auto& movement = AI_VALUE(LastMovement&, "last movement");
            movement.moveFailReason = MOVE_FAIL_HELD_SHUT_DOOR;
            movement.heldReason = MOVE_FAIL_HELD_SHUT_DOOR;
            return false;
        }
        auto& doors = AI_VALUE(LastMovement&, "last movement").playerDungeonDoors;
        if (!bot->movespline->Finalized() && doors.splineId == bot->movespline->GetId())
        {
            G3D::Vector3 const& end = bot->movespline->FinalDestination();
            if (WorldPosition(bot->GetMapId(), end.x, end.y, end.z).distance(spot) <= 1.0f)
                return true;
        }
        uint32 const nowMs = WorldTimer::getMSTime();
        if (doors.walkMs && nowMs - *doors.walkMs < ai::kFormationStationReaimMs)
            return false;
        doors.walkMs = nowMs;
        bool const moved = MoveTo2(spot, false, false, false, false, nullptr, "move_follow",
            nullptr, false, false, target);
        SetDuration(sPlayerbotAIConfig.reactDelay);
        return moved;
    }
    if (target && target->GetMap() == bot->GetMap() && ai::RunWalkDoorGate(ai, bot, getName().c_str()))
    {
        float x = target->GetPositionX(), y = target->GetPositionY(), z = target->GetPositionZ();
        if (distance > 0.0f)
            StandLeashFollowDestination(target, bot, distance, angle, x, y, z);
        if (ai::RunTargetWalkCrossesShutDoor(ai, bot, x, y, z, getName().c_str()))
            return MoveTo2(WorldPosition(target->GetMapId(), x, y, z),
                false, false, false, false, nullptr, "move_follow", nullptr, false, false, target);
        AI_VALUE(LastMovement&, "last movement").runDoorAction = getName();
    }
    if (auto const result = MeshHoleUnitWalk(target, distance, 0.0f, true))
        return *result;
    if (Player* const leader = movement.gapBlocked.IsEmpty() ? nullptr : ai::GroundFollowLeader(ai, bot, target);
        target && leader && movement.gapBlocked == leader->GetGUID())
    {
        WorldPosition spot(target);
        if (distance > 0.0f)
            StandLeashFollowDestination(target, bot, distance, angle, spot.x, spot.y, spot.z);
        if (auto const recovered = RecoverPlayerFollow(target, &spot))
            return *recovered;
    }
    ai::RememberPlayerGroundWalk(ai);
    bot->GetMotionMaster()->Clear();
    if (target)
        bot->GetMotionMaster()->MoveFollow(target, distance, ChaseAngle(angle));
    return true;
}

bool ai::DungeonFollowFloorReaches(PlayerbotAI* ai, Player* bot, G3D::Vector3 const& from, Player* leader,
    bool station, bool exact)
{
    auto start = from;
    if (!PathTurnPointOnMesh(bot, start))
        return false;
    WorldPosition const destination(leader);
    auto const goal = destination.getVector3();
    PathGenerator path(bot);
    WorldPosition::ExcludeSteepSlopes(path);
    bool const found = path.CalculatePath(from.x, from.y, from.z, goal.x, goal.y, goal.z, false);
    auto const& points = path.GetPath();
    if (!found || path.GetPathType() != PATHFIND_NORMAL || points.size() < 2)
        return false;
    float const startGap = (points.front() - from).length(), endGap = (points.back() - goal).length();
    if ((exact && (startGap > 1.0f || endGap > 1.0f)) ||
        (station && !FormationStationSameFloor(goal.z, from.z) &&
            !FormationStationReturnShort(true, (goal - from).length(), PathLengthCompat(path), startGap, endGap)))
        return false;
    auto route = destination.fromPointsArray(points);
    route.insert(route.begin(), WorldPosition(bot->GetMapId(), from.x, from.y, from.z));
    route.push_back(destination);
    TravelPath walk(route);
    WorldPosition magmaAt;
    ai::TrailStep const startFeet{from.x, from.y, from.z};
    int32 const count = route.size();
    auto const point = [&](int32 i) { return route[i].getVector3(); };
    return (!station || GroundWalkBlockedAt(bot, nullptr, 1, count, point, &startFeet) == count) &&
        !PlayerDungeonShutDoorOnWay(ai, bot, route, leader) && !RouteCrossesShutDoor(bot, route, destination) &&
        !RouteEntersMagma(bot, route.front(), walk, magmaAt);
}

bool ai::FormationSpotRiseAllowed(PlayerbotAI* ai, Player* bot, Player* leader, float x, float y, float z)
{
    return !leader || z - leader->GetPositionZ() <= 1.0f ||
        !GroundStopOnFoot(bot, FollowLedgeWading(bot)) || !GroundStopOnFoot(leader, FollowLedgeWading(leader)) ||
        FollowStepNearHeight(FollowWalkTrail(ai, bot, leader), x, y, z, true);
}

bool MovementAction::RefusedFollowWalkPending(Unit* target)
{
    auto& move = AI_VALUE(LastMovement&, "last movement");
    auto& refusal = move.refusedFollowWalk;
    if (!refusal.pending)
        return false;
    if (!SameRefusedFollow(bot, move, target) || !RefusedFollowWalkApplies(ai, bot, target->ToPlayer()) ||
        (bot->GetExactDist(target) <= 5.0f && bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS) &&
            ai::FormationStationSameFloor(target->GetPositionZ(), bot->GetPositionZ())))
    {
        refusal = {};
        return false;
    }
    return true;
}

static bool RefusedFollowLineClear(ai::RefusedFollowWalk<ai::TrailStep> const& refusal, G3D::Vector3 const& from,
    G3D::Vector3 const& to, ai::OwnerTrail const* trail)
{
    if (!refusal.refusedAt)
        return true;
    auto const& p = *refusal.refusedAt;
    if (ai::GroundTrailSupports(trail, p))
        return true;
    G3D::Vector3 const refused(p.x, p.y, p.z);
    auto const leg = to - from;
    float const lengthSquared = leg.squaredLength();
    auto const offset = refused - from;
    float const projection = offset.x * leg.x + offset.y * leg.y + offset.z * leg.z;
    if (projection <= 0.0f && offset.squaredLength() < 0.25f)
        return true;
    float const t = lengthSquared > 0.0f ? std::clamp(projection / lengthSquared, 0.0f, 1.0f) : 0.0f;
    return (from + leg * t - refused).squaredLength() >= 0.25f;
}

bool MovementAction::TryFollowGroundTrail(Player* leader, std::optional<bool>& floorReaches, bool recoverFooting)
{
    auto& move = AI_VALUE(LastMovement&, "last movement");
    bool const refusedWalk = RefusedFollowWalkPending(leader);
    bool const playerLedDungeon = TortoiseBots::aoe::PlayerLedDungeon(bot);
    bool const continuing = playerLedDungeon && bot->movespline->Finalized() &&
        move.followGroundTrailSpline == bot->movespline->GetId();
    if (continuing && !recoverFooting)
        PlayerGroundStopAnchor(ai);
    auto const refuse = [&](char const* reason, ai::TrailStep const* point = nullptr)
    {
        if (continuing)
            move.followGroundTrailSpline.reset();
        if (playerLedDungeon && leader)
        {
            auto const p = point ? *point : ai::GroundFollowPoint(bot);
            ai::NoteFollowPlace(bot, leader, p.x, p.y, p.z, reason);
        }
        return false;
    };
    if (!CanTryPlayerGroundTrail(ai, bot, leader) || !CanReadFollowTrail(bot, leader) || ai->IsFollowDrinkHold() ||
        ai->HasStrategy("stay", ai->GetState()) || ai->HasStrategy("guard", ai->GetState()) ||
        ai::FollowBlockedByCast(bot->IsNonMeleeSpellCast(false, true, true)))
    {
        if (continuing)
            return refuse("follow-ground-trail-end: ineligible");
        return false;
    }
    auto* const trail = FollowWalkTrail(ai, bot, leader);
    WorldPosition const start(bot), goal(leader);
    if ((continuing || recoverFooting) && (!ai->CanMove() || ai::ExitLatchBlocks(ai, bot) || !ai::GroundFollowOnFoot(bot) ||
        bot->IsFalling() || ai->IsJumping()))
        return refuse("follow-ground-trail-end: held");
    if (continuing && (start.getVector3() - bot->movespline->FinalDestination()).squaredLength() >
        ai::kFollowGroundTrailResumeYd * ai::kFollowGroundTrailResumeYd)
        return refuse("follow-ground-trail-end: interrupted");
    if (continuing && start.distance(goal) <= ai::kTrailArriveYd)
        return refuse("follow-ground-trail-end: arrived");
    if (!trail || trail->steps.size() < 2)
        return refuse("follow-ground-trail-end: missing");
    if (playerLedDungeon && !continuing)
        move.followStartProbeMs = WorldTimer::getMSTime();
    bool supportRefused = move.gapBlocked == leader->GetGUID() &&
        move.followRefusal.SupportRefusalDue(WorldTimer::getMSTime());
    if (refusedWalk)
        floorReaches.reset();
    supportRefused |= refusedWalk || recoverFooting;
    if (!continuing && !supportRefused)
        floorReaches = ai::DungeonFollowFloorReaches(ai, bot, start.getVector3(), leader);
    if (!continuing && floorReaches.value_or(false))
        return refuse("follow-ground-trail-end: mesh");

    auto const* clouds = CloudsForWalk();
    auto const* trailSupport = playerLedDungeon ? trail : nullptr;
    ai::GroundWalkFailure<ai::TrailStep> failure;
    auto const clear = [&](ai::TrailStep const& from, ai::TrailStep const& to, bool recorded, bool afterJump = false,
        bool shortJoin = false)
    {
        G3D::Vector3 const a(from.x, from.y, from.z), b(to.x, to.y, to.z);
        if (refusedWalk && !RefusedFollowLineClear(move.refusedFollowWalk, a, b, trail))
        {
            failure = {*move.refusedFollowWalk.refusedAt, 0.0f, "refused gap"};
            return false;
        }
        if (clouds && (CloudWalkEnters(true, *clouds, {from.x, from.y, from.z}, {to.x, to.y, to.z}) ||
                CorpseCloudWalkEnters(*clouds, {from.x, from.y, from.z}, {to.x, to.y, to.z})))
        {
            failure = {to, 0.0f, "cloud"};
            return false;
        }
        return ai::GroundCrossingLineClear(bot, a, b, [&](auto const& p)
            { return IsHazardNearPosition(WorldPosition(bot->GetMapId(), p.x, p.y, p.z)); },
            false, recorded, afterJump ? nullptr : trailSupport, &failure, true, shortJoin);
    };
    Movement::PointsArray points{start.getVector3()};
    bool usesLiveStep = false;
    auto const append = [&](auto const& p, bool liveStep) { points.emplace_back(p.x, p.y, p.z); usesLiveStep = liveStep; };
    ai::GroundTrailPiece piece;
    auto const feet = ai::GroundFollowPoint(bot);
    ai::TrailStep const* shortLanding = nullptr;
    if (trailSupport && !continuing && !trail->falling && ai->CanMove() && !ai::ExitLatchBlocks(ai, bot) &&
        ai::GroundStopOnFoot(bot))
        for (auto const& step : trail->steps)
        {
            if (step.jump)
                break;
            float const dz = feet.z - step.z;
            if (dz > (recoverFooting ? 0.0f : ai::kGroundTrailHeightYd) &&
                trail->steps.back().ms - step.ms <= trail->steps.back().ms - trail->ground.reached.value_or(step.ms) &&
                ai::GroundTrailJoinNear(feet, step) && clear(feet, step, false, false, true))
                shortLanding = &step;
        }
    if (shortLanding)
        append(*shortLanding, false);
    while (!shortLanding)
    {
        auto const firstJoin = piece.nextJoin;
        if (ai::FollowGroundTrailWalk(*trail, feet, {goal.x, goal.y, goal.z},
            clear, append, continuing || refusedWalk, &piece))
            break;
        if (piece.nextJoin > firstJoin && failure.reason && std::string_view(failure.reason) == "sight")
        {
            if (points.size() > 1)
                break;
            continue;
        }
        if (failure.reason)
            return refuse((std::string("follow-ground-trail-end: segment: ") + failure.reason).c_str(), &failure.point);
        return refuse("follow-ground-trail-end: segment");
    }
    if (ai::FollowFallbackTooLow(start.z, goal.z, points.back().z, true))
        return refuse("follow-ground-trail-end: height");
    if (!FollowRouteClear(ai, bot, points, nullptr, {}, true) || (launchGuard && !launchGuard(points)))
        return refuse("follow-ground-trail-end: route");
    if (ai::StandLeashJudgeDestination(ai, bot, ai::StandLeashSource::Follow, goal.x, goal.y, goal.z).move !=
        ai::StandLeashMove::Allow)
        return refuse("follow-ground-trail-end: leash");
    std::vector<StandPullIdlePack> packs;
    ai::CollisionIdlePacksRead(ai, bot, packs);
    PackHoldResult hold;
    if (sPlayerbotAIConfig.dungeonFollowHoldBeforePacks)
        TravelPath(start.fromPointsArray(points)).ClipBeforePack(ai, bot, false, hold, true);
    if (hold.hold || FollowWalkWakesIdlePack(bot, points, packs))
        return refuse("follow-ground-trail-end: pack");

    ai->StopMoving(!recoverFooting);
    bot->GetMotionMaster()->Update(0);
    if ((WorldPosition(bot).getVector3() - points.front()).squaredLength() > 0.0f)
        return refuse("follow-ground-trail-end: start");
    Movement::MoveSplineInit init(bot);
    init.MovebyPath(points);
    init.SetWalk(false);
    if (init.Launch() <= 0)
        return refuse("follow-ground-trail-end: launch");
    if (usesLiveStep)
        ai::TrailPush(*trail, goal.x, goal.y, goal.z, WorldTimer::getMSTime(), false, 0);
    trail->ground.end = shortLanding ? std::optional{shortLanding->ms} : piece.reached;
    if (usesLiveStep && (points.back() - goal.getVector3()).squaredLength() <= 0.01f)
        trail->ground.end = trail->steps.back().ms;
    move.followGroundTrailSpline = move.directFollowerSplineId = move.playerDungeonDoors.splineId = bot->movespline->GetId();
    move.ClearFollowRefusal();
    ai::NoteFollowPlace(bot, leader, points.back().x, points.back().y, points.back().z, "follow-ground-trail");
    return true;
}

bool MovementAction::TryFollowRescueDrop(Unit* target)
{
    auto& move = AI_VALUE(LastMovement&, "last movement");
    Player* const leader = target ? target->ToPlayer() : nullptr;
    auto const& place = move.followLevelPlace;
    if (!RefusedFollowWalkApplies(ai, bot, leader, true) || !bot->movespline->Finalized() || !ai->CanMove() ||
        (move.refusedFollowWalk.prefixEnd && SameRefusedFollow(bot, move, leader) &&
            bot->GetExactDist(move.refusedFollowWalk.prefixEnd->x, move.refusedFollowWalk.prefixEnd->y,
                move.refusedFollowWalk.prefixEnd->z) <= 1.0f) ||
        !ai::GroundStopOnFoot(bot, ai::FollowLedgeWading(bot)) || ai->IsJumping() ||
        ai::ExitLatchBlocks(ai, bot) || bot->GetPositionZ() - leader->GetPositionZ() <= 1.0f || !place ||
        !place->Matches(bot->GetMapId(), bot->GetInstanceId(), leader->GetGUID(), ai->GetTransitionGeneration()))
        return false;
    WorldPosition const from(bot), landing = place->spot;
    float const drop = from.z - landing.z;
    auto const start = from.getVector3();
    if (drop <= 0.0f || drop > ai::kGroundDropMaxHeightYd || (start - place->last).squaredLength() > 0.0f)
        return false;
    Movement::PointsArray path(place->steps.rend() - place->count, place->steps.rend());
    if ((start - path.front()).squaredLength() > 0.0f)
        path.insert(path.begin(), start);
    float length = 0.0f;
    G3D::Vector3 door, lift(0.0f, 0.0f, 1.0f);
    auto const& hazards = AI_VALUE(std::list<HazardPosition>, "hazards");
    for (std::size_t i = 1; i < path.size(); ++i)
    {
        auto const& a = path[i - 1];
        auto const& b = path[i];
        auto const leg = b - a;
        length += leg.length();
        WorldPosition const first(from.GetMapId(), a.x, a.y, a.z), next(from.GetMapId(), b.x, b.y, b.z);
        if (length > 8.0f || ai::FollowFindClosedDoorOnSegment(bot, a + lift, b + lift, door) ||
            ai::PlayerDungeonShutDoorOnWay(ai, bot, {first, next}, leader) ||
            WalkCloudLandingRefused(ai, bot, b, AoePoint{a.x, a.y, a.z}) || ai::DropWakesPack(ai, bot, first, next) ||
            std::any_of(hazards.begin(), hazards.end(), [&](auto const& hazard) {
                auto const offset = hazard.first.getVector3() - a;
                float const t = std::clamp(offset.dot(leg) / leg.squaredLength(), 0.0f, 1.0f);
                return hazard.first.GetMapId() == from.GetMapId() && (offset - leg * t).length() <= hazard.second;
            }))
            return false;
    }
    ai->StopMoving(false);
    bot->GetMotionMaster()->Update(0);
    if ((WorldPosition(bot).getVector3() - start).squaredLength() > 0.0f)
        return false;
    Movement::MoveSplineInit init(bot);
    init.MovebyPath(path);
    init.SetWalk(false);
    if (init.Launch() <= 0)
        return false;
    move.followLevelPlace.reset();
    move.gapDropSpline = move.directFollowerSplineId = move.playerDungeonDoors.splineId = bot->movespline->GetId();
    move.ClearFollowRefusal();
    move.refusedFollowWalk = {};
    ai::NoteFollowPlace(bot, leader, landing.x, landing.y, landing.z, "follow-rescue-drop");
    return true;
}

bool MovementAction::TryFollowFromOffMesh(Unit* target, bool stalled)
{
    auto* const group = bot->GetGroup();
    auto* const map = bot->FindMap();
    bool const checkLanding = map && map->IsNonRaidDungeon() && group && !group->isRaidGroup() &&
        group->GetMembersCount() <= 5;
    if (stalled && !checkLanding)
        return false;
    Player* const leader = ai::GroundFollowLeader(ai, bot, target);
    if (!leader || !ai::GroundFollowOnFoot(leader) || leader->IsFalling() || bot->IsMounted() ||
        !bot->movespline->Finalized() ||
        (!stalled && bot->GetDistance(leader) <= ai->GetRange("follow")) || !ai->CanMove() || ai::ExitLatchBlocks(ai, bot))
        return false;
    if (stalled && (!CanJudgeFollowDetour(ai, bot, leader) || !ai::GroundFollowOnFoot(bot) ||
        bot->IsFalling() || ai->IsJumping() || leader->IsMounted() ||
        ai->IsFollowDrinkHold() || ai->HasStrategy("stay", ai->GetState()) || ai->HasStrategy("guard", ai->GetState()) ||
        ai::FollowBlockedByCast(bot->IsNonMeleeSpellCast(false, true, true))))
        return false;
    bool const unsupportedStart = !stalled && ai::GroundCoreStartBlocked(bot);
    if (unsupportedStart && (ai->HasStrategy("stay", ai->GetState()) || ai->HasStrategy("guard", ai->GetState())))
        return false;
    if (!unsupportedStart && (bot->IsInCombat() || leader->IsInCombat() || ai->IsStateActive(BotState::BOT_STATE_COMBAT)))
        return false;

    auto& movement = AI_VALUE(LastMovement&, "last movement");
    uint32 const now = WorldTimer::getMSTime();
    if (stalled)
    {
        auto const leaderKey = tbhost::GuidKey(leader->GetGUID());
        if (!movement.followIslandStep.Due(now, bot->GetPositionX(), bot->GetPositionY(), leaderKey))
            return false;
        movement.followIslandStep.Probed(now, ai::LedgeProbeResult::NotStuck);
    }
    else
    {
        if (movement.followStartProbeMs && now - *movement.followStartProbeMs < ai::kOwnerStepsProbeMs)
            return false;
        movement.followStartProbeMs = now;
    }

    WorldPosition const start(bot), goal(leader);
    G3D::Vector3 const from(start.x, start.y, start.z);
    std::optional<bool> floorReaches;
    if (!launchGuard && TryFollowGroundTrail(leader, floorReaches))
        return true;
    if (auto meshStart = from; !stalled && PathTurnPointOnMesh(bot, meshStart))
        return false;
    if (!stalled && !unsupportedStart)
    {
        auto const path = goal.getPathStepFrom(start, bot);
        uint32 const type = WorldPosition::LastPathStepType();
        if (path.size() >= 2 && !(type & PATHFIND_FARFROMPOLY_START) &&
            ai::ClassifyLandPath(type, start.x, start.y, start.z, path.back().x, path.back().y, path.back().z,
                goal.x, goal.y, goal.z) == ai::LandWalkVerdict::Walk)
            return false;
    }

    constexpr float range = 15.0f;
    auto const* const trail = FollowWalkTrail(ai, bot, leader);
    bool const checkLowLanding = checkLanding && (getName() == "follow" || getName() == "formation station");
    auto const connectedFromStart = [&]
    {
        if (!floorReaches)
            floorReaches = ai::DungeonFollowFloorReaches(ai, bot, from, leader);
        return *floorReaches;
    };
    auto const* clouds = CloudsForWalk();
    std::optional<std::vector<StandPullIdlePack>> packs;
    auto const unsafe = [&](G3D::Vector3 const& p, bool drop) {
        if (checkLanding && drop)
        {
            LiquidData liquid{};
            auto const status = map->GetLiquidStatus(bot->GetPhaseShift(), p.x, p.y, p.z, {}, &liquid);
            if (TortoiseBots::run::liquid::PointRefused(static_cast<uint32>(status), liquid.level, p.z))
                return true;
        }
        return (checkLanding && CloudWalkVerdict(clouds, p.x, p.y, p.z) != CloudWalk::Allow) ||
            IsHazardNearPosition(WorldPosition(bot->GetMapId(), p.x, p.y, p.z));
    };
    auto const clearLeg = [&](G3D::Vector3 const& a, G3D::Vector3 const& b, bool drop) {
        return (!checkLanding || !drop || FollowGroundLineClear(ai, bot, a, b, 0.01f, false)) &&
            ai::GroundCrossingLineClear(bot, a, b, [&](auto const& p) { return unsafe(p, drop); }, drop);
    };
    unsigned int searchesLeft = 24;
    bool const playerLedDungeon = TortoiseBots::aoe::PlayerLedDungeon(bot);
    auto const safeRoute = [&](Movement::PointsArray const& line) {
        WorldPosition const spot(bot->GetMapId(), line.back().x, line.back().y, line.back().z);
        if (checkLanding && !packs)
            ai::CollisionIdlePacksRead(ai, bot, packs.emplace());
        std::vector<StandPullWalkPoint> points;
        if (packs && !packs->empty())
            for (auto const& p : line)
                points.push_back({p.x, p.y, p.z});
        if (ai::PathCrossesExit(bot, line) || ai::PlayerDungeonFollowRouteBlocked(ai, bot, line, spot))
            return false;
        if (playerLedDungeon && packs)
            return !ai::WalkWakesPlayerDungeonIdlePack(bot, points, *packs);
        return (!packs || !ai::WalkWakesIdlePack(bot, points, *packs)) && !ai::HealSightWalkWakes(ai, bot, spot, &line);
    };
    float const maxDrop = stalled ? ai::kGroundDropMaxHeightYd : ai::kFollowIslandDropYd;
    auto const safe = [&](G3D::Vector3 const& end, bool& blocked) {
        float const distance = (end - from).length();
        if (distance <= sPlayerbotAIConfig.targetPosRecalcDistance || distance > range + 0.01f ||
            (stalled && !ai::FollowIslandLandingHeight(from.z, end.z, maxDrop)) ||
            CloudWalkVerdict(clouds, end.x, end.y, end.z) != CloudWalk::Allow)
            return false;
        if (checkLowLanding && ai::FollowFallbackTooLow(from.z, goal.z, end.z,
            trail && !trail->falling && trail->steps.size() >= 2) && CanTryPlayerGroundTrail(ai, bot, leader) &&
            !connectedFromStart())
            return false;
        bool const drop = (stalled && from.z - end.z > ai::kGroundDepartureYd) ||
            !GroundWalkSupported(bot, nullptr, 0, 1, [&](int32) { return end; });
        if (drop && !ai::GroundDropLeader(ai, bot))
            return false;
        blocked = (drop && !ai::GroundDropLine(bot, leader, end, stalled)) || !clearLeg(from, end, drop);
        return !blocked && safeRoute({from, end});
    };
    auto const rimPath = [&](G3D::Vector3 const& end, Movement::PointsArray& line) {
        ai::TrailStep const landing{end.x, end.y, end.z};
        G3D::Vector3 door, lift(0.0f, 0.0f, 1.0f);
        if (!bot->InSamePhase(leader) || !ai::GroundDropLeader(ai, bot) || !safeRoute({from, end}) ||
            ai::FollowFindClosedDoorOnSegment(bot, from + lift, end + lift, door) ||
            !ai::GroundDropAllowed(ai::GroundFollowPoint(bot), landing, ai::GroundFollowPoint(leader),
                0, 0, true, true, stalled) ||
            !ai::GroundCrossingLineClear(bot, from, end, [&](auto const& p) { return unsafe(p, true); }, true))
            return false;
        line = {from};
        return ai::FollowIslandRimClear(from, end, [&](auto const& a, auto const& b) {
                line.push_back(b);
                return map->isInLineOfSight(bot->GetPhaseShift(), a.x, a.y, a.z + 0.02f, b.x, b.y, b.z + 0.02f,
                    LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing) && clearLeg(a, b, true);
            }, maxDrop) && safeRoute(line);
    };
    auto const walk = [&](G3D::Vector3 const& landing, bool needsMesh)
    {
        if (needsMesh && checkLanding && !searchesLeft)
            return false;
        Movement::PointsArray rim;
        bool blocked = false;
        if (!safe(landing, blocked) && !(stalled && blocked && rimPath(landing, rim)))
            return false;
        WorldPosition const end(bot->GetMapId(), landing.x, landing.y, landing.z);
        auto const leg = rim.empty() ? std::vector<WorldPosition>{start, end} : start.fromPointsArray(rim);
        uint32 const before = bot->movespline->GetId();
        LeashSourceScope const leashScope(*this, ai::StandLeashSource::Follow);
        auto savedGuard = std::move(launchGuard);
        launchGuard = [&](std::vector<G3D::Vector3> const& points)
        {
            if (rim.empty() ? points.size() != 2 || !safe(points.back(), blocked) : points != rim)
                return false;
            G3D::Vector3 meshEnd = points.back();
            if (!needsMesh && std::fabs(meshEnd.z - landing.z) > 0.1f)
                return false;
            bool const onMesh = (needsMesh || checkLanding) && PathTurnPointOnMesh(bot, meshEnd);
            if (onMesh && checkLanding)
            {
                if (!searchesLeft)
                    return false;
                --searchesLeft;
                if (!ai::DungeonFollowFloorReaches(ai, bot, points.back(), leader))
                    return false;
            }
            return (!needsMesh || onMesh) && (!savedGuard || savedGuard(points));
        };
        followLanding = checkLanding;
        followRim = !rim.empty();
        followIsland = stalled;
        bool const moved = MoveTo2(end, false, false, false, false, nullptr, "move_follow", &leg, true, false, leader,
            true, false, true);
        followLanding = followRim = followIsland = false;
        launchGuard = std::move(savedGuard);
        if (!moved || bot->movespline->GetId() == before || bot->movespline->Finalized())
            return false;
        movement.directFollowerSplineId = bot->movespline->GetId();
        movement.ClearFollowRefusal();
        movement.formationStation.ResetFloorChecks();
        auto const& actual = checkLanding ? bot->movespline->FinalDestination() : landing;
        ai::NoteFollowPlace(bot, leader, actual.x, actual.y, actual.z,
            stalled ? "follow-island-step" : "follow-from-off-mesh");
        return true;
    };

    if (stalled)
    {
        bool const connected = connectedFromStart();
        if (connected && movement.gapBlocked == leader->GetGUID())
            movement.gapFloorBlocked = false;
        auto const floor = [&](ai::LedgePoint& point)
        {
            float const z = map->GetHeight(bot->GetPhaseShift(), point.x, point.y, from.z + ai::kFollowIslandRiseYd,
                true, ai::kFollowIslandRiseYd + maxDrop);
            G3D::Vector3 mesh(point.x, point.y, z);
            if (z <= INVALID_HEIGHT || !PathTurnPointOnMesh(bot, mesh))
                return false;
            point = {mesh.x, mesh.y, mesh.z};
            return true;
        };
        auto const score = [&](ai::LedgePoint const& point) {
            G3D::Vector3 const p(point.x, point.y, point.z);
            float distance = (p - goal.getVector3()).squaredLength();
            if (trail)
                for (auto const& step : trail->steps)
                    distance = std::min(distance, (p - G3D::Vector3(step.x, step.y, step.z)).squaredLength());
            return distance;
        };
        bool const moved = ai::TryFollowIslandLanding({from.x, from.y, from.z}, {goal.x, goal.y, goal.z},
            connected, floor, score, [&](ai::LedgePoint const& p) { return walk({p.x, p.y, p.z}, true); }, maxDrop);
        if (!connected)
            movement.followIslandStep.Probed(now, moved ? ai::LedgeProbeResult::Stepped : ai::LedgeProbeResult::NoFloor);
        if (!connected && !moved)
            ai::NoteFollowPlace(bot, leader, from.x, from.y, from.z, "follow-island-no-floor");
        return moved;
    }

    if (trail)
        for (auto const& step : trail->steps)
        {
            G3D::Vector3 point(step.x, step.y, step.z);
            if ((point - from).length() <= range && PathTurnPointOnMesh(bot, point) && walk(point, true))
                return true;
        }

    if (unsupportedStart && std::fabs(start.z - goal.z) <= ai::kGroundDepartureYd)
    {
        float const remaining = (goal.getVector3() - from).length() - ai->GetRange("follow");
        float const minStep = std::max(1.0f, sPlayerbotAIConfig.targetPosRecalcDistance);
        for (float step = std::min(range, remaining); step >= minStep; step *= 0.5f)
        {
            auto const end = ai::GroundCrossingEnd(ai::GroundFollowPoint(bot), ai::GroundFollowPoint(leader), step);
            float const floor = ai::GroundCrossingFloor(bot, end.x, end.y, end.z);
            if (floor > INVALID_HEIGHT && walk({end.x, end.y, floor}, false))
                return true;
        }
    }

    std::vector<G3D::Vector3> points;
    {
        tbhost::travel::NavMeshQueryScope navMesh(bot->GetMapId(), bot->GetInstanceId());
        if (!navMesh.Ready())
            return false;
        auto const* query = navMesh.Query();
        dtQueryFilter filter;
        filter.setIncludeFlags(NAV_GROUND | NAV_ROAD);
        filter.setExcludeFlags(NAV_MAGMA_SLIME | NAV_GROUND_STEEP | NAV_WATER);
        float const center[] = {from.y, from.z, from.x};
        float const extent[] = {range, range, range};
        dtPolyRef polys[128];
        int count = 0;
        dtStatus const status = query->queryPolygons(center, extent, &filter, polys, &count, 128);
        if (dtStatusFailed(status) || dtStatusDetail(status, DT_BUFFER_TOO_SMALL))
            return false;
        for (int i = 0; i < count; ++i)
        {
            float point[3];
            if (dtStatusSucceed(query->closestPointOnPoly(polys[i], center, point, nullptr)))
                points.emplace_back(point[2], point[0], point[1]);
        }
    }
    std::sort(points.begin(), points.end(), [&](auto const& a, auto const& b)
    {
        return (a - from).squaredLength() < (b - from).squaredLength();
    });
    return std::any_of(points.begin(), points.end(), [&](auto const& point) { return walk(point, true); });
}

bool MovementAction::TryPlayerFollowGapHop(Player* leader)
{
    if (!ai::GroundFollowOnFoot(leader) || leader->IsFalling() || !bot->movespline->Finalized() ||
        bot->GetDistance(leader) <= ai->GetRange("follow") ||
        std::fabs(bot->GetPositionZ() - leader->GetPositionZ()) > ai::kGroundWalkCheckDz)
        return false;
    return TryGroundGapHop(leader, leader);
}

bool MovementAction::TryGroundGapHop(Player* leader, Unit* target)
{
    if (!bot->movespline->Finalized() ||
        std::fabs(bot->GetPositionZ() - target->GetPositionZ()) > ai::kGroundWalkCheckDz)
        return false;
    auto const* trail = FollowWalkTrail(ai, bot, leader);
    if (!trail)
        return false;
    WorldPosition const from(bot);
    WorldPosition const goal(target);
    auto const* landing = ai::OwnerGapLanding(*trail, {from.x, from.y, from.z}, {goal.x, goal.y, goal.z},
        [&](ai::TrailStep const& step)
        {
            float ground = step.z;
            return SameLevelFloorHeight(bot->GetMap(), step.x, step.y, step.z, ground, 1.5f) &&
                MapLineOfSight(bot->GetMap(), from.x, from.y, from.z + 0.5f, step.x, step.y, step.z + 0.5f) &&
                bot->IsWithinLOS(step.x, step.y, step.z + bot->GetCollisionHeight(), LINEOFSIGHT_ALL_CHECKS);
        });
    if (!landing)
        return false;
    WorldPosition const end(from.GetMapId(), landing->x, landing->y, landing->z);
    std::vector<WorldPosition> const leg{from, end};
    auto const points = from.toPointsArray(leg);
    bool const follows = target == leader;
    LeashSourceScope const leashScope(*this, follows ? StandLeashSource::Follow : StandLeashSource::HostileReach);
    LeashOrderScope const leashOrder(*this, !follows && ai::StandPullPlayerOrdered(ai, target) ?
        target->GetGUID() : ObjectGuid());
    uint32 const before = bot->movespline->GetId();
    return (follows || ai::FightTetherAllowsPointForTarget(ai, bot, target, end.x, end.y, end.z)) &&
        !IsHazardNearPosition(end) && !ai::HealSightWalkWakes(ai, bot, end, &points, follows) &&
        MoveTo2(end, false, false, false, false, nullptr, follows ? "move_follow" : "move_reach",
            &leg, false, false, follows ? leader : nullptr, true) &&
        bot->movespline->GetId() != before && !bot->movespline->Finalized();
}

bool MovementAction::AttackGroundFightTarget(Player* leader, Unit* target)
{
    return AttackAction(ai, "ground fight recovery").Attack(leader, target);
}

bool MovementAction::RecoverGroundFight(Player* leader, Unit* target)
{
    if (!bot->IsValidAttackTarget(target) || target->FindMap() != bot->FindMap() ||
        ai->HasStrategy("stay", ai->GetState()) || ai->HasStrategy("guard", ai->GetState()))
        return false;
    bool const melee = ai->IsTank(bot) || (!ai->IsRanged(bot) && !ai->IsHeal(bot));
    if (!melee && bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS))
        return false;
    if (melee && bot->IsWithinMeleeRange(target) && bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS))
        return false;
    bool const meleeFloor = melee && PlayerDungeonGroundLeader(ai, bot);
    if (melee && !meleeFloor && ai->CanMove() && !ai::BossOwnerHoldsMeleeReach(ai, bot, target) &&
        ai::GroundFightHopTarget(bot, target) && TryGroundGapHop(leader, target))
    {
        AI_VALUE(LastMovement&, "last movement").groundFight.hopSpline = bot->movespline->GetId();
        return true;
    }

    CcGuard cc(ai);
    bool const canWalk = ai->CanMove();
    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "attackers"))
    {
        Unit* const other = ai->GetUnit(guid);
        if (!other || other == target || other->FindMap() != bot->FindMap() || !other->IsAlive() ||
            !other->IsInCombat() || !bot->IsValidAttackTarget(other) ||
            cc.IsHeldCcMark(other) || FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, other) ||
            AttackersValue::IsKeepoutSetAside(other, bot) || PossibleAttackTargetsValue::LeftAsImmune(other, bot))
            continue;
        if (ai::GroundFightReachable(bot, other, canWalk, sPlayerbotAIConfig.sightDistance,
                !meleeFloor && ai::GroundDropLeader(ai, bot)) &&
            !ai::PlayerChaseHeld(ai, bot, other) && AttackGroundFightTarget(leader, other))
        {
            AI_VALUE(LastMovement&, "last movement").groundFight.wakeAtRetry = false;
            return true;
        }
    }

    if (bot->GetVictim() == target)
        bot->AttackStop();
    return !meleeFloor && canWalk && !bot->IsNonMeleeSpellCast(true, false, true) && ai::GroundFollowOnFoot(leader) &&
        !leader->IsFalling() && bot->GetDistance(leader) > ai->GetRange("follow") && Follow(leader);
}

bool MovementAction::TryFollowDetour(Player* leader, Movement::PointsArray const& way)
{
    if (!CanJudgeFollowDetour(ai, bot, leader))
        return false;
    LaunchGuard const tryRoute = [&](Movement::PointsArray const& route) {
        return route.size() >= 2 && LaunchFollowRecovery(leader, route, "follow-detour");
    };
    return FollowDetourReplacement(ai, bot, leader, way, true, &tryRoute, nullptr, true).has_value();
}

bool MovementAction::LaunchFollowRecovery(Player* leader, Movement::PointsArray const& points, char const* reason)
{
    auto const route = WorldPosition(bot).fromPointsArray(points);
    auto savedGuard = std::move(launchGuard);
    launchGuard = [&](Movement::PointsArray const& launched)
    {
        bool const drop = launched.size() == 2 && ai::GroundDropLeader(ai, bot) &&
            !GroundWalkSupported(bot, nullptr, 1, 2, [&](int32 i) { return launched[i]; }) &&
            ai::GroundDropLine(bot, leader, launched.back());
        if (!drop && launched.size() != points.size())
            return false;
        G3D::Vector3 const start(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        if (drop)
        {
            if (!ai::GroundCrossingLineClear(bot, start, launched.back(), [&](G3D::Vector3 const& p)
                { return IsHazardNearPosition(WorldPosition(bot->GetMapId(), p.x, p.y, p.z)); }, true))
                return false;
        }
        else
            for (std::size_t i = 1; i < launched.size(); ++i)
                if (!FollowGroundLineClear(ai, bot, i == 1 ? start : launched[i - 1], launched[i]))
                    return false;
        return !savedGuard || savedGuard(launched);
    };
    uint32 const before = bot->movespline->GetId();
    LeashSourceScope const leashScope(*this, ai::StandLeashSource::Follow);
    bool const moved = MoveTo2(route.back(), false, false, false, false, nullptr, "move_follow",
        &route, true, true, leader, true);
    launchGuard = std::move(savedGuard);
    if (!moved || !dispatchLaunched || bot->movespline->GetId() == before || bot->movespline->Finalized())
        return false;

    auto& movement = AI_VALUE(LastMovement&, "last movement");
    movement.directFollowerSplineId = bot->movespline->GetId();
    auto const& end = bot->movespline->FinalDestination();
    ai::NoteFollowPlace(bot, leader, end.x, end.y, end.z, reason);
    return true;
}

std::string MovementAction::RunFollowStallState() const
{
    return "flags " + std::to_string(static_cast<uint32>(bot->m_movementInfo.GetMovementFlags())) +
        " stand " + std::to_string(static_cast<uint32>(bot->GetStandState())) +
        " finalized " + std::to_string(bot->movespline->Finalized()) +
        " rooted " + std::to_string(bot->HasUnitState(UNIT_STATE_ROOT)) +
        " stunned " + std::to_string(bot->HasUnitState(UNIT_STATE_STUNNED)) +
        " confused " + std::to_string(bot->HasUnitState(UNIT_STATE_CONFUSED)) +
        " noFreeMove " + std::to_string(bot->HasUnitState(UNIT_STAT_NO_FREE_MOVE)) +
        " distracted " + std::to_string(bot->HasUnitState(UNIT_STATE_DISTRACTED)) +
        " castingBlocksMove " + std::to_string(bot->IsMovementPreventedByCasting()) +
        " runSpeed " + std::to_string(bot->GetSpeed(MOVE_RUN)) +
        " walkSpeed " + std::to_string(bot->GetSpeed(MOVE_WALK));
}

void MovementAction::NoteRunFollowStall(Unit* target, WorldPosition const& point, char const* event,
    char const* reason, std::string state, RunFollowLaunch const* prior)
{
    auto const launch = [](RunFollowLaunch const& sample)
    {
        return " points " + std::to_string(sample.points) + " length " + std::to_string(sample.length) +
            " launchMs " + std::to_string(sample.launchMs);
    };
    if (state.empty())
        state = RunFollowStallState();
    state += " reason ";
    state += reason;
    state += launch(runFollowLaunch);
    if (prior)
        state += " priorFollow" + launch(*prior);
    TortoiseBots::RunTraceService::Instance().NoteFollowPlace(bot, target, point.x, point.y, point.z, event, state.c_str());
}

bool MovementAction::WalkRunFollowUnstick(Unit* target, std::optional<RunFollowUnstickWatch::Point>& retryPoint)
{
    WorldPosition const start(bot);
    auto const retry = retryPoint;
    retryPoint.reset();
    auto const prior = runFollowLaunch;
    runFollowLaunch = {};
    std::string const state = recordRunFollowLaunch ? RunFollowStallState() : std::string();
    auto const note = [&](WorldPosition const& point, char const* outcome)
    {
        if (recordRunFollowLaunch)
            NoteRunFollowStall(target, point, "follow-unstick", outcome, state, &prior);
    };

    WorldPosition goal;
    if (retry)
        goal = WorldPosition(start.GetMapId(), retry->x, retry->y, retry->z);
    else
    {
        auto const path = WorldPosition(target).getPathStepFrom(start, bot);
        auto const next = std::find_if(path.begin(), path.end(),
            [&](WorldPosition const& p) { return p.distance(start) >= 3.0f; });
        if (next == path.end())
        {
            note(start, "no-path");
            return false;
        }
        WorldPosition const& previous = next == path.begin() ? start : *std::prev(next);
        float const fraction = std::min(1.0f, (5.0f - previous.distance(start)) / previous.distance(*next));
        goal = previous + (*next - previous) * fraction;
    }
    if (!SameLevelFloorHeight(bot->GetMap(), goal.x, goal.y, goal.z, goal.z, 1.0f) ||
        ai::FormationWalkRefused(ai, bot, goal.x, goal.y, goal.z) || ai::LeadWayWaitBeforeWalk(ai, bot) ||
        ai::FollowShutDoorWaitBeforeFollow(ai, bot, goal.x, goal.y, goal.z))
    {
        note(goal, retry ? "point-refused" : "refused");
        return false;
    }

    auto& movement = AI_VALUE(LastMovement&, "last movement");
    movement.ClearRoute();
    movement.splineId = 0;
    movement.plannedRouteSplineId = 0;
    movement.directFollowerSplineId = 0;
    movement.runFollowSplineId = 0;
    movement.followShutDoor.pointSplineId = 0;
    movement.plannedRouteSplineEndSet = false;
    ai->StopMoving(false);
    bot->SetStandState(UNIT_STAND_STATE_STAND);

    auto savedGuard = std::move(launchGuard);
    launchGuard = [&](Movement::PointsArray const& points)
    {
        if (points.size() < 2)
            return false;
        float const reach = (points.back() - start.getVector3()).length();
        if (reach < 3.0f || reach > 6.0f || (savedGuard && !savedGuard(points)))
            return false;
        if (retry && (points.size() != 2 || (points.back() - goal.getVector3()).squaredLength() > 0.0001f))
            return false;
        for (std::size_t i = 1; i < points.size(); ++i)
            if (!FollowGroundLineClear(ai, bot, points[i - 1], points[i]))
                return false;
        return true;
    };
    LeashSourceScope const leashScope(*this, ai::StandLeashSource::Follow);
    ai::FollowShutDoorWalkScope const doorWalk(ai, bot);
    uint32 const before = bot->movespline->GetId();
    dispatchLaunched = false;
    bool accepted;
    if (retry)
    {
        std::vector<WorldPosition> const route{start, goal};
        runUnstickPointWalk = true;
        accepted = MoveTo2(goal, false, false, false, false, nullptr, "move_follow",
            &route, true, true, nullptr, true, false, true);
        runUnstickPointWalk = false;
    }
    else
        accepted = WalkChecked(goal, false, true, true, nullptr, false, true);
    launchGuard = std::move(savedGuard);
    if (!retry && accepted && !dispatchLaunched)
        retryPoint = RunFollowUnstickWatch::Point{goal.x, goal.y, goal.z};
    bool const moved = accepted && dispatchLaunched && bot->movespline->GetId() != before && !bot->movespline->Finalized();
    if (moved)
        movement.directFollowerSplineId = movement.followShutDoor.pointSplineId = bot->movespline->GetId();
    note(goal, retry ? (moved ? "point-launched" : "point-refused") : (moved ? "launched" : "refused"));
    return moved;
}

bool MovementAction::TryFollowStartAside(Player* leader)
{
    G3D::Vector3 const start(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    G3D::Vector3 const goal(leader->GetPositionX(), leader->GetPositionY(), leader->GetPositionZ());
    float const bearing = std::atan2(goal.y - start.y, goal.x - start.x);
    for (float const yards : {2.0f, 5.0f})
        for (float const side : {-1.0f, 1.0f})
        {
            G3D::Vector3 point(start.x - side * yards * std::sin(bearing),
                start.y + side * yards * std::cos(bearing), start.z);
            if (!SameLevelFloorHeight(bot->GetMap(), point.x, point.y, start.z, point.z, 1.5f) ||
                !FollowGroundLineClear(ai, bot, start, point))
                continue;
            PathGenerator probe(bot);
            WorldPosition::ExcludeSteepSlopes(probe);
            if (!probe.CalculatePath(point.x, point.y, point.z, goal.x, goal.y, goal.z, false) ||
                probe.GetPathType() != PATHFIND_NORMAL)
                continue;
            auto const& path = probe.GetPath();
            if (path.size() < 2 || (path.front() - point).length() > 1.0f || (path.back() - goal).length() > 2.0f)
                continue;
            Movement::PointsArray route{start, point};
            if ((path.front() - point).length() > 0.01f)
                route.push_back(path.front());
            route.insert(route.end(), std::next(path.begin()), path.end());
            if (LaunchFollowRecovery(leader, route, "follow-recovery-aside"))
                return true;
        }
    return false;
}

std::optional<bool> MovementAction::RecoverPlayerFollow(Unit* target, WorldPosition const* retryDestination,
    bool refusedWalkRescue)
{
    auto& movement = AI_VALUE(LastMovement&, "last movement");
    Player* const leader = ai::GroundFollowLeader(ai, bot, target);
    if (!CanJudgeFollowDetour(ai, bot, leader) || !ai::GroundFollowOnFoot(leader) || leader->IsFalling() ||
        !ai->CanMove() || ai::ExitLatchBlocks(ai, bot) || ai->IsFollowDrinkHold() ||
        ai->HasStrategy("stay", ai->GetState()) || ai::FollowBlockedByCast(bot->IsNonMeleeSpellCast(false, true, true)) ||
        (!refusedWalkRescue && !(movement.gapFloorBlocked && movement.gapBlocked == leader->GetGUID()) &&
            bot->GetDistance(leader) <= ai->GetRange("follow") &&
            std::fabs(bot->GetPositionZ() - leader->GetPositionZ()) <= ai::kGroundWalkCheckDz))
        return std::nullopt;
    if (!refusedWalkRescue && RefusedFollowWalkPending(target))
        return false;
    bool const refused = movement.gapBlocked == leader->GetGUID() || movement.moveFailReason == MOVE_FAIL_NO_LAND_PATH ||
        movement.moveFailReason == MOVE_FAIL_EMPTY_ROUTE || movement.moveFailReason == MOVE_FAIL_DISPATCH_SHORT ||
        movement.moveFailReason == MOVE_FAIL_SHORTCUT_EMPTY;
    if (!retryDestination && !refused)
        return std::nullopt;
    uint32 const now = WorldTimer::getMSTime();
    if (!refusedWalkRescue && movement.gapFloorBlocked && ai::HoldRefusedDungeonFormation(ai, bot, target))
        return false;
    auto const goal = ai::GroundFollowPoint(leader);
    if (!refusedWalkRescue && movement.gapBlocked == leader->GetGUID() &&
        !movement.followRefusal.ProbeDue(now, goal.x, goal.y, goal.z))
        return false;
    if (!bot->movespline->Finalized())
    {
        if (!retryDestination || bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != FOLLOW_MOTION_TYPE)
            return false;
        ai->StopMoving();
        if (!bot->movespline->Finalized())
            return false;
    }
    movement.BlockFollow(leader->GetGUID());
    movement.followRefusal.Probed(now, goal.x, goal.y, goal.z);
    if (auto* retryTrail = refusedWalkRescue ? FollowWalkTrail(ai, bot, leader) : nullptr)
        retryTrail->ground = {};
    if (std::optional<bool> floorReaches; TryFollowGroundTrail(leader, floorReaches))
        return true;

    std::vector<ai::StandPullIdlePack> packs;
    if (refusedWalkRescue)
        ai::CollisionIdlePacksRead(ai, bot, packs);
    auto savedGuard = std::move(launchGuard);
    launchGuard = [&](Movement::PointsArray const& line)
    {
        if (refusedWalkRescue)
        {
            if (FollowWalkWakesIdlePack(bot, line, packs))
                return false;
            auto const* trail = FollowWalkTrail(ai, bot, leader);
            for (std::size_t i = 1; i < line.size(); ++i)
                if (!RefusedFollowLineClear(movement.refusedFollowWalk, line[i - 1], line[i], trail))
                    return false;
        }
        return (followRim || FollowRouteClear(ai, bot, line, leader, {}, false, followIsland)) && (!savedGuard || savedGuard(line));
    };
    LeashSourceScope const leashScope(*this, ai::StandLeashSource::Follow);
    auto const tryDestination = [&]
    {
        if (!retryDestination)
            return false;
        WorldPosition spot = *retryDestination;
        auto const read = ai::PlayerDungeonFollowSpot(ai, bot, spot, false);
        if (read == ai::FormationSlotRead::Waiting || read == ai::FormationSlotRead::NoSpot ||
            ai::FormationWalkRefused(ai, bot, spot.x, spot.y, spot.z))
            return false;
        uint32 const before = bot->movespline->GetId();
        return MoveTo2(spot, false, false, false, false, nullptr, "move_follow",
            nullptr, false, false, target, true) && dispatchLaunched && bot->movespline->GetId() != before &&
            !bot->movespline->Finalized();
    };
    auto const tryTrail = [&](Player* guide, ai::OwnerTrail const* trail, char const* reason)
    {
        if (!trail || !CanReadFollowTrail(bot, guide))
            return false;
        auto const route = FollowDetourReplacement(ai, bot, guide, {}, false, nullptr, trail);
        return route && LaunchFollowRecovery(leader, *route, reason);
    };
    auto const tryRecovery = [&]
    {
        if (TryFollowFromOffMesh(leader, true))
            return true;
        // Off the walking mesh (a deck) every planned path starts below his feet: only the checked straight ways count.
        if (ai::GroundCoreStartBlocked(bot))
            return TryFollowFromOffMesh(leader) ||
                tryTrail(leader, FollowWalkTrail(ai, bot, leader), "follow-recovery-player");
        if (tryTrail(leader, FollowWalkTrail(ai, bot, leader), "follow-recovery-player") || TryPlayerFollowGapHop(leader))
            return true;
        if (bot->GetMap()->IsNonRaidDungeon())
            for (Player* peer : LiveGroupMembers(bot->GetGroup()))
            {
                if (peer == bot || peer == leader || !peer->IsInWorld() || peer->FindMap() != bot->FindMap() ||
                    peer->IsInCombat() || peer->GetExactDist(leader) + 2.0f >= bot->GetExactDist(leader))
                    continue;
                auto* const peerAI = PlayerbotAIStorage::Instance().GetAI(peer);
                if (peerAI && tryTrail(peer, peerAI->GetRecentFollowTrail(), "follow-recovery-party"))
                    return true;
            }
        return TryFollowStartAside(leader) || StepDownOffLedge(target ? target : leader, true);
    };
    bool const moved = (!refused && tryDestination()) || tryRecovery() || (refused && tryDestination());
    launchGuard = std::move(savedGuard);
    if (moved)
    {
        movement.directFollowerSplineId = bot->movespline->GetId();
        movement.ClearFollowRefusal();
        if (refusedWalkRescue)
            movement.refusedFollowWalk = {};
        movement.formationStation.ResetFloorChecks();
        return true;
    }
    if (movement.followRefusal.CanTell(now) && movement.gapWaitSaid != leader->GetGUID())
    {
        movement.gapWaitSaid = leader->GetGUID();
        ai->TellPlayerNoFacing(leader, "I cannot find a safe way to you. I will wait here.");
    }
    return false;
}

// The default 45-degree tolerance could overlap rear slots or accept a spot in front.
static constexpr float kBehindChaseTolerance = M_PI_F / 60.0f;
// The zero-offset chase discards the angle. This offset stays within melee reach.
static constexpr float kBehindMeleeChaseDistance = 0.5f;

std::optional<bool> MovementAction::MeshHoleUnitWalk(Unit* target, float stopDistance, float spellRange, bool follow,
    std::function<bool()> const& inReach)
{
    if (bot->GetMapId() != mesh::kShadowfangKeep || !target || !target->IsInWorld() ||
        target->FindMap() != bot->FindMap())
        return std::nullopt;
    if (!follow && !sServerFacade.IsHostileTo(bot, target))
        return std::nullopt;

    PullStrategy const* const pull = getName() == "reach pull" ? PullStrategy::Get(ai) : nullptr;
    bool const body = pull && pull->GetPullActionName() == "reach pull";
    if (pull)
        spellRange = stopDistance = body ? 0.0f : pull->GetRange();
    if (getName() == "reach melee")
        spellRange = stopDistance = 0.0f;
    WorldPosition destination(target);
    bool redirected = false;
    if (auto const result = PrepareMeshHoleWalk(ai, bot, destination, getName().c_str(), redirected,
            launchGuard ? &launchGuard : nullptr, false, follow ? nullptr : target,
            stopDistance, spellRange, pull ? std::function<bool()>{} : inReach, false))
        return result;
    if (!redirected)
        return std::nullopt;
    return MoveTo2(destination, false, false, false, false, nullptr, follow ? "move_follow" : "move_reach",
        nullptr, false, false, nullptr, false, false, true);
}

bool MovementAction::GuardedChase(Unit* target, float distance, float angle, bool behind)
{
    if (ai::GroundFightApproachBlocked(ai, target, true) || GroundFloorMissing(ai, bot))
        return false;
    if (Player* const leader = GroundWalkLeader(ai, bot); leader && ai::GroundCoreStartBlocked(bot))
    {
        auto const motion = bot->GetMotionMaster()->GetCurrentMovementGeneratorType();
        if (motion == FOLLOW_MOTION_TYPE || motion == CHASE_MOTION_TYPE)
            ai->StopMoving();
        return TryFollowFromOffMesh(leader);
    }
    if (!sServerFacade.IsHostileTo(bot, target) && ai->KeepTrackedShore())
        return true;
    if (target->GetMap() == bot->GetMap() && ai::RunWalkDoorGate(ai, bot))
    {
        if (distance > 0.0f || !bot->IsWithinMeleeRange(target) || !bot->IsWithinLOSInMap(target))
        {
            float x, y, z;
            float const bearing = distance > 0.0f ? target->ToAbsoluteAngle(angle) : target->GetAbsoluteAngle(bot);
            target->GetNearPoint(bot, x, y, z, std::max(0.0f, distance), bearing);
            if (ai::RunTargetWalkCrossesShutDoor(ai, bot, x, y, z, getName().c_str()))
                return MoveTo(target->GetMapId(), x, y, z);
        }
        AI_VALUE(LastMovement&, "last movement").runDoorAction = getName();
    }
    if (auto const result = MeshHoleUnitWalk(target, distance, std::max(distance, MeshHoleSpellRange())))
        return *result;
    ai::RememberPlayerGroundWalk(ai);
    if (behind)
    {
        bot->GetMotionMaster()->MoveChase(target, ChaseRange(distance), ChaseAngle(angle, kBehindChaseTolerance));
        behindChaseTarget = target->GetGUID();
    }
    else
    {
        MoveChaseCompat(*bot->GetMotionMaster(), target, distance, angle);
        behindChaseTarget.Clear();
    }
    if (bot->GetMap()->IsNonRaidDungeon())
        AI_VALUE(LastMovement&, "last movement").playerChaseWait.chaseTarget =
            playerOrder ? ObjectGuid() : target->GetGUID();
    return true;
}

bool MovementAction::Follow(Unit* target, float distance, float angle)
{
    if (TortoiseBots::bg::BgObjectiveWalkHolds(bot))
        return false;
    LeashSourceScope const leashScope(*this, ai::StandLeashSource::Follow);
    // #1265: the way out of a damaging liquid is under way: the follow waits.
    if (ai::ExitLatchBlocks(ai, bot))
        return true;
    bool sunkRunGoal = false;
    // TortoiseBots.Run.FollowShutDoorWaitSec: before a follow starts, with the route it would take.
    if (target && target != bot && target->IsInWorld() && target->GetMapId() == bot->GetMapId())
    {
        float destX = target->GetPositionX(), destY = target->GetPositionY(), destZ = target->GetPositionZ();
        if (distance > 0.0f)
            StandLeashFollowDestination(target, bot, distance, angle, destX, destY, destZ);
        sunkRunGoal = CorrectRunFollowGoal(target, destX, destY, destZ);
        if (ai::FollowShutDoorWaitBeforeFollow(ai, bot, destX, destY, destZ))
            return true;
        if (ai::LeadWayWaitBeforeWalk(ai, bot))
            return true;
    }
    ai::FollowShutDoorWalkScope const doorWalk(ai, bot);
    // A leader on the other level of a lift place (the Undercity floor under the Ruins, a mesa
    // top): ride the lift to him. The core's follow path otherwise walks down the shaft.
    if (target && !bot->GetTransport() && MoveToTravelTargetAction::FollowViaLift(ai, target))
        return true;
    // SideRoomGates: no native follow through a shut side-room gate, before the follow starts and before the already-following keep.
    if (target && target->IsInWorld() && target->GetMapId() == bot->GetMapId() &&
        ai::SideRoomWalkRefused(ai, bot, target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()))
        return false;
    if (!ai->IsSafe(target))
        return MoveTo2(target, false, false, false, false, nullptr, "move_follow");

    MotionMaster &mm = *bot->GetMotionMaster();

    distance = distance <= target->GetBoundingRadius() ? 0 : distance - target->GetBoundingRadius();

    if (bot->IsMounted() && !bot->IsInCombat() && bot->GetMap() && !bot->GetMap()->IsDungeon())
        distance += kMountedFollowSpacing;

    UpdateMovementState();

    if (FollowOnTransport(target))
        return true;

    WorldPosition botPos(bot);
    WorldPosition tarPos(target);

    if (target && target->IsInWorld() && target->GetMapId() == bot->GetMapId() && ai::FormationWalkGuardOn(ai, bot))
    {
        float slotX = 0.0f, slotY = 0.0f, slotZ = 0.0f;
        StandLeashFollowDestination(target, bot, distance, angle, slotX, slotY, slotZ);
        sunkRunGoal = CorrectRunFollowGoal(target, slotX, slotY, slotZ) || sunkRunGoal;
        if (ai::FormationWalkRefused(ai, bot, slotX, slotY, slotZ))
        {
            if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
                ai->StopMoving();
            return true;
        }
    }

    auto const* clouds = CloudsForWalk();
    if (clouds)
    {
        float x, y, z;
        StandLeashFollowDestination(target, bot, distance, angle, x, y, z);
        if (CloudWalkVerdict(clouds, x, y, z) != CloudWalk::Allow)
            return FollowOutsideCloud(target, x, y, z);
        sunkRunGoal = CorrectRunFollowGoal(target, x, y, z) || sunkRunGoal;
    }

    //Move to target corpse if alive.
    if (!target->IsAlive() && bot->IsAlive() && target->GetGUID().IsPlayer())
    {
        Player* pTarget = (Player*)target;

        Corpse* corpse = pTarget->GetCorpse();

        if (corpse)
        {
            WorldPosition cPos(corpse);

            if(botPos.fDist(cPos) > sPlayerbotAIConfig.spellDistance)
                return MoveTo(cPos.GetMapId(),cPos.getX(),cPos.getY(), cPos.getZ());
            return false;
        }
    }

    float tDist = botPos.fDist(tarPos);

    if (auto const swim = TrySwimApproach(target, distance + target->GetCombatReach() + bot->GetCombatReach(),
            "move_follow", true))
        return *swim;

    if (tDist > sPlayerbotAIConfig.sightDistance || (target->IsFlying() && !bot->IsFlying()) || target->IsInFlight())
    {
        if (target->GetGUID().IsPlayer())
        {
            Player* player = (Player*)target;

            if (ai->IsSafe(player))
            {
                if (PlayerbotAIStorage::Instance().GetAI(player)) //Try to move to where the bot is going if it is closer and in the same direction.
                {
                    WorldPosition longMove = PAI_VALUE(WorldPosition, "last long move");

                    if (longMove)
                    {
                        return MoveTo(longMove.GetMapId(), longMove.getX(), longMove.getY(), longMove.getZ());
                    }
                }
            }

        }
        if (!target->IsInFlight()/* || bot->GetTransport()*/)
        {
            if (ai::PlayerDungeonHasShutDoor(ai, bot) ||
                (!bot->IsInCombat() && !target->IsInCombat() && PlayerDungeonGroundLeader(ai, bot) == target &&
                    ai::GroundFollowOnFoot(target->ToPlayer()) && !target->IsFalling()))
                return GuardedFollow(target, 0.0f, angle);
            return MoveTo(target, ai->GetRange("follow"), "follow");
        }
    }

    // Handle water transition
    {
        bool targetInWater = (tarPos.isInWater() || tarPos.isUnderWater()) && !botPos.isInWater() && !botPos.isUnderWater();
        bool selfInWater = (botPos.isInWater() || botPos.isUnderWater()) && !tarPos.isInWater() && !tarPos.isUnderWater();
        bool targetOnSurface = botPos.isUnderWater() && tarPos.isInWater() && !tarPos.isUnderWater();
        bool selfOnSurface = tarPos.isUnderWater() && botPos.isInWater() && !botPos.isUnderWater();
        if ((targetInWater || selfInWater || targetOnSurface || selfOnSurface) && !(tarPos.isUnderWater() && botPos.isUnderWater()))
        {
            // in or out of water
            WorldPosition moveToPos = (targetInWater || selfOnSurface) ? tarPos : botPos;
            Unit* targetToCheck = (targetInWater || selfOnSurface) ? target : bot;
            if (const TerrainInfo* terrain = moveToPos.GetTerrain())
            {
                float bottom = const_cast<TerrainInfo*>(terrain)->GetStaticHeight(PhasingHandler::GetEmptyPhaseShift(), terrain->GetId(), moveToPos.getX(), moveToPos.getY(), moveToPos.getZ());
                float waterLevel = const_cast<TerrainInfo*>(terrain)->GetWaterOrGroundLevel(PhasingHandler::GetEmptyPhaseShift(), terrain->GetId(), moveToPos.getX(), moveToPos.getY(), moveToPos.getZ(), &bottom, true);
                bool canSwimToTarget = selfOnSurface && botPos.IsInLineOfSight(tarPos);
                moveToPos.setZ(waterLevel);
                if (waterLevel > -200000.0f && waterLevel > bottom)
                {
                    PathGenerator pathfinder(bot);
                    WorldPosition::ExcludeSteepSlopes(pathfinder);
                    //Use standard pathfinder to find a route.
                    WorldPosition prevPoint = botPos;
                    pathfinder.CalculatePath(moveToPos.getX(), moveToPos.getY(), moveToPos.getZ(), tarPos.getX(), tarPos.getY(), tarPos.getZ());
                    Movement::PointsArray const& pathPoints = pathfinder.GetPath();
                    if (pathPoints.size() >= 2)
                    {
                        if ((selfInWater || targetOnSurface) && ai->PlayerDungeonSwimFollow(target))
                        {
                            auto const route = botPos.fromPointsArray(pathPoints);
                            float const stop = distance + target->GetCombatReach() + bot->GetCombatReach();
                            if (auto const swim = PlayerSwimShortcut(target, botPos, route, "move_follow", stop))
                                return *swim;
                        }
                        for (uint32 i = 1; i < pathPoints.size() - 1; i++)
                        {
                            WorldPosition pathPoint(bot->GetMapId(), pathPoints[i].x, pathPoints[i].y, pathPoints[i].z);
                            if (selfInWater)
                            {
                                if (pathPoint.isInWater())
                                {
                                    prevPoint = pathPoint;
                                    continue;
                                }
                                if (!MoveTo(prevPoint))
                                {
                                    return MoveTo(pathPoint);
                                }
                                return true;
                            }
                        }
                    }
                    moveToPos = tarPos;
                    return MoveTo(moveToPos);
                }
            }
        }
    }

    bot->SetEmoteState(EMOTE_ONESHOT_NONE);
    if (bot->GetStandState() != UNIT_STAND_STATE_STAND)
        bot->SetStandState(UNIT_STAND_STATE_STAND);

    if (bot->IsNonMeleeSpellCast(true))
    {
        ai::LogCastCancelStop(ai, "follow");
        bot->CastStop();
        ai->InterruptSpell(true, "follow");
    }

    AI_VALUE(LastMovement&, "last movement").Set(target);
    ClearIdleState();

    // Creature aura keep-out: never follow into a listed creature's hazard.
    // Checked before the native follow continues, so a running follow is
    // stopped at the edge too; normal follow resumes once the goal is clear.
    if (sPlayerbotAIConfig.avoidCreatureAuras && HoldFollowOutsideKeepout(target, distance, angle))
        return true;

    // Magma guard (MagmaHazardPolicy.h, RFC first-bridge deaths 2026-11-13):
    // the native follow is not magma-sampled, and the core puts its slot on
    // the navmesh, which calls a shallow lava shelf plain ground. The slot is
    // probed at the z the core will move the bot to (its own clamp, 2 yd into
    // the magma over a thin floor, RFC 2026-11-14): a sinking slot is walked
    // at the dry navmesh z by the module, never held, and the native follow
    // resumes at the caller's distance and angle once the slot clears
    // (PlanMagmaFollow, RestoreFollow).
    // Checked before the FOLLOW_MOTION_TYPE early return, so a follow already
    // running is re-checked too.
    if (HoldFollowOutOfMagma(target, distance, angle))
        return true;

    // dmn-r11 (Codex r11 high 1, Opus F4): the native follow plans its own route like the core chase: under the stand pull's leash, with an
    // idle pack near its line to the target, no native follow starts or goes on: the guarded walk to the follow slot takes its place.
    // The follow's own edge rule sits here, not only in FollowAction::Execute: every caller of Follow() (the flee to the master among them)
    // meets it, so the supervision does not end a follow its caller starts again every tick.
    // r21: the walk is to the formation slot, not to the followed unit, so the edge rule asks the slot: a leader standing inside the stand
    // used to pass its follower a slot past the edge with both checks clear.
    // The slot costs a GetNearPoint probe on every follow: only a member the leash holds can have the judge answer anything but
    // Allow, so an ordinary follower never computes it.
    bool const leashHolds = target->IsInWorld() && target->GetMapId() == bot->GetMapId() && ai::StandLeashHoldsMember(ai, bot);
    float slotX = 0.0f, slotY = 0.0f, slotZ = 0.0f;
    if (leashHolds)
    {
        StandLeashFollowDestination(target, bot, distance, angle, slotX, slotY, slotZ);
        sunkRunGoal = CorrectRunFollowGoal(target, slotX, slotY, slotZ) || sunkRunGoal;
        StandLeashMoveVerdict const followVerdict = ai::StandLeashJudgeDestination(ai, bot, StandLeashSource::Follow, slotX, slotY, slotZ);
        if (followVerdict.move == StandLeashMove::Hold)
            return false;
        if (followVerdict.move == StandLeashMove::ToEdge)
            return MoveTo(bot->GetMapId(), followVerdict.x, followVerdict.y, followVerdict.z);
        if (ai::StandLeashCoreChaseHeld(ai, bot, target->GetGUID(), slotX, slotY, slotZ))
            return StandLeashGuardedFollow(slotX, slotY, slotZ);
    }

    // The core follow picks its spot itself and keeps picking while the leader turns: beside an instance exit the module
    // walks a checked spot instead (ExitTriggerSpotPolicy.h). Before the early return below, so a running follow ends too.
    if (HoldFollowOutOfExit(target, distance, angle))
        return true;

    // Run trace only: the spot this follow walks to (the core keeps it to itself).
    if (TortoiseBots::RunTraceService::Instance().Active() && target->IsInWorld() && target->GetMapId() == bot->GetMapId())
    {
        float spotX = 0.0f, spotY = 0.0f, spotZ = 0.0f;
        StandLeashFollowDestination(target, bot, distance, angle, spotX, spotY, spotZ);
        ai::NoteFollowPlace(bot, target, spotX, spotY, spotZ, "follow");
    }

    auto const walkToLeadFeet = [&]
    {
        ai::NoteFollowPlace(bot, target, tarPos.x, tarPos.y, tarPos.z, "follow-run-feet");
        return MoveTo2(tarPos, false, false, false, false, nullptr, "move_follow", nullptr, false, false, target);
    };
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
    {
        Unit* currentTarget = sServerFacade.GetChaseTarget(bot);
        // The Penqle generator intentionally keeps its requested angle and
        // offset private. The public target/current-motion contract is enough
        // to let the native generator continue; repeatedly replacing it while
        // following causes jitter and defeats the follow dead-zone.
        if (currentTarget && currentTarget->GetGUID() == target->GetGUID())
        {
            if (ai::PlayerDungeonHasShutDoor(ai, bot))
                return GuardedFollow(target, distance, angle);
            if (sunkRunGoal)
                return walkToLeadFeet();
            return InWaterForApproach(bot) && WaterMovementLive(target, true);
        }
    }

    // A follower stranded on a dungeon navmesh island (a dais the core follow
    // cannot leave) steps down off the edge; see StepDownOffLedge. After the
    // follow-generator guard above: an active follow move is still closing the
    // gap and must not be cleared for a new spline every tick.
    if (tDist > distance + 3.0f && StepDownOffLedge(target))
        return true;

    // Find jump shortcut
    if (ai->HasStrategy("follow jump", BotState::BOT_STATE_NON_COMBAT) && ai->AllowActivity())
    {
        WorldPosition botPos(bot);
        if (!botPos.isInWater())
        {
            bool tryJump = ai->DoSpecificAction("jump::follow", Event(), true);
            if (tryJump)
                return true;
        }
    }

    // A floor-sink guard for dungeon follow: ForeverCore's FollowMovementGenerator
    // recomputes the slot with GetNearPoint + UpdateAllowedPositionZ and can place
    // the follower off a WMO ledge or clamp it under the floor. Try side offsets
    // when the rear slot hangs off a turn/ledge so Follow keeps moving instead of stalling,
    // and preserve the resolved slot offset on thin WMO decks instead of collapsing on target.
    if (bot->GetMap() && bot->GetMap()->IsDungeon() && !bot->IsFlying() && !bot->IsInFlight() &&
        !bot->GetTransport() && !bot->IsInWater() && !bot->IsUnderWater() &&
        !bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING) && !sServerFacade.IsUnderwater(bot) &&
        !target->GetTransport() && !target->IsInWater() && !target->IsUnderWater() && distance > 0.0f)
    {
        auto evalSlot = [&](float candAngle, float& outFx, float& outFy, float& outFloorZ, bool& outSameFloor, float& outClampedZ)
        {
            float fz = 0.0f;
            StandLeashFollowDestination(target, bot, distance, candAngle, outFx, outFy, fz);
            outFloorZ = target->GetPositionZ();
            outSameFloor = SameLevelFloorHeight(bot->GetMap(), outFx, outFy, target->GetPositionZ(), outFloorZ);
            outClampedZ = outSameFloor ? outFloorZ : target->GetPositionZ();
            bot->UpdateAllowedPositionZ(outFx, outFy, outClampedZ);
            return !outSameFloor || (target->GetPositionZ() - outClampedZ > kMaxWaypointDrop);
        };

        float fx = 0.0f, fy = 0.0f, slotFloorZ = target->GetPositionZ(), clampedSlotZ = target->GetPositionZ();
        bool slotSameFloor = false;
        bool slotSinks = evalSlot(angle, fx, fy, slotFloorZ, slotSameFloor, clampedSlotZ);
        if (slotSinks)
        {
            float const altOffsets[] = { M_PI_F / 4.0f, -M_PI_F / 4.0f, M_PI_F / 2.0f, -M_PI_F / 2.0f };
            for (float const delta : altOffsets)
            {
                float altX = 0.0f, altY = 0.0f, altFloorZ = 0.0f, altClampedZ = 0.0f;
                bool altSameFloor = false;
                if (!evalSlot(angle + delta, altX, altY, altFloorZ, altSameFloor, altClampedZ))
                {
                    angle += delta;
                    fx = altX;
                    fy = altY;
                    clampedSlotZ = altClampedZ;
                    slotSinks = false;
                    break;
                }
            }
        }
        if (slotSinks)
        {
            if (tDist > distance + sPlayerbotAIConfig.targetPosRecalcDistance)
            {
                float destX = slotSameFloor ? fx : target->GetPositionX();
                float destY = slotSameFloor ? fy : target->GetPositionY();
                float destZ = slotSameFloor ? slotFloorZ : target->GetPositionZ();
                CorrectRunFollowGoal(target, destX, destY, destZ);
                if (!CloudWalkAppliesTo(PlayerbotAI::IsHeal(bot, true)) && !clouds)
                    return MoveTo(target->GetMapId(), destX, destY, destZ, false, false, false, false, "move_follow");
                return MoveTo2(WorldPosition(target->GetMapId(), destX, destY, destZ),
                    false, false, false, false, nullptr, "move_follow", nullptr, false, false, target);
            }
            if (slotSameFloor)
                return true;
        }
        if (CloudWalkVerdict(clouds, fx, fy, clampedSlotZ) != CloudWalk::Allow)
            return FollowOutsideCloud(target, fx, fy, clampedSlotZ);
        sunkRunGoal = CorrectRunFollowGoal(target, fx, fy, clampedSlotZ);
    }

    if (sunkRunGoal)
        return walkToLeadFeet();
    return GuardedFollow(target, distance, angle);
}

bool MovementAction::FollowOutsideCloud(Unit* target, float x, float y, float z)
{
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
        ai->StopMoving();
    CorrectRunFollowGoal(target, x, y, z);
    return MoveTo2(WorldPosition(target->GetMapId(), x, y, z),
        false, false, false, false, nullptr, "move_follow", nullptr, false, false, target);
}

bool MovementAction::HoldFollowOutOfExit(Unit* target, float distance, float angle)
{
    float const radius = distance + target->GetCombatReach() + bot->GetCombatReach();
    if (bot->GetTransport() || !ai::FollowNearExit(bot, target, radius))
        return false;

    float x = 0.0f, y = 0.0f, z = 0.0f;
    target->GetNearPoint(bot, x, y, z, distance, target->ToAbsoluteAngle(angle));
    bool const spot = ai::FinalizeFollowSpot(bot, bot->GetMap(), target->GetPositionX(), target->GetPositionY(),
        target->GetPositionZ(), x, y, z);
    if (!spot || bot->GetExactDist2d(x, y) <= ai::kFormationStationExitYd)
    {
        ai->StopMoving();
        return true;
    }
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
        ai->StopMoving();
    MoveTo(bot->GetMapId(), x, y, z, false, false, false, false, "move_follow");
    return true;
}

bool MovementAction::HoldFollowOutsideKeepout(Unit* target, float distance, float angle)
{
    // Follow goal: the slot the native follow aims for (target position plus
    // `distance` at `angle` off the target's facing), else the target itself.
    // Bands and hysteresis: PlanCreatureAuraFollow (CreatureAuraKeepoutPolicy.h).
    float const slotAngle = target->GetOrientation() + angle;
    float const slotX = target->GetPositionX() + distance * cos(slotAngle);
    float const slotY = target->GetPositionY() + distance * sin(slotAngle);
    return HoldOutsideKeepout(slotX, slotY, target->GetPositionZ(), target->GetPositionX(), target->GetPositionY(),
        keepoutFollowEngaged, FOLLOW_MOTION_TYPE);
}

bool MovementAction::HoldFollowOutOfMagma(Unit* target, float distance, float angle)
{
    MotionMaster& mm = *bot->GetMotionMaster();
    ObjectGuid const targetGuid = target->GetGUID();
    // A previous hold re-pointed the running follow at distance 0
    // (MagmaHazardPolicy.h: PlanMagmaFollow, RestoreFollow).
    bool const engaged = magmaFollowEngaged == targetGuid;

    // Where the guard runs at all (MagmaHazardPolicy.h): an instance map where
    // magma can be, a listed lava map or one a move's own check has learned.
    // The open world keeps its old movement, and an unlisted map without
    // magma answer is not queried per tick. Leaving the map ends a hold too:
    // the follow generator would keep the distance-0 goal it was handed, so
    // the caller's own slot is sent again.
    if (!MagmaGuardOn(bot))
    {
        if (HoldFollowAtMagma(target, distance, angle))
            return true;
        if (magmaFollowEngaged != targetGuid)
            return false;
        magmaFollowEngaged = ObjectGuid();
        GuardedFollow(target, distance, angle);
        return true;
    }
    // Follow goal: the slot the native follow aims for (target position plus
    // `distance` at `angle` off the target's facing), the same point
    // HoldFollowOutsideKeepout plans against.
    float const slotAngle = target->GetOrientation() + angle;
    float const slotX = target->GetPositionX() + distance * cos(slotAngle);
    float const slotY = target->GetPositionY() + distance * sin(slotAngle);
    // Per-tick cost: the memo answers first. The same slot, checked less than
    // kMagmaRecheckMs ago and not moved kMagmaRecheckYd, is a dry follow at
    // once; only a held verdict goes on to the plan, and only a due check
    // costs the bot's own liquid, the slot's route and the target's spot.
    uint32 const nowMs = WorldTimer::getMSTime();
    bool const recheck = ai::MagmaRecheckDue(magmaFollowMemo.valid, slotX, slotY, magmaFollowMemo.x,
        magmaFollowMemo.y, nowMs, magmaFollowMemo.atMs);
    if (!recheck && !magmaFollowMemo.held)
        return false;

    // A bot already standing in magma walks out first: holding it there is a
    // death, and the MoveTo guard lets it out too (MagmaHazardPolicy.h). A
    // hold that already walks it to the target itself keeps running: that is
    // the way out.
    if (WorldPosition(bot).isInMagma())
        return engaged;

    WorldPosition magmaAt = magmaFollowMemo.hazard;
    bool slotInMagma = magmaFollowMemo.held;
    bool targetInMagma = magmaFollowMemo.targetHeld;
    if (recheck)
    {
        WorldPosition const slot(target->GetMapId(), slotX, slotY, target->GetPositionZ());
        ai::MagmaMoveProbe slotMove;
        slotInMagma = SlotGoesIntoMagma(bot, slot, magmaAt, &slotMove);
        // The target's own spot is planned against only when the slot is wet:
        // it decides between following the target itself and holding in place.
        targetInMagma = false;
        magmaFollowMemo.escape = false;
        if (slotInMagma)
        {
            // The rich row carries the clamped and navmesh heights when the
            // slot's own move point sinks; a route-only hazard keeps the
            // refusal line on the route's first magma point.
            if (slotMove.moveInMagma)
                LogMagmaMoveZ(bot, AI_VALUE(LastMovement&, "last movement"), "follow slot", slotX, slotY, slotMove);
            else
                LogMagmaRefusal(bot, AI_VALUE(LastMovement&, "last movement"), magmaAt, "follow slot");
            WorldPosition targetMagmaAt;
            targetInMagma = SlotGoesIntoMagma(bot, WorldPosition(target), targetMagmaAt);
            // The core slot's move point sinks (RFC first-bridge deaths
            // 2026-11-14): walk a dry navmesh point with the module instead
            // of holding. The slot itself first, else the safe side behind
            // the leader; no dry point at all holds.
            WorldPosition escape;
            if (slotMove.moveInMagma && DryNavmeshPoint(bot, slotX, slotY, target->GetPositionZ(), escape))
            {
                magmaFollowMemo.escape = true;
            }
            else if (slotMove.moveInMagma)
            {
                float const behind = target->GetOrientation() + 3.14159265f;
                float const reaches[2] = { 2.0f, 4.0f };
                for (float const reach : reaches)
                {
                    float const ex = target->GetPositionX() + reach * cos(behind);
                    float const ey = target->GetPositionY() + reach * sin(behind);
                    if (DryNavmeshPoint(bot, ex, ey, target->GetPositionZ(), escape))
                    {
                        magmaFollowMemo.escape = true;
                        break;
                    }
                }
            }
            if (magmaFollowMemo.escape)
            {
                magmaFollowMemo.escapeX = escape.getX();
                magmaFollowMemo.escapeY = escape.getY();
                magmaFollowMemo.escapeZ = escape.getZ();
            }
        }
        magmaFollowMemo.valid = true;
        magmaFollowMemo.held = slotInMagma;
        magmaFollowMemo.targetHeld = targetInMagma;
        magmaFollowMemo.x = slotX;
        magmaFollowMemo.y = slotY;
        magmaFollowMemo.hazard = magmaAt;
        magmaFollowMemo.atMs = nowMs;
    }

    // A sinking slot must not strand the follower: the module walks the dry
    // navmesh point every tick the slot stays wet (re-issued only when no
    // point move is running), and the native follow resumes at the caller's
    // distance and angle once the slot clears (RestoreFollow below).
    if (slotInMagma && magmaFollowMemo.escape)
    {
        magmaFollowEngaged = targetGuid;
        bool const walking = mm.GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE &&
            sServerFacade.isMoving(bot);
        WorldPosition const escape(target->GetMapId(), magmaFollowMemo.escapeX,
            magmaFollowMemo.escapeY, magmaFollowMemo.escapeZ);
        if (!walking && !MoveTo(escape.GetMapId(), escape.getX(), escape.getY(), escape.getZ()))
            ai->StopMoving();
        return true;
    }

    switch (ai::PlanMagmaFollow(slotInMagma, targetInMagma, engaged))
    {
        case ai::MagmaFollowAction::FollowUpstream:
            return false;
        case ai::MagmaFollowAction::RestoreFollow:
            // The slot cleared while the generator still follows at distance
            // 0; Follow's FOLLOW_MOTION_TYPE early return would keep it there,
            // so hand it the caller's slot again. A caller that wants distance
            // 0 already has the goal it asked for; re-dispatching would only
            // reset the generator.
            magmaFollowEngaged = ObjectGuid();
            if (distance > 0.0f)
                GuardedFollow(target, distance, angle);
            return true;
        case ai::MagmaFollowAction::HoldOnTarget:
            // The slot is magma but the target's own spot is dry and
            // reachable: follow the target itself (distance 0) until the slot
            // clears. A follow already running on that goal is left alone;
            // re-dispatching it every tick would reset the generator and
            // jitter.
            LogMagmaRefusal(bot, AI_VALUE(LastMovement&, "last movement"), magmaAt, "follow slot");
            magmaFollowEngaged = targetGuid;
            if (mm.GetCurrentMovementGeneratorType() != FOLLOW_MOTION_TYPE ||
                sServerFacade.GetChaseTarget(bot) != target)
                GuardedFollow(target, 0.0f, 0.0f);
            return true;
        case ai::MagmaFollowAction::HoldInPlace:
            LogMagmaRefusal(bot, AI_VALUE(LastMovement&, "last movement"), magmaAt, "follow slot");
            magmaFollowEngaged = ObjectGuid();
            ai->StopMoving();
            return true;
    }
    return false;
}

// #1265: the follow's half of the walk rule where the instance guard does not run (the open world): a dry follower does not set out through more
// magma than the rule lets him finish, and a follow slot in the magma is replaced by the nearest dry point beside the leader. He waits on dry
// ground and is judged again each second (or when his slot moves). True when it handled the follow.
bool MovementAction::HoldFollowAtMagma(Unit* target, float distance, float angle)
{
    if (!ai::MagmaRouteCheckAllowed(ai::MagmaMapLiquidListed(bot->GetMapId()), MagmaSeenOnMap(bot->GetMapId())) || bot->GetTransport() ||
        !target->IsInWorld() || target->GetMapId() != bot->GetMapId())
        return false;
    TerrainInfo const* const terrain = bot->GetMap()->GetTerrain();
    if (!terrain)
        return false;
    bool const wet = LeaveContactAt(terrain, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    bool const engaged = magmaFollowEngaged == target->GetGUID();
    // In it on a walk this follow re-pointed: the walk goes on (the slot is not ordered again in the middle).
    if (wet && engaged)
        return true;
    float slotX = 0.0f, slotY = 0.0f, slotZ = 0.0f;
    StandLeashFollowDestination(target, bot, distance, angle, slotX, slotY, slotZ);
    uint32 const nowMs = WorldTimer::getMSTime();
    if (magmaFollowRouteWet != wet || magmaFollowRouteWalks != target->IsWalking() || ai::MagmaRecheckDue(magmaFollowRouteMemo.valid, slotX, slotY, magmaFollowRouteMemo.x,
            magmaFollowRouteMemo.y, nowMs, magmaFollowRouteMemo.atMs))
    {
        bool const slotWet = LeaveLiquidNearAt(terrain, slotX, slotY, slotZ);
        float goalX = slotX, goalY = slotY, goalZ = slotZ;
        bool beside = false;
        if (slotWet)
        {
            Map* const map = bot->GetMap();
            beside = ai::FindDryBesideLeader(target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(),
                std::atan2(slotY - target->GetPositionY(), slotX - target->GetPositionX()),
                [map](float x, float y, float& z) { return SameLevelFloorHeight(map, x, y, z, z); },
                [terrain](float x, float y, float z) { return LeaveLiquidNearAt(terrain, x, y, z); }, goalX, goalY, goalZ);
        }
        bool refused = false;
        if (!wet)
        {
            std::vector<ai::MagmaPoint> const route = MagmaMeshRoute(bot, goalX, goalY, goalZ);
            if (!route.empty())
            {
                ai::MagmaStretches const ahead = MagmaOnWalk(bot, route);
                float const speed = ai::MagmaFollowSpeed(target->IsWalking(), bot->IsWalking(), bot->GetSpeed(MOVE_WALK),
                    bot->GetSpeed(MOVE_RUN));
                refused = !ai::MagmaFollowAllowed(ahead, speed, bot->GetHealth(), bot->GetMaxHealth(), false) ||
                    AI_VALUE(LastMovement&, "last movement").magmaTurnBacks.Bars(nowMs, bot->GetMapId(), ahead);
                if (ahead.found)
                    magmaFollowRouteMemo.hazard = WorldPosition(bot->GetMapId(), ahead.at.x, ahead.at.y, ahead.at.z);
            }
        }
        magmaFollowRouteWet = wet;
        magmaFollowRouteWalks = target->IsWalking();
        magmaFollowRouteStep = ai::PlanFollowAtMagma(wet, engaged, slotWet, beside, refused);
        magmaFollowRouteMemo.valid = true;
        magmaFollowRouteMemo.x = slotX;
        magmaFollowRouteMemo.y = slotY;
        magmaFollowRouteMemo.atMs = nowMs;
        magmaFollowRouteMemo.escapeX = goalX;
        magmaFollowRouteMemo.escapeY = goalY;
        magmaFollowRouteMemo.escapeZ = goalZ;
    }
    switch (magmaFollowRouteStep)
    {
        case ai::MagmaFollowStep::Native:
        case ai::MagmaFollowStep::Keep:
            return false;
        case ai::MagmaFollowStep::Beside:
        {
            magmaFollowEngaged = target->GetGUID();
            float const gx = magmaFollowRouteMemo.escapeX, gy = magmaFollowRouteMemo.escapeY;
            float const dx = gx - bot->GetPositionX(), dy = gy - bot->GetPositionY();
            bool walking = false;
            if (bot->movespline && bot->movespline->Initialized() && !bot->movespline->Finalized())
            {
                G3D::Vector3 const fin = bot->movespline->FinalDestination();
                walking = (fin.x - gx) * (fin.x - gx) + (fin.y - gy) * (fin.y - gy) <= 1.0f;
            }
            if (!walking && dx * dx + dy * dy > 1.0f)
                MoveTo(bot->GetMapId(), gx, gy, magmaFollowRouteMemo.escapeZ);
            return true;
        }
        case ai::MagmaFollowStep::Wait:
            break;
    }
    magmaFollowEngaged = ObjectGuid();
    ai->StopMoving();
    LogMagmaRefusal(bot, AI_VALUE(LastMovement&, "last movement"), magmaFollowRouteMemo.hazard, "follow across magma");
    return true;
}

// #1265: the retry cap's rest for a walk that no other check reads (a ranged chase, a MoveTo): while a place rests, a dry bot starts no route
// into the magma there.
bool MovementAction::MagmaRouteResting(std::vector<ai::MagmaPoint> const& route)
{
    ai::MagmaTurnBacks const& turnBacks = AI_VALUE(LastMovement&, "last movement").magmaTurnBacks;
    uint32 const nowMs = WorldTimer::getMSTime();
    if (route.empty() || !turnBacks.Resting(nowMs))
        return false;
    TerrainInfo const* const terrain = bot->GetMap()->GetTerrain();
    if (!terrain || LeaveContactAt(terrain, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()))
        return false;
    ai::MagmaStretches const ahead = MagmaOnWalk(bot, route);
    return turnBacks.Bars(nowMs, bot->GetMapId(), ahead);
}

MovementAction::ChaseMagmaResult MovementAction::HoldChaseOutOfMagma(
    WorldObject* target, float distance, float angle, bool behind, bool rearSlot)
{
    // Where the guard runs at all, as above. Outside it (the open world) a melee chase still reads its route for a bot that has just walked
    // out of magma: HoldMeleeChaseRoute decides.
    if (!MagmaGuardOn(bot))
    {
        Unit* const chased = dynamic_cast<Unit*>(target);
        if (!chased)
            return ChaseMagmaResult::Allow;
        if (rearSlot || !(distance > 0.0f))
            return HoldMeleeChaseRoute(chased) ? ChaseMagmaResult::Handled : ChaseMagmaResult::Allow;
        // A ranged chase is stopped only by the retry cap's rest, and only where it would walk at all. The rest is asked first: this runs on every
        // chase tick, on every map, and the sight line and the route are read only while something rests.
        if (!AI_VALUE(LastMovement&, "last movement").magmaTurnBacks.Resting(WorldTimer::getMSTime()) ||
            (bot->IsWithinDistInMap(chased, distance) && bot->IsWithinLOSInMap(chased)) ||
            !MagmaRouteResting(MagmaMeshRoute(bot, chased->GetPositionX(), chased->GetPositionY(), chased->GetPositionZ())))
            return ChaseMagmaResult::Allow;
        ai->StopMoving();
        return ChaseMagmaResult::Handled;
    }
    // A free melee chase has no fixed bearing, so the whole ring decides.
    if (!(distance > 0.0f))
        return HoldMeleeChaseOutOfMagma(target) ? ChaseMagmaResult::Handled : ChaseMagmaResult::Allow;
    // Chase goal: the slot MoveChase aims for, `distance` from the target at
    // `angle` off the target's facing, with the final angle ChaseTo hands to
    // MoveChase. The rear-slot chase uses the core's combat reaches for the offset point.
    float const slotDistance = distance + (behind ? target->ToUnit()->GetCombatReach() + bot->GetCombatReach()
                                                   : BoundingRadius(target) + BoundingRadius(bot));
    ai::MagmaPoint const goalPoint = ai::ChaseGoalPoint(target->GetPositionX(), target->GetPositionY(),
        target->GetOrientation(), slotDistance, angle);
    // Per-tick cost: the goal point and the memo come first (a chased target
    // barely moves between two ChaseTo ticks). A dry verdict inside the window
    // returns at once; the height query and the route run only on a held hit
    // or a due check.
    uint32 const nowMs = WorldTimer::getMSTime();
    bool const recheck = ai::MagmaRecheckDue(magmaChaseMemo.valid, goalPoint.x, goalPoint.y, magmaChaseMemo.x,
        magmaChaseMemo.y, nowMs, magmaChaseMemo.atMs);
    if (!recheck && !magmaChaseMemo.held)
        return ChaseMagmaResult::Allow;
    // No tank pass: the keep-out's tank exemption is about picking up and
    // holding a mob, while lava kills a tank exactly as fast as anything else.
    // A bot already standing in magma walks out first: its own spot is no
    // reason to hold the chase.
    if (WorldPosition(bot).isInMagma())
        return ChaseMagmaResult::Allow;

    WorldPosition magmaAt = magmaChaseMemo.hazard;
    bool held = magmaChaseMemo.held;
    if (recheck)
    {
        WorldPosition goal(target->GetMapId(), goalPoint.x, goalPoint.y, target->GetPositionZ());
        float ground = 0.0f;
        if (SameLevelFloorHeight(bot->GetMap(), goalPoint.x, goalPoint.y, target->GetPositionZ(), ground))
            goal.setZ(ground);
        ai::MagmaMoveProbe goalMove;
        held = SlotGoesIntoMagma(bot, goal, magmaAt, &goalMove);
        magmaChaseMemo.valid = true;
        magmaChaseMemo.held = held;
        magmaChaseMemo.x = goalPoint.x;
        magmaChaseMemo.y = goalPoint.y;
        magmaChaseMemo.hazard = magmaAt;
        magmaChaseMemo.atMs = nowMs;
        magmaChaseMemo.escape = false;
        if (held && goalMove.moveInMagma)
        {
            LogMagmaMoveZ(bot, AI_VALUE(LastMovement&, "last movement"), "chase goal", goalPoint.x, goalPoint.y,
                goalMove);
            // The core chase's own move point sinks; a dry navmesh point on
            // the goal is walked with the module instead of standing still.
            WorldPosition escape;
            if (DryNavmeshPoint(bot, goalPoint.x, goalPoint.y, target->GetPositionZ(), escape))
            {
                magmaChaseMemo.escape = true;
                magmaChaseMemo.escapeX = escape.getX();
                magmaChaseMemo.escapeY = escape.getY();
                magmaChaseMemo.escapeZ = escape.getZ();
            }
        }
    }
    if (!held)
        return ChaseMagmaResult::Allow;
    if (magmaChaseMemo.escape)
    {
        bool const walking = bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE &&
            sServerFacade.isMoving(bot);
        WorldPosition const escape(target->GetMapId(), magmaChaseMemo.escapeX,
            magmaChaseMemo.escapeY, magmaChaseMemo.escapeZ);
        if (walking || MoveTo(escape.GetMapId(), escape.getX(), escape.getY(), escape.getZ()))
            return ChaseMagmaResult::Handled;
    }
    if (rearSlot)
        return ChaseMagmaResult::RearSlotRefused;
    ai->StopMoving();
    if (!magmaChaseMemo.escape)
        LogMagmaRefusal(bot, AI_VALUE(LastMovement&, "last movement"), magmaAt, "chase goal");
    return ChaseMagmaResult::Handled;
}

// #1265 B2: the chase's route. One path to the target per memo window (a chased target barely moves in a second); the held verdict is
// answered from the memo between two reads. Key off, a bot in magma or a map without magma costs nothing here.
bool MovementAction::HoldMeleeChaseRoute(Unit* chased)
{
    // The key turns the check on for every bot. A bot that has just left a damaging liquid has it on without the key (RunnerLiquidPolicy.h
    // ExitLatch::ChaseGuardOn): 10 s after leaving, and while its target's route keeps crossing the magma: it waits dry instead of walking back in.
    bool const keyOn = sPlayerbotAIConfig.magmaChaseRouteGuard;
    LastMovement& chaseMove = AI_VALUE(LastMovement&, "last movement");
    ai::ExitLatch& personalLatch = chaseMove.exitLatch;
    // The wait ends at 20 s (5 s when the chased unit is a boss), whatever the route check says: then the bot's normal behaviour takes over.
    bool personal = false;
    if (personalLatch.left)
    {
        Creature const* const chasedCreature = chased ? chased->ToCreature() : nullptr;
        bool const chasedIsBoss = chasedCreature && (chasedCreature->IsDungeonBoss() || chasedCreature->isWorldBoss());
        personal = personalLatch.ChaseGuardOn(WorldTimer::getMSTime(), chasedIsBoss);
    }
    // After three turn-backs (the retry cap) the check is on for every bot too.
    bool const resting = chaseMove.magmaTurnBacks.Resting(WorldTimer::getMSTime());
    if (!keyOn && !personal && !resting)
        return false;
    // The key's check is for instances; the personal wait and the rest are for every map with magma (MagmaHazardPolicy.h).
    if (!ai::MagmaChaseRouteReadApplies(personal || resting, bot->GetMap()->IsDungeon(),
            ai::MagmaRouteCheckAllowed(ai::MagmaMapLiquidListed(bot->GetMapId()), MagmaSeenOnMap(bot->GetMapId()))))
        return false;
    if (bot->IsWithinMeleeRange(chased))
        return false;
    uint32 const nowMs = WorldTimer::getMSTime();
    bool const due = ai::MagmaRecheckDue(magmaChaseRouteMemo.valid, chased->GetPositionX(), chased->GetPositionY(),
        magmaChaseRouteMemo.x, magmaChaseRouteMemo.y, nowMs, magmaChaseRouteMemo.atMs);
    if (due)
    {
        magmaChaseRouteMemo.valid = true;
        magmaChaseRouteMemo.held = false;
        magmaChaseRouteMemo.x = chased->GetPositionX();
        magmaChaseRouteMemo.y = chased->GetPositionY();
        magmaChaseRouteMemo.atMs = nowMs;
        TerrainInfo const* terrain = bot->GetMap()->GetTerrain();
        bool const botDry = terrain && !LeaveContactAt(terrain, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        if (botDry)
        {
            std::vector<ai::MagmaPoint> const route =
                MagmaMeshRoute(bot, chased->GetPositionX(), chased->GetPositionY(), chased->GetPositionZ());
            if (!route.empty())
            {
                ai::MagmaStretches const stretches = MagmaOnWalk(bot, route);
                bool const barred = chaseMove.magmaTurnBacks.Bars(nowMs, bot->GetMapId(), stretches);
                if (barred || ai::MagmaChaseRouteHeld(keyOn || personal, true, stretches))
                {
                    magmaChaseRouteMemo.held = true;
                    if (personal)
                        personalLatch.sticky = true;            // the crossing stays the wait's reason until a check finds none
                    magmaChaseRouteMemo.hazard = WorldPosition(bot->GetMapId(), stretches.at.x, stretches.at.y, stretches.at.z);
                    if (stretches.found)
                        NoteMagmaSeenOnMap(bot->GetMapId());
                }
            }
        }
    }
    if (!magmaChaseRouteMemo.held)
    {
        personalLatch.sticky = false;
        return false;
    }
    ai->StopMoving();
    LogMagmaRefusal(bot, AI_VALUE(LastMovement&, "last movement"), magmaChaseRouteMemo.hazard, "melee chase route");
    return true;
}

bool MovementAction::HoldMeleeChaseOutOfMagma(WorldObject* target)
{
    Unit* const chased = dynamic_cast<Unit*>(target);
    if (!chased || TortoiseBots::run::AvoidHeldTarget(bot, chased))
        return false;
    // The core's random attack point sits on a ring around the target: at
    // most the target radius plus the bot's combat reach out.
    float const radius = BoundingRadius(target) + std::max(bot->GetCombatReach(), 1.5f);
    uint32 const nowMs = WorldTimer::getMSTime();
    // The ring is re-sampled only when the target, its radius or the ring's
    // centre moved, or the window passed. Per-tick cost: a memo hit answers
    // before the reach check, the target's liquid and the eight samples, and
    // a dry one means the core chase runs untouched.
    bool const ringUnchanged = magmaRingMemoValid && magmaRingMemoTarget == target->GetGUID() &&
        std::fabs(radius - magmaRingMemoRadius) < 0.5f;
    bool const ringDue = ai::MagmaRecheckDue(ringUnchanged, target->GetPositionX(), target->GetPositionY(),
        magmaRingMemoX, magmaRingMemoY, nowMs, magmaRingMemoAtMs);
    if (!ringDue && !magmaRingMemoHeld)
        return HoldMeleeChaseRoute(chased); // #1265 B2: a dry ring still has a route to read (key off: false)

    // Already in melee reach of the target with line of sight: the core chase
    // does not move at all, so there is no destination to guard.
    if (bot->IsWithinMeleeRange(chased))
        return false;
    bool inMagma[ai::kMeleeRingSamples] = {};
    WorldPosition magmaAt = magmaRingMemoMagmaAt;
    if (ringDue)
    {
        // The core's random attack point can be as close as the two bounding
        // radii, so a target standing in lava has no reliably dry ring around
        // it.
        WorldPosition const targetPos(target);
        if (targetPos.isInMagma())
        {
            NoteMagmaSeenOnMap(bot->GetMapId());
            magmaRingChaseTarget = ObjectGuid();
            magmaRingMemoValid = true;
            magmaRingMemoHeld = true;
            magmaRingMemoTargetHeld = true;
            magmaRingMemoTarget = target->GetGUID();
            magmaRingMemoX = target->GetPositionX();
            magmaRingMemoY = target->GetPositionY();
            magmaRingMemoRadius = radius;
            magmaRingMemoAtMs = nowMs;
            magmaRingMemoMagmaAt = targetPos;
            ai->StopMoving();
            LogMagmaRefusal(bot, AI_VALUE(LastMovement&, "last movement"), targetPos, "melee chase ring");
            return true;
        }
        // No magma has ever answered on this map: the single target lookup
        // above is the whole guard, so no ring sampling (8 liquid and height
        // queries) on the maps that have none. The dry verdict is remembered
        // so the next ticks inside the window answer from it.
        if (!ai::MagmaRouteCheckAllowed(ai::MagmaMapLiquidListed(bot->GetMapId()), MagmaSeenOnMap(bot->GetMapId())))
        {
            magmaRingMemoValid = true;
            magmaRingMemoHeld = false;
            magmaRingMemoTargetHeld = false;
            magmaRingMemoTarget = target->GetGUID();
            magmaRingMemoX = target->GetPositionX();
            magmaRingMemoY = target->GetPositionY();
            magmaRingMemoRadius = radius;
            magmaRingMemoAtMs = nowMs;
            return false;
        }
        // A dry target spot says nothing about which bearing the core draws.
        // Each bearing is probed at the z the core will move the chaser to
        // (ai::MagmaAtMoveZ): a ring point over a thin floor above magma is
        // as deadly as one on the lava itself.
        bool magmaSeen = false;
        for (int i = 0; i < ai::kMeleeRingSamples; ++i)
        {
            ai::MagmaPoint const samplePoint = ai::MeleeRingPoint(target->GetPositionX(), target->GetPositionY(), radius, i);
            WorldPosition sample(target->GetMapId(), samplePoint.x, samplePoint.y, target->GetPositionZ());
            float ground = 0.0f;
            if (SameLevelFloorHeight(bot->GetMap(), samplePoint.x, samplePoint.y, target->GetPositionZ(), ground))
                sample.setZ(ground);
            ai::MagmaMoveProbe const move = ai::MagmaAtMoveZ(bot, sample.getX(), sample.getY(), sample.getZ());
            inMagma[i] = move.moveInMagma;
            if (inMagma[i] && !magmaSeen)
            {
                magmaAt = WorldPosition(target->GetMapId(), sample.getX(), sample.getY(), move.moveZ);
                magmaSeen = true;
            }
        }
        if (magmaSeen)
            NoteMagmaSeenOnMap(bot->GetMapId());
        magmaRingMemoValid = true;
        magmaRingMemoHeld = magmaSeen;
        magmaRingMemoTargetHeld = false;
        magmaRingMemoTarget = target->GetGUID();
        magmaRingMemoX = target->GetPositionX();
        magmaRingMemoY = target->GetPositionY();
        magmaRingMemoRadius = radius;
        magmaRingMemoAtMs = nowMs;
        for (int i = 0; i < ai::kMeleeRingSamples; ++i)
            magmaRingMemoInMagma[i] = inMagma[i];
        magmaRingMemoMagmaAt = magmaAt;
    }
    // A memo hit whose target stood in lava: the ring verdicts were not
    // sampled then, so the target's own spot decides on its own.
    if (!ringDue && magmaRingMemoTargetHeld)
    {
        magmaRingChaseTarget = ObjectGuid();
        ai->StopMoving();
        LogMagmaRefusal(bot, AI_VALUE(LastMovement&, "last movement"), magmaAt, "melee chase ring");
        return true;
    }
    ai::MeleeRingPlan const plan = ringDue ? ai::PlanMeleeRing(inMagma, target->GetAbsoluteAngle(bot))
                                           : ai::PlanMeleeRing(magmaRingMemoInMagma, target->GetAbsoluteAngle(bot));
    if (plan.step == ai::MeleeRingStep::KeepRandom)
    {
        magmaRingChaseTarget = ObjectGuid();
        return HoldMeleeChaseRoute(chased); // #1265 B2 (key off: false, as before)
    }
    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
    if (plan.step == ai::MeleeRingStep::Hold)
    {
        magmaRingChaseTarget = ObjectGuid();
        // Every core bearing lands in lava, but a dry navmesh point at the
        // target may still close the gap; holding at range strands the
        // chaser. The next tick's melee-reach check takes over once the bot
        // is there.
        WorldPosition escape;
        bool const walking = bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE &&
            sServerFacade.isMoving(bot);
        if (!walking && DryNavmeshPoint(bot, target->GetPositionX(), target->GetPositionY(),
                target->GetPositionZ(), escape) &&
            MoveTo(escape.GetMapId(), escape.getX(), escape.getY(), escape.getZ()))
            return true;
        ai->StopMoving();
        LogMagmaRefusal(bot, lastMove, magmaAt, "melee chase ring");
        return true;
    }
    // Mixed ring: chase the dry bearing nearest the bot's. MoveChase with a
    // nonzero offset honours the angle (GetNearPointAroundPosition, no random
    // step) and places the point target radius + offset + the bot's bounding
    // radius out, so this offset lands the core on the sampled bearing.
    // Accepted limit: only the destination bearing is checked. The eight
    // samples test one point on that ring per bearing; the path the core chase
    // (and the MoveTo fallback below) walks from the bot's spot to the dry
    // bearing is not sampled, so a lava pool between the bot and that bearing
    // is crossed. Sampling each spoke would be a route calculation per
    // bearing, the cost this guard exists to avoid; the MoveTo fallback keeps
    // its own MoveTo2 end-point and route guard.
    if (HoldMeleeChaseRoute(chased)) // #1265 B2: the dry bearing's route is read too (key off: false)
    {
        magmaRingChaseTarget = ObjectGuid();
        return true;
    }
    float const offset = radius - BoundingRadius(target) - BoundingRadius(bot);
    float const chaseAngle = plan.angle - target->GetOrientation();
    MotionMaster& mm = *bot->GetMotionMaster();
    // Same target and bearing as the chase already running: re-dispatching
    // would reset the generator every tick.
    if (magmaRingChaseTarget == target->GetGUID() && std::fabs(magmaRingChaseAngle - chaseAngle) < 0.01f &&
        mm.GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE && sServerFacade.GetChaseTarget(bot) == target)
        return true;
    if (!(offset > 0.0f))
    {
        // The generator adds both radii itself, so a zero offset would land
        // back in the random branch: walk to the dry bearing instead.
        ai::MagmaPoint const dry = ai::MeleeRingPoint(target->GetPositionX(), target->GetPositionY(), radius,
            plan.index);
        WorldPosition dryPoint(target->GetMapId(), dry.x, dry.y, target->GetPositionZ());
        float dryGround = 0.0f;
        if (!SameLevelFloorHeight(bot->GetMap(), dry.x, dry.y, target->GetPositionZ(), dryGround))
            return false;
        dryPoint.setZ(dryGround);
        return MoveTo(dryPoint.GetMapId(), dryPoint.getX(), dryPoint.getY(), dryPoint.getZ());
    }
    magmaRingChaseTarget = target->GetGUID();
    magmaRingChaseAngle = chaseAngle;
    bot->SetSelection(chased->GetGUID());
    bot->Attack(chased, false);
    return GuardedChase(chased, offset, chaseAngle);
}

bool MovementAction::HoldChaseOutsideKeepout(WorldObject* target, float distance)
{
    // Chase goal: `distance` from the target toward the bot (the target for a
    // melee chase). Without this a melee chase never met the keep-out: the
    // hazard end-point check below in ChaseTo looks at a point `distance`
    // toward the target from the bot (the bot's own spot for melee), finds no
    // hazard there and hands the move to the core chase, which runs into
    // melee contact with the creature - inside its pulse (Maraudon live test
    // 2026-10-13: a warrior on "reach melee" stood 2-4 yd from a sludge).
    // Tanks pick up and hold mobs: their chase is never held.
    // Not for the rows that give tanks no pass (Living Poison): HoldOutsideKeepout
    // skips only the exempt rows for a tank.
    bool const tankChase = PlayerbotAI::IsTank(bot);
    if (tankChase && !CreatureAuraMapHasNonTankExemptRow(bot->GetMapId()) && !ProximityMineMapListed(bot->GetMapId()))
    {
        keepoutChaseEngaged = ObjectGuid();
        keepoutChaseHoldTarget = ObjectGuid();
        return false;
    }
    float gx = 0.0f, gy = 0.0f;
    CreatureAuraChaseGoal(bot->GetPositionX(), bot->GetPositionY(),
        target->GetPositionX(), target->GetPositionY(), distance, gx, gy);
    // The target itself is planned against first: the cached 15 yd list
    // does not see a sludge chased from farther away until the bot is almost
    // in its pulse.
    Unit* const targetUnit = target->ToUnit();
    if (!HoldOutsideKeepout(gx, gy, target->GetPositionZ(), gx, gy, keepoutChaseEngaged, CHASE_MOTION_TYPE, targetUnit, tankChase))
    {
        keepoutChaseHoldTarget = ObjectGuid();
        return false;
    }

    // Bounded hold: holding outside a ring because the target is inside is
    // no headway. After a few seconds on the same hostile current target the
    // bot sets it aside and picks another (owner decision 2026-10-13), also
    // in group dungeons where the reach give-up is off, so a self-picked
    // sludge is not kited forever. A player's attack order keeps the hold.
    uint32 const nowMs = WorldTimer::getMSTime();
    ObjectGuid const targetGuid = target->GetGUID();
    // The timer starts over for a new target and after a pause in the hold
    // (combat ended mid-hold): a later hold on the same mob must not set it
    // aside on its first tick.
    if (CreatureAuraChaseHoldRestarts(keepoutChaseHoldTarget == targetGuid, nowMs - keepoutChaseHoldLastMs))
    {
        keepoutChaseHoldTarget = targetGuid;
        keepoutChaseHoldSinceMs = nowMs;
    }
    keepoutChaseHoldLastMs = nowMs;
    bool const hostileCurrentTarget = targetUnit && targetUnit == AI_VALUE(Unit*, "current target") &&
        !sServerFacade.IsFriendlyTo(bot, targetUnit);
    bool const ordered = targetGuid == AI_VALUE(ObjectGuid, "explicit attack target");
    if (CreatureAuraSetAsideTarget(hostileCurrentTarget, ordered, nowMs - keepoutChaseHoldSinceMs))
    {
        // Its own book, read by IgnoreTarget and by the picks that bypass
        // the attackers list (the tank's victim, raid marks): all of them
        // refuse the target until the set-aside runs out.
        context->GetValue<std::map<ObjectGuid, uint32>&>("keepout set aside")->Get()[targetGuid] =
            nowMs + kCreatureAuraSetAsideMs;
        context->GetValue<ObjectGuid>("attack target")->Set(ObjectGuid());
        context->GetValue<Unit*>("current target")->Set(nullptr);
        bot->AttackStop();
        // Cached picks would hand the target back within the cache window.
        context->GetValue<std::list<ObjectGuid>>("attackers")->Reset();
        context->GetValue<std::list<ObjectGuid>>("attackers", 1)->Reset();
        context->GetValue<std::list<ObjectGuid>>("possible attack targets")->Reset();
        context->GetValue<Unit*>("dps target")->Reset();
        context->GetValue<Unit*>("dps aoe target")->Reset();
        context->GetValue<Unit*>("tank target")->Reset();
        context->GetValue<bool>("has attackers")->Reset();
        keepoutChaseHoldTarget = ObjectGuid();
        ai->TellDebug(GetMaster(), "Setting aside " + std::string(target->GetName()) +
            " - it stands in a creature aura keep-out", "debug move");
        // Once per set-aside (at most one per 3 s hold), never per tick: the
        // per-bot action log (AiPlayerbot.EnableActionLog) and the detail
        // server log, which carries the other [BOT CHASE] lines.
        botdiag::BotActionLog::Write(ai, "KEEPOUT_SET_ASIDE", "target=%s entry=%u guid=0x%llx forMs=%u",
            (target->GetName().c_str()), target->GetEntry(), (unsigned long long)targetGuid.GetCounter(),
            kCreatureAuraSetAsideMs);
        sLog.outDetail("[BOT CHASE] %s: set aside %s (entry %u) for %u ms - it stands in a creature aura keep-out",
            (bot->GetName().c_str()), (target->GetName().c_str()), target->GetEntry(), kCreatureAuraSetAsideMs);
    }
    return true;
}

bool MovementAction::HoldOutsideKeepout(float gx, float gy, float gz, float ax, float ay, ObjectGuid& engaged,
    MovementGeneratorType nativeType, Unit* first, bool tankChase)
{
    float const bx = bot->GetPositionX(), by = bot->GetPositionY();
    ObjectGuid const explicitTarget = AI_VALUE(ObjectGuid, "explicit attack target");
    MotionMaster& mm = *bot->GetMotionMaster();
    auto stopNative = [&mm, nativeType]()
    {
        // Only the native follow or chase is stopped: the hold and back-off
        // moves and the step-out's strafe are point moves that never head
        // inward.
        if (mm.GetCurrentMovementGeneratorType() == nativeType)
        {
            mm.Clear();
            mm.Clear(MOTION_SLOT_DEFAULT);
            mm.MoveIdle();
        }
    };
    std::list<ObjectGuid> candidates = AI_VALUE(std::list<ObjectGuid>, "possible triggers");
    if (first && PossibleTriggersValue::KeepoutFor(first))
    {
        ObjectGuid const firstGuid = first->GetGUID();
        candidates.remove(firstGuid);
        candidates.push_front(firstGuid);
    }
    // The engage/release transition is ScanKeepoutHold (CreatureAuraKeepoutPolicy.h, driven by a fake scan in
    // tools/test_avoid_aoe_policy.cpp): a candidate that holds the lane makes it engaged, and a scan that holds
    // none releases it.
    return ScanKeepoutHold(candidates, engaged, [&](ObjectGuid const& guid) -> bool
    {
        Unit* unit = ai->GetUnit(guid);
        CreatureAuraKeepout const* row = PossibleTriggersValue::KeepoutFor(unit);
        // #1116: a live proximity mine holds follow and chase like a keep-out
        // row, judged on the trigger's own terms (alive, hostile, no tank in
        // combat). Its ring is the keep-out, so a goal inside it is a hold.
        CreatureAuraKeepout mineRow{};
        ProximityMine const* const mine = (!row && unit && unit->IsCreature())
            ? FindProximityMine(unit->GetMapId(), unit->GetEntry()) : nullptr;
        // The arming clock decides the tank, as the step-out's trigger does: a
        // tank in combat is held out only once the mine is armed or about to be.
        bool armed = true;
        std::int32_t armingLeftMs = 0;
        if (mine && mine->armingAura)
            if (Aura* const arming = unit->GetAura(mine->armingAura))
            {
                armed = false;
                armingLeftMs = arming->GetDuration();
            }
        std::uint32_t const mineLeadMs = mine ? ProximityMineLeadTimeMs(
            ProximityMineRingYd(*mine, unit->GetCombatReach(), bot->GetCombatReach()), bot->GetSpeed(MOVE_RUN)) : 0;
        bool const mineRowInUse = mine &&
            ProximityMineAvoidedBy(true, sServerFacade.IsAlive(unit), sServerFacade.IsHostileTo(unit, bot),
                PlayerbotAI::IsTank(bot), bot->IsInCombat(), armed, armingLeftMs, mineLeadMs);
        if (mineRowInUse)
        {
            // #1116: the bands are 2D, so a mine is judged by the height of the
            // bot and of the goal it is heading for: a bot above a mine whose
            // goal stands at the mine's level is still held.
            if (!ProximityMineKeepoutRowAt(*mine, unit->GetCombatReach(), bot->GetCombatReach(),
                    ProximityMineHoldDz(unit->GetPositionZ(), bot->GetPositionZ(), gz), mineRow))
                return false;
            row = &mineRow;
        }
        else
        {
            if (!CreatureAuraKeepoutApplies(true, row, true, true, guid == explicitTarget))
                return false;
            if (tankChase && CreatureAuraChaseExempt(*row, true))
                return false; // a tank's chase is not held at this row
        }
        bool const wasEngaged = guid == engaged;
        float const cx = unit->GetPositionX(), cy = unit->GetPositionY();
        float hx = 0.0f, hy = 0.0f;
        CreatureAuraFollowStep step = PlanCreatureAuraFollow(*row, wasEngaged, bx, by, gx, gy, cx, cy, hx, hy);
        if (step == CreatureAuraFollowStep::Follow)
            step = PlanCreatureAuraFollow(*row, wasEngaged, bx, by, ax, ay, cx, cy, hx, hy);
        if (step == CreatureAuraFollowStep::Follow)
            return false;
        if (step == CreatureAuraFollowStep::BackOff || step == CreatureAuraFollowStep::Approach)
        {
            float pointZ = bot->GetPositionZ();
            if (SameLevelFloorHeight(bot->GetMap(), hx, hy, bot->GetPositionZ(), pointZ) &&
                MoveTo(bot->GetMapId(), hx, hy, pointZ))
                return true;
        }
        else if (step == CreatureAuraFollowStep::Hold && mm.GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE)
        {
            // A point move left over from before (e.g. an earlier move toward
            // the master) that ends inside the hazard is stopped too; the
            // hold and back-off moves end outside it and keep running.
            LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
            if (!lastMove.lastPath.empty())
            {
                WorldPosition const end = lastMove.lastPath.GetBack();
                float const ex = end.getX() - cx, ey = end.getY() - cy;
                float const hazard = CreatureAuraHazardRadius(*row);
                if (ex * ex + ey * ey < hazard * hazard)
                {
                    lastMove.clear();
                    ai->StopMoving();
                }
            }
        }
        // StepOut (the avoid-aoe step-out moves the bot), Hold, or no way to
        // the point: stop rather than follow or chase into the pulse.
        stopNative();
        return true;
    });
}

bool MovementAction::EndPointInCreatureAuraKeepout(float x, float y, float z)
{
    if (!sPlayerbotAIConfig.avoidCreatureAuras)
        return false;
    // A tank in combat is exempt from the rows that give tanks a pass only.
    bool const tankInCombat = PlayerbotAI::IsTank(bot) && bot->IsInCombat();
    if (tankInCombat && !CreatureAuraMapHasNonTankExemptRow(bot->GetMapId()))
        return false;
    return PossibleTriggersValue::EndPointRinged(ai, x, y, z, AI_VALUE(Unit*, "current target"), tankInCombat);
}

WorldPosition CalculatePerpendicularPoint(const WorldPosition& A, const WorldPosition& B, float offset, bool left = true)
{
    WorldPosition direction = (B - A);
    if (direction)
        direction = direction/direction.size();

    WorldPosition perpendicularDirection(0,-direction.getY(), direction.getX(), direction.getZ());

    if (!left)
    {
        perpendicularDirection.setX(-perpendicularDirection.getX());
        perpendicularDirection.setY(-perpendicularDirection.getY());
    }

    return B + (perpendicularDirection * offset);
}

// dmn-r10 (Codex r10): ChaseTo (or Follow, `source`) while the leash holds the member with an idle pack near its line to the target: the
// walk is a guarded route to the goal (`distance` from the target toward the bot; the target's reach for a melee chase), never a core
// chase or follow. A generator that runs ends here (only that one); a refused walk (the destination or the route rule) is the caller's
// retry later. dmn-r11 (Opus F2): the reach is measured in 3D with both bounding radii (a target on a ledge, a big mob), and the goal
// is not sent again while a walk to it runs and the target has not moved 2 yd.
bool MovementAction::StandLeashGuardedChase(WorldObject* obj, float distance, StandLeashSource source)
{
    MotionMaster& mm = *bot->GetMotionMaster();
    auto const generator = mm.GetCurrentMovementGeneratorType();
    if (generator == CHASE_MOTION_TYPE || generator == FOLLOW_MOTION_TYPE)
    {
        mm.Clear();
        mm.Clear(MOTION_SLOT_DEFAULT);
        mm.MoveIdle(); // only the generator ends; the guarded walk below starts its own spline
    }
    // dmn-r11 (Opus N1): the core's GetDistance already subtracts both combat reaches (it is an edge distance): no radius is added again.
    // A melee chase is in reach when the core says so (IsWithinMeleeRange); a ranged one at its distance, in 3D.
    Unit* const chasedUnit = dynamic_cast<Unit*>(obj);
    bool const inReach = distance > 0.0f ? bot->GetDistance(obj) <= distance
                                         : (chasedUnit ? bot->IsWithinMeleeRange(chasedUnit) : bot->GetDistance(obj) <= sPlayerbotAIConfig.meleeDistance);
    if (inReach)
    {
        leashChaseGoalOn = false;
        leashChaseGoalFallback = false;
        leashChaseFallbackRetry = false;
        leashChaseFallbackBlocked = false;
        leashChaseGoalWalkFullEnd = false;
        leashChaseGoalEndFull = false;
        return true; // in reach (3D): nothing to walk, and nothing to start
    }
    // The goal stands `standoff` from the target's centre toward the bot (the direction from the centres, not from the edge distance).
    float const centreDx = bot->GetPositionX() - obj->GetPositionX();
    float const centreDy = bot->GetPositionY() - obj->GetPositionY();
    float const centre2d = std::sqrt(centreDx * centreDx + centreDy * centreDy);
    float const standoff = (distance > 0.0f ? distance : sPlayerbotAIConfig.meleeDistance) * 0.8f + BoundingRadius(obj) + BoundingRadius(bot);
    float goalX = obj->GetPositionX(), goalY = obj->GetPositionY();
    if (centre2d > 0.5f)
    {
        goalX += centreDx / centre2d * standoff;
        goalY += centreDy / centre2d * standoff;
    }
    float const goalZ = obj->GetPositionZ();
    bool const cacheOn = ai::StandLeashChasePathCacheOn();
    if (cacheOn && leashChaseGoalOn && obj->GetGUID() != leashChaseGoalTargetGuid)
    {
        // Another enemy near the previous one is its own guarded walk: no inherited progress, fallback or wait.
        leashChaseGoalOn = false;
        leashChaseGoalFallback = false;
        leashChaseFallbackRetry = false;
        leashChaseFallbackBlocked = false;
        leashChaseGoalWalkFullEnd = false;
        leashChaseGoalEndFull = false;
    }
    if (cacheOn && leashChaseGoalOn && leashChaseGoalFallback)
    {
        float const tx = obj->GetPositionX() - leashChaseGoalTargetX;
        float const ty = obj->GetPositionY() - leashChaseGoalTargetY;
        float const tz = obj->GetPositionZ() - leashChaseGoalTargetZ;
        bool const sameGuid = obj->GetGUID() == leashChaseGoalTargetGuid;
        bool const sameTarget = sameGuid && tx * tx + ty * ty + tz * tz < 4.0f;
        bool const sameTargetSettled = ai::StandLeashChaseFallbackSettled(sameGuid, obj->GetPositionX(), obj->GetPositionY(),
            obj->GetPositionZ(), leashChaseGoalTargetX, leashChaseGoalTargetY, leashChaseGoalTargetZ);
        if (sameTarget)
        {
            bool running = false;
            if (bot->movespline)
            {
                float endX = 0.0f, endY = 0.0f, endZ = 0.0f;
                bool const haveEnd = StandLeashSplineEnd(bot, endX, endY, endZ);
                running = ai::StandLeashChaseFallbackWalkRuns(bot->movespline->Finalized(), bot->movespline->GetId(),
                    leashChaseGoalFallbackSpline,
                    bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE,
                    haveEnd ? endX : 0.0f, haveEnd ? endY : 0.0f, haveEnd ? endZ : 0.0f,
                    leashChaseGoalEndX, leashChaseGoalEndY, leashChaseGoalEndZ);
            }
            bool const reached = leashChaseGoalEndFull &&
                ai::StandLeashWalkEndReached(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                    leashChaseGoalEndX, leashChaseGoalEndY, leashChaseGoalEndZ);
            if (running || (reached && sameTargetSettled))
                return true; // the route-to-target walk runs, or ended as close as the mesh allows; re-evaluate when the target moves
        }
        leashChaseGoalFallback = false; // the fallback walk ended short, another move replaced it, or the target moved: retry below
        leashChaseFallbackRetry = true;
    }
    bool const retryFallback = cacheOn && leashChaseFallbackRetry;
    bool sameGoal = false;
    if (leashChaseGoalOn)
    {
        float const mx = goalX - leashChaseGoalX, my = goalY - leashChaseGoalY, mz = goalZ - leashChaseGoalZ;
        sameGoal = mx * mx + my * my + mz * mz < 4.0f;
    }
    bool const stoppedAtWalkEnd = cacheOn && sameGoal && leashChaseGoalWalkFullEnd &&
        ai::StandLeashWalkEndReached(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
            leashChaseGoalWalkEndX, leashChaseGoalWalkEndY, leashChaseGoalWalkEndZ);
    if (ai::StandLeashChaseFallbackAllowed(cacheOn, sameGoal, leashChaseGoalFallback, retryFallback, bot->IsStopped(), stoppedAtWalkEnd))
    {
        uint32 const nowMs = WorldTimer::getMSTime();
        if (ai::StandLeashChaseFallbackWaiting(cacheOn, leashChaseFallbackBlocked, nowMs, leashChaseFallbackBlockedMs,
            bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
            leashChaseFallbackBlockedX, leashChaseFallbackBlockedY, leashChaseFallbackBlockedZ))
            return false;
        // The guarded walk to the ordinary goal ended out of reach: the mesh snapped that point off itself. Walk the route to the
        // target and pick the point on it at the ordinary standoff (the route's end when the mesh ends closer), so a ledge or a
        // unit in geometry no longer sticks the chase re-sending the same off-mesh goal.
        WorldPosition const from(bot);
        WorldPosition const to(obj->GetMapId(), obj->GetPositionX(), obj->GetPositionY(), obj->GetPositionZ());
        std::vector<WorldPosition> route = from.GetPathTo(to, bot);
        if (route.size() < 2)
        {
            // No next step from the mesh boundary: bound the read and do not resend the off-mesh goal every tick.
            leashChaseFallbackBlocked = true;
            leashChaseFallbackBlockedMs = nowMs;
            leashChaseFallbackBlockedX = bot->GetPositionX();
            leashChaseFallbackBlockedY = bot->GetPositionY();
            leashChaseFallbackBlockedZ = bot->GetPositionZ();
            return false;
        }
        {
            WorldPosition chosen = route.back();
            for (std::size_t i = route.size(); i > 1; --i)
            {
                WorldPosition const& nearPoint = route[i - 1];
                WorldPosition const& farPoint = route[i - 2];
                float const nearD = nearPoint.distance(to);
                if (nearD >= standoff)
                {
                    chosen = nearPoint;
                    break;
                }
                float const farD = farPoint.distance(to);
                if (farD >= standoff)
                {
                    float crossX = 0.0f, crossY = 0.0f, crossZ = 0.0f;
                    if (ai::StandLeashStandoffCrossing(farPoint.getX(), farPoint.getY(), farPoint.getZ(),
                            nearPoint.getX(), nearPoint.getY(), nearPoint.getZ(),
                            to.getX(), to.getY(), to.getZ(), standoff, crossX, crossY, crossZ))
                    {
                        chosen = WorldPosition(farPoint.GetMapId(), crossX, crossY, crossZ);
                        break;
                    }
                }
            }
            if (!ai::StandLeashFallbackLandingAllowed(ai, bot, obj, chosen.getX(), chosen.getY(), chosen.getZ(), leashReachYd))
            {
                leashChaseFallbackBlocked = true;
                leashChaseFallbackBlockedMs = nowMs;
                leashChaseFallbackBlockedX = bot->GetPositionX();
                leashChaseFallbackBlockedY = bot->GetPositionY();
                leashChaseFallbackBlockedZ = bot->GetPositionZ();
                return false;
            }
            LeashSourceScope const leashScope(*this, source);
            LeashFallbackLandingScope const fallbackLandingScope(*this, obj);
            bool const moved = MoveTo(obj->GetMapId(), chosen.getX(), chosen.getY(), chosen.getZ(),
                false, false, false, false, nullptr, true, true);
            if (moved)
            {
                LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
                leashChaseGoalEndX = chosen.getX();
                leashChaseGoalEndY = chosen.getY();
                leashChaseGoalEndZ = chosen.getZ();
                bool const launched = StandLeashLaunchedWalkEnd(bot, lastMove, leashChaseGoalEndX, leashChaseGoalEndY, leashChaseGoalEndZ);
                if (launched)
                {
                    leashChaseFallbackBlocked = false;
                    leashChaseGoalOn = true;
                    leashChaseGoalFallback = true;
                    leashChaseFallbackRetry = false;
                    leashChaseGoalEndFull = lastMove.plannedRouteEndSet && lastMove.plannedRouteEndFull;
                    leashChaseGoalFallbackSpline = bot->movespline ? bot->movespline->GetId() : 0;
                    leashChaseGoalTargetGuid = obj->GetGUID();
                    leashChaseGoalTargetX = obj->GetPositionX();
                    leashChaseGoalTargetY = obj->GetPositionY();
                    leashChaseGoalTargetZ = obj->GetPositionZ();
                    return true;
                }
            }
            leashChaseFallbackBlocked = true;
            leashChaseFallbackBlockedMs = nowMs;
            leashChaseFallbackBlockedX = bot->GetPositionX();
            leashChaseFallbackBlockedY = bot->GetPositionY();
            leashChaseFallbackBlockedZ = bot->GetPositionZ();
            return false;
        }
    }
    if (leashChaseGoalOn && !bot->IsStopped() && sameGoal)
        return true; // the guarded walk to this goal is running and its route is supervised
    LeashSourceScope const leashScope(*this, source);
    LeashFallbackLandingScope const chaseLandingScope(*this, cacheOn ? obj : nullptr);
    bool const moved = MoveTo(obj->GetMapId(), goalX, goalY, goalZ, false, false, false, false, nullptr, true, cacheOn);
    leashChaseGoalOn = moved;
    leashChaseGoalFallback = false;
    leashChaseFallbackRetry = false;
    leashChaseFallbackBlocked = false;
    leashChaseGoalX = goalX;
    leashChaseGoalY = goalY;
    leashChaseGoalZ = goalZ;
    leashChaseGoalTargetGuid = obj->GetGUID();
    if (moved)
    {
        leashChaseGoalWalkEndX = goalX;
        leashChaseGoalWalkEndY = goalY;
        leashChaseGoalWalkEndZ = goalZ;
        LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
        bool const launched = StandLeashLaunchedWalkEnd(bot, lastMove, leashChaseGoalWalkEndX, leashChaseGoalWalkEndY, leashChaseGoalWalkEndZ);
        leashChaseGoalWalkFullEnd = launched && lastMove.plannedRouteEndSet && lastMove.plannedRouteEndFull;
    }
    else
        leashChaseGoalWalkFullEnd = false;
    return moved;
}

// dmn-r10 follow: the native follow plans its own route, so a pack on its line refuses it; the walk that takes its place goes to the
// formation slot the follow aimed for, never to the point on the member's side of the target (that dropped the slot, and a member
// already within the follow distance on the wrong side reported arrival on every retry). Arrival is measured at the slot; a refused
// route holds the member (true: no native follow starts, and the guarded walk is asked again on the next tick).
bool MovementAction::StandLeashGuardedFollow(float slotX, float slotY, float slotZ)
{
    MotionMaster& mm = *bot->GetMotionMaster();
    auto const generator = mm.GetCurrentMovementGeneratorType();
    if (generator == CHASE_MOTION_TYPE || generator == FOLLOW_MOTION_TYPE)
    {
        mm.Clear();
        mm.Clear(MOTION_SLOT_DEFAULT);
        mm.MoveIdle(); // only the generator ends; the guarded walk below starts its own spline
    }
    bool const cacheOn = ai::StandLeashChasePathCacheOn();
    float const dx = bot->GetPositionX() - slotX, dy = bot->GetPositionY() - slotY, dz = bot->GetPositionZ() - slotZ;
    if (dx * dx + dy * dy + dz * dz <= ai::kStandLeashFollowSlotYd * ai::kStandLeashFollowSlotYd)
    {
        leashFollowGoalOn = false;
        leashFollowGoalSettled = false;
        return true; // at its slot: nothing to walk
    }
    bool sameSlot = false;
    bool sameSlotSettled = false;
    if (leashFollowGoalOn || leashFollowGoalSettled)
    {
        float const mx = slotX - leashFollowGoalX, my = slotY - leashFollowGoalY, mz = slotZ - leashFollowGoalZ;
        float const slotDistSq = mx * mx + my * my + mz * mz;
        sameSlot = slotDistSq < 4.0f;
        sameSlotSettled = slotDistSq <= ai::kStandLeashFollowSettleSlotYd * ai::kStandLeashFollowSettleSlotYd;
    }
    if (!cacheOn)
        leashFollowGoalSettled = false;
    bool const stopped = bot->IsStopped();
    bool const atWalkEnd = ai::StandLeashWalkEndReached(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
        leashFollowEndX, leashFollowEndY, leashFollowEndZ);
    if (cacheOn && leashFollowGoalSettled && sameSlotSettled && atWalkEnd)
        return true; // stopped as close to the off-mesh slot as the mesh allows; re-evaluate when the slot moves
    if (cacheOn && leashFollowGoalSettled && (!sameSlotSettled || !atWalkEnd))
        leashFollowGoalSettled = false; // moved away or the slot changed: walk again
    if (leashFollowGoalOn && !stopped && sameSlot)
        return true; // the walk to this slot is running and its route is supervised
    bool const walkEndOffSlot = !ai::StandLeashWalkEndReached(leashFollowEndX, leashFollowEndY, leashFollowEndZ,
        leashFollowGoalX, leashFollowGoalY, leashFollowGoalZ);
    if (ai::StandLeashFollowWalkSettles(cacheOn, leashFollowGoalOn, stopped, sameSlotSettled,
        leashFollowEndFull, atWalkEnd, walkEndOffSlot))
    {
        // The guarded walk ended at its navigable endpoint short of the slot (the mesh snapped it off itself): settle here instead
        // of re-sending it every tick. A walk stopped short by supervision or a clipped leg is not settled: the walk retries it.
        leashFollowGoalOn = false;
        leashFollowGoalSettled = true;
        return true;
    }
    LeashSourceScope const leashScope(*this, StandLeashSource::Follow);
    bool const moved = MoveTo(bot->GetMapId(), slotX, slotY, slotZ, false, false, false, false, nullptr, true, cacheOn);
    leashFollowGoalOn = moved;
    leashFollowGoalSettled = false;
    leashFollowGoalX = slotX;
    leashFollowGoalY = slotY;
    leashFollowGoalZ = slotZ;
    if (moved)
    {
        LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
        leashFollowEndX = slotX;
        leashFollowEndY = slotY;
        leashFollowEndZ = slotZ;
        bool const launched = StandLeashLaunchedWalkEnd(bot, lastMove, leashFollowEndX, leashFollowEndY, leashFollowEndZ);
        leashFollowEndFull = launched && lastMove.plannedRouteEndSet && lastMove.plannedRouteEndFull;
    }
    else
        leashFollowEndFull = false;
    return true; // the slot is this member's goal: a refused route holds it here
}

bool MovementAction::UsesOwnSideReach(float distance) const
{
    if (!sPlayerbotAIConfig.rangedChaseOwnSide || !(distance > 0.0f))
        return false;
    bool const rangedOrHealer = ai->IsRanged(bot) || ai->IsHeal(bot);
    bool const tank = rangedOrHealer && ai->IsTank(bot);
    bool const behind = rangedOrHealer && !tank && ai->HasStrategy("behind", BotState::BOT_STATE_COMBAT);
    return ai::OwnSideReachEligible(rangedOrHealer, tank, behind);
}

bool MovementAction::ChaseTo(WorldObject* obj, float distance, float angle)
{
    if (TortoiseBots::bg::BgObjectiveWalkHolds(bot))
        return true;

    // Player control first: a chase of the bot's player-issued attack target carries that target identity into its moves and is
    // not the stand-pull leash's (the party's own chases keep it).
    Unit* const orderedUnit = obj ? obj->ToUnit() : nullptr;
    if (ai::GroundFightApproachBlocked(ai, orderedUnit, true))
        return false;
    if (ai::PlayerChaseHeld(ai, bot, orderedUnit))
    {
        if (sServerFacade.GetChaseTarget(bot) == orderedUnit)
            ai->StopMoving();
        return false;
    }
    if (TortoiseBots::run::AvoidHeldTarget(bot, orderedUnit))
        return false;
    ObjectGuid const orderedTarget = orderedUnit && ai::StandPullPlayerOrdered(ai, orderedUnit->GetGUID()) ?
        orderedUnit->GetGUID() : ObjectGuid();
    bool const playerOrdered = !orderedTarget.IsEmpty();
    LeashOrderScope const leashOrderScope(*this, orderedTarget);

    if (ai::OpeningHoldFor(ai, bot, orderedUnit, playerOrder || playerOrdered))
        return false;
    if (!ai->CanMove())
    {
        sLog.outDetail("[BOT CHASE] %s: CanMove() blocked", (bot->GetName().c_str()));
        return false;
    }

    // #1265: the way out of a damaging liquid is under way: the chase waits (it neither replaces the exit nor stops it).
    if (ai::ExitLatchBlocks(ai, bot))
        return true;

    if (!orderedUnit || !ai->IsSafe(obj))
    {
        sLog.outDetail("[BOT CHASE] %s: IsSafe() blocked", (bot->GetName().c_str()));
        return false;
    }

    Unit* const chased = orderedUnit;
    uint32 const before = bot->movespline->GetId();
    Unit* const previousFightTarget = groundFightTarget;
    groundFightTarget = chased;
    TortoiseBots::orderguard::AtExit const restoreFightTarget([&]
    {
        groundFightTarget = previousFightTarget;
        uint32 const id = bot->movespline->GetId();
        if (!previousFightTarget && before != id && bot->IsValidAttackTarget(chased) &&
            (bot->GetMap()->IsDungeon() || bot->GetMap()->IsRaid()))
        {
            auto& wait = AI_VALUE(LastMovement&, "last movement").playerChaseWait;
            wait.reachTarget = chased->GetGUID();
            wait.reachSplineId = id;
            wait.reachPlayerOrdered = playerOrder || playerOrdered;
        }
    });
    bool const ownSide = UsesOwnSideReach(distance);
    bool const melee = distance <= 0.0f;
    bool behind = !ownSide && chased->GetVictim() != bot && ai->HasStrategy("behind", BotState::BOT_STATE_COMBAT);
    auto const stopRearChase = [&]()
    {
        if (behindChaseTarget != obj->GetGUID())
            return;
        if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE &&
            sServerFacade.GetChaseTarget(bot) == chased)
            ai->StopMoving();
        behindChaseTarget.Clear();
    };
    if (!behind)
        stopRearChase();

    // The keep-out sees melee reach before it becomes an offset for the core chase.
    if (sPlayerbotAIConfig.avoidCreatureAuras && HoldChaseOutsideKeepout(obj, distance))
        return true;

    if (behind)
        angle = GetBehindChaseAngle();
    if (angle > 20)
        angle = 0;

    // A live boss anchor (BossAnchorPolicy.h, Hakkar's platform): no chase to a hostile beyond its radius plus the melee
    // reach, and every chase destination stays on the circle. Without a live anchor row none of this runs.
    // The meet receiver's chase of its own meet Son inside the bounded allowance (DungeonRunSeekMeetTakeReach,
    // MeetSonChaseExempt) skips the gate and the clamps for that target only; every other chase stays anchored.
    BossAnchorCircle anchor;
    const bool anchored = LiveBossAnchor(ai, bot, anchor) && !MeetSonChaseExempt(ai, bot, chased);
    if (anchored && bot->IsHostileTo(chased) &&
        !AnchorAllowsChase(anchor, obj->GetPositionX(), obj->GetPositionY(), kBossAnchorChaseReachYd))
    {
        sLog.outDetail("[BOT CHASE] %s -> %s: outside the boss anchor, held", (bot->GetName().c_str()), (obj->GetName().c_str()));
        return false;
    }


    UpdateMovementState();

    bot->SetEmoteState(EMOTE_ONESHOT_NONE);
    if (bot->GetStandState() != UNIT_STAND_STATE_STAND)
        bot->SetStandState(UNIT_STAND_STATE_STAND);


    // Calculate the chase position
    const WorldPosition botPosition(bot);
    const WorldPosition targetPosition(obj);

    const float distanceToTarget = botPosition.distance(targetPosition);

    if (ownSide && bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE &&
        sServerFacade.GetChaseTarget(bot) == obj)
        ai->StopMoving();

    // MoveTo checks the destination and route in instances. The chase's outdoor retry hold also applies to point walks.
    if (ownSide && !bot->GetMap()->IsDungeon() &&
        HoldChaseOutOfMagma(obj, distance, angle) == ChaseMagmaResult::Handled)
        return true;

    // A target out of line of sight is approached the way a far one is: by path to the
    // target itself. The straight-line chase point below is snapped to the ground and
    // must be visible from the bot (IsValidPosition), so for a target inside a mine
    // and a bot on the hill above it that point is the hill - the bot walks there,
    // still sees nothing and repeats, or falls back to a chase that does not move.
    if (distanceToTarget > sPlayerbotAIConfig.sightDistance || !bot->IsWithinLOSInMap(obj, LINEOFSIGHT_ALL_CHECKS))
    {
        float farX = targetPosition.getX();
        float farY = targetPosition.getY();
        float farZ = targetPosition.getZ();
        if (anchored && !ClampMoveToBossAnchor(ai, bot, farX, farY, farZ))
            return false;
        // #1265: nor is a far or hidden melee target walked to through magma where its chase would wait (outdoors MoveTo reads no magma).
        if (melee && HoldMeleeChaseRoute(chased))
            return true;
        return MoveTo(targetPosition.GetMapId(), farX, farY, farZ);
    }

    BossAnchorCircle const* const activeAnchor = anchored ? &anchor : nullptr;
    if (behind && melee)
    {
        if (ChaseNearTarget(chased, kBehindMeleeChaseDistance, angle, ownSide, true, true, playerOrdered, activeAnchor))
            return true;
        // The running generator can otherwise path back to the refused spot on its next update.
        stopRearChase();
        distance = 0.0f;
        angle = 0.0f;
        behind = false;
    }
    return ChaseNearTarget(chased, distance, angle, ownSide, behind, false, playerOrdered, activeAnchor);
}

bool MovementAction::ChaseNearTarget(Unit* chased, float distance, float angle, bool ownSide, bool behind,
    bool rearSlot, bool playerOrdered, BossAnchorCircle const* activeAnchor)
{
    WorldObject* const obj = chased;
    bool const anchored = activeAnchor != nullptr;
    BossAnchorCircle const anchor = anchored ? *activeAnchor : BossAnchorCircle{};
    const WorldPosition botPosition(bot);
    const WorldPosition targetPosition(obj);
    const G3D::Vector3 botPoint = botPosition.GetVector3();
    const G3D::Vector3 targetPoint = targetPosition.GetVector3();
    const float distanceToTarget = botPosition.distance(targetPosition);

    float slotX = obj->GetPositionX(), slotY = obj->GetPositionY(), slotZ = obj->GetPositionZ();
    if (rearSlot)
    {
        obj->GetNearPoint(bot, slotX, slotY, slotZ, distance, obj->ToAbsoluteAngle(angle));
        if (ai::SideRoomWalkRefused(ai, bot, slotX, slotY, slotZ) ||
            (!playerOrdered && ai::LedgeHoldWalkRefused(ai, bot, slotX, slotY, slotZ)))
            return false;
    }
    auto const getChaseSlot = [&](float& x, float& y, float& z)
    {
        if (rearSlot)
        {
            x = slotX;
            y = slotY;
            z = slotZ;
        }
        else
            obj->GetNearPoint(bot, x, y, z, distance, obj->ToAbsoluteAngle(angle));
    };

    auto const* clouds = CloudsForWalk();
    if (clouds && !ownSide)
    {
        float x = obj->GetPositionX(), y = obj->GetPositionY(), z = obj->GetPositionZ();
        if (distance > 0.0f)
            getChaseSlot(x, y, z);
        CloudWalk const walk = CloudWalkVerdict(clouds, x, y, z, chased);
        if (walk != CloudWalk::Allow)
        {
            if (rearSlot)
                return false;
            if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE)
                ai->StopMoving();
            return walk == CloudWalk::FindMeleePoint && MoveTo(obj->GetMapId(), x, y, z);
        }
    }

    if (ownSide)
    {
        if (ai::OwnSideReachStepFor(true, true, bot->GetDistance(obj) <= distance, false) == ai::OwnSideReachStep::Stop)
            return true;
        if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == EFFECT_MOTION_TYPE && !bot->IsStopped())
            return false;
        if (ai::SideRoomWalkRefused(ai, bot, obj->GetPositionX(), obj->GetPositionY(), obj->GetPositionZ()) ||
            (!playerOrdered &&
                ai::LedgeHoldWalkRefused(ai, bot, obj->GetPositionX(), obj->GetPositionY(), obj->GetPositionZ())))
            return false;
    }

    // dmn-r10 (Codex r10): THE gate of the core chase under a stand pull's leash. Every branch below that starts or keeps a chase
    // generator (the magma ring chase, the hazard path, the running-chase early return, the jump shortcut, the final MoveChase) is
    // behind it: a chase plans and re-plans its own route, which no idle-pack guard reads, so while the leash holds this member with an
    // idle unit in its read no core chase exists here. The goal is walked by the guarded route instead (StandLeashGuardedChase: the
    // same MoveTo2 judge and route object as the hostile reach), and StandLeashRouteSupervise ends any chase started elsewhere.
    // Codex r19: the route checked is the one the generator walks: its offset near point (distance at the final angle), not the
    // target's own position.
    if (!ownSide && ai::StandLeashHoldsMember(ai, bot))
    {
        float chaseX = obj->GetPositionX(), chaseY = obj->GetPositionY(), chaseZ = obj->GetPositionZ();
        if (distance > 0.0f)
            getChaseSlot(chaseX, chaseY, chaseZ);
        if (!playerOrdered && ai::StandLeashCoreChaseHeld(ai, bot, obj->GetGUID(), chaseX, chaseY, chaseZ))
            return !rearSlot && StandLeashGuardedChase(obj, std::max(0.0f, distance));
    }

    // Magma hold (MagmaHazardPolicy.h, RFC first-bridge deaths 2026-11-13):
    // the chase goal comes off the navmesh unsampled, so a melee chase could
    // walk onto a lava-covered shelf. Here, after the far/out-of-sight
    // hand-off above (a MoveTo to the target itself, guarded by MoveTo) and
    // before the point move and core chase below; `angle` is the final one
    // MoveChase gets, so the guard plans against the slot the core walks to.
    if (!ownSide)
    {
        ChaseMagmaResult const magma = HoldChaseOutOfMagma(obj, distance, angle, behind, rearSlot);
        if (magma == ChaseMagmaResult::RearSlotRefused)
            return false;
        if (magma == ChaseMagmaResult::Handled)
            return true;
    }

    Unit const* targetUnit = chased;
    bool const chaseFloorExempt = bot->IsFlying() || bot->IsInFlight() || bot->GetTransport() ||
        bot->IsInWater() || bot->IsUnderWater() || bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING) ||
        sServerFacade.IsUnderwater(bot) || obj->GetTransport() ||
        (targetUnit && (targetUnit->IsFlying() || targetUnit->IsInFlight() ||
            targetUnit->IsInWater() || targetUnit->IsUnderWater() ||
            targetUnit->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING) ||
            sServerFacade.IsUnderwater(const_cast<Unit*>(targetUnit))));

    auto const targetChaseFloorSinks = [&]()
    {
        float clampedTargetZ = obj->GetPositionZ();
        bot->UpdateAllowedPositionZ(obj->GetPositionX(), obj->GetPositionY(), clampedTargetZ);
        return obj->GetPositionZ() - clampedTargetZ > kMaxWaypointDrop;
    };
    auto const chaseSlotSinks = [&](ai::ApproachPoint const& target, ai::ApproachPoint& slot)
    {
        ai::ChaseSlotFacts facts;
        facts.keyOn = TortoiseBots::run::tuning::ChaseSlotFloorOn();
        facts.dungeon = bot->GetMap()->IsDungeon();
        facts.floorExempt = chaseFloorExempt;
        facts.liveRun = facts.keyOn && TortoiseBots::run::BotInLiveRun(bot);
        facts.playerOrdered = playerOrdered;
        facts.realPlayer = ai->IsRealPlayer();
        facts.distance = distance;
        if (!ai::ChaseSlotRuleApplies(facts))
            return false;

        if (!ownSide)
            getChaseSlot(slot.x, slot.y, slot.z);
        auto const ringZ = [&](float bearing)
        {
            float x = target.x, y = target.y, z = target.z;
            obj->GetNearPoint(bot, x, y, z, distance, bearing);
            return z;
        };
        if (!ai::ChaseSlotSinks(target.z, slot.z, kMaxWaypointDrop, ringZ))
            return false;

        TortoiseBots::run::BotRunNoteChaseFloor(bot, targetUnit, slot.z);
        return true;
    };
    auto const chaseFloorWalkGoal = [&](ai::ApproachPoint const& slot, ai::ApproachPoint const& fallback)
    {
        float levelZ = fallback.z;
        bool const levelFound = SameLevelFloorHeight(bot->GetMap(), slot.x, slot.y, fallback.z, levelZ);
        return ai::ChaseSlotWalkGoal(slot, levelFound, levelZ, fallback);
    };

    const G3D::Vector3 directionToTarget = (targetPoint - botPoint).directionOrZero();
    G3D::Vector3 endPoint = botPoint + (directionToTarget * std::min(distance, distanceToTarget));
    if (behind)
        getChaseSlot(endPoint.x, endPoint.y, endPoint.z);
    else if (ownSide)
    {
        // GetNearPoint can try other bearings for sight. A checked walk needs a point independent of the target's facing.
        ai::ApproachPoint const target{obj->GetPositionX(), obj->GetPositionY(), obj->GetPositionZ()};
        float const slotDistance = distance + BoundingRadius(obj) + BoundingRadius(bot);
        ai::MagmaPoint const radial = ai::ChaseGoalPoint(target.x, target.y, 0.0f, slotDistance, obj->GetAbsoluteAngle(bot));
        endPoint = G3D::Vector3(radial.x, radial.y, target.z);
        if (!chaseFloorExempt)
        {
            bot->UpdateAllowedPositionZ(endPoint.x, endPoint.y, endPoint.z);
            if (bot->GetMap() && bot->GetMap()->IsDungeon())
            {
                ai::ApproachPoint slot{endPoint.x, endPoint.y, endPoint.z};
                if (targetChaseFloorSinks() || chaseSlotSinks(target, slot))
                {
                    ai::ApproachPoint const goal = chaseFloorWalkGoal(slot, target);
                    endPoint = G3D::Vector3(goal.x, goal.y, goal.z);
                }
            }
        }
    }
    WorldPosition endPosition(obj->GetMapId(), endPoint.x, endPoint.y, endPoint.z);
    bool endValid = endPosition.isValid();
    bool holdForHazard = false;
    if (!ownSide && !chaseFloorExempt)
    {
        float floorZ = endPoint.z;
        if (SameLevelFloorHeight(bot->GetMap(), endPoint.x, endPoint.y, endPoint.z, floorZ))
            endPosition.setZ(floorZ);
        else if (distance > 0.0f)
            endValid = false;
    }
    if (anchored && endValid)
    {
        float endX = endPosition.getX();
        float endY = endPosition.getY();
        float endZ = endPosition.getZ();
        if (!ClampMoveToBossAnchor(ai, bot, endX, endY, endZ))
            return false;
        endPosition = WorldPosition(obj->GetMapId(), endX, endY, endZ);
        endPoint = G3D::Vector3(endX, endY, endZ);
    }

    // Check if the end position is inside a hazard
    HazardPosition hazardPosition;
    bool const endInHazard = endValid && endPosition.isValid() && IsHazardNearPosition(endPosition, &hazardPosition);
    if (endInHazard)
    {
        // Try to generate a nearby position outside the hazard
        const G3D::Vector3 hazardPoint = hazardPosition.first.GetVector3();
        const float hazardRangeOffset = hazardPosition.second * 1.5f;
        // A hazard centred on the fixed slot supplies no bearing for a sideways step.
        G3D::Vector3 const dodgeFrom =
            ownSide && ai::OwnSideDodgeFromBot(endPoint.x, endPoint.y, hazardPoint.x, hazardPoint.y) ? botPoint : endPoint;

        if (anchored)
        {
            // A live boss anchor: both dodges, left then right, are clamped onto the circle and must clear the hazard,
            // stand on the platform floor and pass the hazard and navigation checks; the first that passes is taken,
            // and with neither the chase is held this tick.
            const G3D::Vector3 left = CalculatePerpendicularPoint(dodgeFrom, hazardPoint, hazardRangeOffset, true).GetVector3();
            const G3D::Vector3 right = CalculatePerpendicularPoint(dodgeFrom, hazardPoint, hazardRangeOffset, false).GetVector3();
            const float dodgeXs[2] = {left.x, right.x};
            const float dodgeYs[2] = {left.y, right.y};
            float dodgeX = 0.0f;
            float dodgeY = 0.0f;
            float dodgeZ = 0.0f;
            auto const accept = [&](float px, float py)
            {
                Map* map = bot->GetMap();
                float const floor = map ? MapHeight(map, px, py, anchor.z + 5.0f) : INVALID_HEIGHT;
                if (!AnchorFloorOk(anchor, floor > INVALID_HEIGHT, floor))
                    return false;
                WorldPosition const candidate(obj->GetMapId(), px, py, floor);
                if (IsHazardNearPosition(candidate) || !IsValidPosition(candidate, botPosition))
                    return false;
                dodgeZ = floor;
                return true;
            };
            if (AnchorPickDodge(anchor, hazardPoint.x, hazardPoint.y, hazardPosition.second, dodgeXs, dodgeYs,
                    dodgeX, dodgeY, accept) < 0)
                return false;
            endPosition = WorldPosition(obj->GetMapId(), dodgeX, dodgeY, dodgeZ);
        }
        else if (ownSide)
        {
            auto const readDodge = [&](bool left, ai::ApproachPoint& point)
            {
                auto const dodge = CalculatePerpendicularPoint(dodgeFrom, hazardPoint, hazardRangeOffset, left).GetVector3();
                point = {dodge.x, dodge.y, dodge.z};
                if (!chaseFloorExempt && !SameLevelFloorHeight(bot->GetMap(), point.x, point.y, endPoint.z, point.z))
                    return false;
                return IsValidPosition(WorldPosition(bot->GetMapId(), point.x, point.y, point.z), botPosition);
            };
            ai::ApproachPoint left, right;
            bool const leftClear = readDodge(true, left);
            bool const rightClear = !leftClear && readDodge(false, right);
            ai::OwnSideDodgeChoice const dodge = ai::OwnSideDodgeFor(left, leftClear, right, rightClear);
            if (dodge.step == ai::OwnSideReachStep::Hold)
                return false;
            endPosition.setX(dodge.point.x);
            endPosition.setY(dodge.point.y);
            endPosition.setZ(dodge.point.z);
        }
        else
        {
            float const floorReferenceZ = botPoint.z;
            // Generate point translated to the left
            G3D::Vector3 possibleEndPoint = CalculatePerpendicularPoint(dodgeFrom, hazardPoint, hazardRangeOffset, true).GetVector3();
            float leftFloorZ = possibleEndPoint.z;
            bool const leftOnFloor = chaseFloorExempt ||
                SameLevelFloorHeight(bot->GetMap(), possibleEndPoint.x, possibleEndPoint.y, floorReferenceZ, leftFloorZ);

            // Check if point is valid
            WorldPosition possibleEndPosition(bot->GetMapId(), possibleEndPoint.x, possibleEndPoint.y, leftFloorZ);
            if (leftOnFloor && IsValidPosition(possibleEndPosition, botPosition))
            {
                endPosition.x = possibleEndPoint.x;
                endPosition.y = possibleEndPoint.y;
                endPosition.z = leftFloorZ;
            }
            else
            {
                // Generate point translated to the right
                possibleEndPoint = CalculatePerpendicularPoint(dodgeFrom, hazardPoint, hazardRangeOffset, false).GetVector3();
                float rightFloorZ = possibleEndPoint.z;
                bool const rightOnFloor = chaseFloorExempt ||
                    SameLevelFloorHeight(bot->GetMap(), possibleEndPoint.x, possibleEndPoint.y, floorReferenceZ, rightFloorZ);
                if (rightOnFloor)
                {
                    endPosition.x = possibleEndPoint.x;
                    endPosition.y = possibleEndPoint.y;
                    endPosition.z = rightFloorZ;
                }
                else
                {
                    endValid = false;
                    holdForHazard = true;
                }
            }
        }
    }

    if (ownSide)
    {
        if (!endValid || !endPosition.isValid())
            return false;
        float const x = endPosition.getX(), y = endPosition.getY(), z = endPosition.getZ();
        if (chased && bot->IsHostileTo(chased) && !ai::FightTetherAllowsPoint(ai, bot, x, y, z))
            return false;
        return MoveTo(obj->GetMapId(), x, y, z, false, false, false, false, "move_reach");
    }

    MotionMaster& mm = *bot->GetMotionMaster();

    // Prevent moving if requested to move into a hazard
    if (endValid && endPosition.isValid() && IsValidPosition(endPosition, botPosition))
    {
        std::vector<WorldPosition> path = botPosition.GetPathTo(endPosition,bot);
        if (!chaseFloorExempt && ai::FirstShaftIndex(path.size(), [&](std::size_t i, float& x, float& y, float& z)
                { x = path[i].getX(); y = path[i].getY(); z = path[i].getZ(); }, path.size()) < path.size())
        {
            sLog.outDetail("[BOT CHASE] %s -> %s: chase path crosses shaft, held",
                (bot->GetName().c_str()), (obj->GetName().c_str()));
            return false;
        }
        if (rearSlot && (path.empty() ||
            targetPosition.distance(path.back()) >= bot->GetMeleeRange(chased)))
            return false;
        bool const hazardPath = GeneratePathAvoidingHazards(path);
        // The hazard-avoiding path inserts sideways points; under a live boss anchor every one must stay inside, or
        // the chase is held this tick.
        std::vector<std::pair<float, float>> pathXY;
        if (anchored && hazardPath)
            for (const WorldPosition& point : path)
                pathXY.emplace_back(point.getX(), point.getY());
        if (anchored && hazardPath && !AnchorPathInside(anchor, pathXY))
        {
            sLog.outDetail("[BOT CHASE] %s -> %s: hazard path leaves the boss anchor, held", (bot->GetName().c_str()),
                (obj->GetName().c_str()));
            return false;
        }
        if (hazardPath)
        {
            WorldPosition const& end = path.back();
            if (CloudWalkVerdict(clouds, end.getX(), end.getY(), end.getZ(), chased) != CloudWalk::Allow)
                return false;
            if (auto const result = MeshHoleUnitWalk(chased, distance, std::max(distance, MeshHoleSpellRange())))
                return *result;
            float distance = botPosition.GetPathLength(path);
            ai::RememberPlayerGroundWalk(ai);
            mm.Clear();
            mm.Clear(MOTION_SLOT_DEFAULT);
            mm.MoveIdle();
            mm.Update(0); // Idle initialization calls StopMoving, so run it before launching the spline.
            if (ai::RestorePlayerGroundWalk(ai))
                return false;

            std::vector<G3D::Vector3> pointsArray = WorldPosition().toPointsArray(path);
            if (ai::PlayerGroundRouteBlocked(ai, bot, pointsArray) ||
                ai::RunWalkDoorVetoed(ai, bot, pointsArray, getName().c_str()))
                return false;
            Movement::MoveSplineInit init(bot);
            init.MovebyPath(pointsArray);
            if (init.Launch() <= 0 && PacesGroundReach() && GroundReachOnFoot(ai, chased))
                return false;
            sLog.outDetail("[BOT CHASE] %s -> %s: dist=%.1f target=%.1f pts=%u wait=%.2f (MovePath)",
                (bot->GetName().c_str()), (obj->GetName().c_str()), distanceToTarget, distance, (uint32)path.size(), distance / bot->GetSpeed(MOVE_RUN));
            WaitForReach(distance);
            return true;
        }
        sLog.outDetail("[BOT CHASE] %s -> %s: dist=%.1f no hazard-avoidance path (no hazards or unroutable), using MoveChase", (bot->GetName().c_str()), (obj->GetName().c_str()), distanceToTarget);
    }
    else
    {
        endValid = false;
        sLog.outDetail("[BOT CHASE] %s -> %s: dist=%.1f endPos invalid, falling back", (bot->GetName().c_str()), (obj->GetName().c_str()), distanceToTarget);
    }

    auto const keepChaseVictim = [&]()
    {
        bot->SetSelection(obj->GetGUID());
        if (!ai->IsOrderedRogueTarget(chased) || bot->GetVictim() != chased ||
            !bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING))
            bot->Attack(chased, false);
    };
    auto const keepChasing = [&]()
    {
        if (mm.GetCurrentMovementGeneratorType() != CHASE_MOTION_TYPE || bot->IsStopped() ||
            (behind && behindChaseTarget != obj->GetGUID()) || sServerFacade.GetChaseTarget(bot) != obj)
            return false;
        keepChaseVictim();
        return true;
    };
    if (!rearSlot && keepChasing())
        return true;

    // charge
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == EFFECT_MOTION_TYPE && !bot->IsStopped())
    {
        return false;
    }

    if (!ai->IsSafe(obj)) return false;

    // Find jump shortcut
    if (!rearSlot && ai->HasStrategy("follow chase", BotState::BOT_STATE_NON_COMBAT) && ai->AllowActivity())
    {
        bool tryJump = ai->DoSpecificAction("jump::chase", Event(), true);
        if (tryJump)
            return true;
    }

    if (holdForHazard)
        return false;

    // The core chase follows its target wherever it goes: never toward one outside a live boss anchor.
    if (anchored && !InsideAnchor(anchor, obj->GetPositionX(), obj->GetPositionY()))
        return false;

    keepChaseVictim();

    // #1265 ledge hold v3: the walk to the target is tested as the dispatch tests a route, before the sinking-floor MoveTo and the core
    // chase below (the chase is no dispatch, so the route test never sees it), in and out of combat. A refusal RETURNS: a refused
    // MoveTo must not fall through to the core chase.
    // The slot (distance + angle off the target) is where the core chase walks to, and it can lie past the line with the target on the safe
    // side: the slot is tested as well as the target's own spot.
    // SideRoomGates has no player exemption: a bot never chases through a shut side-room gate.
    if (ai::SideRoomWalkRefused(ai, bot, obj->GetPositionX(), obj->GetPositionY(), obj->GetPositionZ()))
        return false;
    if (!rearSlot && distance > 0.0f)
    {
        float slotX = obj->GetPositionX(), slotY = obj->GetPositionY(), slotZ = obj->GetPositionZ();
        obj->GetNearPoint(bot, slotX, slotY, slotZ, distance, obj->ToAbsoluteAngle(angle));
        if (ai::SideRoomWalkRefused(ai, bot, slotX, slotY, slotZ))
            return false;
    }
    if (!playerOrdered)
    {
        if (ai::LedgeHoldWalkRefused(ai, bot, obj->GetPositionX(), obj->GetPositionY(), obj->GetPositionZ()))
            return false;
        if (!rearSlot && distance > 0.0f)
        {
            float slotX = obj->GetPositionX(), slotY = obj->GetPositionY(), slotZ = obj->GetPositionZ();
            obj->GetNearPoint(bot, slotX, slotY, slotZ, distance, obj->ToAbsoluteAngle(angle));
            if (ai::LedgeHoldWalkRefused(ai, bot, slotX, slotY, slotZ))
                return false;
        }
    }

    // Inside a dungeon on a WMO floor over terrain/water, ForeverCore's MoveChase
    // clamps destinations with UpdateAllowedPositionZ and can sink bots under the
    // floor. Preserve distance/angle and route via MoveTo (KeepStairNavmeshZ) instead.
    if (bot->GetMap() && bot->GetMap()->IsDungeon() && !chaseFloorExempt)
    {
        if (targetChaseFloorSinks())
        {
            float destX = obj->GetPositionX();
            float destY = obj->GetPositionY();
            float destZ = obj->GetPositionZ();
            if (distance > 0.0f)
            {
                getChaseSlot(destX, destY, destZ);
                destZ = chaseFloorWalkGoal({destX, destY, destZ}, {destX, destY, obj->GetPositionZ()}).z;
            }
            if (MoveTo(obj->GetMapId(), destX, destY, destZ))
                return true;
            if (rearSlot || (PacesGroundReach() && GroundReachOnFoot(ai, chased)))
                return false;
            if (ai::SideRoomWalkRefused(ai, bot, destX, destY, destZ))
                return false;
            // #1265: a MoveTo the ledge hold refused ends the chase here; it does not fall through to the core chase below.
            if (!playerOrdered && ai::LedgeHoldWalkRefused(ai, bot, destX, destY, destZ))
                return false;
        }
        else
        {
            // TortoiseBots.Run.ChaseSlotFloor (RangedApproachPolicy.h): the target's own spot is fine, the slot the core would walk
            // to may not be. A running rear chase must check its slot again when the target turns. A refused floor walk
            // keeps the target and the order and ends any running chase.
            ai::ApproachPoint const target{obj->GetPositionX(), obj->GetPositionY(), obj->GetPositionZ()};
            ai::ApproachPoint slot = target;
            if (chaseSlotSinks(target, slot))
            {
                // A walk that still ends in reach of the target is kept: the side comes from where the bot stands now.
                if (!bot->IsStopped() && !bot->movespline->Finalized() &&
                    bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != CHASE_MOTION_TYPE)
                {
                    G3D::Vector3 const end = bot->movespline->FinalDestination();
                    float const reach = distance + bot->GetCombatReach() + (targetUnit ? targetUnit->GetCombatReach() : 0.0f);
                    if (ai::ChaseSlotKeepWalk({end.x, end.y, end.z}, target, reach, kMaxWaypointDrop))
                        return true;
                }
                ai::ApproachPoint const goal = chaseFloorWalkGoal(slot, target);
                if (MoveTo(obj->GetMapId(), goal.x, goal.y, goal.z))
                    return true;
                // An older chase left idle would take a new slot by itself when the target moves or turns, and sink after
                // all: it ends here. The target and the order stay.
                if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE)
                    ai->StopMoving();
                return false;
            }
        }
    }

    if (rearSlot && (!endValid || endInHazard || (anchored && !InsideAnchor(anchor, slotX, slotY))))
        return false;
    if (rearSlot && keepChasing())
        return true;

    if (!GuardedChase(chased, distance, angle, behind))
        return false;
    float dist = sServerFacade.GetDistance2d(bot, obj);
    float distDiff = dist > distance ? dist - distance : 0.f;
    sLog.outDetail("[BOT CHASE] %s -> %s: dist=%.1f target=%.1f wait=%.2f (MoveChase)",
        (bot->GetName().c_str()), (obj->GetName().c_str()), dist, distance, distDiff / bot->GetSpeed(MOVE_RUN));
    WaitForReach(distDiff);

    return true;
}

float MovementAction::MoveDelay(float distance)
{
    return distance / bot->GetSpeed(MOVE_RUN);
}

namespace
{
    // #577: one INFO line per bot and decision change, never per tick, so the next live run reads the follow's ride
    // decisions without Detail logging. "board" is the relocation onto the master's own stopped deck spot, "leave" the
    // relocation to his settled position off every platform, "hold" a wait for a stop or a reachable master, "detach"
    // a cleared stale transport state. Returning to no decision is silent.
    enum FollowRideLog : int
    {
        FollowRideNone = 0,
        FollowRideBoard = 1,
        FollowRideLeave = 2,
        FollowRideHold = 3,
        FollowRideDetach = 4
    };

    char const* FollowRideLogName(int state)
    {
        switch (state)
        {
            case FollowRideBoard: return "board";
            case FollowRideLeave: return "leave";
            case FollowRideHold: return "hold";
            case FollowRideDetach: return "detach";
            default: return "none";
        }
    }

    void LogFollowRide(Player* bot, Unit* target, int state, float distance2d, float levelGap)
    {
        static thread_local std::unordered_map<std::uint64_t, int> lastState;
        int& last = lastState[bot->GetGUID().GetCounter()];
        if (last == state)
            return;
        last = state;
        if (state == FollowRideNone)
            return;
        sLog.outString("[W5] follow-ride bot=%s master=%s decision=%s dist2d=%.1f dz=%.1f",
            bot->GetName().c_str(), target->GetName().c_str(), FollowRideLogName(state), distance2d, levelGap);
    }

    // The master's settle watch behind TransportFollowPolicy::MasterSettled: one per bot, reset every tick the master
    // rides a platform so his step-off starts the clock. The 1 s keeps a relocation from chasing a position a teleport
    // or a fall has not finished moving.
    bool MasterSettledFor(Player* bot, Unit* target, bool masterAboard)
    {
        static thread_local std::unordered_map<std::uint64_t, ai::TransportFollowPolicy::MasterSettledWatch> watches;
        ai::TransportFollowPolicy::MasterSettledWatch& watch = watches[bot->GetGUID().GetCounter()];
        if (masterAboard)
        {
            ai::TransportFollowPolicy::ResetMasterSettled(watch);
            return false;
        }
        Player* const master = target->ToPlayer();
        bool const teleporting = master && master->IsBeingTeleported();
        return ai::TransportFollowPolicy::MasterSettled(watch,
            target->HasUnitMovementFlag(MOVEMENTFLAG_FALLING), teleporting,
            target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(), WorldTimer::getMSTime());
    }

    // The board lands the bot just beside the master on the deck rather than inside him; local yards, on the platform's
    // own deck plane.
    constexpr float kBoardSpotSideOffsetYd = 0.5f;
}

// The follow step's hold while a transport decision says wait: the walk under way stops and the follow generator goes,
// so nothing carries the bot on until the decision changes (review of 3cd066baa).
void MovementAction::HoldTransportFollow()
{
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE || !bot->movespline->Finalized())
        ai->StopMoving(false);
}

bool MovementAction::FollowOnTransport(Unit* target)
{
    auto const* botShip = TransportOfCompat(bot);
    auto& landing = ai->GetFollowShipLanding();
    if (landing.first && (botShip || landing.first != bot->FindMap())) ai->ClearFollowShipLanding();
    if (!target || !bot->IsInWorld() || !target->IsInWorld() || target->FindMap() != bot->FindMap() ||
        (botShip && target->GetVehicle()))
    {
        if (botShip)
            HoldTransportFollow();
        return botShip || landing.first;
    }
    if (landing.first && !target->GetTransport())
    {
        auto& departure = ai->GetFollowShipDeparture();
        uint32 const now = WorldTimer::getMSTime();
        uint32 const retryMs = departure.CatchUpDue(bot) ? 3000 : 1000;
        if (landing.second != bot->movespline->GetId()) landing.second = 0;
        if (!landing.second && bot->GetExactDist(target) <= 1.0f &&
            ai::DryShipLanding(bot) && ai::RouteLeaveOnFoot(bot, target->ToPlayer()))
            ai->ClearFollowShipLanding();
        else if (!landing.second && (!departure.lastTryMs || now - departure.lastTryMs >= retryMs) &&
            ai->CanMove() && !ai::ExitLatchBlocks(ai, bot))
        {
            departure.lastTryMs = now;
            if (ai::RouteLeaveOnFoot(bot, target->ToPlayer()) && ai::WalkToDock(bot, target, {}, false, nullptr, true))
                landing.second = bot->movespline->GetId();
        }
        if (landing.first && (!landing.second ||
            (landing.second == bot->movespline->GetId() && !bot->movespline->Finalized())))
            return true;
        ai->ClearFollowShipLanding();
    }

    // #577: a passenger whose attach landed while its platform moved (a catch-up teleport onto a
    // moving lift) carries an offset off the deck (+4.4 / -3.39 yd on the Deeprun Tram) and can neither board nor step
    // off: the deck check answers "not on the deck" and the platform is the same. Put it back on the deck surface under
    // it first, or detach it when the hull has none there, and decide on the corrected state.
    WorldObject* const botPlatformObject = tbhost::ride::PlatformObjectOf(bot);
    if (botPlatformObject && !botShip)
        tbhost::ride::ResetPassengerOnDeck(bot, botPlatformObject);
    // Either platform implementation counts: a ship or zeppelin, and the Deeprun Tram and the city lifts (animated
    // type-11 game objects) (review of 666975d9f, high 1). A vehicle seat is a TransportBase too: a bot carried by one
    // stays the core's vehicle business, and a master riding one has no deck to step onto.
    TransportBase* const botPlatform = PlatformOfCompat(bot);
    TransportBase* const masterPlatform = PlatformOfCompat(target);
    if ((bot->GetTransport() && !botPlatform) || (target->GetTransport() && !masterPlatform))
        return false;

    WorldObject* const masterPlatformObject = masterPlatform ? tbhost::ride::PlatformObjectOf(target) : nullptr;

    ai::TransportFollowPolicy::TransportFollowInput in;
    in.botAboard = botPlatform != nullptr;
    in.masterAboard = masterPlatform != nullptr;
    in.routeTransport = dynamic_cast<Transport*>(masterPlatform) != nullptr;
    in.botRouteTransport = dynamic_cast<Transport*>(botPlatform) != nullptr;
    in.sameTransport = botPlatform == masterPlatform;
    in.botStaleTransport = !bot->GetTransport() && !bot->m_movementInfo.transport.guid.IsEmpty();
    // Feet to feet (review of 1139adb93): GetDistance subtracts both combat reaches.
    in.distance2d = bot->GetExactDist2d(target);
    in.levelGap = std::fabs(bot->GetPositionZ() - target->GetPositionZ());
    // The master's platform must stand at its stop before the bot is put on it; an unreadable platform reads as moving.
    if (masterPlatformObject)
        in.platformStopped = tbhost::ride::PlatformStopped(masterPlatformObject);
    auto& [dock, stop, spline, tries, progress, closestPier] = ai->GetFollowDock();
    if (!in.routeTransport || !in.platformStopped)
        dock.Clear();
    else if (dock != masterPlatformObject->GetGUID() ||
        masterPlatformObject->GetExactDistSq(stop.GetPositionX(), stop.GetPositionY(), stop.GetPositionZ()) > 1.0f)
        ai->GetFollowDock() = {masterPlatformObject->GetGUID(), masterPlatformObject->GetPosition(), {}, 0, {},
            std::numeric_limits<float>::max()};
    if (in.routeTransport && in.platformStopped && !in.botAboard &&
        (in.distance2d > ai::TransportFollowPolicy::kBoardReachYd ||
            in.levelGap > ai::TransportFollowPolicy::kBoardLevelYd))
        in.dockDeckInReach = tbhost::ride::DockDeckInReach(bot, masterPlatformObject);
    // A bot aboard its own platform rides it until that platform stops; an unreadable platform never lets it off.
    in.botPlatformStopped = !in.botAboard;
    if (in.botAboard)
        in.botPlatformStopped = botPlatformObject && tbhost::ride::PlatformStopped(botPlatformObject);
    // The leave gate: the master is off every transport and his own position has held still (never falling, never a
    // teleport in flight). The watch resets while he rides, so his step-off starts the clock; the relocation below is
    // to the settled position for lifts and trams.
    if (in.botAboard || in.masterAboard)
        in.masterSettled = MasterSettledFor(bot, target, in.masterAboard);

    in.masterOnDryGround = in.botRouteTransport && in.botPlatformStopped && !in.masterAboard &&
        in.distance2d <= ai::TransportFollowPolicy::kRouteLeaveReachYd && ai::RouteLeaveOnFoot(bot, target->ToPlayer());
    bool boardAtEdge = false;
    switch (ai::TransportFollowPolicy::DecideTransportFollow(in))
    {
        case ai::TransportFollowPolicy::TransportFollowStep::None:
            LogFollowRide(bot, target, FollowRideNone, in.distance2d, in.levelGap);
            if (in.routeTransport)
            {
                HoldTransportFollow();
                return true;
            }
            return false;
        case ai::TransportFollowPolicy::TransportFollowStep::DetachStale:
            // State with no transport behind it freezes every later move: drop
            // it here, without a teleport, and let ordinary following resume.
            LogFollowRide(bot, target, FollowRideDetach, in.distance2d, in.levelGap);
            ClearStaleTransportStateCompat(bot);
            if (in.routeTransport)
                HoldTransportFollow();
            return in.routeTransport;
        case ai::TransportFollowPolicy::TransportFollowStep::Wait:
            if (in.routeTransport && in.platformStopped && !in.botAboard && !ai->CanMove())
                spline.reset();
            if (in.routeTransport && in.platformStopped && !in.botAboard && ai->CanMove())
            {
                uint32 const now = WorldTimer::getMSTime();
                if (spline == bot->movespline->GetId() && !bot->movespline->Finalized())
                {
                    auto const& [lastProgress, progressMs] = progress;
                    if (ai::GroundWalkDistance(lastProgress, ai::GroundFollowPoint(bot)) >= 0.1f)
                        progress = {ai::GroundFollowPoint(bot), now};
                    if (now - progressMs < 3000)
                        return true;
                }
                tries += spline.has_value();
                Position const* const pier = ai::BoatPierAtStop(masterPlatformObject);
                bool const retry = ai::DockWalkDue(bot, pier, now - progress.second, tries, closestPier);
                if (retry && pier)
                {
                    char const* const refusal = tries > 0 || closestPier <= 1.0f ?
                        ai::PierGapRefusal(bot, target, masterPlatformObject, *pier) : "approach";
                    boardAtEdge = !refusal;
                    if (refusal)
                        sLog.outString("[W5] pier-board-check refusal=%s tries=%u closest=%.1f dist2d=%.1f dz=%.1f",
                            refusal, tries, closestPier, in.distance2d, in.levelGap);
                }
                if (!boardAtEdge && retry && ai::WalkToDock(bot, target, ai->GetFollowGround(), !pier && tries == 0,
                    closestPier > 1.0f ? pier : nullptr))
                {
                    spline = bot->movespline->GetId();
                    progress = {ai::GroundFollowPoint(bot), now};
                    return true;
                }
                spline.reset();
                if (retry)
                {
                    tries += tries < 4;
                    progress.second = now;
                }
            }
            // Out of reach, a moving platform, or a falling master: a HOLD,
            // not a hand-off (review of 3cd066baa): the core follow checks
            // neither transports nor a falling target, so ordinary following
            // would walk a passenger off toward the master or up a lift shaft.
            // Stop and consume the follow step; this step looks again next tick.
            if (!boardAtEdge)
            {
                LogFollowRide(bot, target, FollowRideHold, in.distance2d, in.levelGap);
                HoldTransportFollow();
                return true;
            }
            [[fallthrough]];
        case ai::TransportFollowPolicy::TransportFollowStep::Board:
        {
            // The master's own transport offset is the only trusted deck spot: relocate the bot there (just beside him)
            // and make it a passenger. No walk, no navmesh or static-height sample; the decision has checked that the
            // platform stands at its stop.
            LogFollowRide(bot, target, FollowRideBoard, in.distance2d, in.levelGap);
            Position offset = masterPlatform->GetPositionOffsetTo(target->GetPosition());
            offset.Relocate(offset.GetPositionX() + kBoardSpotSideOffsetYd, offset.GetPositionY(),
                offset.GetPositionZ(), target->GetOrientation());
            Position const deckSpot = masterPlatform->GetPositionWithOffset(offset);
            ai->StopMoving(false);
            if (Map* const map = bot->GetMap())
                map->PlayerRelocation(bot, deckSpot.GetPositionX(), deckSpot.GetPositionY(), deckSpot.GetPositionZ(),
                    deckSpot.GetOrientation());
            masterPlatform->AddPassenger(bot, offset);
            // The core's transport-enter movement in the platform's frame, as a vehicle seat is entered, so every client
            // that sees the bot learns it is aboard (review of 1139adb93, high 3).
            bot->GetMotionMaster()->LaunchMoveSpline([offset](Movement::MoveSplineInit& init)
            {
                init.DisableTransportPathTransformations();
                init.MoveTo(offset.GetPositionX(), offset.GetPositionY(), offset.GetPositionZ(), false, true);
                init.SetFacing(offset.GetOrientation());
                init.SetTransportEnter();
            });
            return true;
        }
        case ai::TransportFollowPolicy::TransportFollowStep::Leave:
        {
            LogFollowRide(bot, target, FollowRideLeave, in.distance2d, in.levelGap);
            ai->StopMoving(false);
            ai->GetFollowDock() = {};
            ai->ForgetFollowGround();
            ai->ForgetStoredRoute();
            if (!in.botRouteTransport)
                botPlatform->RemovePassenger(bot);
            // A same-map teleport, not a bare relocation: every client sees the bot land, and its movement info drops
            // the transport. Combat and the pet stay.
            float const fromX = bot->GetPositionX(), fromY = bot->GetPositionY(), fromZ = bot->GetPositionZ();
            if (bot->TeleportTo(bot->GetMapId(), target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(),
                    target->GetOrientation(), TELE_TO_NOT_LEAVE_COMBAT | TELE_TO_NOT_UNSUMMON_PET))
            {
                if (in.botRouteTransport && botPlatformObject)
                {
                    landing = {bot->FindMap(), 0};
                    ai->GetFollowShipDeparture() = {botPlatformObject->GetGUID(), WorldTimer::getMSTime()};
                }
                TortoiseBots::BotCommands::NoteRunBotMoved(bot, "ride-place", fromX, fromY, fromZ, target->GetPositionX(),
                    target->GetPositionY(), target->GetPositionZ(), "left a transport its leader is off");
            }
            return true;
        }
    }
    return false;
}

void MovementAction::WaitForReach(float distance)
{
    float duration = 1000.0f * MoveDelay(distance) + sPlayerbotAIConfig.reactDelay;
    if (duration > sPlayerbotAIConfig.maxWaitForMove)
        duration = sPlayerbotAIConfig.maxWaitForMove;

    /*Unit* target = *ai->GetAiObjectContext()->GetValue<Unit*>("current target");
    Unit* player = *ai->GetAiObjectContext()->GetValue<Unit*>("enemy player target");
    if ((player || target) && duration > sPlayerbotAIConfig.globalCoolDown)
        duration = sPlayerbotAIConfig.globalCoolDown;*/

    if (duration < 0.0f)
        duration = 0.0f;

    SetDuration(duration);
}

void MovementAction::WaitForReach(const Movement::PointsArray& path)
{
    float distance = 0.0f;
    if(!path.empty())
    {
        const G3D::Vector3* previousPoint = &path[0];
        for (auto it = path.begin() + 1; it != path.end(); ++it)
        {
            const G3D::Vector3& pathPoint = (*it);
            distance += (*previousPoint - pathPoint).length();
            previousPoint = &pathPoint;
        }
    }

    WaitForReach(distance);
}

// #1265 AiPlayerbot.AvoidAoeKeepLanding: no flee walks through a creature's ground cloud. "flee from area" ran a mage from the spot his
// step-out had reached straight back through the ghoul's cloud, and he died there (Scholomance, 2026-12-24).
static bool FleeCrossesCloud(PlayerbotAI* botAi, Player* bot, float x, float y)
{
    if (!TortoiseBots::aoe::KeepLandingOn(bot) || !TortoiseBots::DungeonRun::Tuning().hazardWalkOutFirm)
        return false;
    std::vector<AoeHazardCircle> clouds;
    CollectDamagingDynObjHazards(botAi, bot, clouds, true);
    return AoeWalkCrosses(clouds, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), x, y);
}

// #1265: a heal on another member under 35% (the firm walk-out's one exception; a heal on himself never holds him).
static bool HealsOtherInNeed(PlayerbotAI* botAi, Player* bot)
{
    Spell* spell = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    if (!spell)
        spell = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    SpellInfo const* info = spell && bot->IsNonMeleeSpellCast(false, false, true) ? spell->GetSpellInfo() : nullptr;
    if (!info)
        return false;
    for (auto const& effect : info->GetEffects())
        if (effect.Effect == SPELL_EFFECT_HEAL || effect.ApplyAuraName == SPELL_AURA_PERIODIC_HEAL)
        {
            Unit* const healed = botAi->GetUnit(spell->m_targets.GetUnitTargetGUID());
            return healed && healed != bot && healed->GetHealthPct() < 35.0f;
        }
    return false;
}

bool MovementAction::Flee(Unit* target, bool ordered, bool spellSpacing)
{
    if (TortoiseBots::bg::BgObjectiveWalkHolds(bot))
        return false;
    // dmn-r10: every flee walk (the lead trail, the step away, the manager's spot, the walk to a member) is the Flee source.
    LeashSourceScope const leashScope(*this, ai::StandLeashSource::Flee);
    Player* master = GetMaster();
    if (!target)
        target = master;

    if (!target)
        return false;

    if (!sPlayerbotAIConfig.fleeingEnabled)
        return false;

    LastMovement& fleeMovement = AI_VALUE(LastMovement&, "last movement");
    uint32 const nowMs = WorldTimer::getMSTime();
    // Every flee candidate shares the same sleeping-pack read.
    bool const playerLeash = !ordered && ai::PlayerLeashPositioningApplies(ai, bot, target);
    fleeIdleSteps = ai::ClearOfIdleStepsOn(bot) || playerLeash;
    if (fleeIdleSteps && ai::FleeClearBackedOff(fleeIdleRefusedMs, nowMs))
        return false;
    auto const fleeStop = [&]() -> bool
    {
        if (fleeIdleSteps && fleeIdleRefused)
        {
            fleeIdleRefusedMs = nowMs ? nowMs : 1;
            ai::IdleStepRefusedLog(bot, "flee");
            if (playerLeash)
                ai::TellPlayerLeashHeld(ai, bot);
        }
        return false;
    };
    fleeMovement.fleeFailures.Observe(tbhost::GuidKey(target->GetGUID()),
        target->GetMapId(), sServerFacade.GetDistance2d(bot, target), nowMs, bot->movespline->GetId());

    if (!ai->CanMove())
    {
        fleeMovement.fleeFailures.Clear();
        ai->TellError(GetMaster(), "I am stuck while fleeing");
        return false;
    }

    // (#903: melee-range repositioning is not a hazard escape - stepping
    // out mid-cast cancels the bar. Finish the cast first; the trigger
    // re-fires next tick. The already-running flee above keeps running.)
    if (ai::MoveBlockedByCast(bot->IsNonMeleeSpellCast(false, true, true), false))
        return false;

    Unit* const currentVictim = target->GetThreatManager().GetLastVictim();
    const bool isTarget = currentVictim == bot;

    time_t lastFlee = AI_VALUE(LastMovement&, "last movement").lastFlee;
    time_t now = time(0);
    uint32 fleeDelay = urand(2, sPlayerbotAIConfig.returnDelay / 1000);

    // let hunter kite mob
    if (isTarget && bot->GetClass() == CLASS_HUNTER)
    {
        fleeDelay = 1;
    }

    if (lastFlee && sServerFacade.isMoving(bot))
    {
        if ((now - lastFlee) <= fleeDelay)
        {
            return true;
        }
    }

    if (mesh::FindHole(bot->GetMapId(), {bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()}) &&
        MeshHoleRun(bot))
        return false;
    fleeMeshHoleRefused = false;
    fleeIdleRefused = false;
    fleeIdlePacks.clear();
    if (fleeIdleSteps)
        ai::CollisionIdlePacksRead(ai, bot, fleeIdlePacks);
    FleeManager::DestinationVeto playerRouteVeto;
    if (playerLeash && !fleeIdlePacks.empty())
        playerRouteVeto = [&](float x, float y, float z)
        {
            if (!ai::WalkWakesIdlePack(bot, WorldPosition(bot), WorldPosition(bot->GetMapId(), x, y, z), fleeIdlePacks))
                return false;
            fleeIdleRefused = true;
            return true;
        };

    if (spellSpacing && bot->GetClass() == CLASS_MAGE && bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS))
        return FleeStepAway(target, ai->GetRange("flee"), ai->GetRange("spell") - sPlayerbotAIConfig.contactDistance);
    const bool isHealer = ai->IsHeal(bot);
    const bool isTank = ai->IsTank(bot);
    const bool isDps = !isHealer && !isTank;
    const bool isRanged = ai->IsRanged(bot);
    const bool needHealer = !isHealer && AI_VALUE2(uint8, "health", "self target") < 50;

    Unit* fleeTarget = nullptr;
    Group* group = bot->GetGroup();
    // Cleared ground first: in a dungeon or raid a mob on a caster, healer or
    // ranged bot backs it off along the recorded trail before the old order runs, whose run-to-member
    // step can walk toward the next pack and whose usefulness check refuses a
    // mob that hits from melee range without standing inside the bot yet.
    // Hold position turns every self-initiated move away off.
    Map* instanceMap = bot->GetMap();
    if (isTarget && !isTank && (isRanged || isHealer) && !ai->HasStrategy("hold position", BotState::BOT_STATE_COMBAT) &&
        group && instanceMap && (instanceMap->IsDungeon() || instanceMap->IsRaid()))
    {
        bool const playerAttacker = target->IsPlayer();
        float const trailDistance = (playerAttacker || WorldPosition(bot).isOverworld())
            ? (ai->GetRange("flee") * 2) : ai->GetRange("flee");
        IdleMobVeto const trailVeto(ai, bot, AI_VALUE(std::list<ObjectGuid>, "possible targets no los"), target, trailDistance);
        if (FleeAlongLeadTrail(target, trailDistance, trailVeto, nowMs))
            return true;
        if (fleeMeshHoleRefused)
            return false;
    }

    if (group)
    {
        Unit* spareTarget = nullptr;
        std::vector<Unit*> possibleTargets;
        const float minFleeDistance = 5.0f;
        const float maxFleeDistance = isTarget ? 40.0f : ai->GetRange("spell") * 1.5;
        const float minRangedTargetDistance = ai->GetRange("spell") / 2 + ai->GetRange("follow");

        for (Player* groupMember : LiveGroupMembers(group))
        {

            // Ignore group member if is not alive or on a different zone
            if (!groupMember || groupMember->IsBeingTeleported() || groupMember == bot || groupMember == master || !sServerFacade.IsAlive(groupMember) || bot->GetMapId() != groupMember->GetMapId())
                continue;

            // Don't flee to group member if too close or too far
            float const distanceToGroupMember = sServerFacade.GetDistance2d(bot, groupMember);
            if (distanceToGroupMember < minFleeDistance || distanceToGroupMember > maxFleeDistance)
                continue;

            if (PlayerbotAI* groupMemberBotAi = PlayerbotAIStorage::Instance().GetAI(groupMember))
            {
                // Ignore if the group member is affected by an aoe spell
                if (groupMemberBotAi->GetAiObjectContext()->GetValue<bool>("has area debuff", "self target")->Get())
                    continue;
            }

            // If the bot is currently being targeted
            if(isTarget)
            {
                // Try to flee to tank
                if (ai->IsTank(groupMember))
                {
                    float distanceToTank = sServerFacade.GetDistance2d(bot, groupMember);
                    float distanceToTarget = sServerFacade.GetDistance2d(bot, target);
                    if (distanceToTank > minFleeDistance && distanceToTank < maxFleeDistance)
                    {
                        possibleTargets.push_back(groupMember);
                    }
                }
            }
            else
            {
                // Try to flee to healers (group healers together or approach a healer if needed)
                if ((isHealer && ai->IsHeal(groupMember)) || needHealer)
                {
                    const float distanceToTarget = sServerFacade.GetDistance2d(groupMember, target);
                    if (distanceToTarget > minRangedTargetDistance && (needHealer || groupMember->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS)))
                    {
                        possibleTargets.push_back(groupMember);
                    }
                }
                // Try to flee to ranged (group ranged together)
                else if (isRanged && ai->IsRanged(groupMember))
                {
                    const float distanceToTarget = sServerFacade.GetDistance2d(groupMember, target);
                    if (distanceToTarget > minRangedTargetDistance && distanceToTarget < ai->GetRange("spell") &&
                        groupMember->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS))
                    {
                        possibleTargets.push_back(groupMember);
                    }
                }
            }
        }

        auto const masterAllowed = [&]() -> bool
        {
            if (!master || !sServerFacade.IsAlive(master) || !master->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS))
                return false;
            // Don't flee to group member if too close or too far
            float const distanceToMaster = sServerFacade.GetDistance2d(bot, master);
            if (distanceToMaster <= minFleeDistance || distanceToMaster >= maxFleeDistance)
                return false;
            if (isRanged)
            {
                const float distanceToTarget = sServerFacade.GetDistance2d(master, target);
                return distanceToTarget > minRangedTargetDistance && distanceToTarget < ai->GetRange("spell");
            }
            return true;
        };
        if (!possibleTargets.empty())
        {
            fleeTarget = possibleTargets[urand(0, possibleTargets.size() - 1)];
        }
        else if (masterAllowed())
        {
            fleeTarget = master;
        }
        if (fleeIdleSteps)
        {
            // Try another member (then the master) when the walk to the chosen one would wake a sleeping pack.
            std::vector<Unit*> candidates = possibleTargets;
            for (std::size_t i = candidates.size(); i > 1; --i)
                std::swap(candidates[i - 1], candidates[urand(0, static_cast<uint32>(i - 1))]);
            if (masterAllowed())
                candidates.push_back(master);
            fleeTarget = nullptr;
            for (Unit* const candidate : candidates)
            {
                WorldPosition const memberSpot(candidate->GetMapId(), candidate->GetPositionX(),
                    candidate->GetPositionY(), candidate->GetPositionZ());
                if (!fleeIdlePacks.empty() &&
                    ai::WalkWakesIdlePack(bot, WorldPosition(bot), memberSpot, fleeIdlePacks))
                {
                    fleeIdleRefused = true;
                    ai::IdleStepRefusedLog(bot, "flee");
                    continue;
                }
                fleeTarget = candidate;
                break;
            }
        }
    }

    // #947: a member hit in a dungeon runs to a group member only where neither the way there nor the spot it lands
    // on wakes a pack nobody has pulled (an unpulled mob's aggro radius, the same veto the step-away and the lead trail
    // use). `IsDungeon()` is every dungeon or raid map and every group, not only a run's: a real player's bots in a
    // dungeon get the same protection. A member standing inside such a pack's reach (a tank fighting at its edge, a
    // healer that ran ahead) is no refuge, nor is one behind a sleeping pack: the flee goes on to the step-away below,
    // which refuses those landings too.
    IdleMobVeto const* memberVeto = nullptr;
    std::optional<IdleMobVeto> memberVetoStore;
    if (fleeTarget && instanceMap && instanceMap->IsDungeon())
    {
        if (ai::PoolFleeMemberBackedOff(fleeMovement.memberFleeRefusedMs, nowMs, fleeMovement.memberFleeRefusedKey,
                tbhost::GuidKey(fleeTarget->GetGUID())))
        {
            // A flee to a member the veto refused a moment ago is not read again: no path query every tick while the bot is hit and the
            // step-away finds nothing either.
            fleeTarget = nullptr;
        }
        else
        {
            // The walk the bot takes is the navmesh path to the member (it can bend round terrain, and an incomplete one stops short of the
            // member), so that path is read; with no path the straight line is. The sleeping mobs are picked by that walk's length, not by
            // the straight distance: a bend takes the far points beyond it.
            float const memberX = fleeTarget->GetPositionX(), memberY = fleeTarget->GetPositionY();
            std::vector<std::pair<float, float>> pathPoints;
            for (WorldPosition const& step : WorldPosition(fleeTarget->GetMapId(), memberX, memberY, fleeTarget->GetPositionZ())
                     .getPathStepFrom(WorldPosition(bot), bot))
                pathPoints.emplace_back(step.getX(), step.getY());
            float const walkYd = ai::PoolFleeWalkLength(pathPoints, bot->GetPositionX(), bot->GetPositionY(), memberX, memberY);
            memberVetoStore.emplace(ai, bot, AI_VALUE(std::list<ObjectGuid>, "possible targets no los"), target, walkYd);
            memberVeto = &*memberVetoStore;
            // The veto keeps the 16 nearest sleepers; a relevant one cut beyond them (Saturated) means nothing found is no proof of a clear
            // way, which refuses it.
            if (memberVeto->Saturated() || ai::PoolFleePathWakes(pathPoints, bot->GetPositionX(), bot->GetPositionY(), memberX, memberY,
                    [memberVeto](float x, float y) { return memberVeto->Wakes(x, y); }))
            {
                fleeMovement.memberFleeRefusedMs = nowMs ? nowMs : 1;
                fleeMovement.memberFleeRefusedKey = tbhost::GuidKey(fleeTarget->GetGUID());
                fleeTarget = nullptr;
            }
        }
    }

    if (fleeTarget && FleeCrossesCloud(ai, bot, fleeTarget->GetPositionX(), fleeTarget->GetPositionY()))
        fleeTarget = nullptr;
    if (fleeTarget && ai::OwnStepShutDoorPathVetoed(ai, bot, fleeTarget->GetPositionX(), fleeTarget->GetPositionY(),
        fleeTarget->GetPositionZ(), "flee", false))
        fleeTarget = nullptr;

    bool succeeded = false;
    if (fleeTarget)
    {
        succeeded = MoveNear(fleeTarget, sPlayerbotAIConfig.contactDistance, memberVeto, false, nullptr, playerRouteVeto);
        if (fleeMeshHoleRefused)
            return false;
        if (succeeded)
            fleeIdleRefusedMs = 0;
    }

    if (!ai->HasRealPlayerMaster() && !ai->IsRealPlayer(target))
    {
        // A flee toward a group member is already under way: keep it.
        if (succeeded)
            return true;

        bool fullDistance = false;
        if (target->IsPlayer())
            fullDistance = true;
        if (WorldPosition(bot).isOverworld())
            fullDistance = true;

        float distance = fullDistance ? (ai->GetRange("flee") * 2) : ai->GetRange("flee");

        // Not a MoveChase at flee range: the core chase generator holds
        // position while a standing target is within 1.4x the offset, so that
        // flee "succeeded" every tick without moving. A checked point step
        // moves for real, and fails when there is nowhere to go so the
        // engine falls back to fighting.
        bool const stepped = FleeStepAway(target, distance);
        return stepped ? true : fleeStop();
    }

    // Generate a position to flee
    if(!succeeded)
    {
        if (lastFlee && bot->GetGroup())
        {
            if (!lastFlee)
            {
                AI_VALUE(LastMovement&, "last movement").lastFlee = now;
            }
            else
            {
                if ((now - lastFlee) > fleeDelay)
                {
                    AI_VALUE(LastMovement&, "last movement").lastFlee = 0;
                }
                else
                {
                    succeeded = false;
                }
            }
        }
        bool fullDistance = false;
        if (target->IsPlayer())
            fullDistance = true;
        if (WorldPosition(bot).isOverworld())
            fullDistance = true;

        float const fleeDistance = fullDistance ? (ai->GetRange("flee") * 2) : ai->GetRange("flee");
        FleeManager manager(bot, fleeDistance, (target ? bot->GetAbsoluteAngle(target) : 0.0f) + M_PI);
        if (!manager.isUseful())
        {
            return fleeStop();
        }

        // Around a corner the next pack has no line of sight to the bot yet,
        // so the list without the sight filter is the one that knows it.
        IdleMobVeto const idleMobs(ai, bot, AI_VALUE(std::list<ObjectGuid>, "possible targets no los"), target, fleeDistance);
        if (FleeAlongLeadTrail(target, fleeDistance, idleMobs, nowMs))
            return true;
        if (fleeMeshHoleRefused)
            return false;
        if (!playerLeash)
            manager.SetIdleMobVeto(&idleMobs);

        if (!urand(0, 50) && ai->HasStrategy("emote", BotState::BOT_STATE_NON_COMBAT))
        {
            std::vector<uint32> sounds;
            sounds.push_back(304); // guard
            sounds.push_back(306); // flee
            ai->PlayEmote(sounds[urand(0, sounds.size() - 1)]);
        }

        float rx, ry, rz;
        if (!manager.CalculateDestination(&rx, &ry, &rz, &fleeMovement.fleeFailures, nowMs, playerRouteVeto))
        {
            ai->TellDebug(GetMaster(), "Nowhere to flee", "debug move");
            return fleeStop();
        }

        if (!playerLeash && fleeIdleSteps && !fleeIdlePacks.empty() &&
            ai::WalkWakesIdlePack(bot, WorldPosition(bot), WorldPosition(target->GetMapId(), rx, ry, rz), fleeIdlePacks))
        {
            fleeIdleRefused = true;
            return fleeStop();
        }
        if (FleeCrossesCloud(ai, bot, rx, ry))
            return fleeStop();
        if (ai::OwnStepShutDoorPathVetoed(ai, bot, rx, ry, rz, "flee", false))
            return fleeStop();
        float const fleeHeading = WorldPosition(bot).GetAngleTo(
            WorldPosition(target->GetMapId(), rx, ry, rz));
        float const fleeStartDistance = sServerFacade.GetDistance2d(bot, target);
        if(MoveTo(target->GetMapId(), rx, ry, rz))
        {
            NoteFleeDispatch(target, fleeHeading, fleeStartDistance, nowMs);
            succeeded = true;
        }
    }

    if (succeeded)
        return true;
    return fleeStop();
}

// Back off the way the group came: the leader's recorded path is ground the
// group already walked through. Farthest step first, shorter ones after it.
bool MovementAction::FleeAlongLeadTrail(Unit* target, float distance, IdleMobVeto const& idleMobs, uint32 nowMs)
{
    std::vector<FollowTrailPoint> const& trail = ai->GetLeadTrail();
    int nearest = -1;
    int const first = FollowTrailBackOffIndex(trail, bot->GetPositionX(), bot->GetPositionY(), distance, &nearest);
    if (first < 0)
        return false;

    LastMovement& lm = AI_VALUE(LastMovement&, "last movement");
    WorldPosition const botPos(bot);
    float const startDistance = sServerFacade.GetDistance2d(bot, target);
    // The leash (FleeTrailPointLeashed): the nearest living tank of the group on this map, not the bot itself.
    // Dungeons only (the general flee calls this in the open world too): there no tank is looked for.
    bool tankKnown = false;
    float tankX = 0.0f, tankY = 0.0f, tankYd = 0.0f;
    Map* const leashMap = bot->GetMap();
    if (Group* group = leashMap && leashMap->IsDungeon() ? bot->GetGroup() : nullptr)
        for (Player* member : LiveGroupMembers(group))
        {
            if (!member || member == bot || !sServerFacade.IsAlive(member) || member->GetMapId() != bot->GetMapId() ||
                !ai->IsTank(member))
                continue;
            float const yd = sServerFacade.GetDistance2d(bot, member);
            if (!tankKnown || yd < tankYd)
            {
                tankKnown = true;
                tankX = member->GetPositionX();
                tankY = member->GetPositionY();
                tankYd = yd;
            }
        }
    for (int i = first; i < nearest; ++i)
    {
        FollowTrailPoint const& point = trail[static_cast<std::size_t>(i)];
        if (sServerFacade.GetDistance2d(target, point.x, point.y) < startDistance + sPlayerbotAIConfig.followDistance)
            continue;
        if (!FleeTrailPointLeashed(point.x, point.y, tankKnown, tankX, tankY))
            continue;
        float const heading = botPos.GetAngleTo(WorldPosition(bot->GetMapId(), point.x, point.y, point.z));
        if (!lm.fleeFailures.IsHeadingFree(heading, nowMs))
            continue;
        if (idleMobs.Wakes(point.x, point.y) || FleeCrossesCloud(ai, bot, point.x, point.y))
            continue;
        if (!target->IsWithinLOS(point.x, point.y, point.z + bot->GetCollisionHeight(), LINEOFSIGHT_ALL_CHECKS))
            continue;
        if (fleeIdleSteps && !fleeIdlePacks.empty() &&
            ai::WalkWakesIdlePack(bot, botPos, WorldPosition(bot->GetMapId(), point.x, point.y, point.z), fleeIdlePacks))
        {
            fleeIdleRefused = true;
            ai::IdleStepRefusedLog(bot, "flee");
            continue;
        }
        if (ai::OwnStepShutDoorPathVetoed(ai, bot, point.x, point.y, point.z, "flee", false))
            continue;
        if (!MoveTo(bot->GetMapId(), point.x, point.y, point.z) && !fleeMeshHoleRefused)
            continue;
        if (fleeMeshHoleRefused)
            return false;
        NoteFleeDispatch(target, heading, startDistance, nowMs);
        return true;
    }
    return false;
}

void MovementAction::NoteFleeDispatch(Unit* target, float heading, float startDistance, uint32 nowMs)
{
    LastMovement& lm = AI_VALUE(LastMovement&, "last movement");
    time_t const now = time(0);
    // Count successive flee dispatches so FleeMultiplier can detect a flee loop and
    // hand priority back to spellcasting. A dispatch within the return window of the
    // previous one is "subsequent" (loop); otherwise it's a fresh flee episode.
    if (lm.lastFleeAttempt && (now - lm.lastFleeAttempt) <= (time_t)(sPlayerbotAIConfig.returnDelay / 1000))
        lm.fleeCount++;
    else
        lm.fleeCount = 1;
    lm.lastFleeAttempt = now;
    lm.lastFlee = now;
    lm.fleeFailures.BeginAttempt(tbhost::GuidKey(target->GetGUID()),
        target->GetMapId(), heading, startDistance, nowMs, bot->movespline->GetId());
    lm.lastSpreadStepMs = WorldTimer::getMSTime();
    // #1317: a solo bot's run from a pack is timed (SoloPackPolicy.h).
    SoloPackFight fight;
    if (ai::ReadSoloPackFight(ai, fight))
        SoloFleeNoteStep(lm.soloFlee, nowMs);
    fleeIdleRefusedMs = 0;
}

bool MovementAction::FleeStepAway(Unit* target, float distance, float spellRange)
{
    LastMovement& lm = AI_VALUE(LastMovement&, "last movement");
    uint32 const nowMs = WorldTimer::getMSTime();
    // A search that just found nothing is not repeated every tick.
    if (PoolFleeSearchBackedOff(lm.fleeNoSpotMs, nowMs))
        return false;

    WorldPosition const botPos(bot);
    float const startDistance = sServerFacade.GetDistance2d(bot, target);
    // R3 (fair-fight losses): flee from the attackers' pack, not from one
    // mob. A bot between two attackers that ran from the current target
    // alone could step toward the second one (median 0 yd gained, Oct 2026
    // poll). The centroid of the live attackers is the pack's middle; the
    // single-target heading stays when there is no pack (solo target).
    float away;
    {
        // Fixed stack scratch: attacker counts are tiny and this runs every
        // flee tick, so no heap vector. Total live attackers is counted
        // separately because the centroid only sees the capped prefix.
        Unit* liveAttackers[kPoolFleeMaxPackAttackers];
        int liveCount = 0;
        int totalLive = 0;
        for (Unit* attacker : bot->getAttackers())
        {
            if (!attacker || !sServerFacade.IsAlive(attacker) || attacker->GetMapId() != bot->GetMapId())
                continue;
            ++totalLive;
            if (liveCount < kPoolFleeMaxPackAttackers)
                liveAttackers[liveCount++] = attacker;
        }
        ai::FleePackPoint pack = ai::PoolFleePackCentroid(
            ai::FleeAttackerPrefix<Unit*>{ liveAttackers, liveCount },
            [](Unit* unit, float& x, float& y) { x = unit->GetPositionX(); y = unit->GetPositionY(); return true; });
        if (pack.valid && totalLive > 1)
            away = std::atan2(bot->GetPositionY() - pack.y, bot->GetPositionX() - pack.x);
        else
            away = target->GetAbsoluteAngle(bot);
    }

    IdleMobVeto const idleMobs(ai, bot, AI_VALUE(std::list<ObjectGuid>, "possible targets"), target, distance);

    float offsets[kPoolFleeHeadingCount];
    int const count = PoolFleeHeadingOffsets(offsets);
    for (int i = 0; i < count; ++i)
    {
        float const heading = away + offsets[i];
        // Headings that just failed to gain distance are skipped; when every
        // one has failed the bot fights instead of fleeing again.
        if (!lm.fleeFailures.IsHeadingFree(heading, nowMs))
            continue;

        WorldPosition cand = botPos + WorldPosition(0, distance * cos(heading), distance * sin(heading), 0.0f);
        float const allowedStep = ai::FloorMaxStepForDistance(distance);
        float candZ = botPos.getZ();
        if (!SameLevelFloorHeight(bot->GetMap(), cand.getX(), cand.getY(), botPos.getZ(), candZ, allowedStep))
        {
            WorldPosition onMesh(bot->GetMapId(), cand.getX(), cand.getY(), botPos.getZ());
            if (!onMesh.ClosestCorrectPoint(3.0f, allowedStep, bot->GetInstanceId()) ||
                !ai::FloorHeightOnSameLevel(botPos.getZ(), onMesh.getZ(), allowedStep))
                continue;
            candZ = onMesh.getZ();
        }
        cand.setZ(candZ);
        // The cast queries from the target and the core lifts the destination itself.
        if (spellRange > 0.0f && (!target->IsInMap(bot) ||
            target->GetDistance(cand.getX(), cand.getY(), candZ) > spellRange + bot->GetCombatReach() ||
            !target->IsWithinLOS(cand.getX(), cand.getY(), candZ, LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::M2)))
            continue;
        if (cand.isInWater())
            continue;

        if (idleMobs.Wakes(cand.getX(), cand.getY()) || FleeCrossesCloud(ai, bot, cand.getX(), cand.getY()))
            continue;
        if (!bot->IsWithinLOS(cand.getX(), cand.getY(), cand.getZ() + bot->GetCollisionHeight()))
            continue;
        if (fleeIdleSteps && !fleeIdlePacks.empty() &&
            ai::WalkWakesIdlePack(bot, botPos, cand, fleeIdlePacks))
        {
            fleeIdleRefused = true;
            ai::IdleStepRefusedLog(bot, "flee");
            continue;
        }
        if (!botPos.canPathTo(cand, bot))
            continue;
        // #1049: a flee lands inside the fight tether's bound of the tank, like the lead-trail flee's leash.
        if (!ai::FightTetherAllowsPoint(ai, bot, cand.getX(), cand.getY(), cand.getZ()))
            continue;
        if (ai::OwnStepShutDoorPathVetoed(ai, bot, cand.getX(), cand.getY(), cand.getZ(), "flee", false))
            continue;
        if (!MoveTo(bot->GetMapId(), cand.getX(), cand.getY(), cand.getZ()) && !fleeMeshHoleRefused)
            continue;
        if (fleeMeshHoleRefused)
            return false;

        NoteFleeDispatch(target, heading, startDistance, nowMs);
        lm.fleeNoSpotMs = 0;
        return true;
    }

    lm.fleeNoSpotMs = nowMs ? nowMs : 1;
    return false;
}

void MovementAction::ClearIdleState()
{
    context->GetValue<time_t>("stay time")->Set(0);
    context->GetValue<ai::PositionMap&>("position")->Get()["random"].Reset();
}

bool MovementAction::IsValidPosition(const WorldPosition& position, const WorldPosition& visibleFromPosition)
{
    const WorldPosition botPosition(bot);
    return botPosition.canPathTo(position, bot) &&
           MaNGOS::IsValidMapCoord(position.getX(), position.getY(), position.getZ(), 0.0f) &&
           position.IsInLineOfSight(visibleFromPosition, bot->GetCollisionHeight()) &&
           !IsHazardNearPosition(position);
}

bool MovementAction::IsHazardNearPosition(const WorldPosition& position, HazardPosition* outHazard)
{
    AiObjectContext* context = PlayerbotAIStorage::Instance().GetAI(bot)->GetAiObjectContext();
    std::list<HazardPosition> hazards = AI_VALUE(std::list<HazardPosition>, "hazards");
    if (!hazards.empty())
    {
        for (const HazardPosition& hazard : hazards)
        {
            const WorldPosition& hazardPosition = hazard.first;
            const float hazardRange = hazard.second;
            const float distance = position.distance(hazardPosition);
            if (distance <= hazardRange)
            {
                if (outHazard)
                {
                    *outHazard = hazard;
                }

                return true;
            }
        }
    }

    return false;
}

bool MovementAction::StepDownOffLedge(Unit* target, bool clearOfSleepers, bool clearSpellReach)
{
    // Dungeon navmeshes have islands: raised daises and ledges the mesh does
    // not link to the floor (Uldaman's Hall of the Keepers has 17, about 4 yd
    // up). A bot summoned or teleported onto one gets only a partial path to
    // its target that can end about a yard from it; the core's chase and follow
    // stand still on such a path in sight of the target and the reach waited
    // out the whole fight (Uldaman VM run 2026-10-12, the party on the dais
    // above the Rockchewer). Owner decision 2026-10-12: in dungeons only, the
    // bot steps down off the ledge like a player does. Nothing here runs
    // outside instances, and the probe is paced by ledgeStepDown so no bot
    // searches on every tick.
    if (!target || !target->IsInWorld() || target->GetMapId() != bot->GetMapId())
        return false;
    if (GroundFightBlocksDrop(ai, bot, target) || GroundFloorMissing(ai, bot))
        return false;

    Map* map = bot->GetMap();
    if (!map || !map->IsDungeon() || bot->GetTransport() || bot->IsInFlight() || bot->IsFlying() || bot->IsInWater())
        return false;

    if (!ai->CanMove() || !ai->IsSafe(target) || bot->IsNonMeleeSpellCast(true, false, true))
        return false;

    // Not while something is hitting the bot: stepping away would drag the
    // fight off the tank, and a creature in melee contact is reachable anyway.
    bool beingHit = false;
    for (Unit* attacker : bot->getAttackers())
    {
        if (attacker && attacker->IsAlive() && attacker->IsWithinMeleeRange(bot))
        {
            beingHit = true;
            break;
        }
    }
    if (beingHit)
        return false;

    uint32 const nowMs = WorldTimer::getMSTime();
    if (!ledgeStepDown.Due(nowMs, bot->GetPositionX(), bot->GetPositionY(), tbhost::GuidKey(target->GetGUID())))
        return false;

    LedgePoint const from{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
    LedgePoint const goal{target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()};

    PathGenerator path(bot);
    WorldPosition::ExcludeSteepSlopes(path);
    path.CalculatePath(goal.x, goal.y, goal.z, false);
    bool const incomplete = (static_cast<uint32>(path.GetPathType()) & PATHFIND_INCOMPLETE) != 0;
    float partialEndDistance = 0.0f;
    Movement::PointsArray const& points = path.GetPath();
    if (!points.empty())
    {
        // Horizontal only: the partial end sits on the navmesh, which can be a
        // yard above or below the bot's feet on stairs or slopes, and that Z
        // gap alone must not read as headway (or its absence).
        float const dx = points.back().x - from.x;
        float const dy = points.back().y - from.y;
        partialEndDistance = std::sqrt(dx * dx + dy * dy);
    }

    Player* const playerLeader = ai::GroundFollowLeader(ai, bot);
    bool const ledge = UseLedgeStepDown(true, incomplete, partialEndDistance, beingHit);
    bool const followSideStep = incomplete && getName() == "follow" &&
        map->IsNonRaidDungeon() && !bot->IsInCombat() &&
        !ai->IsStateActive(BotState::BOT_STATE_COMBAT) &&
        target == ai::PlayerDungeonRealPlayer(ai, bot) &&
        TortoiseBots::run::RunRoleOf(bot) != ai::OwnerRunRole::BotLed;
    if (!ledge && !followSideStep)
    {
        ledgeStepDown.Probed(nowMs, LedgeProbeResult::NotStuck);
        return false;
    }

    auto const groundAt = [map](float x, float y, float z, float& outZ)
    {
        if (!MaNGOS::IsValidMapCoord(x, y, z))
            return false;
        float const height = MapHeight(map, x, y, z + 0.5f, true, kLedgeStepMaxDrop + 2.0f);
        if (height <= INVALID_HEIGHT)
            return false;
        outZ = height;
        return true;
    };
    // The height query can put a landing on the bed under lava or slime.
    auto const* trail = target == playerLeader ? FollowWalkTrail(ai, bot, playerLeader) : nullptr;
    ai::TrailStep const start{from.x, from.y, from.z};
    auto const landingSafe = [&](LedgePoint const& point)
    {
        if (target == playerLeader && ai::FollowLedgeLandingTooLow(trail, start, goal.z, {point.x, point.y, point.z}) &&
            CanTryPlayerGroundTrail(ai, bot, playerLeader))
            return false;
        LiquidData liquid{};
        // Half a yard above the bed: a ray from exactly on it can miss its own floor (t > 0, WorldModel.cpp:75; cf. GridMap.cpp:1212).
        if (TerrainLiquidStatus(map->GetTerrain(), point.x, point.y, point.z + 0.5f, &liquid) != LIQUID_MAP_NO_WATER &&
            (ClassicLiquidFlags(liquid.type_flags) & (0x01 | 0x04)))
            return false;
        return !IsHazardNearPosition(WorldPosition(bot->GetMapId(), point.x, point.y, point.z));
    };
    // Each leg is checked low (half a yard up, so a railing or a low wall
    // blocks it) and at eye height (so a wall or an overhang does).
    float const eyeHeight = bot->GetCollisionHeight();
    auto const clearLine = [map, eyeHeight](LedgePoint const& a, LedgePoint const& b)
    {
        return MapLineOfSight(map, a.x, a.y, a.z + 0.5f, b.x, b.y, b.z + 0.5f, true) &&
            MapLineOfSight(map, a.x, a.y, a.z + eyeHeight, b.x, b.y, b.z + eyeHeight, true);
    };
    auto const pathFromLanding = [this, &goal](LedgePoint const& point)
    {
        PathGenerator probe(bot);
        WorldPosition::ExcludeSteepSlopes(probe);
        probe.CalculatePath(point.x, point.y, point.z, goal.x, goal.y, goal.z, false);
        LedgePathProbe result;
        result.normal = static_cast<uint32>(probe.GetPathType()) == PATHFIND_NORMAL;
        Movement::PointsArray const& steps = probe.GetPath();
        if (!steps.empty())
        {
            result.hasStart = true;
            result.start.x = steps.front().x;
            result.start.y = steps.front().y;
            result.start.z = steps.front().z;
        }
        return result;
    };

    std::vector<StandPullIdlePack> packs;
    if (clearSpellReach)
        ai::CollisionIdlePacksRead(ai, bot, packs);
    auto const wakes = [this, clearOfSleepers, &from, &packs](LedgePoint const& edge, LedgePoint const& point)
    {
        if (!packs.empty() && ai::WalkWakesIdlePack(bot, {{from.x, from.y, from.z}, {edge.x, edge.y, edge.z},
            {point.x, point.y, point.z}}, packs))
            return true;
        if (!clearOfSleepers)
            return false;
        std::vector<G3D::Vector3> const legs{ G3D::Vector3(from.x, from.y, from.z), G3D::Vector3(edge.x, edge.y, edge.z),
            G3D::Vector3(point.x, point.y, point.z) };
        return ai::HealSightWalkWakes(ai, bot, WorldPosition(bot->GetMapId(), point.x, point.y, point.z), &legs);
    };

    bool sideStep = false;
    LedgeStepDownChoice const choice = SelectLedgeRecovery(ledge, followSideStep,
        [&] { return SelectLedgeStepDownPoint(from, goal, groundAt, landingSafe, clearLine, pathFromLanding, wakes); },
        [&]
        {
            sideStep = true;
            if (!clearSpellReach)
                ai::CollisionIdlePacksRead(ai, bot, packs);
            return SelectMeshSideStep(from, goal, groundAt, landingSafe, clearLine, pathFromLanding, wakes);
        });
    if (!choice.valid)
    {
        ledgeStepDown.Probed(nowMs, ledge ? LedgeProbeResult::NoFloor : LedgeProbeResult::NotStuck);
        ai->TellDebug(GetMaster(), "No safe step towards " + std::string(target->GetName()), "debug move");
        return false;
    }
    // dmn-r9c: a healer's support walk under the pull window's hold does not step down into an idle pack's aggro range; the raw
    // spline's own legs are the route, so they are checked before the launch. A refused step only stamps the probe clock.
    {
        std::vector<WorldPosition> route;
        route.emplace_back(bot->GetMapId(), from.x, from.y, from.z);
        route.emplace_back(bot->GetMapId(), choice.edge.x, choice.edge.y, choice.edge.z);
        route.emplace_back(bot->GetMapId(), choice.point.x, choice.point.y, choice.point.z);
        if (ai::StandLeashRouteVetoed(ai, bot, leashSource, route, leashOrderedTarget))
        {
            ledgeStepDown.Probed(nowMs, LedgeProbeResult::NotStuck);
            ai->TellDebug(GetMaster(), "Holding position because the step would wake a sleeping group", "debug move");
            return false;
        }
    }
    bot->SetEmoteState(EMOTE_ONESHOT_NONE);
    if (bot->GetStandState() != UNIT_STAND_STATE_STAND)
        bot->SetStandState(UNIT_STAND_STATE_STAND);

    // A raw two-leg spline, no navmesh (it has no link off the island, so a
    // path-finding move would stop at the edge again): flat out over the edge
    // at the bot's own height, then down to the floor. A straight line from
    // foot to foot would cut through the platform itself. path[0] is the
    // current position, as the core's spline expects. Both legs must have
    // length: Launch overwrites legs[0] with the live position, so a bot that
    // drifted onto the edge (or an edge sampled at the feet) would launch a
    // zero-length spline and freeze in MoveIdle.
    float const ex = choice.edge.x - from.x;
    float const ey = choice.edge.y - from.y;
    float const lx = choice.point.x - choice.edge.x;
    float const ly = choice.point.y - choice.edge.y;
    float const lz = choice.point.z - choice.edge.z;
    if (ex * ex + ey * ey < 0.01f || lx * lx + ly * ly + lz * lz < 0.01f)
    {
        ledgeStepDown.Probed(nowMs, LedgeProbeResult::NotStuck);
        return false;
    }
    std::vector<G3D::Vector3> legs;
    legs.push_back(G3D::Vector3(from.x, from.y, from.z));
    legs.push_back(G3D::Vector3(choice.edge.x, choice.edge.y, choice.edge.z));
    legs.push_back(G3D::Vector3(choice.point.x, choice.point.y, choice.point.z));

    bool const followsDown = trail && ai::OwnerTrailFollowsDrop(*trail, start,
        {choice.point.x, choice.point.y, choice.point.z});
    bool drop = false;
    if (!followsDown && (playerLeader || GroundWalkLeader(ai, bot)) &&
        !GroundWalkSupported(bot, nullptr, 1, legs.size(), [&](int32 i) { return legs[i]; }) &&
        !(drop = ai::GroundDropLeader(ai, bot) && ai::GroundDropRoute(bot, target, legs)))
    {
        ledgeStepDown.Probed(nowMs, LedgeProbeResult::NoFloor);
        return false;
    }
    if (drop)
    {
        WorldPosition const start(bot), end(bot->GetMapId(), legs.back().x, legs.back().y, legs.back().z);
        if (LandWalkRouteRefused(ai, bot, legs, ai::LedgeHoldGate::Route, true) ||
            ai::StandLeashRouteVetoed(ai, bot, leashSource, start.fromPointsArray(legs), leashOrderedTarget) ||
            (clearOfSleepers && ai::HealSightWalkWakes(ai, bot, end, &legs)))
            return false;
    }

    LaunchGuard const* recoveryGuard = leashSource == ai::StandLeashSource::Follow && launchGuard &&
        AI_VALUE(LastMovement&, "last movement").followRefusal.sinceMs ? &launchGuard : nullptr;
    if ((recoveryGuard && ((!drop && from.z - choice.point.z > ai::kGroundWalkCheckDz) || !(*recoveryGuard)(legs))) ||
        (getName() == "follow" && ai::PlayerDungeonFollowRouteBlocked(ai, bot, legs,
            WorldPosition(bot->GetMapId(), choice.point.x, choice.point.y, choice.point.z))) ||
        ai::RunWalkDoorVetoed(ai, bot, legs, getName().c_str()))
    {
        ledgeStepDown.Probed(nowMs, LedgeProbeResult::NotStuck);
        return false;
    }
    ai::RememberPlayerGroundWalk(ai);
    MotionMaster& mm = *bot->GetMotionMaster();
    mm.Clear();
    mm.Clear(MOTION_SLOT_DEFAULT);
    mm.MoveIdle();
    mm.Update(0); // Idle initialization calls StopMoving, so run it before launching the spline.
    if (ai::RestorePlayerGroundWalk(ai))
        return false;
    if (drop && (WalkStartLeft(bot, legs.front()) || !ai::GroundDropLine(bot, target, legs.back())))
        return false;
    if (recoveryGuard && WalkStartLeft(bot, legs.front()))
        return false;
    if (recoveryGuard && (WorldPosition(bot).getVector3() - legs.front()).squaredLength() > 0.0f)
    {
        legs.front() = WorldPosition(bot).getVector3();
        if ((!drop && legs.front().z - choice.point.z > ai::kGroundWalkCheckDz) || !(*recoveryGuard)(legs))
            return false;
    }
    Movement::MoveSplineInit init(bot);
    init.MovebyPath(legs);
    init.SetWalk(false);
    int32 const launchMs = init.Launch();
    if (launchMs <= 0)
    {
        ledgeStepDown.Probed(nowMs, LedgeProbeResult::NotStuck);
        return false;
    }
    ledgeStepDown.Probed(nowMs, LedgeProbeResult::Stepped);
    if (followsDown || drop)
        AI_VALUE(LastMovement&, "last movement").gapDropSpline = bot->movespline->GetId();
    if (playerLeader && getName() == "follow")
    {
        auto& movement = AI_VALUE(LastMovement&, "last movement");
        movement.directFollowerSplineId = bot->movespline->GetId();
        movement.ClearFollowRefusal();
    }
    // Codex r14: the step's spline is a guarded route like any other: recorded, the supervision reads it again against the live idle packs
    // (a patrol that walks into a leg after the launch check).
    if (ai::StandPullPlayerOrdered(ai, leashOrderedTarget))
        ai::StandLeashRouteForget(bot);
    else if (ai::StandLeashRouteGuardOn(ai, bot, leashSource))
        ai::StandLeashRouteRemember(bot, leashSource);
    if (leashSource == ai::StandLeashSource::Hazard)
        ai::StandLeashRouteExempt(bot);

    WaitForReach(std::sqrt(ex * ex + ey * ey) + std::sqrt(lx * lx + ly * ly + lz * lz));

    ai->TellDebug(GetMaster(), (sideStep ? "Stepping sideways towards " : "Stepping down off a ledge towards ") +
        std::string(target->GetName()), "debug move");
    sPlayerbotAIConfig.logEvent(ai, "LedgeStepDown", target->GetName(),
        "drop=" + std::to_string((int)(from.z - choice.point.z)) + "|map=" + std::to_string(bot->GetMapId()) +
        (sideStep ? "|side=1" : ""));
    return true;
}

bool MovementAction::GeneratePathAvoidingHazards(std::vector<WorldPosition>& movePath)
{
    std::list<HazardPosition> hazards = AI_VALUE(std::list<HazardPosition>, "hazards");
    if (creatureEscape || hazards.empty())
        return false;

    std::vector<WorldPosition> collidingHazards;
    // The rewrite below moves points sideways off the navmesh route; the
    // post-pass validates each moved leg and restores this snapshot when one
    // has no real path (the callers then keep the original route).
    std::vector<WorldPosition> const originalPath = movePath;
    std::vector<WorldPosition> movedPoints;
    bool pathModified = false;

    // Start the iteration on the second point (the first and last points can't be modified)
    bool firstPoint = true;
    uint8 pointsInserted = 0;
    const uint8 maxPointsInserted = 20;
    WorldPosition previousPosition = movePath.front();
    for (uint32 i = 1; i < movePath.size() - 1; i++)
    {
        bool pointInserted = false;
        WorldPosition pathPoint = movePath[i];
        for (auto const& [hazardPosition, hazardRange, creatureAura] : hazards)
        {
            const float hazardRangeOffset = hazardRange * 1.5f;

            // Check if the path point is inside a hazard
            {
                const float distanceToHazard = pathPoint.distance(hazardPosition);
                if (distanceToHazard <= hazardRange)
                {
                    collidingHazards.push_back(hazardPosition);

                    // Move the point out of the hazard range in perpendicular from previous point
                    // Generate point translated to the left
                    WorldPosition possiblePathPoint = CalculatePerpendicularPoint(previousPosition, hazardPosition, hazardRangeOffset, true);

                    // Check if point is valid
                    WorldPosition possiblePathPosition(bot->GetMapId(), possiblePathPoint.getX(), possiblePathPoint.getY(), possiblePathPoint.getZ());
                    if (IsValidPosition(possiblePathPosition, previousPosition))
                    {
                        pathModified = true;
                        pathPoint = possiblePathPoint;
                        movedPoints.push_back(possiblePathPoint);
                    }
                    else
                    {
                        // Generate point translated to the right
                        possiblePathPoint = CalculatePerpendicularPoint(previousPosition, hazardPosition, hazardRangeOffset, false);

                        // Check if point is valid
                        WorldPosition possiblePathPosition(bot->GetMapId(), possiblePathPoint.getX(), possiblePathPoint.getY(), possiblePathPoint.getZ());
                        if (IsValidPosition(possiblePathPosition, previousPosition))
                        {
                            pathModified = true;
                            pathPoint = possiblePathPoint;
                            movedPoints.push_back(possiblePathPoint);
                        }
                    }
                }
            }

            // Check if the line between the previous point and the current point goes through a hazard
            // Don't check for the line between the first point and second
            if (!firstPoint && (pointsInserted < maxPointsInserted))
            {
                WorldPosition directionFromPreviousPoint = (pathPoint - previousPosition);
                const float distanceToPreviousPoint = std::max(directionFromPreviousPoint.size(), 0.0001f);
                directionFromPreviousPoint = directionFromPreviousPoint / distanceToPreviousPoint;
                WorldPosition inBetweenPathPoint = previousPosition + (directionFromPreviousPoint * distanceToPreviousPoint * 0.5f);

                // Check if the point between path points is inside a hazard
                WorldPosition directionFromHazard = (inBetweenPathPoint - hazardPosition);
                const float distanceToHazard = std::max(directionFromHazard.size(), 0.0001f);
                if (distanceToHazard <= hazardRange)
                {
                    collidingHazards.push_back(hazardPosition);

                    // If so generate a new path point to go around it
                    inBetweenPathPoint = hazardPosition + ((directionFromHazard / distanceToHazard) * hazardRangeOffset);

                    // Check if the point is valid
                    WorldPosition inBetweenPathPosition(bot->GetMapId(), inBetweenPathPoint.getX(), inBetweenPathPoint.getY(), inBetweenPathPoint.getZ());
                    if (IsValidPosition(inBetweenPathPosition, previousPosition))
                    {
                        // Insert the new point to the path (before current point)
                        pathModified = true;
                        pointInserted = true;
                        movePath.insert(movePath.begin() + i, inBetweenPathPoint);
                        movedPoints.push_back(inBetweenPathPoint);
                        pointsInserted++;
                        continue;
                    }
                }
            }
        }

        if (pointInserted)
        {
            // Go back one step to validate the inserted point and move to next loop
            i--;
        }
        else
        {
            firstPoint = false;
            movePath[i] = pathPoint;
            previousPosition.x = pathPoint.getX();
            previousPosition.y = pathPoint.getY();
            previousPosition.z = pathPoint.getZ();
        }
    }

    // A moved point must lie on the navmesh and the leg into it must be a
    // real path: IsValidPosition above only proved the bot reaches it and
    // sees it from the leg start. Ask the navmesh for each moved leg; when
    // one has no path, drop the whole rewrite and keep the original route.
    if (pathModified && !movedPoints.empty() && !movePath.empty())
    {
        for (WorldPosition const& moved : movedPoints)
        {
            bool legOk = false;
            for (uint32 i = 1; i < movePath.size(); ++i)
            {
                if (!(movePath[i] == moved))
                    continue;
                std::vector<WorldPosition> leg = movePath[i - 1].GetPathTo(moved, bot);
                if (!leg.empty())
                {
                    WorldPosition const& legEnd = leg.back();
                    float const dx = legEnd.getX() - moved.getX();
                    float const dy = legEnd.getY() - moved.getY();
                    if (ai::HazardLegReaches(legEnd.GetMapId() == moved.GetMapId(),
                            dx * dx + dy * dy, legEnd.getZ() - moved.getZ()))
                    {
                        legOk = true;
                        break;
                    }
                }
            }
            if (!legOk)
            {
                movePath = originalPath;
                return false;
            }
        }
    }

    if (pathModified && !movePath.empty())
    {
        if (ai->HasStrategy("debug move", BotState::BOT_STATE_COMBAT))
        {
            for (auto& pathPoint : movePath)
            {
                bot->SummonCreature(1, pathPoint.getX(), pathPoint.getY(), pathPoint.getZ(), 0.0f, TEMPSUMMON_TIMED_DESPAWN, Milliseconds(5000));
            }

            for (auto& hazards : collidingHazards)
            {
                bot->SummonCreature(15631, hazards.getX(), hazards.getY(), hazards.getZ(), 0.0f, TEMPSUMMON_TIMED_DESPAWN, Milliseconds(5000));
            }
        }

        return true;
    }

    return false;
}

bool FleeAction::Execute(Event& event)
{
    return Flee(AI_VALUE(Unit*, "current target"), event.IsPlayerOrder(),
        !event.IsPlayerOrder() && event.getSource() == "enemy too close for spell");
}

bool FleeAction::isUseful()
{
    if (!MovementAction::isUseful())
        return false;
    if (ai->HasStrategy("hold position", BotState::BOT_STATE_COMBAT))
        return false;
    // AiPlayerbot.BossStandWholeRaid: a bot on its seat does not flee, the seat is the escape (the stand action keeps
    // it there, and the reach, the dodge and the tank post's seated read already treat it as seated). The lookup runs
    // only with the key on.
    return !(sPlayerbotAIConfig.bossStandWholeRaid && FleeYieldsToStand(true, FindBossStand(ai, bot).valid));
}

bool FleeFromAreaAction::isUseful()
{
    if (!MovementAction::isUseful())
        return false;
    // The step-out (avoid aoe) owns a hostile ground cloud over the bot: a
    // plain flee runs in one straight line and ignores the landing filter, so
    // it can carry the bot into the next cloud. Creature-cast clouds only, the
    // same sensor the step-out uses.
    std::vector<AoeHazardCircle> clouds;
    CollectDamagingDynObjHazards(ai, bot, clouds, true);
    for (AoeHazardCircle const& cloud : clouds)
    {
        if (cloud.affectsBot || InsideAoeHazard(cloud, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()))
            return false;
    }
    // A tank that holds its boss does not run off it: fleeing drops the
    // threat and drags the fight onto the casters. The step-out (avoid aoe)
    // is the tank's way out of a ground effect. Only this fallback row skips a
    // tank; the shared "flee" action (panic, outnumbered, critical health,
    // range control) keeps its own rules.
    Unit* target = AI_VALUE(Unit*, "current target");
    return !(PlayerbotAI::IsTank(bot) && target && target->GetVictim() == bot);
}

bool AvoidAoeAction::isUseful()
{
    if (TortoiseBots::bg::BgObjectiveWalkHolds(bot))
        return false;
    // Stepping out of a ground hazard beats `stay` (TrapHoldMultiplier holds
    // the return walk while the stay spot remains covered).
    float radius = 0.0f;
    WorldPosition center;
    keepoutSource = ObjectGuid();
    keepoutRow = nullptr;
    hazardIsMine = false;
    // Cheap sensor first (dynobj scan the value already caches); the GO
    // and trigger scans run only when no aura already marks the bot.
    if (AvoidAuraWithDynamicObj(radius, center) || AvoidDamagingTrap(radius, center))
        return !PackSearchBackedOff();
    if (!AvoidTriggerNpc(radius, center))
        return false;
    // A keep-out step-out that just found no landing spot backs off briefly.
    if (!keepoutSource.IsEmpty() && WorldTimer::getMSTime() < keepoutNoLandingUntilMs)
        return false;
    return !PackSearchBackedOff();
}

bool AvoidAoeAction::PackGuardOn() const
{
    // #1265 TortoiseBots.Run.HazardWalkOutFirm: a tank's step never ends by a sleeping pack in a five-man run, whatever the key
    // (Scholomance: 11 yd east out of a cloud woke nine).
    // A mine and a creature keep-out keep their own picks, under the run's rule too.
    bool const runRule = TortoiseBots::DungeonRun::Tuning().hazardWalkOutFirm && TortoiseBots::aoe::KeepLandingOn(bot);
    return AoePackGuardOn(sPlayerbotAIConfig.avoidAoePackGuard || runRule || corpseCloud,
        hazardIsMine, !keepoutSource.IsEmpty());
}

bool AvoidAoeAction::PackSearchBackedOff() const
{
    std::uint32_t const nowMs = WorldTimer::getMSTime();
    if (packNoWayMs && PackGuardOn() && WorldTimer::getMSTimeDiff(packNoWayMs, nowMs) < kAoePackRetryMs)
        return true;
    // On a row with a ledge line a step that found no way is tried again soon, not after the reaction engine's 5 s
    // stand-down, for a cloud kills in seconds (#1265).
    return AoeStayBackedOff(ledgeStay, nowMs) && ai::LedgeHoldStepOutArmed(ai, bot);
}

bool AvoidAoeAction::ReactionExemptFromStandDown() const
{
    return PackGuardOn() || ai::LedgeHoldStepOutArmed(ai, bot);
}

bool AvoidAoeAction::ShouldReactionInterruptMovement() const
{
    // #1265 HazardWalkOutFirm: a walk under way that leads out of the clouds (the run's walk out) is not cut by a new search,
    // which may find nothing and leave him standing.
    if ((corpseCloud || (TortoiseBots::DungeonRun::Tuning().hazardWalkOutFirm &&
        TortoiseBots::aoe::KeepLandingOn(bot))) &&
        bot->movespline->Initialized() && !bot->movespline->Finalized())
    {
        G3D::Vector3 const to = bot->movespline->FinalDestination();
        std::vector<AoeHazardCircle> clouds;
        CollectDamagingDynObjHazards(ai, bot, clouds, true);
        if (!LandingInsideHazard(clouds, to.x, to.y, to.z))
            return false;
    }
    return AoeStepStopsAtPick(ai::LedgeHoldStepOutArmed(ai, bot));
}

bool AvoidAoeAction::ReactionDefersCastBreak() const
{
    return PackGuardOn() || ai::LedgeHoldDefersCastCut(ai::LedgeHoldGate::StepOut, ai::LedgeHoldStepOutArmed(ai, bot));
}

void AvoidAoeAction::PackSleepers(std::vector<AoeSleeper>& sleepers, std::vector<Creature*>& units) const
{
    for (ObjectGuid const& guid : packEnemies)
    {
        Unit* const found = ai->GetUnit(guid);
        Creature* const creature = found ? found->ToCreature() : nullptr;
        // A passive creature or a totem never comes by itself: it is no pack.
        if (!creature || !sServerFacade.IsAlive(creature) || creature->IsInCombat() || creature->GetVictim() ||
            creature->IsTotem() || creature->HasReactState(REACT_PASSIVE) || creature->IsTrigger() ||
            creature->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) || creature->HasUnitFlag(UNIT_FLAG_UNINTERACTIBLE) ||
            creature->HasUnitFlag(UNIT_FLAG_IMMUNE_TO_PC) || FindProximityMine(creature->GetMapId(), creature->GetEntry()) ||
            StandLeashSummonInFight(bot, creature))
            continue;
        float const wakeYd = AggroWakeRangeYd(creature->GetAttackDistance(bot), creature->m_CombatDistance,
            creature->GetCombatReach(), bot->GetCombatReach());
        float const upYd = creature->CanFly() ? wakeYd + kAoePackMarginYd
            : CREATURE_Z_ATTACK_RANGE + creature->m_CombatDistance + creature->GetCombatReach() + bot->GetCombatReach();
        sleepers.push_back({ creature->GetPositionX(), creature->GetPositionY(), creature->GetPositionZ(), wakeYd, upYd });
        units.push_back(creature);
    }
}

bool AvoidAoeAction::OwnsHazardWalk() const
{
    return keptStep.splineId && bot->movespline->Initialized() && !bot->movespline->Finalized() &&
        bot->movespline->GetId() == keptStep.splineId;
}

bool AvoidAoeAction::ReactionEndsEarly() const
{
    if (!keptStep.splineId)
        return false;
    // Still our walk: not arrived, no other movement (a player's order, a run hold, a teleport).
    bool const walking = bot->IsInWorld() && sServerFacade.IsAlive(bot) && !bot->IsBeingTeleported() &&
        bot->movespline->Initialized() && !bot->movespline->Finalized() && bot->movespline->GetId() == keptStep.splineId;
    std::vector<AoeHazardCircle> hazards, clouds, creaturePulses;
    bool const playerLedDungeon = walking && TortoiseBots::aoe::PlayerLedDungeon(bot);
    keptStep.keepout &= playerLedDungeon;
    std::vector<AoeSleeper> sleepers;
    std::vector<Creature*> units;
    if (walking)
    {
        CollectDamagingTrapHazards(ai, bot, hazards); // the cached lists: no scan of its own
        CollectDamagingDynObjHazards(ai, bot, clouds);
        hazards.insert(hazards.end(), clouds.begin(), clouds.end());
        if (playerLedDungeon && sPlayerbotAIConfig.avoidCreatureAuras)
        {
            ObjectGuid const explicitTarget = AI_VALUE(ObjectGuid, "explicit attack target");
            bool const tank = PlayerbotAI::IsTank(bot), inCombat = bot->IsInCombat();
            for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "possible triggers"))
            {
                Unit* const unit = ai->GetUnit(guid);
                auto const* row = unit && unit->IsInWorld() ? PossibleTriggersValue::KeepoutFor(unit) : nullptr;
                if (row && guid != explicitTarget && !CreatureAuraCombatExempt(*row, tank, inCombat))
                    creaturePulses.push_back(CreaturePulseCircle(unit->GetPositionX(), unit->GetPositionY(),
                        unit->GetPositionZ(), row->pulseRadius, bot->GetCombatReach()));
            }
        }
        if (PackGuardOn())
            PackSleepers(sleepers, units); // the enemies the guard read last
    }
    AoeKeptVerdict const verdict = AoeKeptJudge(keptStep, walking,
        AoePoint{ bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ() }, WorldTimer::getMSTime(), hazards,
        [&](std::vector<AoePoint> const& ahead, float marginYd)
        {
            return AoeWalkWakes(sleepers, ahead, [&](std::size_t i, AoePoint const& p)
            {
                return IsWithinLOSCompat(units[i], p.x, p.y, p.z + bot->GetCollisionHeight(), false);
            }, marginYd);
        }, ai->QueuedChatCommandCount() > 0, creaturePulses);
    if (verdict == AoeKeptVerdict::Stop)
        ai::StopPlayerGroundWalk(ai);
    if (verdict != AoeKeptVerdict::Keep && ledgeStepExempt)
    {
        ledgeStepExempt = false;
        ai::StandLeashRouteExemptEnd(bot);
    }
    return verdict != AoeKeptVerdict::Keep;
}

bool AvoidAoeAction::Execute(Event& event)
{
    (void)event;
    traceHazard = {};
    LeashSourceScope const leashScope(*this, ai::StandLeashSource::Hazard); // a hazard step wins over the stand (the keep-out ring's rule)
    float radius = 0.0f;
    WorldPosition center;
    keepoutSource = ObjectGuid();
    keepoutRow = nullptr;
    hazardIsMine = false;
    bool const fromEffect = AvoidAuraWithDynamicObj(radius, center) || AvoidDamagingTrap(radius, center);
    if (!fromEffect && !AvoidTriggerNpc(radius, center))
        return false;
    // A pet left on the boss keeps biting inside the spin: pull it out with
    // the bot when it stands inside the hazard. Packet only, no stance
    // change (the CC-discipline passive gate in CanPetAttack is untouched).
    RecallPetFromHazard(radius, center);
    AoeStepOutcome outcome = AoeStepOutcome::None;
    bool const ownedBefore = OwnsHazardWalk();
    AoeKeptStep previousStep = std::move(keptStep);
    keptStep = AoeKeptStep{};
    ledgeStepExempt = false;
    uint32 const splineBefore = bot->movespline->GetId();
    bool const fromKeepout = !keepoutSource.IsEmpty();
    bool const playerLedDungeon = TortoiseBots::aoe::PlayerLedDungeon(bot);
    bool const keepLanding = TortoiseBots::aoe::KeepLandingOn(bot, playerLedDungeon && (fromEffect || fromKeepout));
    bool const keepEffectWalk = (keepLanding || corpseCloud) && fromEffect;
    bool const keepCreatureWalk = playerLedDungeon && keepLanding && fromKeepout;
    creatureEscape = keepCreatureWalk;
    bool const moved = StrafeToSafety(center, radius,
        keepEffectWalk || keepCreatureWalk || ai->PartyReclaimHeld(), playerLedDungeon, &outcome);
    creatureEscape = false;
    // #1281: ordered out of this cloud. A step from a trap or a trigger NPC is no order out of a cloud.
    if (moved && stepFromCloud && sPlayerbotAIConfig.reactionMetrics)
        ai->NoteReactionHazardOrder(center.getX(), center.getY());
    // AiPlayerbot.AvoidAoeKeepLanding: the reaction lasts the walk, so nothing orders it again or stops it.
    if (moved)
    {
        if (TortoiseBots::aoe::KeepLandingOn(bot))
            SetDuration(sPlayerbotAIConfig.reactDelay);
        uint32 const splineId = bot->movespline->GetId();
        bool const keptWalk = ownedBefore && splineId == splineBefore;
        bool const newWalk = splineId != splineBefore && (keepEffectWalk || keptStep.keepout || ai->PartyReclaimHeld());
        if ((keptWalk || newWalk) && bot->movespline->Initialized() && !bot->movespline->Finalized())
        {
            if (keptWalk)
                keptStep = std::move(previousStep);
            G3D::Vector3 const to = bot->movespline->FinalDestination();
            keptStep.splineId = splineId;
            keptStep.landing = { to.x, to.y, to.z };
            keptStep.last = { bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ() };
            keptStep.movedMs = WorldTimer::getMSTime();
            if (keepEffectWalk || (keepCreatureWalk && keptStep.keepout))
                SetDuration(bot->movespline->Duration() + sPlayerbotAIConfig.reactDelay);
        }
    }
    if (!moved && !keepoutSource.IsEmpty() && keepoutRow)
        keepoutNoLandingUntilMs = CreatureAuraNoLandingUntilMs(*keepoutRow, WorldTimer::getMSTime());
    if (hazardIsMine)
        LogMineStep(outcome, moved);
    if (!moved && outcome == AoeStepOutcome::LedgeHeld)
        LogLedgeStay();
    if (ai::LedgeHoldStepOutArmed(ai, bot))
        AoeStayNote(ledgeStay, moved, WorldTimer::getMSTime()); // PackSearchBackedOff: when to look again
    return moved;
}

std::string AvoidAoeAction::ReactionHazardTrace() const
{
    if (!traceHazard.kind || !TortoiseBots::RunTraceService::Instance().Active())
        return {};
    char detail[128];
    snprintf(detail, sizeof(detail), "%s %u %.1f %.1f %.1f %.1f", traceHazard.kind, traceHazard.spellId,
        traceHazard.x, traceHazard.y, traceHazard.z, traceHazard.radius);
    return detail;
}

void AvoidAoeAction::LogLedgeStay()
{
    // The reaction pick asks again while the effect lasts: one line per member per 2 s.
    std::uint32_t const nowMs = WorldTimer::getMSTime();
    if (!ai::LedgeHoldStayLineDue(ledgeStayLogged, ledgeStayLogMs, nowMs))
        return;
    ledgeStayLogged = true;
    ledgeStayLogMs = nowMs;
    ai::LedgeHoldStepOutNote(bot, ledgeStayX, ledgeStayY, ledgeStayZ);
    sLog.outBasic("[BOT] ledge-step %s stays in the ground effect at (%.1f %.1f %.1f): no step out on this side of the ledge line",
        bot->GetName().c_str(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    TortoiseBots::RunTraceService::Instance().NoteReactionStep(ai, getName(),
        "stays: no step on this side of the ledge line", ReactionHazardTrace());
}

void AvoidAoeAction::RecallPetFromHazard(float radius, const WorldPosition& center)
{
    Pet* pet = bot->GetPet();
    if (!pet || !pet->IsInWorld() || !sServerFacade.IsAlive(pet))
        return;
    // Only when the pet itself stands inside the hazard: no packet spam
    // when it already waits outside with the bot.
    WorldPosition petPos(pet);
    if (petPos.distance(center) > radius)
        return;
    // COMMAND_FOLLOW, the same packet ChooseTargetActions sends when the
    // fight ends: the pet breaks off and trails the stepping-out bot.
    // No stance change, so an explicitly passive pet stays passive and the
    // autonomous stance pin re-sends the attack once the bot re-engages.
    ObjectGuid const& petGuid = pet->GetGUID();
    ObjectGuid const targetGuid;
    uint8 const flag = ACT_COMMAND;
    uint32 const spellId = COMMAND_FOLLOW;
    uint32 const command = (uint32(flag) << 24) | spellId;
    WorldPackets::Pet::PetAction packet{ WorldPacket(CMSG_PET_ACTION) };
    packet.PetGUID = petGuid;
    packet.Action = command;
    packet.TargetGUID = targetGuid;
    bot->GetSession()->HandlePetAction(packet);
}

void AvoidAoeAction::LogMineStep(AoeStepOutcome outcome, bool moved)
{
    // One line per mine per 2 s: the reaction pick runs the action again every
    // tick, and a step-out spans several ticks.
    std::uint32_t const nowMs = WorldTimer::getMSTime();
    if (hazardMine == mineStepLogMine && WorldTimer::getMSTimeDiff(mineStepLogMs, nowMs) < 2000)
        return;
    mineStepLogMine = hazardMine;
    mineStepLogMs = nowMs;
    char const* const result = !moved ? "no-landing"
        : outcome == AoeStepOutcome::LastResort ? "last-resort" : "moved";
    sLog.outBasic("[BOT] mine-step %s tank=%d combat=%d mine=%u armed=%d left=%d lead=%u dist=%.1f ring=%.1f result=%s",
        bot->GetName().c_str(), PlayerbotAI::IsTank(bot) ? 1 : 0, bot->IsInCombat() ? 1 : 0,
        uint32(hazardMine.GetCounter()), hazardMineArmed ? 1 : 0, int(hazardMineLeftMs), hazardMineLeadMs,
        hazardMineDist, hazardMineRingYd, result);
}

void AvoidAoeAction::LogMineHold(ObjectGuid const& mine, float dist, float ringYd)
{
    if (!mineHoldLogged.insert(mine).second)
        return;
    sLog.outBasic("[BOT] mine-hold %s mine=%u dist=%.1f ring=%.1f",
        bot->GetName().c_str(), uint32(mine.GetCounter()), dist, ringYd);
}

bool AvoidAoeAction::AvoidAuraWithDynamicObj(float& outRadius, WorldPosition& outCenter)
{
    // Proactive: a hostile ground cloud (Poison Cloud, Blizzard, Rain of Fire,
    // Consecration) whose circle covers the bot starts the step as soon as the
    // cloud appears, before its first 1 s tick lands. The old "has area debuff"
    // gate only saw the cloud after the aura was already on the bot.
    // Creature-cast clouds only: a player's (or a pet's) ground effect is left
    // to the normal engines, so the open world and PvP stay unchanged.
    hazardFlat = false;
    hazardFlatDzYd = kAoeFlatDzYd;
    stepFromCloud = false;
    corpseCloud = false;
    std::vector<AoeHazardCircle> clouds;
    CollectDamagingDynObjHazards(ai, bot, clouds, true);
    for (AoeHazardCircle const& circle : clouds)
    {
        if (!circle.affectsBot && !InsideAoeHazard(circle, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()))
            continue;
        if (circle.corpseCloud && LeaveBossMoves(ai, bot))
            continue;
        outRadius = circle.radius + circle.landOutYd; // where a landing is clear of it
        hazardFlat = circle.flat;
        hazardFlatDzYd = circle.flatDzYd;
        stepFromCloud = true;
        corpseCloud = circle.corpseCloud;
        float const z = circle.affectsBot ? bot->GetPositionZ() : circle.z;
        if (circle.affectsBot)
            outRadius = std::max(outRadius, std::hypot(circle.x - bot->GetPositionX(), circle.y - bot->GetPositionY()) +
                circle.landOutYd);
        outCenter = WorldPosition(bot->GetMapId(), circle.x, circle.y, z);
        traceHazard = {"ground", circle.spellId, circle.x, circle.y, circle.z, circle.effectRadius};
        return true;
    }
    return false;
}

bool AvoidAoeAction::AvoidDamagingTrap(float& outRadius, WorldPosition& outCenter)
{
    std::list<ObjectGuid> const& traps = AI_VALUE(std::list<ObjectGuid>, "nearest damaging traps");
    for (ObjectGuid const& guid : traps)
    {
        GameObject* go = ai->GetGameObject(guid);
        if (!go || !go->IsInWorld())
            continue;
        GameObjectTemplate const* goInfo = go->GetGOInfo();
        if (!goInfo || goInfo->type != GAMEOBJECT_TYPE_TRAP)
            continue;
        // The trap spell's own circle when it is an AoE at the source, the
        // GO's activation radius (1.12 traps carry no diameter) otherwise.
        float radius = DamagingTrapHazardRadius(go);
        if (!IsAvoidableAoeRadius(radius))
            continue;
        AoeHazardCircle const circle{go->GetPositionX(), go->GetPositionY(), go->GetPositionZ(), radius};
        if (!InsideAoeHazard(circle, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()))
            continue;
        outRadius = radius;
        outCenter = WorldPosition(go->GetMapId(), go->GetPositionX(), go->GetPositionY(), go->GetPositionZ());
        traceHazard = {"trap", GameObjectTrapSpellIdCompat(goInfo), circle.x, circle.y, circle.z, radius};
        return true;
    }
    return false;
}

bool AvoidAoeAction::AvoidTriggerNpc(float& outRadius, WorldPosition& outCenter)
{
    std::list<ObjectGuid> const& triggers = AI_VALUE(std::list<ObjectGuid>, "possible triggers");
    ObjectGuid const explicitTarget = AI_VALUE(ObjectGuid, "explicit attack target");
    // A hold is logged once per mine: forget a mine that left the trigger
    // list, and the whole set when the fight ends.
    if (!mineHoldLogged.empty())
    {
        if (!bot->IsInCombat())
            mineHoldLogged.clear();
        else
            for (std::set<ObjectGuid>::iterator it = mineHoldLogged.begin(); it != mineHoldLogged.end();)
            {
                bool present = false;
                for (ObjectGuid const& known : triggers)
                    if (known == *it)
                    {
                        present = true;
                        break;
                    }
                if (present)
                    ++it;
                else
                    it = mineHoldLogged.erase(it);
            }
    }
    for (ObjectGuid const& guid : triggers)
    {
        Unit* unit = ai->GetUnit(guid);
        if (!unit || !unit->IsInWorld() || !sServerFacade.IsAlive(unit))
            continue;
        // Listed permanent-aura creature (AiPlayerbot.AvoidCreatureAuras):
        // keep out to the row's keep-out radius, wider than the pulse, for
        // every role. The creature the player ordered this bot to attack is
        // left alone (the order wins).
        if (CreatureAuraKeepout const* row = PossibleTriggersValue::KeepoutFor(unit))
        {
            if (!CreatureAuraKeepoutApplies(true, row, true, true, guid == explicitTarget))
                continue;
            // A tank in combat may stand in the ring to hold its mobs.
            if (CreatureAuraCombatExempt(*row, PlayerbotAI::IsTank(bot), bot->IsInCombat()))
                continue;
            // Centre to centre, the same measure as the movement hazard.
            if (!InsideCreatureAuraKeepout(*row, WorldPosition(bot).distance(WorldPosition(unit))))
                continue;
            // A stand pull's leash owns this ring for a member in the fight: its own step-out stays within the stand's bound and clear
            // of idle packs (and holds the member when no such point exists). The scan passes the ring over and keeps looking, so a
            // ground cloud, a trap, a mine or a spin further down the list still moves the member whatever the order. The cheap
            // flags come first: the leash read only matters for a member in the fight that is not the tank.
            if (!row->hazardOnly && bot->IsInCombat() && !PlayerbotAI::IsTank(bot, true) &&
                ai::StandLeashHoldsMember(ai, bot))
                continue;
            keepoutSource = guid;
            keepoutRow = row;
            outRadius = row->keepoutRadius;
            outCenter = WorldPosition(unit->GetMapId(), unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ());
            traceHazard = {"list", row->auraSpellId, outCenter.getX(), outCenter.getY(), outCenter.getZ(), outRadius};
            return true;
        }
        // A listed proximity mine (Gnomeregan's Dark Iron Land Mine, #1080):
        // every role but a tank with more than the lead time of arming left
        // steps out of its ring (the mine blows on the first player in range
        // once armed, so the step has to be under way before then). The ring is
        // the mine's trigger range plus both combat reaches plus a margin,
        // centre to centre in 3D.
        if (ProximityMine const* mine = unit->IsCreature() ? FindProximityMine(unit->GetMapId(), unit->GetEntry()) : nullptr)
        {
            // The arming aura's remaining duration is the only clock the mine
            // has: the tank has to start leaving before the aura ends, not
            // after, or the core can fire the mine on it first.
            bool armed = true;
            std::int32_t armingLeftMs = 0;
            if (mine->armingAura)
                if (Aura* const arming = unit->GetAura(mine->armingAura))
                {
                    armed = false;
                    armingLeftMs = arming->GetDuration();
                }
            AoeHazardCircle const circle = ProximityMineCircle(*mine, unit->GetPositionX(), unit->GetPositionY(),
                unit->GetPositionZ(), unit->GetCombatReach(), bot->GetCombatReach());
            bool const inside = InsideAoeHazard(circle, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
            std::uint32_t const leadMs = ProximityMineLeadTimeMs(circle.radius, bot->GetSpeed(MOVE_RUN));
            if (!ProximityMineAvoidedBy(sPlayerbotAIConfig.avoidCreatureAuras, true, sServerFacade.IsHostileTo(unit, bot),
                    PlayerbotAI::IsTank(bot), bot->IsInCombat(), armed, armingLeftMs, leadMs))
            {
                // A tank in combat standing in an arming mine's ring holds it
                // until the lead time: log the decision that lets it fire.
                if (inside && PlayerbotAI::IsTank(bot) && bot->IsInCombat())
                    LogMineHold(guid, bot->GetExactDist(unit), circle.radius);
                continue;
            }
            if (!inside)
                continue;
            outRadius = circle.radius;
            outCenter = WorldPosition(unit->GetMapId(), unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ());
            traceHazard = {"trap", mine->armingAura, circle.x, circle.y, circle.z, circle.radius};
            hazardIsMine = true;
            hazardMine = guid;
            hazardMineArmed = armed;
            hazardMineLeftMs = armingLeftMs;
            hazardMineLeadMs = leadMs;
            hazardMineDist = bot->GetExactDist(unit);
            hazardMineRingYd = circle.radius;
            return true;
        }
        // Selectable spinning bosses (Herod 8989) count; a selectable mob
        // with a permanent burning aura (Fire Shield II 184) does not — its
        // school-damage pulse keeps the invisible-emitter-only rule, or
        // melee would step out forever and never fight it.
        bool const selectable = !unit->HasUnitFlag(UNIT_FLAG_UNINTERACTIBLE);
        bool hazardFound = false;
        for (AuraEffect const* effect : unit->GetAuraEffectsByType(SPELL_AURA_PERIODIC_TRIGGER_SPELL))
        {
            if (hazardFound)
                break;
            if (!effect || effect->GetEffIndex() >= MAX_EFFECT_INDEX)
                continue;
            SpellInfo const* spellProto = effect->GetSpellInfo();
            if (!spellProto || effect->GetEffIndex() >= spellProto->GetEffects().size())
                continue;
            SpellInfo const* triggerProto = sSpellMgr->GetSpellInfo(
                spellProto->GetEffects()[effect->GetEffIndex()].TriggerSpell, DIFFICULTY_NONE);
            if (!triggerProto)
                continue;
            auto const& triggerEffects = triggerProto->GetEffects();
            size_t const effectCount = std::min<size_t>(MAX_EFFECT_INDEX, triggerEffects.size());
            for (size_t i = 0; i < effectCount; ++i)
            {
                SpellEffectInfo const& triggerEff = triggerEffects[i];
                // School damage lists invisible emitters only; self-centred
                // weapon-damage spins (Herod's Whirlwind 8989 -> 15578) list
                // anyone. The radius gate and the range test below are
                // unchanged.
                // A periodic tick that lays a ground cloud (effect 27) at an
                // invisible emitter's feet marks the cloud's circle too.
                if (!TriggerSpellMarksSpinHazard((int)triggerEff.Effect,
                    (int)triggerEff.TargetA.GetTarget(), (int)triggerEff.TargetB.GetTarget(), selectable) &&
                    !TriggerSpellMarksGroundHazard((int)triggerEff.Effect,
                    triggerProto->IsPositiveEffect(uint8(i)), selectable))
                    continue;
                SpellRadiusEntry const* radiusEntry = triggerEff.TargetARadiusEntry;
                float radius = radiusEntry ? radiusEntry->Radius : 0.0f;
                if (!IsAvoidableAoeRadius(radius))
                    continue;
                AoeHazardCircle const circle{unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ(),
                    AoeCircleRadius(radius, bot->GetCombatReach(), TortoiseBots::aoe::KeepLandingOn(bot))};
                if (!InsideAoeHazard(circle, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()))
                    continue;
                outRadius = circle.radius;
                outCenter = WorldPosition(unit->GetMapId(), unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ());
                traceHazard = {"creature", triggerProto->Id, circle.x, circle.y, circle.z, radius};
                hazardFound = true;
                break;
            }
        }
        if (hazardFound)
            return true;
    }
    return false;
}

void AvoidAoeAction::NotePackStep(char const* branch, WorldPosition const& centre, float radius, float toX, float toY,
    std::vector<AoeSleeper> const& sleepers, std::vector<Creature*> const& units)
{
    // One line per member per 2 s: the reaction pick runs the action again every tick.
    std::uint32_t const nowMs = WorldTimer::getMSTime();
    if (packStepLogMs && WorldTimer::getMSTimeDiff(packStepLogMs, nowMs) < 2000)
        return;
    packStepLogMs = nowMs;
    // The idle hostile with the least room past its wake range at the step's end.
    int nearest = -1;
    float slack = 0.0f;
    for (std::size_t i = 0; i < sleepers.size(); ++i)
    {
        float const dx = sleepers[i].x - toX, dy = sleepers[i].y - toY;
        float const room = std::sqrt(dx * dx + dy * dy) - sleepers[i].wakeYd;
        if (nearest < 0 || room < slack)
        {
            nearest = int(i);
            slack = room;
        }
    }
    char why[256];
    snprintf(why, sizeof(why),
        "member=%s branch=%s effect=(%.1f, %.1f) r=%.1f from=(%.1f, %.1f) to=(%.1f, %.1f) hostile=%u slack=%.1f",
        bot->GetName().c_str(), branch, centre.getX(), centre.getY(), radius, bot->GetPositionX(), bot->GetPositionY(), toX, toY,
        nearest < 0 ? 0u : uint32(units[nearest]->GetEntry()), slack);
    TortoiseBots::run::NoteCloudStep(bot, why);
    TortoiseBots::RunTraceService::Instance().NoteReactionStep(ai, getName(), std::string("cloud-step ") + why,
        ReactionHazardTrace());
}

bool AvoidAoeAction::StrafeToSafety(const WorldPosition& hazardCenter, float radius, bool heldWalk,
    bool playerLedDungeon, AoeStepOutcome* outcome)
{
    // AiPlayerbot.AvoidAoePackGuard (#1265): no step lands by, or walks past, a pack nobody has pulled.
    bool const packGuard = PackGuardOn();
    Unit* target = AI_VALUE(Unit*, "current target");
    // Ordered offsets (policy): strafes off the target first, straight
    // lines after; straight landings must stay in the combat band.
    float offsets[kAoeFallbackHeadings] = {};
    int count;
    bool const melee = ai->IsMelee(bot);
    bool tanking = false;
    if (target && target->GetVictim() == bot &&
        !target->HasAuraType(SPELL_AURA_MOD_ROOT) && !target->HasAuraType(SPELL_AURA_MOD_STUN))
        tanking = true;
    // A tank whose own target stands inside the circle must drag the boss out,
    // not only itself: a plain escape step drops the boss at melee reach, i.e.
    // still inside the old cloud with the melee around it. The drag step clears
    // the circle plus both reaches.
    AoeHazardCircle hazardCircle{hazardCenter.getX(), hazardCenter.getY(), hazardCenter.getZ(), radius};
    hazardCircle.flat = hazardFlat;
    hazardCircle.flatDzYd = hazardFlatDzYd;
    // Only when the drag step can reach past the landing test's need: a cloud
    // wider than the drag cap would refuse every drag landing, so the tank
    // falls back to the bot-only escape instead of the cap step.
    bool const dragTargetOut = tanking && target &&
        TankDragFitsCap(radius, target->GetCombatReach(), bot->GetCombatReach()) &&
        InsideAoeHazard(hazardCircle, target->GetPositionX(), target->GetPositionY(), target->GetPositionZ());
    float const step = dragTargetOut
        ? TankDragStep(radius, target->GetCombatReach(), bot->GetCombatReach())
        : AoeEscapeStep(radius, sPlayerbotAIConfig.fleeDistance);
    if (corpseCloud)
        count = 0;
    else if (!target)
    {
        // Donor shape: with no target a single away-from-hazard candidate.
        // The full anchored list would step into the zone (the ranged PI
        // slot heads away+PI = toward the center, and open-ground LOS/path
        // lets it through with no band check to reject it).
        offsets[0] = 0.0f;
        count = 1;
        // AiPlayerbot.AvoidAoeKeepLanding: one direction points into the other cloud. All round, the near step first.
        if (TortoiseBots::aoe::KeepLandingOn(bot))
        {
            AoeFallbackHeadings(offsets);
            count = kAoeFallbackHeadings;
        }
    }
    else if (melee)
        count = MeleeAoeCandidates(tanking, offsets);
    else
        count = RangedAoeCandidates(offsets);
    float const angleFromHazard = hazardCenter.GetAngleTo(WorldPosition(bot));
    // No target (opened on the bot, target died mid-tick): the single
    // candidate above heads straight away from the hazard — never toward it.
    float const angleToTarget = target ? bot->GetAbsoluteAngle(target) : angleFromHazard;
    const WorldPosition botPos(bot);
    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
    uint32 const nowMs = WorldTimer::getMSTime();
    lastMove.fleeFailures.Observe(target ? tbhost::GuidKey(target->GetGUID()) : 0,
        bot->GetMapId(), target ? sServerFacade.GetDistance2d(bot, target) : 0.0f, nowMs, bot->movespline->GetId());
    // Unpulled-hostile guard (mirrors the FindStep aggro sense used by the
    // bomb/spread step-outs: FindStep itself lives in DungeonActions.cpp):
    // one cached "possible targets" read, no scan per candidate.
    // Not read under the pack guard: its flat landing test is not used then.
    std::list<ObjectGuid> const noFlatGuard;
    std::list<ObjectGuid> const& possibleTargets =
        packGuard ? noFlatGuard : AI_VALUE(std::list<ObjectGuid>, "possible targets");
    // Creature aura keep-out: listed creatures other than the one stepped
    // away from (sludges stand in groups; in the Maraudon live test four
    // pulled at once). A landing clears their keep-out, or on the second
    // pass at least their pulse, so a step-out never lands in another one.
    struct OtherKeepout { WorldPosition centre; CreatureAuraKeepout const* row; };
    std::vector<OtherKeepout> otherKeepouts;
    std::vector<AoeHazardCircle> creaturePulses;
    if (sPlayerbotAIConfig.avoidCreatureAuras)
    {
        ObjectGuid const explicitTarget = AI_VALUE(ObjectGuid, "explicit attack target");
        bool const tank = playerLedDungeon && PlayerbotAI::IsTank(bot), inCombat = playerLedDungeon && bot->IsInCombat();
        for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "possible triggers"))
        {
            if (!playerLedDungeon && guid == keepoutSource)
                continue;
            Unit* unit = ai->GetUnit(guid);
            auto const* row = playerLedDungeon && (!unit || !unit->IsInWorld()) ? nullptr :
                PossibleTriggersValue::KeepoutFor(unit);
            if (!CreatureAuraKeepoutApplies(true, row, true, true, guid == explicitTarget))
                continue;
            if (guid != keepoutSource)
                otherKeepouts.push_back({ WorldPosition(unit), row });
            if (playerLedDungeon && (keepoutRow || heldWalk) && !CreatureAuraCombatExempt(*row, tank, inCombat))
                creaturePulses.push_back(CreaturePulseCircle(unit->GetPositionX(), unit->GetPositionY(),
                    unit->GetPositionZ(), row->pulseRadius, bot->GetCombatReach()));
        }
    }
    // Damaging circles: every trap the value lists (the one being left
    // included, so a strafe never stays inside it) and every hostile ground
    // cloud. A landing in any of them is the next fire; a friendly caster's or
    // a positive dynamic object is not a hazard.
    std::vector<AoeHazardCircle> damagingHazards;
    CollectDamagingTrapHazards(ai, bot, damagingHazards);
    std::vector<AoeHazardCircle> dynObjHazards;
    CollectDamagingDynObjHazards(ai, bot, dynObjHazards);
    damagingHazards.insert(damagingHazards.end(), dynObjHazards.begin(), dynObjHazards.end());
    // Every live proximity mine round the bot (#1080): a landing inside a mine's ring is no safer than the one being left (the
    // Agents drop one every 20-24 s, three or four stand round the tank). A scan of its own: the cached 15 yd trigger list
    // does not reach the widest landing (20 yd) plus a ring (Codex review of #1083).
    if (sPlayerbotAIConfig.avoidCreatureAuras)
    {
        for (ProximityMine const& mine : kProximityMines)
        {
            if (mine.mapId != bot->GetMapId())
                continue;
            std::list<Creature*> found;
            bot->GetCreatureListWithEntryInGrid(found, mine.entry, ProximityMineScanYd(mine, kWidestAoeStepYd));
            for (Creature* const unit : found)
                if (unit && unit->IsInWorld() && sServerFacade.IsAlive(unit) && sServerFacade.IsHostileTo(unit, bot))
                    damagingHazards.push_back(ProximityMineCircle(mine, unit->GetPositionX(), unit->GetPositionY(),
                        unit->GetPositionZ(), unit->GetCombatReach(), bot->GetCombatReach()));
        }
    }
    auto const routeHazards = damagingHazards;
    damagingHazards.insert(damagingHazards.end(), creaturePulses.begin(), creaturePulses.end());
    bool creatureLaunchVetoed = false;
    auto moveToLanding = [&](WorldPosition const& out, bool skipCreatureGuard = false)
    {
        creatureLaunchVetoed = false;
        if (creatureEscape && !skipCreatureGuard)
            launchGuard = [&](Movement::PointsArray const& path) {
                auto const enters = [&](AoeHazardCircle const& area, bool canExit) {
                    return std::adjacent_find(path.begin(), path.end(), [&](auto const& from, auto const& to) {
                        if (canExit && AoeHazardDistance(area, from.x, from.y, from.z) <= area.radius)
                            return false;
                        return AoeHazardDistance(area, to.x, to.y, to.z) <= area.radius ||
                            WalkEntersAoeHazard(area, from.x, from.y, from.z, to.x, to.y, to.z);
                    }) != path.end();
                };
                auto const& hazards = AI_VALUE(std::list<HazardPosition>, "hazards");
                bool const vetoed = std::any_of(hazards.begin(), hazards.end(), [&](HazardPosition const& hazard) {
                    auto const& [center, radius, creatureAura] = hazard;
                    return enters({center.getX(), center.getY(), center.getZ(), radius}, creatureAura);
                }) || std::any_of(creaturePulses.begin(), creaturePulses.end(),
                    [&](AoeHazardCircle const& pulse) { return enters(pulse, true); });
                creatureLaunchVetoed |= vetoed;
                return !vetoed;
            };
        bool const moved = MoveTo(out, false, IsReaction(), false, true);
        if (creatureEscape)
            launchGuard = nullptr;
        if (!moved || !creatureEscape || !bot->movespline->Initialized() || bot->movespline->Finalized())
            return moved;
        auto const to = bot->movespline->FinalDestination();
        keptStep.keepout = AoePointDistance(to.x, to.y, to.z, out.getX(), out.getY(), out.getZ()) <= 1.0f &&
            !InsideAoeHazard(hazardCircle, to.x, to.y, to.z) && !LandingInsideHazard(damagingHazards, to.x, to.y, to.z);
        return moved;
    };
    // The pack guard's one read for every candidate: its own look at the creatures round the bot, at most once a second and
    // with no sight filter, so that no throttled shared list can leave it empty. A mob already fighting wakes nothing more by
    // the step; each keeps the range and the height its aggro check allows.
    std::vector<AoeSleeper> sleepers;
    std::vector<Creature*> sleeperUnits;
    auto readSleepers = [&]()
    {
        std::uint32_t const readNow = WorldTimer::getMSTime();
        if (AoeEnemyReadDue(packEnemiesMs, readNow) || packEnemiesMap != bot->GetMapId() ||
            packEnemiesInstance != bot->GetInstanceId())
        {
            std::list<Creature*> found;
            bot->GetCreatureListWithEntryInGrid(found, 0, kAoePackReadYd);
            packEnemies.clear();
            for (Creature* const creature : found)
                if (creature && sServerFacade.IsHostileTo(creature, bot))
                    packEnemies.push_back(creature->GetGUID());
            packEnemiesMs = readNow ? readNow : 1;
            packEnemiesMap = bot->GetMapId();
            packEnemiesInstance = bot->GetInstanceId();
        }
        PackSleepers(sleepers, sleeperUnits);
    };
    if (packGuard)
        readSleepers();
    auto wayTo = [&](std::vector<WorldPosition> const& route)
    {
        std::vector<AoePoint> way{ AoePoint{ botPos.getX(), botPos.getY(), botPos.getZ() } };
        for (WorldPosition const& p : route)
            way.push_back(AoePoint{ p.getX(), p.getY(), p.getZ() });
        return way;
    };
    // Sight is the sleeper's of the point walked, not the bot's of the sleeper: a pack round a corner counts.
    float packMarginYd = kAoePackMarginYd; // dropped for one search of the last resort
    float sleeperEndYd = kAoeStepSleeperYd; // ... and both down to the aggro radius once the anchored step finds nothing
    auto wakesPack = [&](std::vector<AoePoint> const& way)
    {
        bool const runRule = TortoiseBots::DungeonRun::Tuning().hazardWalkOutFirm && TortoiseBots::aoe::KeepLandingOn(bot);
        if (runRule && !way.empty() && AoeEndNearSleeper(sleepers, way.front(), way.back(), sleeperEndYd))
            return true;
        return AoeWalkWakes(sleepers, way, [&](std::size_t i, AoePoint const& p)
        {
            return IsWithinLOSCompat(sleeperUnits[i], p.x, p.y, p.z + bot->GetCollisionHeight(), false);
        }, packMarginYd);
    };
    auto crossesCloud = [&](std::vector<AoePoint> const& way)
    {
        return corpseCloud && (RouteEntersAoeHazard(hazardCircle, way) ||
            std::any_of(routeHazards.begin(), routeHazards.end(),
                [&](AoeHazardCircle const& hazard) { return RouteEntersAoeHazard(hazard, way); }));
    };
    // Dispatch can change the route or landing, so check the final path and scan again around its endpoint.
    LaunchGuard const exitAllowed = [&](std::vector<G3D::Vector3> const& vertices)
    {
        std::vector<AoePoint> points;
        for (G3D::Vector3 const& p : vertices)
            points.push_back(AoePoint{ p.x, p.y, p.z });
        return AoeLaunchAllowed(AoePoint{ bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ() }, points,
            [&](AoePoint const& end)
            {
                std::vector<AoeHazardCircle> traps, clouds;
                CollectDamagingTrapHazardsAt(ai, bot, end.x, end.y, end.z, traps);
                CollectDamagingDynObjHazardsAt(ai, bot, end.x, end.y, end.z, clouds);
                return InsideAoeHazard(hazardCircle, end.x, end.y, end.z) ||
                    LandingInsideHazard(damagingHazards, end.x, end.y, end.z) ||
                    LandingInsideHazard(traps, end.x, end.y, end.z) || LandingInsideHazard(clouds, end.x, end.y, end.z);
            },
            [&](std::vector<AoePoint> const& way)
            {
                keptStep.way = way; // what is launched, and the margin it is judged with
                keptStep.marginYd = packMarginYd;
                return wakesPack(way) || crossesCloud(way);
            });
    };
    auto guardedMove = [&](float x, float y, float z, std::vector<WorldPosition> const& route)
    {
        if (route.size() < 2)
            return false;
        bool launched = false;
        launchGuard = [&](std::vector<G3D::Vector3> const& vertices)
        {
            launched = exitAllowed(vertices);
            return launched;
        };
        bool const moved = MoveTo2(WorldPosition(bot->GetMapId(), x, y, z), false, IsReaction(), false, true, nullptr, nullptr,
            &route);
        launchGuard = nullptr;
        return moved && launched;
    };
    // TortoiseBots.Run.OwnStepsShutDoors: a cloud or hazard exit tries its next candidate point when the walk would
    // cross a shut door.
    auto doorVetoed = [&](float x, float y, float z)
    {
        return ai::OwnStepShutDoorPathVetoed(ai, bot, x, y, z, "avoid aoe", false);
    };
    // #1265 ledge hold: a landing or a mine's route over the row's line is no candidate (ai::LedgeHoldStepOutCrosses), so the
    // search finds an allowed step instead of being refused at the dispatch.
    bool ledgeLeftOut = false;
    ledgeStepRefused = false;
    auto leftOutByLine = [&](float x, float y, float z)
    {
        ledgeLeftOut = true;
        ledgeStayX = x;
        ledgeStayY = y;
        ledgeStayZ = z;
    };
    // Whether the last move was refused by the line at its dispatch (a rewritten path).
    auto refusedOverLedge = [&](float x, float y, float z)
    {
        if (!ledgeStepRefused)
            return false;
        ledgeStepRefused = false;
        leftOutByLine(x, y, z);
        return true;
    };
    auto stepOverLedge = [&](WorldPosition const& to)
    {
        if (!ai::LedgeHoldStepOutWalkRefused(ai, bot, to.getX(), to.getY(), to.getZ()))
            return false;
        leftOutByLine(to.getX(), to.getY(), to.getZ());
        return true;
    };
    auto routeOverLedge = [&](std::vector<WorldPosition> const& route)
    {
        std::vector<G3D::Vector3> vertices;
        vertices.reserve(route.size());
        for (WorldPosition const& p : route)
            vertices.push_back(G3D::Vector3(p.getX(), p.getY(), p.getZ()));
        if (!ai::LedgeHoldStepOutRefused(ai, bot, vertices))
            return false;
        leftOutByLine(route.back().getX(), route.back().getY(), route.back().getZ());
        return true;
    };
    // #1265 a step out is judged from the fight (AoeTankSpotPick), for every member; not for a mine or a keep-out. The tries: within
    // the member's limit of the anchor, then within 20 yd, then over the ledge line; then the old last resorts, never into a sleeping
    // pack's aggro radius; only then he stays.
    bool anchorFailed = false;
    float anchorX = 0.0f, anchorY = 0.0f, anchorZ = 0.0f;
    // The way the bot came, judged alike by the anchored step and the walk back after it: a few path reads of its own, each kept.
    AoeTrailWalks trailWalks;
    std::map<std::size_t, std::vector<WorldPosition>> trailWays;
    auto readTrail = [&](std::size_t k, float x, float y, float z)
    {
        WorldPosition const to(bot->GetMapId(), x, y, z);
        std::vector<WorldPosition>& route = trailWays[k];
        route = botPos.getPathTo(to, bot);
        return to.isPathTo(route) ? AoeWayLength(wayTo(route)) : -1.0f;
    };
    if (!corpseCloud && packGuard && !hazardIsMine && keepoutSource.IsEmpty() &&
        TortoiseBots::DungeonRun::Tuning().hazardWalkOutFirm &&
        TortoiseBots::aoe::KeepLandingOn(bot) &&
        TortoiseBots::run::TankFightAnchorOfMember(bot, anchorX, anchorY, anchorZ))
    {
        bool const ranged = !PlayerbotAI::IsTank(bot) && (ai->IsRanged(bot) || ai->IsHeal(bot));
        std::vector<AoeLineExit> spots;
        auto const ring = [&](float cx, float cy, float cz, float yd)
        {
            for (int k = 0; k < 16; ++k)
            {
                float const heading = static_cast<float>(k) * static_cast<float>(M_PI) / 8.0f;
                spots.push_back(AoeLineExit{ cx + yd * std::cos(heading), cy + yd * std::sin(heading), cz, 0.0f, true });
            }
        };
        for (float const outYd : { 1.0f, 4.0f })
            ring(hazardCenter.getX(), hazardCenter.getY(), botPos.getZ(), radius + outYd);
        std::size_t const trailFirst = spots.size();
        for (FollowTrailPoint const& point : ai->GetOwnTrail()) // the way he came
            spots.push_back(AoeLineExit{ point.x, point.y, point.z, 0.0f, true, true });
        spots.push_back(AoeLineExit{ anchorX, anchorY, anchorZ, 0.0f, true });
        for (float const yd : { 3.0f, 6.0f, 7.9f, 12.0f, 18.0f })
            ring(anchorX, anchorY, anchorZ, yd);
        std::vector<WorldPosition> way;
        bool overLine = false; // the ledge line serves against sleeping packs, not against life
        AoeQueryBudget reads;
        // The cheap tests of a spot, with its floor.
        auto const clear = [&](std::size_t i)
        {
            AoeLineExit& spot = spots[i];
            float z = 0.0f;
            if (!spot.free)
                return false;
            if (!SameLevelFloorHeight(bot->GetMap(), spot.x, spot.y, spot.z, z) || InsideAoeHazard(hazardCircle, spot.x, spot.y, z) ||
                LandingInsideHazard(damagingHazards, spot.x, spot.y, z) || (overLine && std::fabs(z - botPos.getZ()) > kAoeLineExitDzYd) ||
                AoeEndNearSleeper(sleepers, AoePoint{ botPos.getX(), botPos.getY(), botPos.getZ() }, AoePoint{ spot.x, spot.y, z }))
                return spot.free = false;
            spot.z = z;
            return true;
        };
        trailWalks = AoeTrailWalks{ botPos.getX(), botPos.getY(), botPos.getZ(), anchorX, anchorY, radius, PlayerbotAI::IsTank(bot) };
        auto const walk = [&](std::size_t i)
        {
            if (!clear(i))
                return -1.0f;
            std::size_t const k = i - trailFirst;
            return trailWalks.Of(k, spots[i], [&] { return readTrail(k, spots[i].x, spots[i].y, spots[i].z); });
        };
        // `free` of a spot: the cheap tests first, then at most kAoeStepPathQueries path reads in one try. A spot that failed
        // or whose walk was refused at its launch is not asked again (until the ledge line is given up).
        auto const free = [&](std::size_t i)
        {
            if (!clear(i))
                return false;
            AoeLineExit& spot = spots[i];
            WorldPosition const to(bot->GetMapId(), spot.x, spot.y, spot.z);
            if (spot.trail)
                way = trailWays[i - trailFirst]; // read by walk
            else if (!reads.Take())
                return false; // not asked: the next try may
            else
                way = botPos.getPathTo(to, bot);
            if (!to.isPathTo(way) || (!overLine && stepOverLedge(to)) || wakesPack(wayTo(way)))
                return spot.free = false;
            return true;
        };
        // A walk whose straight line enters another cloud than the one he leaves comes last.
        auto const crosses = [&](std::size_t i)
        {
            std::vector<AoeHazardCircle> others;
            for (AoeHazardCircle const& h : routeHazards)
                if (!InsideAoeHazard(h, botPos.getX(), botPos.getY(), botPos.getZ()))
                    others.push_back(h);
            return AoeWalkCrosses(others, botPos.getX(), botPos.getY(), botPos.getZ(), spots[i].x, spots[i].y);
        };
        float const own = ranged ? kAoeRangedAnchorYd : kAoeTankAnchorYd;
        for (int attempt = 0; attempt < 3; ++attempt)
        {
            overLine = attempt == 2;
            reads.NextTry();
            if (overLine)
            {
                if (!ledgeLeftOut)
                    break;
                for (AoeLineExit& spot : spots)
                    spot.free = true;
            }
            float const limit = attempt == 0 ? own : kAoeRangedAnchorYd;
            int pick = -1;
            while ((pick = AoeTankSpotPick(spots, anchorX, anchorY, botPos.getX(), botPos.getY(), limit, free, crosses, walk)) >= 0)
            {
                AoeLineExit const out = spots[static_cast<std::size_t>(pick)];
                if (doorVetoed(out.x, out.y, out.z))
                {
                    spots[static_cast<std::size_t>(pick)].free = false;
                    continue;
                }
                bool launched = false;
                if (!overLine)
                    launched = guardedMove(out.x, out.y, out.z, way);
                else if (isPossible() && !HealsOtherInNeed(ai, bot))
                {
                    bot->InterruptNonMeleeSpells(false);
                    if (bot->IsSitState())
                        bot->SetStandState(UNIT_STAND_STATE_STAND);
                    if (!ai::RunDoorPoint(ai, bot, 0, out.x, out.y, out.z, true, getName().c_str()))
                    {
                        spots[static_cast<std::size_t>(pick)].free = false;
                        continue;
                    }
                    ai::StandLeashRouteExempt(bot); // the ledge net would stop it on the next tick; ReactionEndsEarly ends this
                    ledgeStepExempt = true;
                    launched = true;
                }
                if (!launched)
                {
                    spots[static_cast<std::size_t>(pick)].free = false; // the launch refused it: the next one
                    continue;
                }
                NotePackStep("anchor", hazardCenter, radius, out.x, out.y, sleepers, sleeperUnits);
                if (outcome)
                    *outcome = AoeStepOutcome::Moved;
                return true;
            }
        }
        anchorFailed = true;
        packMarginYd = 0.0f;
        sleeperEndYd = 0.0f;
        count = 0; // no ordinary strafe: the last resorts below
    }
    // Candidate point for a heading: `stepYd` from the bot, on the same-level floor.
    auto candidateAt = [&](int i, float stepYd, WorldPosition& cand)
    {
        bool const hazardAnchored = target && (i == count - 1) && count > 3;
        float const heading = hazardAnchored ? angleFromHazard : angleToTarget + offsets[i];
        cand = botPos + WorldPosition(0, stepYd * cos(heading), stepYd * sin(heading), 0.0f);
        float candZ = 0.0f;
        if (!SameLevelFloorHeight(bot->GetMap(), cand.getX(), cand.getY(), botPos.getZ(), candZ))
            return false;
        cand.setZ(candZ);
        return true;
    };
    // The ring a mine's escape is scored against: its route must leave the ring
    // without coming back in, stay out of every other damaging circle (the exact
    // dispatch skips the hazard rewrite) and prefer the lead time's travel.
    ai::AoeHazardCircle const mineRing{ hazardCenter.getX(), hazardCenter.getY(), hazardCenter.getZ(), radius };
    // The route's clean exit distance: -1 when it is no exit, or when it walks
    // into another damaging circle (a second mine, a trap, a ground cloud).
    auto mineRouteExitYd = [&mineRing, &routeHazards](std::vector<WorldPosition> const& route)
    {
        std::vector<ai::AoePoint> points;
        points.reserve(route.size());
        for (WorldPosition const& p : route)
            points.push_back(ai::AoePoint{ p.getX(), p.getY(), p.getZ() });
        float const exitYd = ai::MineEscapeRouteExitYd(mineRing, points);
        if (exitYd < 0.0f)
            return -1.0f;
        for (ai::AoeHazardCircle const& hazard : routeHazards)
            if (ai::RouteEntersAoeHazard(hazard, points))
                return -1.0f;
        return exitYd;
    };
    // A clean exit over the lead's travel is no candidate while a faster one
    // exists, but the shortest of them is kept for the last resort.
    float bestMineExitYd = 0.0f;
    WorldPosition bestMineOut(bot->GetMapId(), 0.0f, 0.0f, 0.0f);
    std::vector<WorldPosition> bestMineRoute;
    auto rememberMineExit = [&](std::vector<WorldPosition> const& route, WorldPosition const& out, float exitYd)
    {
        if (bestMineRoute.empty() || exitYd < bestMineExitYd)
        {
            bestMineExitYd = exitYd;
            bestMineOut = out;
            bestMineRoute = route;
        }
    };
    // Within aggro range of an enemy nobody has pulled (none read under the pack guard: its own test stands).
    auto nearUnpulled = [&](WorldPosition const& out)
    {
        for (ObjectGuid const& guid : possibleTargets)
        {
            Unit* unit = ai->GetUnit(guid);
            if (!unit || !sServerFacade.IsAlive(unit) || unit == bot)
                continue;
            if (unit->GetVictim())
                continue;
            // The idle keep-out creature being stepped away from is not an
            // unpulled hostile to avoid: every landing is within its aggro
            // range. Other unpulled hostiles still count.
            if (guid == keepoutSource)
                continue;
            // A proximity mine (#1080) wakes nothing: it is the hazard, the ring test above already keeps the landing out of it.
            if (unit->IsCreature() && FindProximityMine(unit->GetMapId(), unit->GetEntry()))
                continue;
            if (sServerFacade.IsDistanceLessThan(sServerFacade.GetDistance2d(unit, out.getX(), out.getY()),
                sPlayerbotAIConfig.aggroDistance))
                return true;
        }
        return false;
    };
    for (int pass = 0; pass < 3; ++pass)
    {
        // First pass keeps the failed-heading veto; the retries drop it. The
        // third pass steps past a fire wider than the flee-distance escape
        // step, which is what the veto and the circles refused before.
        bool const relaxed = (pass != 0);
        float const stepYd = pass == 2 ? kAoeFallbackStepYd : step;
        for (int i = 0; i < count; ++i)
        {
            // Last slot anchors away-from-hazard; the rest anchor the target.
            // Strict = the toward-target re-approach guard only (melee index
            // 2, ranged toward/away/hazard slots): strafes and tank-fallback
            // escapes never band-reject, so a tank can always leave a zone
            // wider than the cast band.
            bool strict = melee ? (i == 2)
                : (offsets[i] == 0.0f || offsets[i] > 3.14f || (i == count - 1 && count > 3));
            WorldPosition cand;
            if (!candidateAt(i, stepYd, cand))
                continue;
            if (target && strict)
            {
                // Reach-relative (donor shape: raw target reach, not the
                // melee-range helper with its +1.33/min-5.0 padding) — on
                // large mobs/bosses the reach is 10-20 yd, and raw center
                // distance would fail every melee landing.
                float landing = sqrtf((cand.getX() - target->GetPositionX()) * (cand.getX() - target->GetPositionX()) +
                    (cand.getY() - target->GetPositionY()) * (cand.getY() - target->GetPositionY()));
                float const distFromReach = std::max(0.0f, landing - target->GetCombatReach());
                if (melee)
                {
                    if (!MeleeAoeLandingInRange(distFromReach, sPlayerbotAIConfig.tooCloseDistance))
                        continue;
                }
                else if (!RangedAoeLandingInRange(distFromReach, sPlayerbotAIConfig.tooCloseDistance, sPlayerbotAIConfig.spellDistance))
                    continue;
            }
            if (!relaxed)
            {
                float checkHeading = botPos.GetAngleTo(cand);
                if (!lastMove.fleeFailures.IsHeadingFree(checkHeading, nowMs))
                    continue;
            }
            // The landing must leave the circle being stepped out of (the
            // same centre-to-centre test the sensor used), or the next tick
            // steps out again. A tank drag must take the boss's whole body
            // out too, not only the bot. Traps and dynobjs are also in
            // damagingHazards below; a spin hazard only lives here.
            if (dragTargetOut)
            {
                if (!TankLandingDragsTargetOut(cand.distance(hazardCenter), radius,
                        target->GetCombatReach(), bot->GetCombatReach()))
                    continue;
            }
            else if (cand.distance(hazardCenter) <= radius)
                continue;
            // A mine's escape never cuts across it or lingers inside: judged on
            // the route below, the path that will be walked.
            bool inOtherKeepout = false;
            for (OtherKeepout const& other : otherKeepouts)
            {
                if (cand.distance(other.centre) <= CreatureAuraLandingClearance(*other.row, relaxed))
                {
                    inOtherKeepout = true;
                    break;
                }
            }
            if (inOtherKeepout)
                continue;
            // Trap/dynobj circle: a landing inside one is no safer than the
            // hazard being left (Jeklik's bats drop one fire after another).
            if (LandingInsideHazard(damagingHazards, cand.getX(), cand.getY(), cand.getZ()))
                continue;
            WorldPosition out = cand;
            if (!bot->IsWithinLOS(out.getX(), out.getY(), out.getZ() + bot->GetCollisionHeight()))
                continue;
            std::vector<WorldPosition> route;
            float mineExitYd = -1.0f;
            if (hazardIsMine)
            {
                route = botPos.getPathTo(out, bot);
                if (!out.isPathTo(route) || routeOverLedge(route))
                    continue;
                mineExitYd = mineRouteExitYd(route);
                if (mineExitYd < 0.0f)
                    continue;
            }
            else if (packGuard)
            {
                route = botPos.getPathTo(out, bot);
                if (!out.isPathTo(route) || stepOverLedge(out) || wakesPack(wayTo(route)))
                    continue;
            }
            else if (!botPos.canPathTo(out, bot) || stepOverLedge(out))
                continue;
            if (nearUnpulled(out))
                continue;
            // A clean exit over the lead's travel (a wall forces the long way
            // round): no step-out while one fits, but the shortest is kept.
            if (hazardIsMine && mineExitYd > mineRing.radius + 0.5f)
            {
                rememberMineExit(route, out, mineExitYd);
                continue;
            }
            if (doorVetoed(out.getX(), out.getY(), out.getZ()))
                continue;
            // A mine's step-out walks exactly the route that was scored: the
            // dispatcher's own resolver could answer with a cached last route to
            // this landing, and its shortcut, clip and hazard rewrite can bend
            // or cut the route back into the ring.
            bool const moved = hazardIsMine
                ? MoveTo2(out, false, IsReaction(), false, true, nullptr, nullptr, &route)
                : packGuard ? guardedMove(out.getX(), out.getY(), out.getZ(), route)
                : moveToLanding(out);
            if (!moved)
            {
                refusedOverLedge(out.getX(), out.getY(), out.getZ());
                continue;
            }
            lastMove.fleeFailures.BeginAttempt(target ? tbhost::GuidKey(target->GetGUID()) : 0,
                bot->GetMapId(), botPos.GetAngleTo(out),
                target ? sServerFacade.GetDistance2d(bot, target) : 0.0f, nowMs, bot->movespline->GetId());
            if (packGuard)
                NotePackStep("ordinary", hazardCenter, radius, out.getX(), out.getY(), sleepers, sleeperUnits);
            if (outcome)
                *outcome = AoeStepOutcome::Moved;
            return true;
        }
    }
    // A lethal keep-out warrants stepping straight away when no ordinary landing works.
    // Staying in the blast is worse than the risks the heading, combat range
    // and unpulled-hostile checks normally guard against.
    if (!keepoutSource.IsEmpty() && keepoutRow && !keepoutRow->tankExempt)
    {
        float px = 0.0f, py = 0.0f;
        CreatureAuraStepAwayPoint(hazardCenter.getX(), hazardCenter.getY(), botPos.getX(), botPos.getY(),
            keepoutRow->keepoutRadius, angleFromHazard, px, py);
        WorldPosition away(bot->GetMapId(), px, py, botPos.getZ(), 0.0f);
        float awayZ = 0.0f;
        if (SameLevelFloorHeight(bot->GetMap(), away.getX(), away.getY(), botPos.getZ(), awayZ))
        {
            away.setZ(awayZ);
            if (!LandingInsideHazard(creaturePulses, away.getX(), away.getY(), awayZ) &&
                bot->IsWithinLOS(away.getX(), away.getY(), away.getZ() + bot->GetCollisionHeight()) &&
                botPos.canPathTo(away, bot) && !stepOverLedge(away) && !doorVetoed(away.getX(), away.getY(), away.getZ()) &&
                moveToLanding(away))
            {
                if (outcome)
                    *outcome = AoeStepOutcome::Moved;
                return true;
            }
            refusedOverLedge(away.getX(), away.getY(), away.getZ());
        }
    }
    // Every ordered landing stands in fire: widen the search before giving up.
    // Sixteen headings all round the bot at three step lengths, nearest first,
    // then the same pick as before with one rule changed - a landing must clear
    // every damaging circle, not only the one it leaves. No such point: stay
    // where the bot is and let the next tick's sensor try again; stepping into
    // the next fire is worse than standing in this one.
    {
        float headings[kAoeFallbackHeadings] = {};
        AoeFallbackHeadings(headings);
        // One route per mine landing (AoeLanding::route): a mine's escape is dispatched exactly.
        std::vector<std::vector<WorldPosition>> landingRoutes;
        float const contactYd = AoeHazardDistance(hazardCircle, botPos.getX(), botPos.getY(), botPos.getZ());
        bool requireDrag = corpseCloud && dragTargetOut;
        float const steps[3] = { step, kAoeFallbackStepYd, kAoeFallbackWideStepYd };
        float const shortStep = std::clamp(radius - contactYd + 0.5f, 1.0f, kWidestAoeStepYd);
        float const corpseSteps[3] = { shortStep, step, kAoeFallbackWideStepYd };
        auto collect = [&](float stepYd, std::vector<AoeLanding>& landings)
        {
            for (int i = 0; i < kAoeFallbackHeadings; ++i)
            {
                float const heading = corpseCloud ? angleFromHazard + headings[i] : headings[i];
                WorldPosition cand = botPos + WorldPosition(0, stepYd * cos(heading), stepYd * sin(heading), 0.0f);
                float candZ = 0.0f;
                if (!SameLevelFloorHeight(bot->GetMap(), cand.getX(), cand.getY(), botPos.getZ(), candZ))
                    continue;
                cand.setZ(candZ);
                if (requireDrag && !TankLandingDragsTargetOut(
                        AoeHazardDistance(hazardCircle, cand.getX(), cand.getY(), candZ),
                        radius, target->GetCombatReach(), bot->GetCombatReach()))
                    continue;
                if (!bot->IsWithinLOS(cand.getX(), cand.getY(), cand.getZ() + bot->GetCollisionHeight()))
                    continue;
                std::vector<WorldPosition> route;
                float packExitYd = 0.0f;
                if (packGuard)
                {
                    // A landing still in an effect is refused below anyway: no path query for it.
                    if (InsideAoeHazard(hazardCircle, cand.getX(), cand.getY(), cand.getZ()) ||
                        LandingInsideHazard(damagingHazards, cand.getX(), cand.getY(), cand.getZ()))
                        continue;
                    route = botPos.getPathTo(cand, bot);
                    if (!cand.isPathTo(route) || stepOverLedge(cand))
                        continue;
                    std::vector<AoePoint> const way = wayTo(route);
                    if (wakesPack(way) || crossesCloud(way))
                        continue;
                    packExitYd = corpseCloud ? AoeWayLength(way) : AoeExitYd(hazardCircle, way);
                }
                else if (hazardIsMine)
                {
                    route = botPos.getPathTo(cand, bot);
                    if (!cand.isPathTo(route) || routeOverLedge(route))
                        continue;
                    float const exitYd = mineRouteExitYd(route);
                    if (exitYd < 0.0f)
                        continue;
                    if (exitYd > mineRing.radius + 0.5f)
                    {
                        rememberMineExit(route, cand, exitYd);
                        continue;
                    }
                }
                else if (!botPos.canPathTo(cand, bot) || stepOverLedge(cand))
                    continue;
                landings.push_back(AoeLanding{ cand.getX(), cand.getY(), cand.getZ(), landingRoutes.size(), packExitYd,
                    nearUnpulled(cand) });
                if (hazardIsMine || packGuard)
                    landingRoutes.push_back(std::move(route));
            }
        };
        char const* ringBranch = "ring";
        auto dispatch = [&](AoeLanding const& out)
        {
            if (doorVetoed(out.x, out.y, out.z))
                return ai::AoeDispatch::NotLaunched;
            ledgeStepRefused = false;
            dispatchLaunched = true;
            bool const moved = hazardIsMine
                ? MoveTo2(WorldPosition(bot->GetMapId(), out.x, out.y, out.z), false, IsReaction(), false, true,
                    nullptr, nullptr, &landingRoutes[out.route])
                : packGuard ? guardedMove(out.x, out.y, out.z, landingRoutes[out.route])
                : moveToLanding(WorldPosition(bot->GetMapId(), out.x, out.y, out.z), out.skipCreatureGuard);
            if (!moved)
            {
                if (refusedOverLedge(out.x, out.y, out.z))
                    return ai::AoeDispatch::OverLine;
                if (creatureEscape && creatureLaunchVetoed)
                    return ai::AoeDispatch::Postponed;
                return dispatchLaunched && !packGuard ? ai::AoeDispatch::Refused : ai::AoeDispatch::NotLaunched;
            }
            lastMove.fleeFailures.BeginAttempt(target ? tbhost::GuidKey(target->GetGUID()) : 0,
                bot->GetMapId(), botPos.GetAngleTo(WorldPosition(bot->GetMapId(), out.x, out.y, out.z)),
                target ? sServerFacade.GetDistance2d(bot, target) : 0.0f, nowMs, bot->movespline->GetId());
            if (packGuard)
                NotePackStep(ringBranch, hazardCenter, radius, out.x, out.y, sleepers, sleeperUnits);
            return ai::AoeDispatch::Moved;
        };
        auto searchRing = [&]()
        {
            return AoeRingSearch(damagingHazards, hazardCircle, corpseCloud ? corpseSteps : steps,
                ledgeLeftOut, collect, dispatch);
        };
        bool found = !anchorFailed && searchRing();
        if (!found && requireDrag)
        {
            requireDrag = false;
            found = searchRing();
        }
        if (found)
        {
            if (outcome)
                *outcome = AoeStepOutcome::Moved;
            return true;
        }
        // No landing and no way is free. Never a pack woken, and no spot still inside an effect: a party member who stands
        // clear, the same ways without the margin, the bot's own steps back; else it stays and goes on casting.
        if (packGuard)
        {
            // A spot walked to as it is, when it is clear of every effect and the way there wakes nobody. No sight test: the
            // way may bend round a corner.
            auto walkTo = [&](float x, float y, float z)
            {
                if (InsideAoeHazard(hazardCircle, x, y, z) || LandingInsideHazard(damagingHazards, x, y, z))
                    return false;
                if (doorVetoed(x, y, z))
                    return false;
                WorldPosition const to(bot->GetMapId(), x, y, z);
                std::vector<WorldPosition> const route = botPos.getPathTo(to, bot);
                return to.isPathTo(route) && !stepOverLedge(to) && !wakesPack(wayTo(route)) && guardedMove(x, y, z, route);
            };
            auto toMember = [&]()
            {
                std::vector<AoeMember> members;
                if (Group* group = bot->GetGroup())
                    for (Player* member : LiveGroupMembers(group))
                        if (member && member != bot && sServerFacade.IsAlive(member) && member->GetMapId() == bot->GetMapId() &&
                            member->GetInstanceId() == bot->GetInstanceId())
                            members.push_back({ { member->GetPositionX(), member->GetPositionY(), member->GetPositionZ() },
                                ai->IsTank(member) });
                auto clearOfEffects = [&](AoePoint const& p)
                {
                    return !InsideAoeHazard(hazardCircle, p.x, p.y, p.z) && !LandingInsideHazard(damagingHazards, p.x, p.y, p.z);
                };
                std::vector<AoeHazardCircle> thereTraps, thereClouds; // round the member: he may be past the bot's own scan
                auto clearThere = [&](AoePoint const& p)
                {
                    return clearOfEffects(p) && !LandingInsideHazard(thereTraps, p.x, p.y, p.z) &&
                        !LandingInsideHazard(thereClouds, p.x, p.y, p.z);
                };
                AoePoint stop;
                // The member stands clear and the whole way to him wakes nobody; the walk ends where the effects end.
                int const at = AoePickMember(members, AoePoint{ botPos.getX(), botPos.getY(), botPos.getZ() },
                    [&](AoeMember const& m)
                {
                    CollectDamagingTrapHazardsAt(ai, bot, m.pos.x, m.pos.y, m.pos.z, thereTraps);
                    CollectDamagingDynObjHazardsAt(ai, bot, m.pos.x, m.pos.y, m.pos.z, thereClouds);
                    if (!clearThere(m.pos))
                        return false;
                    WorldPosition const to(bot->GetMapId(), m.pos.x, m.pos.y, m.pos.z);
                    std::vector<WorldPosition> const route = botPos.getPathTo(to, bot);
                    if (!to.isPathTo(route) || stepOverLedge(to))
                        return false;
                    std::vector<AoePoint> const way = wayTo(route);
                    if (wakesPack(way) || !AoeFirstClearOnWay(way, clearThere, stop))
                        return false;
                    // The stop lies on a straight piece of the way, under the floor where that crosses a ramp's top.
                    auto stopFloor = [&](float probeZ, float& z)
                    {
                        z = GetHeightCompat(bot->GetMap(), stop.x, stop.y, probeZ);
                        return z > INVALID_HEIGHT;
                    };
                    // Only water the bot swims in keeps the stop's height: ankle-deep water on a ramp still takes its floor.
                    auto stopSwims = [&]
                    {
                        Map* const map = bot->GetMap();
                        if (!map)
                            return false;
                        LiquidData liquid{};
                        ZLiquidStatus const status = map->GetLiquidStatus(bot->GetPhaseShift(), stop.x, stop.y, stop.z + 2.0f, {}, &liquid);
                        return ai::FightTetherSwimEnd(status != LIQUID_MAP_NO_WATER, stop.z, liquid.level, liquid.depth_level);
                    };
                    if (!ai::FightTetherFloorNear(stop.z, ai::kWalkFloorLineBandYd, stopSwims(), stopFloor, stop.z))
                        return false;
                    if (doorVetoed(stop.x, stop.y, stop.z))
                        return false;
                    WorldPosition const part(bot->GetMapId(), stop.x, stop.y, stop.z);
                    return guardedMove(stop.x, stop.y, stop.z, botPos.getPathTo(part, bot));
                });
                if (at >= 0)
                    NotePackStep("member", hazardCenter, radius, stop.x, stop.y, sleepers, sleeperUnits);
                return at >= 0;
            };
            auto noMargin = [&]()
            {
                packMarginYd = 0.0f;
                ringBranch = "no-margin";
                bool const moved = searchRing();
                packMarginYd = anchorFailed ? 0.0f : kAoePackMarginYd;
                return moved;
            };
            auto alongTrail = [&]()
            {
                std::vector<FollowTrailPoint> const& trail = ai->GetOwnTrail();
                int const back = AoeTrailBack(trail, AoePoint{ botPos.getX(), botPos.getY(), botPos.getZ() },
                    anchorFailed ? &trailWalks : nullptr,
                    [&](FollowTrailPoint const& point)
                    {
                        return !InsideAoeHazard(hazardCircle, point.x, point.y, point.z) &&
                            !LandingInsideHazard(damagingHazards, point.x, point.y, point.z);
                    },
                    [&](std::size_t k) { return readTrail(k, trail[k].x, trail[k].y, trail[k].z); },
                    [&](FollowTrailPoint const& point) { return walkTo(point.x, point.y, point.z); });
                if (back >= 0)
                    NotePackStep("trail", hazardCenter, radius, trail[back].x, trail[back].y, sleepers, sleeperUnits);
                return back >= 0;
            };
            if (AoeLastResortRun(bot->IsInCombat(), toMember, noMargin, alongTrail) != AoeLastResort::Stays)
            {
                if (outcome)
                    *outcome = AoeStepOutcome::Moved;
                return true;
            }
            std::uint32_t const stayedMs = WorldTimer::getMSTime();
            packNoWayMs = stayedMs ? stayedMs : 1;
            NotePackStep("stays", hazardCenter, radius, botPos.getX(), botPos.getY(), sleepers, sleeperUnits);
        }
    }
    // No landing out of a mine fits the lead's travel (a wall forces the long
    // way round): the shortest clean exit still beats standing in a mine that
    // is already armed.
    if (!bestMineRoute.empty() && !doorVetoed(bestMineOut.getX(), bestMineOut.getY(), bestMineOut.getZ()) &&
        MoveTo2(bestMineOut, false, IsReaction(), false, true, nullptr, nullptr, &bestMineRoute))
    {
        lastMove.fleeFailures.BeginAttempt(target ? tbhost::GuidKey(target->GetGUID()) : 0,
            bot->GetMapId(), botPos.GetAngleTo(bestMineOut),
            target ? sServerFacade.GetDistance2d(bot, target) : 0.0f, nowMs, bot->movespline->GetId());
        if (outcome)
            *outcome = AoeStepOutcome::LastResort;
        return true;
    }
    if (!bestMineRoute.empty())
        refusedOverLedge(bestMineOut.getX(), bestMineOut.getY(), bestMineOut.getZ());
    // #1265 TortoiseBots.Run.HazardWalkOutFirm: nothing on this side of the row's line (Scholomance 2026-12-24: three stayed in the
    // cloud and died): the nearest free spot over it. Under AvoidAoeKeepLanding the walk there is kept like any step.
    if (ledgeLeftOut && !hazardIsMine && TortoiseBots::DungeonRun::Tuning().hazardWalkOutFirm)
    {
        std::vector<AoeLineExit> spots;
        if (!packGuard)
            readSleepers(); // the pack guard's own read, whatever its key: nobody is woken over the line
        for (float const outYd : { 2.0f, 5.0f })
            for (int k = 0; k < 16; ++k)
            {
                float const heading = static_cast<float>(k) * static_cast<float>(M_PI) / 8.0f;
                float const x = hazardCenter.getX() + (radius + outYd) * std::cos(heading);
                float const y = hazardCenter.getY() + (radius + outYd) * std::sin(heading);
                float z = 0.0f;
                if (!SameLevelFloorHeight(bot->GetMap(), x, y, botPos.getZ(), z) ||
                    InsideAoeHazard(hazardCircle, x, y, z) || LandingInsideHazard(damagingHazards, x, y, z))
                    continue;
                WorldPosition const to(bot->GetMapId(), x, y, z);
                std::vector<WorldPosition> const route = botPos.getPathTo(to, bot);
                if (!to.isPathTo(route))
                    continue;
                std::vector<AoePoint> const way = wayTo(route);
                if (wakesPack(way) || crossesCloud(way) || doorVetoed(x, y, z))
                    continue;
                AoeLineExit spot{ x, y, z, 0.0f, true };
                for (std::size_t n = 1; n < route.size(); ++n)
                    spot.walkYd += route[n - 1].distance(route[n]);
                spots.push_back(spot);
            }
        int pick = AoeLineExitPick(spots, botPos.getZ());
        // One cast for another member in need finishes first; any other cast would block the walk and is stopped.
        bool const healing = pick >= 0 && HealsOtherInNeed(ai, bot);
        if (healing && (!ledgeHealMs || nowMs - ledgeHealMs > 10000))
            ledgeHealMs = nowMs ? nowMs : 1u;
        while (pick >= 0 && isPossible() && !(healing && nowMs - ledgeHealMs < 3000))
        {
            AoeLineExit& out = spots[static_cast<std::size_t>(pick)];
            if (corpseCloud)
            {
                WorldPosition const to(bot->GetMapId(), out.x, out.y, out.z);
                bool const walk = bot->HasUnitMovementFlag(MOVEMENTFLAG_WALKING);
                int32 launchMs = 0;
                uint32 const before = bot->movespline->GetId();
                if (!LaunchLandWalk(bot, to, walk, nullptr, getName().c_str(), &launchMs, &exitAllowed,
                        false, nullptr, nullptr, false, LedgeHoldGate::None, false) || launchMs <= 0 ||
                    bot->movespline->GetId() == before)
                {
                    out.free = false;
                    pick = AoeLineExitPick(spots, botPos.getZ());
                    continue;
                }
            }
            bot->InterruptNonMeleeSpells(false);
            if (bot->IsSitState())
                bot->SetStandState(UNIT_STAND_STATE_STAND);
            if (!corpseCloud && !ai::RunDoorPoint(ai, bot, 0, out.x, out.y, out.z, true, getName().c_str()))
                return false;
            // The ledge net (LedgeHoldNet) would stop this walk on the next tick. The exemption is this spline's only and ends
            // with the reaction: arrived, or clear of every cloud (ReactionEndsEarly).
            ai::StandLeashRouteExempt(bot);
            ledgeStepExempt = true;
            sLog.outBasic("[BOT] ledge-step %s leaves the ground effect over the ledge line to (%.1f %.1f %.1f)",
                bot->GetName().c_str(), out.x, out.y, out.z);
            if (outcome)
                *outcome = AoeStepOutcome::LastResort;
            return true;
        }
    }
    if (ledgeLeftOut && outcome)
        *outcome = AoeStepOutcome::LedgeHeld;
    return false;
}

bool FleeWithPetAction::Execute(Event& event)
{
    Pet* pet = bot->GetPet();
    if (pet)
    {
        UnitAI* creatureAI = ((Creature*)pet)->AI();
        if (creatureAI)
        {
            pet->SetReactState(REACT_PASSIVE);
            pet->AttackStop();
        }
    }

    return Flee(AI_VALUE(Unit*, "current target"), event.IsPlayerOrder());
}

bool RunAwayAction::Execute(Event& event)
{
    return Flee(AI_VALUE(Unit*, "master target"), event.IsPlayerOrder());
}

bool RunAwayAction::isUseful()
{
    return MovementAction::isUseful() && !ai->HasStrategy("hold position", BotState::BOT_STATE_COMBAT);
}

bool MoveToLootAction::StuckOnApproach(ObjectGuid guid, float dist3d)
{
    return ai::LootApproachStuck(approachWatchdog, tbhost::GuidKey(guid), dist3d, time(0));
}

bool MoveToLootAction::Execute(Event& event)
{
    if (ai::UnderwaterClimbHolds(ai, bot))
        return false;
    // #1265: no looting inside a creature's ground cloud (it walked a priest back into one, Scholomance 2026-12-24).
    if (StandsInGroundCloud(ai, bot))
        return false;
    LootObject loot = AI_VALUE(LootObject, "loot target");
    if (!loot.IsLootPossible(bot))
    {
        sLog.outDebug("[BOT LOOT] %s: MoveToLoot abort guid=%llu (IsLootPossible=false)",
            (bot->GetName().c_str()), (unsigned long long)tbhost::GuidKey(loot.guid));
        if (ai->HasStrategy("debug loot", BotState::BOT_STATE_NON_COMBAT))
        {
            WorldObject* wo = loot.GetWorldObject(bot);

            if (!wo)
            {
                ai->TellPlayerNoFacing(GetMaster(), "Can not move to loot " + loot.guid.ToString() +  " because it no longer exists.");
            }
            else
            {
                ai->TellPlayerNoFacing(GetMaster(), "Can not move to loot " + ChatHelper::formatWorldobject(wo) + " because it is not possible to loot.");
            }
        }

        return false;
    }

    WorldObject *wo = loot.GetWorldObject(bot);
    if (!wo)
        return false;

    float const dist3d = bot->GetDistance(wo);
    float const absDz = std::fabs(wo->GetPositionZ() - bot->GetPositionZ());
    if (ai::LootTargetOutOfReach(dist3d, absDz, sPlayerbotAIConfig.lootDistance, loot.playerOrder))
    {
        sLog.outDebug("[BOT LOOT] %s: dropping out-of-reach loot guid=%llu (dist3d=%.1f dz=%.1f max=%.1f)",
            (bot->GetName().c_str()), (unsigned long long)tbhost::GuidKey(loot.guid), dist3d, absDz, sPlayerbotAIConfig.lootDistance);
        if (LootObjectStack* lootStack = AI_VALUE(LootObjectStack*, "available loot"))
            lootStack->Remove(loot.guid);
        context->GetValue<LootObject>("loot target")->Set(LootObject());
        return false;
    }

    // A bot's own walk to loot in a dungeon or raid is judged like the crowd sidestep: the idle enemies the walk would wake
    // (the leash's read, once per question) against the real route to the loot (GetPathTo). Refused: no walk; an own-walk
    // corpse is abandoned on the same stack and failure memory as an unreachable corpse, while a won-roll fetch stays
    // queued and is held 20 s (tried again while the corpse is there), and the target is cleared so the next corpse is
    // picked at once and nothing waits for him. A real player or commander loot order (a peek at the stack's order mark,
    // never the entry's provenance flag), the run's own loot rows and the open world keep the old walk. A walk already
    // under way is asked again at most once a second (the guarded sleep is capped at kLootWalkWakeRecheckMs and the
    // running spline is not relaunched): a pack that wandered into the way stops the bot's own spline and drops the
    // loot. No line in chat.
    LootObjectStack* lootStack = AI_VALUE(LootObjectStack*, "available loot");
    uint32 orderedItem = 0;
    bool const orderedLoot = (lootStack && lootStack->HasPlayerOrder(loot.guid)) ||
        TortoiseBots::RemoteCommander::LootOrders().Watching(tbhost::GuidKey(bot->GetGUID()),
            tbhost::GuidKey(loot.guid), orderedItem);
    if (ai->IsWaitingForOwner() && !orderedLoot)
        return false;
    bool const wakeGuard = ai::LootWalkWakeGuardApplies(
        bot->GetMap() && (bot->GetMap()->IsDungeon() || bot->GetMap()->IsRaid()), orderedLoot);
    if (wakeGuard)
    {
        uint32 const nowMs = WorldTimer::getMSTime();
        bool const sameLoot = wakeLootGuid == loot.guid;
        if (ai::LootWalkWakeQuestionDue(sameLoot, wakeAsked, wakeAskMs, nowMs))
        {
            std::vector<ai::StandPullIdlePack> idlePacks;
            ai::CollisionIdlePacksRead(ai, bot, idlePacks);
            bool refused = false;
            if (!idlePacks.empty())
            {
                WorldPosition const from(bot);
                WorldPosition const to(wo);
                std::vector<WorldPosition> const path = from.GetPathTo(to, bot);
                std::vector<ai::StandPullWalkPoint> route;
                route.reserve(path.size() + 2);
                route.push_back(ai::StandPullWalkPoint{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()});
                for (WorldPosition const& point : path)
                    route.push_back(ai::StandPullWalkPoint{point.getX(), point.getY(), point.getZ()});
                route.push_back(ai::StandPullWalkPoint{to.getX(), to.getY(), to.getZ()});
                refused = ai::MoveOutCollisionRouteRefused(route, idlePacks.data(), idlePacks.size());
            }
            wakeLootGuid = loot.guid;
            wakeAskMs = nowMs;
            wakeAsked = true;
            if (refused)
            {
                bool const splineRunning = bot->movespline && bot->movespline->Initialized() && !bot->movespline->Finalized();
                if (ai::LootWalkOwnSpline(sameLoot, wakeWalkLaunched, wakeSplineId, splineRunning,
                        splineRunning ? bot->movespline->GetId() : 0))
                    ai->StopMoving();
                bool const wonFetch = lootStack && lootStack->HasWonLootFetch(loot.guid);
                if (lootStack)
                {
                    if (wonFetch)
                        lootStack->HoldWonLootFetch(loot.guid);
                    else
                        lootStack->Abandon(loot.guid);
                }
                context->GetValue<LootObject>("loot target")->Set(LootObject());
                wakeLootGuid = ObjectGuid();
                wakeAskMs = 0;
                wakeAsked = false;
                wakeWalkLaunched = false;
                wakeSplineId = 0;
                sLog.outDebug("[BOT LOOT] %s: dropping loot guid=%llu whose walk wakes an idle pack",
                    (bot->GetName().c_str()), (unsigned long long)tbhost::GuidKey(loot.guid));
                TortoiseBots::RunTraceService::Instance().NoteReactionStep(ai, getName(),
                    std::string("loot-wake drop guid=") + std::to_string(tbhost::GuidKey(loot.guid)) +
                    (wonFetch ? " won-fetch hold" : " own-walk abandon"));
                return false;
            }
        }
    }
    else
    {
        wakeLootGuid = ObjectGuid();
        wakeAskMs = 0;
        wakeAsked = false;
        wakeWalkLaunched = false;
        wakeSplineId = 0;
    }

    if (ai->HasStrategy("debug move", BotState::BOT_STATE_NON_COMBAT) || ai->HasStrategy("debug loot", BotState::BOT_STATE_NON_COMBAT))
    {
        std::ostringstream out;
        out << "Moving to loot " << ChatHelper::formatWorldobject(wo);
        ai->TellPlayerNoFacing(GetMaster(), out);
    }

    bool los = sServerFacade.IsWithinLOSInMap(bot, wo);
    float dist = sServerFacade.GetDistance2d(bot, wo);
    bool const sameFloorLos = los && absDz <= INTERACTION_DISTANCE;
    bool const splineRunning = bot->movespline && bot->movespline->Initialized() && !bot->movespline->Finalized();
    bool const ownWalkUnderWay = wakeGuard && splineRunning &&
        ai::LootWalkOwnSpline(wakeLootGuid == loot.guid, wakeWalkLaunched, wakeSplineId, splineRunning,
            bot->movespline->GetId());
    if (!ownWalkUnderWay && ai::OwnStepShutDoorPathVetoed(ai, bot, wo->GetPositionX(), wo->GetPositionY(),
            wo->GetPositionZ(), "loot walk"))
        return false;
    bool moved = true;
    if (!ownWalkUnderWay)
    {
        moved = sameFloorLos ? MoveNear(wo, sPlayerbotAIConfig.contactDistance) : MoveTo(WorldPosition(wo));
        if (wakeGuard)
        {
            wakeWalkLaunched = wakeLootGuid == loot.guid && moved;
            wakeSplineId = wakeWalkLaunched && bot->movespline && bot->movespline->Initialized() &&
                !bot->movespline->Finalized() ? bot->movespline->GetId() : 0;
        }
    }
    // MEDIUM 2: a guarded own loot walk sleeps at most 1 s at a time (WaitForReach otherwise sleeps the whole spline,
    // up to maxWaitForMove), so a patrol that enters the way is seen; the re-run keeps the running spline above.
    if (wakeGuard && wakeWalkLaunched)
        SetDuration(ai::LootWalkWakeSleepMs(GetDuration()));

    // Bounded give-up: a corpse or object the bot cannot path to must not pin the loot
    // chain (and with it the next pull) indefinitely. Count failed approaches
    // per target -- a move that failed to launch and a move that launched without
    // closing 3D distance (see StuckOnApproach); once one is abandoned, drop it
    // and clear the target so "loot" selects the next corpse. The memory lives
    // in the loot stack and ages out, so a target that becomes reachable later
    // is retried.
    if (!moved || StuckOnApproach(loot.guid, dist3d))
    {
        if (lootStack)
        {
            lootStack->NoteApproachFailure(loot.guid);
            if (lootStack->IsAbandoned(loot.guid))
            {
                sLog.outDebug("[BOT LOOT] %s: giving up on unreachable guid=%llu after repeated failed approaches",
                    (bot->GetName().c_str()), (unsigned long long)tbhost::GuidKey(loot.guid));
                lootStack->Remove(loot.guid);
                context->GetValue<LootObject>("loot target")->Set(LootObject());
            }
        }
    }

    sLog.outDebug("[BOT LOOT] %s: MoveToLoot guid=%llu dist=%.1f dz=%.1f los=%d via=%s result=%d",
        (bot->GetName().c_str()), (unsigned long long)tbhost::GuidKey(loot.guid), dist, absDz, los ? 1 : 0, sameFloorLos ? "MoveNear" : "MoveTo", moved ? 1 : 0);
    return moved;
}

bool MoveOutOfEnemyContactAction::Execute(Event& event)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;
    if (ai::OwnStepShutDoorPathVetoed(ai, bot, target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(),
            "move out of enemy contact"))
        return false;

    return MoveTo(target, sPlayerbotAIConfig.contactDistance, "step_out");
}

bool MoveOutOfEnemyContactAction::isUseful()
{
    return MovementAction::isUseful() && AI_VALUE2(bool, "inside target", "current target");
}

bool SetFacingTargetAction::Execute(Event& event)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;

    if (bot->IsInFlight())
        return true;
    if (bot->IsNonMeleeSpellCast(false) ||
        bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL) != nullptr ||
        !bot->IsStopped() ||
        (bot->movespline && !bot->movespline->Finalized()))
        return false;

    sServerFacade.SetFacingTo(bot, target, true);
    //SetDuration(sPlayerbotAIConfig.globalCoolDown);
    return true;
}

bool SetFacingTargetAction::isUseful()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;
    bool const autoAttacking = bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING) && bot->GetVictim() == target;
    bool const casting = bot->IsNonMeleeSpellCast(false) ||
        bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL) != nullptr;
    bool const turnInProgress = bot->movespline && !bot->movespline->Finalized();
    return melee_facing::NeedsTurn(sServerFacade.IsAlive(target),
        bot->IsWithinMeleeRange(target), AI_VALUE2(bool, "facing", "current target"), autoAttacking,
        casting, bot->IsStopped(), turnInProgress);
}

bool SetFacingTargetAction::isPossible()
{
    if (sServerFacade.IsFrozen(bot) || bot->IsPolymorphed() ||
        (sServerFacade.UnitIsDead(bot) && !bot->HasPlayerFlag(PLAYER_FLAGS_GHOST)) ||
        bot->IsBeingTeleported() ||
        bot->HasAuraType(SPELL_AURA_MOD_CONFUSE) || sServerFacade.IsCharmed(bot) ||
        bot->HasAuraType(SPELL_AURA_MOD_STUN) || bot->IsInFlight() ||
        bot->HasUnitState(UNIT_STAT_CAN_NOT_REACT_OR_LOST_CONTROL))
        return false;

    return true;
}

bool SetBehindTargetAction::Execute(Event& event)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;
    bool const idleSteps = !event.IsPlayerOrder() && (ai::ClearOfIdleStepsOn(bot) ||
        (TortoiseBots::aoe::PlayerLedDungeon(bot) && !IsBossUnit(target) && !ai::StandPullPlayerOrdered(ai, target)));
    uint32 const nowMs = WorldTimer::getMSTime();
    if (idleSteps && !ai::MoveOutCollisionSearchDue(wakeRetrySet, wakeRetryMs, nowMs))
        return false;
    std::vector<ai::StandPullIdlePack> idlePacks;
    if (idleSteps)
        ai::CollisionIdlePacksRead(ai, bot, idlePacks);
    auto refuseWake = [&]()
    {
        wakeRetrySet = true;
        wakeRetryMs = nowMs;
        ai::IdleStepRefusedLog(bot, "set behind");
        return false;
    };

    float angle = GetFollowAngle() / 3 + target->GetOrientation() + M_PI / 2.0f;

    float distance = bot->GetMeleeRange(target) * 0.8f;
    float x = target->GetPositionX() + cos(target->GetOrientation()) * -1.0f * distance,
        y = target->GetPositionY() + sin(target->GetOrientation()) * -1.0f * distance,
        z = target->GetPositionZ();
    bool onFloor = SameLevelFloorHeight(target->GetMap(), x, y, target->GetPositionZ(), z);

    // prevent going into terrain
    float ox, oy, oz;
    target->GetPosition(ox, oy, oz);
    if (onFloor)
        LineHitPosition(target->GetMap(), ox, oy, oz + bot->GetCollisionHeight(), x, y, z, -0.5f);

    const bool isLos = onFloor && target->IsWithinLOS(x, y, z + bot->GetCollisionHeight(), LINEOFSIGHT_ALL_CHECKS);
    // Creature aura keep-out: never end behind a mob inside a listed
    // creature's ring (the hazard check only bends the path there).
    bool moved = false;
    if (onFloor && !EndPointInCreatureAuraKeepout(x, y, z))
    {
        if (idleSteps && ai::WalkWakesIdlePack(bot, WorldPosition(bot), WorldPosition(bot->GetMapId(), x, y, z), idlePacks))
            return refuseWake();
        if (ai::OwnStepShutDoorPathVetoed(ai, bot, x, y, z, "set behind"))
            return false;
        moved = MoveTo(bot->GetMapId(), x, y, z);
    }
    if (!moved && !isLos)
    {
        distance = sPlayerbotAIConfig.contactDistance;
        x = target->GetPositionX() + cos(angle) * distance;
        y = target->GetPositionY() + sin(angle) * distance;
        z = target->GetPositionZ();
        if (SameLevelFloorHeight(target->GetMap(), x, y, target->GetPositionZ(), z))
        {
            if (EndPointInCreatureAuraKeepout(x, y, z))
                return false;
            if (idleSteps && ai::WalkWakesIdlePack(bot, WorldPosition(bot), WorldPosition(bot->GetMapId(), x, y, z), idlePacks))
                return refuseWake();
            if (ai::OwnStepShutDoorPathVetoed(ai, bot, x, y, z, "set behind"))
                return false;
            moved = MoveTo(bot->GetMapId(), x, y, z);
        }
    }

    return moved;
}

bool SetBehindTargetAction::isUseful()
{
    if(!MovementAction::isUseful())
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || OpeningHoldFor(ai, bot, target, playerOrder))
        return false;

    // Mirror isPossible/Execute (donor): while the mob attacks the bot or is
    // moving, set-behind cannot act, so do not count the streak either.
    if ((target->GetVictim() && target->GetVictim()->GetGUID() == bot->GetGUID()) || target->isMoving())
        return false;

    // Issue #911: position only once in melee reach (donor shape); closing in
    // is "reach melee"'s job, which this ACTION_HIGH row used to starve.
    const bool inMeleeReach = bot->IsWithinMeleeRange(target);
    const bool alreadyBehind = !target->HasInArc(float(M_PI), bot);
    if (!inMeleeReach || alreadyBehind)
        return false;

    // Bounded per-target streak: a blocked behind spot falls back to
    // attacking from the front instead of re-issuing the move forever.
    const uint32 nowMs = WorldTimer::getMSTime();
    SetBehindStreakPoll(streak, tbhost::GuidKey(target->GetGUID()), nowMs);
    return SetBehindUseful(inMeleeReach, alreadyBehind, SetBehindStreakExpired(streak, nowMs));
}

bool SetBehindTargetAction::isPossible()
{
    if(MovementAction::isPossible())
    {
        // Check if the target is targeting the bot
        Unit* target = AI_VALUE(Unit*, "current target");
        if (target)
        {
            // If the target is a player
            Player* playerTarget = dynamic_cast<Player*>(target);
            if(playerTarget)
            {
                return bot->GetGUID() != playerTarget->GetTarget();
            }
            // If the target is a NPC
            else
            {
                return !(target->GetVictim() && (target->GetVictim()->GetGUID() == bot->GetGUID()));
            }
        }
    }

    return false;
}

bool RearFlankAction::isUseful()
{
    if (!MovementAction::isUseful())
        return false;
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsCreature() || !sServerFacade.IsAlive(target) || OpeningHoldFor(ai, bot, target, playerOrder))
        return false;
    // Front-arc-only (mirrors the trigger): the tail clause would re-fire
    // at set-behind's exact-rear destination and ping-pong every tick.
    // (1.12 HasInArc takes the target first, arc second.)
    return target->HasInArc(2.0f * (float)M_PI / 2.0f, bot);
}

bool RearFlankAction::isPossible()
{
    if (!MovementAction::isPossible() || !ai->CanMove())
        return false;
    // Tank guard (mirrors SetBehindTargetAction::isPossible): an aggro flip
    // between trigger poll and Execute must not walk a tank off its mob.
    Unit* target = AI_VALUE(Unit*, "current target");
    return !target || !(target->GetVictim() && target->GetVictim()->GetGUID() == bot->GetGUID());
}

bool RearFlankAction::Execute(Event& event)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !sServerFacade.IsAlive(target))
        return false;
    bool const idleSteps = !event.IsPlayerOrder() && (ai::ClearOfIdleStepsOn(bot) ||
        (TortoiseBots::aoe::PlayerLedDungeon(bot) && !IsBossUnit(target) && !ai::StandPullPlayerOrdered(ai, target)));
    uint32 const nowMs = WorldTimer::getMSTime();
    if (idleSteps && !ai::MoveOutCollisionSearchDue(wakeRetrySet, wakeRetryMs, nowMs))
        return false;
    std::vector<ai::StandPullIdlePack> idlePacks;
    if (idleSteps)
        ai::CollisionIdlePacksRead(ai, bot, idlePacks);
    // Donor shape: nearest of +-frand(90, 120)-degree polar offsets at
    // meleeRange x 0.5. The sidestep lands on a flank, never through the
    // frontal cone to the exact rear point.
    float facing = target->GetOrientation();
    float flankAngle = frand((float)M_PI / 2.0f, 2.0f * (float)M_PI / 3.0f);
    float baseDist = bot->GetMeleeRange(target) * 0.5f;
    float leftX = target->GetPositionX() + cosf(facing + flankAngle) * baseDist;
    float leftY = target->GetPositionY() + sinf(facing + flankAngle) * baseDist;
    float rightX = target->GetPositionX() + cosf(facing - flankAngle) * baseDist;
    float rightY = target->GetPositionY() + sinf(facing - flankAngle) * baseDist;
    float dxl = leftX - bot->GetPositionX(), dyl = leftY - bot->GetPositionY();
    float dxr = rightX - bot->GetPositionX(), dyr = rightY - bot->GetPositionY();
    bool leftFirst = (dxl * dxl + dyl * dyl) < (dxr * dxr + dyr * dyr);
    // Resolve each flank to where the bot would really stand (ground height,
    // then pulled in by the line of sight from the mob) before the keep-out
    // check, so its 5 yd height filter judges the destination's floor, not
    // the mob's.
    float ox, oy, oz;
    target->GetPosition(ox, oy, oz);
    auto resolve = [&](float& x, float& y, float& z)
    {
        if (!SameLevelFloorHeight(target->GetMap(), x, y, oz, z))
            return false;
        LineHitPosition(target->GetMap(), ox, oy, oz + bot->GetCollisionHeight(), x, y, z, -0.5f);
        return ai::FloorHeightOnSameLevel(oz, z);
    };
    float leftZ = 0.0f, rightZ = 0.0f;
    bool const leftOk = resolve(leftX, leftY, leftZ);
    bool const rightOk = resolve(rightX, rightY, rightZ);
    // Creature aura keep-out: a flank inside a listed creature's ring is
    // refused; take the other flank, or stay put when both are ringed.
    bool const leftWakes = idleSteps && leftOk &&
        ai::WalkWakesIdlePack(bot, WorldPosition(bot), WorldPosition(bot->GetMapId(), leftX, leftY, leftZ), idlePacks);
    bool const rightWakes = idleSteps && rightOk &&
        ai::WalkWakesIdlePack(bot, WorldPosition(bot), WorldPosition(bot->GetMapId(), rightX, rightY, rightZ), idlePacks);
    bool const leftBad = !leftOk || EndPointInCreatureAuraKeepout(leftX, leftY, leftZ) || leftWakes;
    bool const rightBad = !rightOk || EndPointInCreatureAuraKeepout(rightX, rightY, rightZ) || rightWakes;
    if (leftBad && rightBad)
    {
        if (leftWakes || rightWakes)
        {
            wakeRetrySet = true;
            wakeRetryMs = nowMs;
            ai::IdleStepRefusedLog(bot, "rear flank");
        }
        return false;
    }
    if (leftBad || rightBad)
        leftFirst = !leftBad;
    float const destX = leftFirst ? leftX : rightX;
    float const destY = leftFirst ? leftY : rightY;
    float const destZ = leftFirst ? leftZ : rightZ;
    if (!target->IsWithinLOS(destX, destY, destZ + bot->GetCollisionHeight(), LINEOFSIGHT_ALL_CHECKS))
        return false;
    if (ai::OwnStepShutDoorPathVetoed(ai, bot, destX, destY, destZ, "rear flank"))
        return false;
    return MoveTo(bot->GetMapId(), destX, destY, destZ);
}

namespace
{
struct TankFacingSnapshot
{
    tankface::Facts facts;
    std::array<Unit*, tankface::kMaxHeld> units{};
};

bool ReadTankFacing(PlayerbotAI* ai, TankFacingSnapshot& snapshot)
{
    Player* bot = ai->GetBot();
    if (!sPlayerbotAIConfig.tankFaceAway || ai->RunHoldActive() ||
        !ai->IsTank(bot) || !ai->HasStrategy("tank face", BotState::BOT_STATE_COMBAT) ||
        ai->HasStrategy("stay", BotState::BOT_STATE_COMBAT) ||
        ai->HasStrategy("wait for attack", BotState::BOT_STATE_COMBAT))
        return false;
    Unit* target = ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsCreature() || !sServerFacade.IsAlive(target) ||
        target->GetMap() != bot->GetMap() || target->GetVictim() != bot ||
        !bot->IsWithinMeleeRange(target) || target->isMoving() || !bot->GetGroup())
        return false;
    snapshot.facts.tank = {bot->GetPositionX(), bot->GetPositionY()};
    auto add = [&](Unit* unit)
    {
        unsigned i = snapshot.facts.count++;
        snapshot.units[i] = unit;
        snapshot.facts.held[i] = {{unit->GetPositionX(), unit->GetPositionY()}, bot->GetMeleeRange(unit)};
    };
    add(target);
    // Read the tank's existing attacker set, never a world scan. Distant adds
    // cannot constrain this melee sidestep; a crowd beyond the cap holds still.
    if (bot->getAttackers().size() > 64)
        return false;
    for (Unit* unit : bot->getAttackers())
    {
        if (!unit || unit == target || !unit->IsCreature() || !sServerFacade.IsAlive(unit) ||
            unit->GetMap() != bot->GetMap() || unit->GetVictim() != bot ||
            bot->GetDistance(unit) > 15.0f || std::fabs(unit->GetPositionZ()-bot->GetPositionZ()) > 5.0f)
            continue;
        if (unit->isMoving() || snapshot.facts.count == tankface::kMaxHeld)
            return false;
        add(unit);
    }
    unsigned members = 0;
    for (Player* member : LiveGroupMembers(bot->GetGroup()))
    {
        if (!member || member == bot || !sServerFacade.IsAlive(member) ||
            member->GetMap() != bot->GetMap() || bot->GetDistance(member) > 50.0f ||
            std::fabs(member->GetPositionZ()-bot->GetPositionZ()) > 5.0f)
            continue;
        snapshot.facts.party.x += member->GetPositionX();
        snapshot.facts.party.y += member->GetPositionY();
        ++members;
    }
    if (!members)
        return false;
    snapshot.facts.party.x /= members;
    snapshot.facts.party.y /= members;
    return tankface::Needed(snapshot.facts);
}
}

bool ai::TankFaceAwayNeeded(PlayerbotAI* ai)
{
    TankFacingSnapshot snapshot;
    return ReadTankFacing(ai, snapshot);
}

bool TankFaceAwayAction::Execute(Event& event)
{
    (void)event;
    bool const idleSteps = ai::ClearOfIdleStepsOn(bot);
    std::uint32_t const now = WorldTimer::getMSTime();
    if (!tankface::Ready(facingMemory, now))
        return false;
    TankFacingSnapshot snapshot;
    if (!ReadTankFacing(ai, snapshot))
        return false;
    std::array<tankface::Choice, 3> choices;
    if (!tankface::Candidates(snapshot.facts, facingMemory, now, choices))
        return false;
    std::vector<ai::StandPullIdlePack> idlePacks;
    if (idleSteps)
        ai::CollisionIdlePacksRead(ai, bot, idlePacks);
    bool refused = false;
    for (tankface::Choice const& choice : choices)
    {
        float x = choice.point.x, y = choice.point.y, z = bot->GetPositionZ();
        if (!SameLevelFloorHeight(bot->GetMap(), x, y, bot->GetPositionZ(), z))
            continue;
        LineHitPosition(bot->GetMap(), bot->GetPositionX(), bot->GetPositionY(),
            bot->GetPositionZ() + bot->GetCollisionHeight(), x, y, z, -0.5f);
        if (!ClampMoveToBossAnchor(ai, bot, x, y, z) ||
            std::fabs(z-bot->GetPositionZ()) > 5.0f ||
            !tankface::Safe(snapshot.facts, {x, y}) || EndPointInCreatureAuraKeepout(x, y, z))
            continue;
        bool visible = true;
        for (unsigned i = 0; i < snapshot.facts.count; ++i)
            visible = visible && snapshot.units[i]->IsWithinLOS(x, y, z + bot->GetCollisionHeight(), LINEOFSIGHT_ALL_CHECKS);
        if (!visible)
            continue;
        if (idleSteps && ai::WalkWakesIdlePack(bot, WorldPosition(bot), WorldPosition(bot->GetMapId(), x, y, z), idlePacks))
        {
            refused = true;
            continue;
        }
        if (ai::OwnStepShutDoorPathVetoed(ai, bot, x, y, z, "tank face away"))
            continue;
        if (MoveTo(bot->GetMapId(), x, y, z))
        {
            // The sidestep walks the tank along the path; turn its final facing
            // back toward the mob so the tank does not end the move with its back
            // turned (the generic melee facing row covers any turn the core drops).
            sServerFacade.SetFacingTo(bot, snapshot.units[0]);
            tankface::Moved(facingMemory, now, choice.side);
            return true;
        }
    }
    if (refused)
        ai::IdleStepRefusedLog(bot, "tank face away");
    tankface::Failed(facingMemory, now);
    return false;
}

bool MoveOutOfCollisionAction::Execute(Event& event)
{
    // Dungeons and raids (bot-led and player-led): a crowd sidestep must not wake an idle pack. The open world and an empty
    // read keep the old step. The idle list is read once for all candidate points, then each candidate's route is judged.
    bool const wakeGuard = bot->GetMap() && (bot->GetMap()->IsDungeon() || bot->GetMap()->IsRaid());
    uint32 const nowMs = WorldTimer::getMSTime();
    if (wakeGuard && !ai::MoveOutCollisionSearchDue(wakeRetrySet, wakeRetryMs, nowMs))
        return false;
    Player* const leader = ai::DungeonFollowGuardLeader(ai, bot);
    Player* const floorLeader = leader ? leader : PlayerDungeonGroundLeader(ai, bot);
    auto& stand = AI_VALUE(LastMovement&, "last movement").formationStand;
    bool const standing = leader && stand.stands;
    bool const resting = standing && bot->GetExactDist(leader) <= 10.0f;
    if (resting && (stand.steppedAside || sServerFacade.isMoving(bot)))
        return false;
    std::vector<ai::StandPullIdlePack> idlePacks;
    if (wakeGuard)
        ai::CollisionIdlePacksRead(ai, bot, idlePacks);
    Group const* const group = bot->GetGroup();
    Player* const swimLeader = group && !group->isRaidGroup() && group->GetMembersCount() <= MAX_GROUP_SIZE &&
        ai::InSwimmableWater(bot, true) && TortoiseBots::aoe::PlayerLedDungeon(bot) ?
        ObjectAccessor::FindPlayer(group->GetLeaderGUID()) : nullptr;
    float const stepRange = standing ? std::min(ai->GetRange("follow"), 2.0f) : ai->GetRange("follow");
    auto wakesPack = [&](float x, float y, float z)
    {
        WorldPosition spot(bot->GetMapId(), x, y, z);
        if ((standing && bot->GetExactDist(x, y, z) > stepRange) ||
            (leader && ai::DungeonFollowPointRefused(leader, spot, standing, idlePacks)) ||
            (resting ? ai::PlayerDungeonFormationSpot(ai, bot, leader, spot) != FormationSlotRead::Clear :
                !ai::FormationSpotRiseAllowed(ai, bot, floorLeader, x, y, z)))
            return true;
        if (swimLeader && swimLeader->FindMap() == bot->GetMap() &&
            !SwimStepSightClear(bot, spot, WorldPosition(swimLeader)))
            return true;
        if (!wakeGuard || idlePacks.empty())
            return false;
        WorldPosition const from(bot);
        return ai::WalkWakesIdlePack(bot, from, spot, idlePacks);
    };
    auto const behindDoor = [&](float x, float y, float z)
    {
        if (!ai::PlayerDungeonHasShutDoor(ai, bot))
            return false;
        WorldPosition const from(bot), to(bot->GetMapId(), x, y, z);
        std::vector<WorldPosition> route = from.GetPathTo(to, bot);
        if (route.size() < 2)
            route = {from, to};
        return ai::PlayerDungeonShutDoorOnWay(ai, bot, route);
    };
    auto noMove = [&]()
    {
        if (wakeGuard)
        {
            wakeRetrySet = true;
            wakeRetryMs = nowMs;
        }
        return false;
    };
    auto const moveAside = [&](float x, float y, float z) {
        if (floorLeader)
            launchGuard = [&](Movement::PointsArray const& points) {
                if (points.empty())
                    return false;
                auto const& end = points.back();
                return ai::FormationSpotRiseAllowed(ai, bot, floorLeader, end.x, end.y, end.z);
            };
        bool const moved = MoveTo(bot->GetMapId(), x, y, z);
        launchGuard = {};
        return moved;
    };

    WorldPosition botPos(bot);
    float gx, gy, gz;
    gx = botPos.getX();
    gy = botPos.getY();
    gz = botPos.getZ();

    uint32 tries = 1;
    for (; tries < 10; ++tries)
    {
        WorldPosition randomPoint = botPos;
        if (randomPoint.GetReachableRandomPointOnGround(bot, stepRange))
        {
            // Creature aura keep-out: try another point rather than unstack
            // into a listed creature's ring.
            if (EndPointInCreatureAuraKeepout(randomPoint.getX(), randomPoint.getY(), randomPoint.getZ()))
                continue;
            // A step aside never ends in an instance exit: the bot would leave.
            if (ai::SpotInExitTrigger(bot, bot->GetMap(), randomPoint.getX(), randomPoint.getY(), randomPoint.getZ()))
                continue;
            // No idle pack woke at the point or on the way there: being stacked is harmless, waking a pack is not.
            if (wakesPack(randomPoint.getX(), randomPoint.getY(), randomPoint.getZ()))
                continue;
            if (ai::OwnStepShutDoorPathVetoed(ai, bot, randomPoint.getX(), randomPoint.getY(), randomPoint.getZ(),
                    "move out of collision"))
                continue;
            if (behindDoor(randomPoint.getX(), randomPoint.getY(), randomPoint.getZ()))
                continue;
            if (moveAside(randomPoint.getX(), randomPoint.getY(), randomPoint.getZ()))
            {
                if (resting)
                    stand.placed = stand.steppedAside = true;
                wakeRetrySet = false;
                return true;
            }
            return noMove();
        }
    }

    // old style
    float angle = M_PI * 2000 / (float)urand(1, 1000);
    float distance = stepRange;
    float const oldX = bot->GetPositionX() + cos(angle) * distance;
    float const oldY = bot->GetPositionY() + sin(angle) * distance;
    float oldZ = bot->GetPositionZ();
    if (!SameLevelFloorHeight(bot->GetMap(), oldX, oldY, bot->GetPositionZ(), oldZ))
        return noMove();
    if (EndPointInCreatureAuraKeepout(oldX, oldY, oldZ) || ai::SpotInExitTrigger(bot, bot->GetMap(), oldX, oldY, oldZ))
        return noMove();
    if (wakesPack(oldX, oldY, oldZ))
        return noMove();
    if (ai::OwnStepShutDoorPathVetoed(ai, bot, oldX, oldY, oldZ, "move out of collision"))
        return noMove();
    if (behindDoor(oldX, oldY, oldZ))
        return noMove();
    if (moveAside(oldX, oldY, oldZ))
    {
        if (resting)
            stand.placed = stand.steppedAside = true;
        wakeRetrySet = false;
        return true;
    }
    return noMove();
}

bool MoveOutOfCollisionAction::isUseful()
{
    if(!MovementAction::isUseful())
        return false;
    if (ai->RunHoldActive())
        return false; // a run hold keeps the bot on its landing, even in a crowd

    // Stepping out of a crowd is not a hazard escape, and a move mid-cast cancels the bar: a long cast
    // (a party portal at 9.9 s, a conjure at 3 s) never finished when the bot was stacked beside a player.
    // The collision trigger re-fires once the cast ends.
    if (ai::MoveBlockedByCast(bot->IsNonMeleeSpellCast(false, true, true), false))
        return false;

    return AI_VALUE2(bool, "collision", "self target") && ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid> >("nearest friendly players")->Get().size() < 15 &&
        ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid> >("nearest non bot players")->Get().size() > 0;
}

bool MoveRandomAction::Execute(Event& event)
{
    //uint32 randnum = bot->GetGUIDLow();                            //Semi-random but fixed number for each bot.
    //uint32 cycle = floor(WorldTimer::getMSTime() / (1000*60));     //Semi-random number adds 1 each minute.

    //randnum = ((randnum + cycle) % 1000) + 1;

    uint32 randnum = urand(1, 2000);

    float angle = M_PI  * (float)randnum / 1000; //urand(1, 1000);
    float distance = urand(20,200);

    return MoveTo(bot->GetMapId(), bot->GetPositionX() + cos(angle) * distance, bot->GetPositionY() + sin(angle) * distance, bot->GetPositionZ());
}

bool MoveRandomAction::isUseful()
{
    if (ai::CompanionFieldErrandBlockedByInstance(ai->HasRealPlayerMaster(), bot->GetGroup() != nullptr,
            !WorldPosition(bot).isOverworld(), bot->IsInCombat()))
        return false;
    return !ai->HasRealPlayerMaster() && ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid> >("nearest friendly players")->Get().size() > urand(25, 100);
}

bool IdleWanderAction::Execute(Event& event)
{
    // One short drift to a near reachable point (donor mod-playerbots
    // MoveRandomNear, same shape): 8 sampled candidates, height + static
    // line-of-sight vetted inside GetReachableRandomPointOnGround, and the
    // ordinary core path runs the winner. A bad roll returns false and the
    // next often tick tries again - never a blind walk.
    WorldPosition botPos(bot);
    WorldPosition wanderTo = botPos;
    if (!wanderTo.GetReachableRandomPointOnGround(bot, ai::IDLE_WANDER_RANGE_YD))
        return false;
    // The helper may return a point underfoot when every sample fails open;
    // standing still is not a wander.
    if (wanderTo.sqDistance2d(botPos) < 5.0f * 5.0f)
        return false;
    return MoveTo(bot->GetMapId(), wanderTo.getX(), wanderTo.getY(), wanderTo.getZ());
}

bool IdleWanderAction::isUseful()
{
    if (!MovementAction::isUseful())
        return false;
    // An order leg owns the bot's walk: the drift must not tug a farm bot
    // away from the travel move that is taking it to its zone.
    if (ai::GuildOrderLegOwnsBot(bot))
        return false;
    if (ai::CompanionFieldErrandBlockedByInstance(ai->HasRealPlayerMaster(), bot->GetGroup() != nullptr,
            !WorldPosition(bot).isOverworld(), sServerFacade.IsInCombat(bot)))
        return false;
    // No grind-target clause: a held-but-unattackable pick must not veto the
    // only motion that can break the standstill (see IdleWanderAllowed). The
    // attack row (5.0) outranks this drift (0.6), so a usable prey still wins.
    if (!ai::IdleWanderAllowed(sRandomBotFacade.IsFreeBot(bot) && !ai->HasRealPlayerMaster(),
        AI_VALUE(bool, "travel target active"), sServerFacade.IsInCombat(bot),
        bot->InBattleground(), WorldPosition(bot).isOverworld(),
        AI_VALUE(bool, "can move around")))
        return false;
    // A bot already walking to its held prey is not standing still: never
    // turn that approach into a drift.
    if (bot->isMoving() && AI_VALUE(Unit*, "grind target"))
        return false;
    return true;
}

bool MoveToAction::Execute(Event& event)
{
    std::list<GuidPosition> guidList = AI_VALUE_SAFE(std::list<GuidPosition>, getQualifier());

    if (guidList.empty())
        return false;

    GuidPosition guid = guidList.front();

    return MoveTo(guid.WorldPosition::GetMapId(), guid.getX(), guid.getY(), guid.getZ());
}

bool JumpAction::isUseful()
{
    return bot->IsInWorld() && ai->HasPlayerNearby() && !ai->IsJumping();
}

// The point `distance` yards ahead of the bot along its running spline (the core's own position at that time on it). False
// when the spline ends sooner.
static bool PointAheadOnSpline(Player* bot, float distance, float& x, float& y)
{
    Movement::MoveSpline const* spline = bot->movespline.get();
    if (spline->Finalized() || bot->GetTransport() || spline->Velocity() <= 0.0f)
        return false;
    int32 const ahead = int32(distance / spline->Velocity() * IN_MILLISECONDS);
    if (ahead > spline->timeRemaining())
        return false;
    Movement::Location const at = spline->ComputePosition(ahead);
    x = at.x;
    y = at.y;
    return true;
}

bool JumpAction::Execute(ai::Event &event)
{
    Player* const owner = event.GetOwner();
    if (!owner && event.HasOwner())
        return false;

    // Audit fix 125: no automatic jumps inside dungeons/raids (strategies);
    // an explicit player `jump` command (event has an owner) still works.
    if (!ai::JumpAllowedOnMap(bot->GetMap() && bot->GetMap()->IsDungeon(), owner != nullptr))
        return false;

    // don't jump while casting without real player command
    if (!owner && bot->IsNonMeleeSpellCast(false, false, true))
        return false;

    std::string param = event.GetParam();
    std::string qualify = getQualifier();
    std::string options = !param.empty() ? param : !qualify.empty() ? qualify : "";
    std::string const asked = options;
    // Any new order of a player replaces a kept one, whatever it asks for.
    ai->HearJumpOrder(owner != nullptr, event.getSource() == "jump order");
    bool jumpInPlace = false;
    bool jumpBackward = false;
    bool showLanding = false;
    bool toPosition = false;

    // only show landing
    if (options.find("show") != std::string::npos && options.size() > 5)
    {
        options = options.substr(5);
        showLanding = true;
    }
    // to position
    if (options.find("position") != std::string::npos && options.size() > 9)
    {
        options = options.substr(9);
        toPosition = true;
    }
    // handle options
    if (options.empty() || options == "i" || options == "inplace")
    {
        jumpInPlace = true;
    }
    if (options == "r" || options == "random")
    {
        jumpInPlace = !sServerFacade.isMoving(bot) && bot->movespline->Finalized() && !bot->IsMounted();
        // Disable automatic standing jumps because their landing animation can end before touchdown.
        if (!owner && jumpInPlace)
            return false;
        jumpBackward = false;
    }
    if (options == "b" || options == "back")
    {
        jumpBackward = true;
        jumpInPlace = false;
    }
    if (options == "f" || options == "forward")
    {
        jumpInPlace = false;
        jumpBackward = false;
    }
    if (ai->HasStrategy("stay", ai->GetState()))
    {
        if (!jumpInPlace && !showLanding)
            return false;
    }

    // find jump position
    if (options == "tome" || options == "follow" || options == "chase" || toPosition)
    {
        if (options == "follow" && !(ai->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) || ai->HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT)))
            return false;

        WorldPosition const src = WorldPosition(bot);
        WorldPosition dest = WorldPosition();
        WorldPosition jumpPoint = WorldPosition();
        WorldPosition possibleLanding = WorldPosition();
        float requiredSpeed = 0.f;
        float distanceTo = 30.f;
        float distanceFrom = 30.f;

        if (options == "tome")
        {
            if (!owner)
                return false;

            dest = WorldPosition(owner);
        }

        if (options == "follow")
        {
            if (!ai->HasRealPlayerMaster())
                return false;

            Unit* followTarget = AI_VALUE(Unit*, "follow target");
            if (!followTarget || !ai->IsSafe(followTarget))
                return false;

            if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE &&
            (sServerFacade.GetChaseTarget(bot) != followTarget ||
            /*bot->InBattleGround() ||*/
            bot->GetTransport()))
                return false;

            // do not try if very close
            Formation* formation = AI_VALUE(Formation*, "formation");
            if (formation)
            {
                WorldPosition loc = formation->GetLocation();
                if (!Formation::IsNullLocation(loc) && loc.mapId != -1)
                {
                    if (sServerFacade.GetDistance2d(bot, loc.x, loc.y) < ai->GetRange("follow") && fabs(src.getZ() - loc.z) < ai->GetRange("follow"))
                        return false;
                }
            }

            dest = WorldPosition(followTarget);
            distanceTo = 30.f;
            distanceFrom = 40.f;
        }

        if (options == "chase")
        {
            Unit* chaseTarget = AI_VALUE(Unit*, "current target");
            if (!chaseTarget || !ai->IsSafe(chaseTarget) || GroundFightBlocksDrop(ai, bot, chaseTarget))
                return false;
            if (!owner && bot->GetClass() == CLASS_MAGE &&
                bot->IsWithinLOSInMap(chaseTarget, LINEOFSIGHT_ALL_CHECKS))
                return false;

            if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE &&
            (sServerFacade.GetChaseTarget(bot) != chaseTarget ||
            /*bot->InBattleGround() ||*/
            bot->GetTransport()))
                return false;

            dest = WorldPosition(chaseTarget);
            distanceTo = 30.f;
            distanceFrom = sPlayerbotAIConfig.sightDistance;
        }

        if (toPosition)
        {
            ai::PositionMap& posMap = context->GetValue<ai::PositionMap&>("position")->Get();
            ai::PositionEntry pos = context->GetValue<ai::PositionMap&>("position")->Get()[options];
            if (!pos.isSet())
                return false;

            dest = WorldPosition(pos.Get());
            distanceTo = 50.0f;
            distanceFrom = 50.0f;
        }

        // A bot's own wait after a failed automatic try; a player's `jump` order is never made to wait.
        bool const automatic = !owner;
        if (automatic && retryPause.Waits(WorldTimer::getMSTime(), dest.getX(), dest.getY(), dest.getZ()))
            return false;

        directionResume.Start(src.getX(), src.getY(), src.getZ(), dest.getX(), dest.getY(), dest.getZ());
        bool wasTry = false;
        bool noTime = false;
        {
            // The search stops when the server turn's shared time for jump searches is used up.
            ai::JumpSearchMeter meter(ai::WorldJumpSearchBudget(), GameTime::GetGameTimeMS(), &WorldTimer::getMSTime, !automatic);
            // try nearby random points
            if (!jumpPoint && ai->AllowActivity())
                jumpPoint = GetPossibleJumpStartForInRange(meter, src, dest, possibleLanding, bot, requiredSpeed, distanceTo, distanceFrom);
            // try with pathfinder
            if (!jumpPoint)
                jumpPoint = GetPossibleJumpStartFor(meter, src, dest, possibleLanding, bot, requiredSpeed, distanceTo, distanceFrom);
            wasTry = meter.Tried();
            noTime = meter.Short();
        }
        // A player's order that found nothing for want of time is tried again on the next turns.
        if (!automatic)
            ai->NoteJumpOrder(!jumpPoint && noTime, asked, event.GetOwnerGuid(), event.getSource() == "jump order",
                WorldTimer::getMSTime(), bot->IsInCombat());
        // Says how a try ended. One that found the turn's time already gone is no try and starts no wait.
        auto const tried = [&](bool worked)
        {
            if (worked)
                retryPause.Clear();
            else if (automatic && wasTry)
                retryPause.Failed(WorldTimer::getMSTime(), dest.getX(), dest.getY(), dest.getZ());
            return worked;
        };
        if (jumpPoint && requiredSpeed > 0.f)
        {
            // check if jumping is much faster
            if (options == "follow" || options == "chase" || toPosition)
            {
                if (!IsJumpFasterThanWalking(src, dest, possibleLanding, bot))
                    return tried(false);
            }
            sLog.outDebug("%s: GetPossibleJumpStartFor success! Jump speed: %f", (bot->GetName().c_str()), requiredSpeed);

            // move to jump point
            if (src != jumpPoint && src.distance(jumpPoint) > sPlayerbotAIConfig.contactDistance)
            {
                if (ai->HasStrategy("debug", BotState::BOT_STATE_NON_COMBAT))
                {
                    std::string text = "Moving to jumping position!";
                    bot->Say(text, (bot->GetTeam() == ALLIANCE ? LANG_COMMON : LANG_ORCISH));
                }

                if (showLanding)
                {
                    Creature* wpCreature = bot->SummonCreature(2334, jumpPoint.getX(), jumpPoint.getY(), jumpPoint.getZ() - 1, bot->GetOrientation(), TEMPSUMMON_TIMED_DESPAWN, Milliseconds(3000));
                    if (wpCreature)
                        PlayerbotAI::AddAura(wpCreature, 246);

                    float pointAngle = src.GetAngleTo(jumpPoint);
                    sServerFacade.SetFacingTo(bot, pointAngle, true);
                    bot->HandleEmoteCommand(EMOTE_ONESHOT_POINT);
                    SetDuration(sPlayerbotAIConfig.reactDelay);
                    return tried(true);
                }

                // A refused walk to a found jump point starts no wait: the walk ordered before may still be under way.
                bool const moved = MoveTo(jumpPoint.GetMapId(), jumpPoint.getX(), jumpPoint.getY(), jumpPoint.getZ());
                return moved ? tried(true) : false;
            }
            else // jump from current position
            {
                if (ai->HasStrategy("debug", BotState::BOT_STATE_NON_COMBAT))
                {
                    std::string text = "Jumping to you!";
                    bot->Say(text, (bot->GetTeam() == ALLIANCE ? LANG_COMMON : LANG_ORCISH));
                }

                if (showLanding)
                {
                    Creature* wpCreature = bot->SummonCreature(2334, possibleLanding.getX(), possibleLanding.getY(), possibleLanding.getZ() - 1, bot->GetOrientation(), TEMPSUMMON_TIMED_DESPAWN, Milliseconds(3000));
                    if (wpCreature)
                        PlayerbotAI::AddAura(wpCreature, 246);

                    float pointAngle = src.GetAngleTo(possibleLanding);
                    sServerFacade.SetFacingTo(bot, pointAngle, true);
                    bot->HandleEmoteCommand(EMOTE_ONESHOT_POINT);
                    SetDuration(sPlayerbotAIConfig.reactDelay);
                    return tried(true);
                }

                float pointAngle = jumpPoint.GetAngleTo(possibleLanding ? possibleLanding : dest);
                sServerFacade.SetFacingTo(bot, pointAngle, true);
                bool success = JumpTowards(jumpPoint, possibleLanding ? possibleLanding : dest, bot, requiredSpeed, possibleLanding);

                return tried(success);
            }
        }
        return tried(false);
    }

    float angle = bot->GetOrientation();
    if (jumpBackward)
        angle += M_PI_F;

    float jumpSpeed;
    if (jumpInPlace)
        jumpSpeed = 0.f;
    else
    {
        jumpSpeed = jumpBackward ? bot->GetSpeed(MOVE_WALK) : bot->GetSpeedRate(MOVE_RUN) * sPlayerbotAIConfig.jumpHSpeed;
    }

    // A running bot jumps along its own path and lands back on it. It does not jump when that path ends within the jump
    // and a few yards more: it would stop on landing.
    if ((options == "r" || options == "random") && !jumpInPlace && !bot->movespline->Finalized())
    {
        float const reach = jumpSpeed * 2.0f * sPlayerbotAIConfig.jumpVSpeed / 19.2911f;
        float ax, ay;
        if (!PointAheadOnSpline(bot, reach + 4.0f, ax, ay) || !PointAheadOnSpline(bot, reach, ax, ay))
            return false;
        angle = bot->GetAbsoluteAngle(ax, ay);
    }

    float timeToLand, distToLand, maxHeight;
    bool goodLanding = true;
    std::vector<WorldPosition> path;
    WorldPosition jumpLanding = JumpAction::CalculateJumpParameters(WorldPosition(bot), bot, angle, sPlayerbotAIConfig.jumpVSpeed, jumpSpeed, timeToLand, distToLand, maxHeight, goodLanding, path);
    if (jumpLanding)
    {
        // not jump randomly in the water
        if ((options == "r" || options == "random") && !owner && (jumpLanding.isInWater() || jumpLanding.isUnderWater()))
        {
            sLog.outDetail("%s: Jump random fail: landing in water!", (bot->GetName().c_str()));
            return false;
        }

        // only show landing
        if (showLanding || ai->HasStrategy("debug move", BotState::BOT_STATE_NON_COMBAT))
        {
            Creature* wpCreature = bot->SummonCreature(2334, jumpLanding.getX(), jumpLanding.getY(), jumpLanding.getZ() - 1, bot->GetOrientation(), TEMPSUMMON_TIMED_DESPAWN, Milliseconds(3000));
            if (wpCreature)
                PlayerbotAI::AddAura(wpCreature, 246);
            if (showLanding)
            {
                WorldPosition botPos = WorldPosition(bot);
                float pointAngle = botPos.GetAngleTo(jumpLanding);
                sServerFacade.SetFacingTo(bot, pointAngle, true);
                bot->HandleEmoteCommand(EMOTE_ONESHOT_POINT);
                SetDuration(sPlayerbotAIConfig.reactDelay);
                return true;
            }
        }

        // set highest jump point to relocate
        WorldPosition highestPoint = jumpLanding;
        for (auto& point : path)
        {
            if (point.getZ() > highestPoint.getZ())
                highestPoint = point;
        }

        bool const jumped = DoJump(jumpLanding, highestPoint, angle, sPlayerbotAIConfig.jumpVSpeed, jumpSpeed, timeToLand, distToLand, maxHeight, goodLanding, jumpInPlace, jumpBackward, showLanding);

        // A player running ahead sometimes jumps two or three times in a row. The first random running jump of a series
        // draws how many follow it (each with a 30% chance, 3 jumps in all at most); the AI launches them one per turn
        // after each landing, while the bot still runs (PlayerbotAI::UpdateAI).
        if (jumped && (options == "r" || options == "random") && event.getSource() != "jump chain")
        {
            constexpr float kJumpChainChance = 0.3f;
            constexpr uint8 kJumpChainMax = 3;
            uint8 left = 0;
            if (!jumpInPlace && !bot->IsInCombat())
                while (left + 1 < kJumpChainMax && frand(0.0f, 1.0f) < kJumpChainChance)
                    ++left;
            ai->SetJumpChainLeft(left);
        }
        return jumped;
    }
    return false;
}

WorldPosition JumpAction::CalculateJumpParameters(const WorldPosition& src, Unit* jumper, float angle, float vSpeed, float hSpeed, float &timeToLand, float &distanceToLand, float &maxHeight, bool &goodLanding, std::vector<WorldPosition>& path, float maxJumpHeight)
{
    if (!jumper)
        return WorldPosition();

    // static data
    float const m_gravity = 19.2911f;
    float const timeForMaxHeight = vSpeed / m_gravity;
    float velocity = sqrt(vSpeed * vSpeed + hSpeed * hSpeed);
    double jumpVerticalAngle = 48.f * M_PI / 180; // approximate
    maxHeight = vSpeed * timeForMaxHeight - m_gravity * timeForMaxHeight * timeForMaxHeight / 2;

    // jump in place
    if (hSpeed == 0.f)
    {
        timeToLand = timeForMaxHeight * 2;
        distanceToLand = 0.f;

        // calculate collision up
        float ox, oy, oz;
        ox = src.getX();
        oy = src.getY();
        oz = src.getZ() + 0.5f;
        float fx = ox;
        float fy = oy;
        float fz = oz + maxHeight + jumper->GetCollisionHeight();
        if (LineHitPosition(jumper->GetMap(), ox, oy, oz, fx, fy, fz, -0.5f))
        {
            // hit object above
            goodLanding = false;
            timeToLand = JumpAction::CalculateJumpTime(fz - oz, vSpeed, true);
            maxHeight = fz;
            return WorldPosition(src.GetMapId(), fx, fy, fz - CONTACT_DISTANCE - jumper->GetCollisionHeight());
        }
        else
        {
            // can jump full height and back
            goodLanding = true;
            maxHeight = fz;
            return src;
        }
    }

    float vsin = sin(angle);
    float vcos = cos(angle);

    // calculate approximate distance on ideal surface
    float rough_distance = 2 * timeForMaxHeight * hSpeed;

    // calculate collision
    float const path_part = rough_distance / 10.0f;
    float check_dist = path_part;
    float ox, oy, oz;
    ox = src.getX();
    oy = src.getY();
    oz = src.getZ() + 0.5f;
    bool foundCollision = false;
    for (auto i = 1; i <= 30; i++)
    {
        // not found - calculate very far
        if (i >= 25 && check_dist > (rough_distance + path_part))
        {
            sLog.outDetail("%s: Jump checks too many, possible no collision!", (jumper->GetName().c_str()));
            check_dist += rough_distance;
        }

        float fx = src.getX() + check_dist * vcos;
        float fy = src.getY() + check_dist * vsin;
        float fz = src.getZ() + 0.5f + float((check_dist * tan(jumpVerticalAngle)) - (m_gravity * check_dist * check_dist)/(2 * velocity * velocity * cos(jumpVerticalAngle) * cos(jumpVerticalAngle)));

        // add collision height while ascending
        bool ascending = fz > src.getZ() && check_dist < (rough_distance / 2);
        if (ascending)
            fz += jumper->GetCollisionHeight();

        // add some collision distances
        fx += jumper->GetBoundingRadius() * vcos;
        fy += jumper->GetBoundingRadius() * vsin;

        foundCollision = LineHitPosition(jumper->GetMap(), ox, oy, oz, fx, fy, fz, -0.5f);

        if (!foundCollision)
        {
            // check distanct collision
            if (ascending)
                fz += jumper->GetCollisionHeight();

            fx += jumper->GetBoundingRadius() * vcos;
            fy += jumper->GetBoundingRadius() * vsin;

            foundCollision = LineHitPosition(jumper->GetMap(), ox, oy, oz + 0.5f, fx, fy, fz, -0.5f);

            if (!foundCollision)
            {
                fx -= jumper->GetBoundingRadius() * vcos;
                fy -= jumper->GetBoundingRadius() * vsin;
                if (ascending)
                    fz -= jumper->GetCollisionHeight();
            }
        }

        path.push_back(WorldPosition(src.GetMapId(), fx, fy, fz));

        // vmaps collision not found - check maps (terrain or water)
        if (!foundCollision && !ascending)
        {
            // check ground below current previous point
            float prevGroundZ = oz;
            float nextGroundZ = fz;
            jumper->UpdateAllowedPositionZ(ox, oy, prevGroundZ);
            jumper->UpdateAllowedPositionZ(fx, fy, nextGroundZ);
            // calculated point is lower than terrain - land on terrain
            if (fz < nextGroundZ && oz > prevGroundZ)
            {
                foundCollision = true;
                fx = ox;
                fy = oy;
                fz = prevGroundZ;
            }
        }

        if (maxJumpHeight > 0.f && fabs(src.getZ() - fz) > maxJumpHeight)
            return WorldPosition();

        // vmaps collision found
        if (foundCollision)
        {
            // hit something while ascending
            if (ascending)
            {
                goodLanding = false;
                // reduce landing height by collision height
                float fz_mod = fz - CONTACT_DISTANCE - jumper->GetCollisionHeight();
                LineHitPosition(jumper->GetMap(), fx, fy, fz, fx, fy, fz_mod, -0.5f);
                fz = fz_mod;
                //fz = fz - CONTACT_DISTANCE - jumper->GetCollisionHeight();
            }

            WorldPosition destination = WorldPosition(src.GetMapId(), fx, fy ,fz);
            if (!IsJumpSafe(src, destination, jumper))
                return WorldPosition();

            distanceToLand = sqrtf(src.sqDistance2d(destination));
            timeToLand = CalculateJumpTime(fz - (src.getZ() + 0.5f), vSpeed, ascending);

            // some error in time calculations - cancel the jump
            if (timeToLand == 0.f)
                return WorldPosition();

            // maybe hit a wall while descending
            if (goodLanding)
            {
                float groundZ = destination.getZ() + 0.5f;
                if (!destination.isInWater())
                    jumper->UpdateAllowedPositionZ(destination.getX(), destination.getY(), groundZ);
                // set to fall after land if not at the ground
                if (groundZ < destination.getZ() && fabs(oz - destination.getZ()) > 5.0f)
                {
                    goodLanding = false;
                }
            }

            maxHeight = fz;
            return destination;
        }

        ox = fx;
        oy = fy;
        oz = fz/* + 0.5f*/;

        check_dist += path_part;
    }

    sLog.outDetail("%s: Jump collision fail to calculate!", (jumper->GetName().c_str()));
    timeToLand = 0.f;
    distanceToLand = 0.f;
    return WorldPosition();
}

float JumpAction::CalculateJumpTime(float srcZ, float destZ, float vSpeed, float hSpeed, float distance)
{
    double jumpVerticalAngle = 48.6717 * M_PI / 180;
    float m_gravity = 19.2911f;
    float timeForMaxHeight = vSpeed / m_gravity;
    float rough_distance = 2 * timeForMaxHeight * hSpeed;
    bool ascending = destZ > srcZ && distance < (rough_distance / 2);
    float jumpTime = 0.f;
    float sqroot = vSpeed * vSpeed - (m_gravity * 2 * (destZ - srcZ));
    // some collision error allowing jump above max height
    if (sqroot < 0.f)
    {
        sLog.outDetail("Jump above max height! srcZ: %f, destZ: %f, distance: %f", srcZ, destZ, distance);
        return 0.f;
    }

    if (ascending)
    {
        jumpTime = (vSpeed - sqrtf(sqroot)) / m_gravity;
    }
    else
        jumpTime = (vSpeed + sqrtf(sqroot)) / m_gravity;

    return jumpTime;
}

float JumpAction::CalculateJumpTime(float z_diff, float vSpeed, bool ascending)
{
    float m_gravity = 19.2911f;
    float jumpTime = 0.f;
    float sqroot = vSpeed * vSpeed - (m_gravity * 2 * (z_diff));
    // some collision error allowing jump above max height
    if (sqroot < 0.f)
    {
        sLog.outDetail("Jump above max height!");
        return 0.f;
    }

    if (ascending)
    {
        jumpTime = (vSpeed - sqrtf(sqroot)) / m_gravity;
    }
    else
        jumpTime = (vSpeed + sqrtf(sqroot)) / m_gravity;

    return jumpTime;
}

bool JumpAction::IsJumpSafe(const WorldPosition &src, const WorldPosition &dest, Unit* jumper)
{
    return CanLand(dest, jumper) && IsNotMagmaSlime(dest, jumper);
}

bool JumpAction::CanWalkTo(const WorldPosition &src, const WorldPosition &dest, Unit* jumper, float maxDistance)
{
    if (!src || !dest)
        return false;

    if (src.GetMapId() != dest.GetMapId())
        return false;

    if (src.fDist(dest) > sPlayerbotAIConfig.sightDistance)
        return false;

    std::vector<WorldPosition> path = dest.GetPathStepFrom(src, jumper, true);
    if (path.empty())
    {
        sLog.outDetail("%s: Jump CanWalkTo Fail! No Path!", (jumper->GetName().c_str()));
        return false;
    }

    float pathLength = src.GetPathLength(path);
    // todo add config
    if (pathLength > maxDistance)
    {
        sLog.outDetail("%s: Jump CanWalkTo Fail! Path is too big! Max Distance: %f, Path Distance %f", (jumper->GetName().c_str()), maxDistance, pathLength);
        return false;
    }

    return true;
}

bool JumpAction::IsJumpFasterThanWalking(const WorldPosition& src, const WorldPosition& dest, const WorldPosition& jumpLanding, Unit* jumper, float maxDistance)
{
    if (!src || !dest || !jumpLanding)
        return false;

    if (src.GetMapId() != dest.GetMapId() || src.GetMapId() != jumpLanding.GetMapId())
        return false;

    // landing too far from destination
    if (dest.fDist(jumpLanding) > maxDistance)
        return false;

    std::vector<WorldPosition> pathWalk = dest.GetPathStepFrom(src, jumper, true);
    std::vector<WorldPosition> pathJump = dest.GetPathStepFrom(jumpLanding, jumper, true);
    if (pathJump.empty())
        return false;
    if (pathWalk.empty())
        return true;

    float pathLengthWalk = src.GetPathLength(pathWalk);
    float pathLengthJump = jumpLanding.GetPathLength(pathJump);

    if (pathLengthWalk > 20.f && pathLengthWalk > (pathLengthJump * 2))
    {
        sLog.outDebug("%s: Jump IsJumpFasterThanWalking Jumping is faster than walking! Walk Distance: %f, Jump Distance: %f", (jumper->GetName().c_str()), pathLengthWalk, pathLengthJump);
        return true;
    }

    sLog.outDebug("%s: Jump IsJumpFasterThanWalking Jumping is slower than walking! Walk Distance: %f, Jump Distance: %f", (jumper->GetName().c_str()), pathLengthWalk, pathLengthJump);
    return false;
}

bool JumpAction::CanLand(const ai::WorldPosition &dest, Unit *jumper)
{
    // do not let jump to abyss
    float mapHeightCheck = MapHeight(jumper->GetMap(), dest.getX(), dest.getY(), dest.getZ() + 0.5f);
    if (mapHeightCheck <= INVALID_HEIGHT)
    {
        sLog.outDetail("%s: Jump Fail! Invalid landing height: %f", (jumper->GetName().c_str()), mapHeightCheck);
        return false;
    }
    return true;
}

bool JumpAction::IsNotMagmaSlime(const WorldPosition &dest, Unit *jumper)
{
    if (const TerrainInfo* terrain = dest.GetTerrain())
    {
        LiquidData data;
        if (TerrainLiquidStatus(terrain, dest.getX(), dest.getY(), dest.getZ(), &data) == LIQUID_MAP_NO_WATER)
            return true;

        if (ClassicLiquidFlags(data.type_flags) & (0x01 | 0x04))
        {
            sLog.outDetail("%s: Jump Fail! Landing is Magma or Slime!", (jumper->GetName().c_str()));
            return false;
        }
    }

    return true;
}

bool JumpAction::CanJumpTo(ai::JumpSearchMeter& meter, const WorldPosition& src, const WorldPosition& dest, WorldPosition& possiblelanding, float& jumpAngle, Unit* jumper, float jumpSpeed, float maxDistance, int firstDirection, int directions, bool ownSpot)
{
    if (!src || !dest)
        return false;

    if (src.GetMapId() != dest.GetMapId())
        return false;

    if (src.fDist(dest) > sPlayerbotAIConfig.sightDistance)
        return false;

    // some preparation
    static float m_gravity = 19.2911f;
    float timeForMaxHeight = sPlayerbotAIConfig.jumpVSpeed / m_gravity;
    float maxHeight = sPlayerbotAIConfig.jumpVSpeed * timeForMaxHeight - m_gravity * timeForMaxHeight * timeForMaxHeight / 2;

    // can't jump too high
    if ((src.getZ() + maxHeight) < dest.getZ())
        return false;

    float destAngle = src.GetAngleTo(dest);
    for (int i = firstDirection; i < firstDirection + directions; ++i)
    {
        if (!meter.TimeLeft())
            return false;

        float const angle = destAngle + ai::JumpDirectionTurn(i) * M_PI_F / 4.0f;
        float timeToLand, distToLand;
        bool goodLanding = true;
        std::vector<WorldPosition> path;
        WorldPosition jumpLanding = JumpAction::CalculateJumpParameters(src, jumper, angle, sPlayerbotAIConfig.jumpVSpeed, jumpSpeed, timeToLand, distToLand, maxHeight, goodLanding, path);
        // A landing too far off for the walk needs no search.
        if (!jumpLanding || (!dest.isInWater() && !ai::JumpLandingCanWalk(jumpLanding.fDist(dest), maxDistance)))
            continue;

        if (ownSpot ? !meter.MaySearchOwnSpot() : !meter.MaySearch())
            return false;

        if (CanWalkTo(jumpLanding, dest, jumper, maxDistance))
        {
            jumpAngle = angle;
            possiblelanding = jumpLanding;
            return true;
        }
    }

    return false;
}

bool JumpAction::JumpTowards(const ai::WorldPosition &src, const ai::WorldPosition &dest, Unit* jumper, float jumpSpeed, bool preSetLanding)
{
    if (src.GetMapId() != dest.GetMapId())
        return false;

    if (src.fDist(dest) > sPlayerbotAIConfig.sightDistance)
        return false;

    bool jumpInPlace = false;
    bool jumpBackward = false;

    float angle = src.GetAngleTo(dest);

    float timeToLand, distToLand, maxHeight;
    bool goodLanding = true;
    std::vector<WorldPosition> path;
    WorldPosition jumpLanding = JumpAction::CalculateJumpParameters(src, jumper, angle, sPlayerbotAIConfig.jumpVSpeed, jumpSpeed, timeToLand, distToLand, maxHeight, goodLanding, path);
    sLog.outDebug("%s: JumpTowards attempt! Jump speed: %f", (bot->GetName().c_str()), jumpSpeed);
    if (jumpLanding && goodLanding)
    {
        // set highest jump point to relocate
        WorldPosition highestPoint = dest;
        for (auto& point : path)
        {
            if (point.getZ() > highestPoint.getZ())
                highestPoint = point;
        }

        return DoJump((preSetLanding ? dest : jumpLanding), highestPoint, angle, sPlayerbotAIConfig.jumpVSpeed, jumpSpeed, timeToLand, distToLand, maxHeight, goodLanding, jumpInPlace, jumpBackward, false);
    }

    sLog.outDetail("%s: Jump ForwardTo Fail!", (jumper->GetName().c_str()));
    return false;
}

bool JumpAction::DoJump(const WorldPosition &dest, const WorldPosition& highestPoint, float angle, float vSpeed, float hSpeed, float timeToLand, float distanceToLand, float maxHeight, bool goodLanding, bool jumpInPlace, bool jumpBackward, bool showOnly)
{
    if (!dest)
        return false;

    WorldPosition landing = dest;

    // fix height
    if (goodLanding && !dest.isInWater())
    {
        float ox = dest.getX();
        float oy = dest.getY();
        float oz = dest.getZ() + 0.5f;
        bot->UpdateAllowedPositionZ(ox, oy, oz);
        // The landing came out of a collision test against the world; this is only meant to
        // settle it onto the floor. Where the map's floor lookup misses the structure the bot
        // lands on (a WMO deck over terrain: a custom cave, Stormwind's streets and canal
        // edges) UpdateAllowedPositionZ answers with the TERRAIN far below - same family as
        // the waypoint clamp of issue #217. A correction of more than kMaxWaypointDrop is a
        // missed floor, not a floor: keep the computed landing.
        if (oz < dest.getZ() - kMaxWaypointDrop)
            oz = dest.getZ();
        landing = WorldPosition(dest.GetMapId(), ox, oy, oz);
    }

    if (ai::OwnStepShutDoorVetoed(ai, bot, {WorldPosition(bot), landing}, getName().c_str()))
        return false;

    // ForeverCore: one core jump spline to the landing. The host's flight watcher keeps IsJumping up for the flight
    // and lands it with the core's own fall damage, so no landing deadline or jump packet is needed here.
    ai->InterruptSpell(false, "jump");
    ai->InterruptMoveBreakingChannel("jump");
    // A moving jump keeps the bot's own move: the core's jump spline goes over it, and the core resumes it from the
    // landing, so a running bot runs on. Clearing it made the bot stop where it landed until its next AI turn.
    bool const inPlace = jumpInPlace || hSpeed <= 0.0f;
    // A running bot runs on to where it was heading as soon as it lands (the host's flight watcher sends it there).
    ai->SetRunOnAfterJump(WorldPosition());
    if (!inPlace && !bot->movespline->Finalized())
    {
        G3D::Vector3 const end = bot->movespline->FinalDestination();
        ai->SetRunOnAfterJump(WorldPosition(bot->GetMapId(), end.x, end.y, end.z));
        // The run on waits under the jump: the core starts it on its first motion update after the landing (the host's
        // flight watcher sees a bot about once a second, far too late to restart it without a stop). A chase or a follow
        // already waits there and goes on after its target: it is kept, not replaced by a run to a fixed point.
        MovementGeneratorType const under = bot->GetMotionMaster()->GetCurrentMovementGeneratorType();
        if (under != CHASE_MOTION_TYPE && under != FOLLOW_MOTION_TYPE &&
            ai::RunDoorPoint(ai, bot, 0, end.x, end.y, end.z, true, getName().c_str()))
        {
            LogMovementReason(ai, bot, getName().c_str(), "MovePoint", bot->GetMapId(), end.x, end.y, end.z);
        }
    }
    if (inPlace)
    {
        // A bot standing in a fight keeps its chase under the jump (it resumes after the landing); any other move stops.
        MovementGeneratorType const held = bot->GetMotionMaster()->GetCurrentMovementGeneratorType();
        if (held != CHASE_MOTION_TYPE && held != FOLLOW_MOTION_TYPE)
            ai->StopMoving();
        // The client only shows a jump it gets a spline for, and the core refuses a jump without horizontal speed: a
        // jump in place lands a hair in front of the bot, on its own floor. The bot's server height often comes from its
        // last path points, a little above the real floor: the landing is settled onto the floor like a running jump's,
        // or the jump ended in the air (the client played the landing early, then dropped the bot to the floor).
        float const o = bot->GetOrientation();
        float lx = bot->GetPositionX() + 0.05f * cos(o);
        float ly = bot->GetPositionY() + 0.05f * sin(o);
        float const z = bot->GetPositionZ();
        float lz = z + 0.5f;
        bot->UpdateAllowedPositionZ(lx, ly, lz);
        // No floor found leaves the search height untouched, half a yard up: the jump would end in the air. A floor missed
        // under a building (see the running jump) answers far below. Both keep the bot's own height.
        if (lz > z + 0.45f || lz < z - kMaxWaypointDrop)
            lz = z;
        landing = WorldPosition(bot->GetMapId(), lx, ly, lz);
    }

    // A jump that hit something ends above the floor: the landing block then simulates the drop from there.
    if (!goodLanding)
        ai->SetFallAfterJump();

    // The flight time, not the horizontal speed: MoveJump derives the spline's duration from the 3D distance, so a speed
    // makes a landing below the take-off fly longer and arc higher than the jump it stands for. With the duration the
    // spline follows the same parabola the landing was computed on, at any drop; the core's 50 yd/s speed cap must not
    // apply either. The arc never goes above the jump's own apex, a player's jump height: a long drop otherwise arcs up.
    float const apex = std::max(1.0f, vSpeed * vSpeed / (2.0f * 19.2911f));
    Milliseconds const airTime = Milliseconds(ai::JumpArc::SplineDurationMs(timeToLand));
    bot->GetMotionMaster()->MoveJump(EVENT_JUMP, landing.ToPosition(), airTime, {}, apex, {}, false, true);

    // The landing animation, timed per model: each race and sex has its own, of its own length, and the client's own end
    // of a jump does not always fit it either. Seen in game, running:
    //   male tauren: the running landing fits 30 ms early; female tauren, night elf, undead: at the touchdown;
    //   human: 30 ms early; orc: none (its running landing looked like a stop, its own standing one is fine);
    //   gnome male, troll: fine as they are.
    // Running jumps play the jump-land-run animation; offsets are from the touchdown. A standing jump keeps the client's own
    // landing: a jump-end animation sent near its touchdown left some bots hanging in the air in the client.
    struct LandAnim { uint8 race; uint8 gender; bool runPlay; int32 runOffsetMs; };
    static constexpr LandAnim kLandAnims[] = {
        { RACE_TAUREN,        GENDER_MALE,   true,  -30 },
        { RACE_TAUREN,        GENDER_FEMALE, true,    0 },
        { RACE_NIGHTELF,      GENDER_MALE,   true,    0 },
        { RACE_NIGHTELF,      GENDER_FEMALE, true,    0 },
        { RACE_UNDEAD_PLAYER, GENDER_MALE,   true,    0 },
        { RACE_UNDEAD_PLAYER, GENDER_FEMALE, true,    0 },
        { RACE_ORC,           GENDER_MALE,   false,   0 },
        { RACE_ORC,           GENDER_FEMALE, false,   0 },
        { RACE_HUMAN,         GENDER_MALE,   true,  -30 },
        { RACE_HUMAN,         GENDER_FEMALE, true,  -30 },
        { RACE_GNOME,         GENDER_MALE,   true,    0 },
    };
    LandAnim anim = { 0, 0, true, 0 };   // every other model: the landing at the touchdown
    for (LandAnim const& row : kLandAnims)
        if (row.race == bot->GetRace() && row.gender == bot->GetNativeGender())
            anim = row;
    Player* const jumper = bot;
    bool const ownShape = !bot->IsMounted() && bot->GetShapeshiftForm() == FORM_NONE;
    auto playLanding = [&](Emote emote, int32 offsetMs)
    {
        bot->m_Events.AddEventAtOffset([jumper, emote]()
        {
            if (jumper->IsAlive() && !jumper->IsMounted())
                jumper->HandleEmoteCommand(emote);
        }, Milliseconds(std::max<int64>(0, int64(airTime.count()) + offsetMs)));
    };

    // A running bot's run waits under the jump. The core would restart it only on the motion update after the jump ends, and the
    // client shows the landing as a stop until then: the run takes over just before the touchdown instead, timed by the bot's
    // own event queue (each world tick). The jump starts now, so the hand-over is timed from its real start.
    if (!inPlace && ai->HasRunOnAfterJump())
    {
        bot->GetMotionMaster()->Update(0);
        Milliseconds const handOver(std::max<int64>(0, int64(airTime.count()) - 50));
        bot->m_Events.AddEventAtOffset([jumper]()
        {
            MotionMaster* mm = jumper->GetMotionMaster();
            if (mm->GetCurrentMovementGeneratorType() != EFFECT_MOTION_TYPE)
                return;   // the jump is over or something replaced it
            mm->Remove(EFFECT_MOTION_TYPE);
            mm->Update(0);   // the run under it starts here, from the jump's last inches
        }, handOver);
        if (anim.runPlay && ownShape)
            playLanding(EMOTE_ONESHOT_JUMPLANDRUN, anim.runOffsetMs);
    }

    if (ai->HasStrategy("debug", BotState::BOT_STATE_NON_COMBAT))
    {
        std::string text = "Jump: distance: " + std::to_string(distanceToLand) + " speed: " + std::to_string(hSpeed);
        bot->Say(text, (bot->GetTeam() == ALLIANCE ? LANG_COMMON : LANG_ORCISH));
    }

    return true;
}

bool JumpAction::CanJumpFromHere(ai::JumpSearchMeter& meter, const WorldPosition& src, const WorldPosition& dest, WorldPosition& possibleLanding, Unit* jumper, float& requiredSpeed, float maxDistance, int firstDirection, int directions)
{
    float jumpAngle;
    float const speeds[] = { jumper->GetSpeed(MOVE_WALK), jumper->GetSpeedRate(MOVE_RUN) * sPlayerbotAIConfig.jumpHSpeed };
    ai::JumpSearchResume straight; // the straight direction is always asked first
    return ai::JumpDirectionsFrom(meter, firstDirection > 0 ? directionResume : straight, directions, [&](int direction, int gait)
    {
        int const i = firstDirection + direction;
        if (!CanJumpTo(meter, src, dest, possibleLanding, jumpAngle, jumper, speeds[gait], maxDistance, i, 1, true))
            return false;
        requiredSpeed = speeds[gait];
        return true;
    });
}

WorldPosition JumpAction::GetPossibleJumpStartFor(ai::JumpSearchMeter& meter, const WorldPosition& src, const WorldPosition& dest, WorldPosition& possibleLanding, Unit* jumper, float &requiredSpeed, float distanceTo, float distanceFrom)
{
    if (!src || !dest)
        return WorldPosition();

    if (src.GetMapId() != dest.GetMapId())
        return WorldPosition();

    if (src.fDist(dest) > sPlayerbotAIConfig.sightDistance)
        return WorldPosition();

    float jumpAngle;
    // try the jump straight at the destination from where at
    if (CanJumpFromHere(meter, src, dest, possibleLanding, jumper, requiredSpeed, distanceFrom, 0, 1))
        return src;

    // go on where the last try stopped, before the other searches use the time up
    if (directionResume.stopped && CanJumpFromHere(meter, src, dest, possibleLanding, jumper, requiredSpeed, distanceFrom, 1, ai::kJumpDirections - 1))
        return src;

    // try find a closer point
    if (!meter.MaySearch())
        return WorldPosition();
    std::vector<WorldPosition> path = dest.GetPathStepFrom(src, jumper);

    // no path found closer to it...
    if (path.empty() || path.size() == 2)
    {
        sLog.outDetail("%s: Jump Fail! Can't pathfind closer!", (jumper->GetName().c_str()));
        path.clear();
    }

    float pathLength = src.GetPathLength(path);
    for (auto& p : path)
    {
        if (meter.Cut() || p.fDist(src) > distanceTo)
            break;

        // try slow jump
        if (CanJumpTo(meter, p, dest, possibleLanding, jumpAngle, jumper, bot->GetSpeed(MOVE_WALK), distanceFrom))
        {
            requiredSpeed = bot->GetSpeed(MOVE_WALK);
            return p;
        }
        else
        {
            // try fast jump
            if (CanJumpTo(meter, p, dest, possibleLanding, jumpAngle, jumper, jumper->GetSpeedRate(MOVE_RUN) * sPlayerbotAIConfig.jumpHSpeed, distanceFrom))
            {
                requiredSpeed = jumper->GetSpeedRate(MOVE_RUN) * sPlayerbotAIConfig.jumpHSpeed;
                return p;
            }
            else
                continue;
        }
    }

    // the other directions from where at, as far as the try's own-spot searches last
    if (CanJumpFromHere(meter, src, dest, possibleLanding, jumper, requiredSpeed, distanceFrom, 1, ai::kJumpDirections - 1))
        return src;

    sLog.outDetail("%s: GetPossibleJumpStartFor Failed to find jump point!", (jumper->GetName().c_str()));
    return WorldPosition();
}

WorldPosition JumpAction::GetPossibleJumpStartForInRange(ai::JumpSearchMeter& meter, const WorldPosition& src, const WorldPosition& dest, WorldPosition& possibleLanding, Unit* jumper, float& requiredSpeed, float distanceTo, float distanceFrom)
{
    if (!src || !dest)
        return WorldPosition();

    if (src.GetMapId() != dest.GetMapId())
        return WorldPosition();

    if (src.fDist(dest) > sPlayerbotAIConfig.sightDistance)
        return WorldPosition();

    if (!meter.TimeLeft())
        return WorldPosition();

    float jumpAngle;
    // try the jump straight at the destination from where at
    if (CanJumpFromHere(meter, src, dest, possibleLanding, jumper, requiredSpeed, distanceFrom, 0, 1))
    {
        if (ai->HasStrategy("debug move", BotState::BOT_STATE_NON_COMBAT))
        {
            jumper->SummonCreature(VISUAL_WAYPOINT, src.getX(), src.getY(), src.getZ(), 0, TEMPSUMMON_TIMED_DESPAWN, Milliseconds(10000));
        }
        return src;
    }

    // go on where the last try stopped, before the other searches use the time up
    if (directionResume.stopped && CanJumpFromHere(meter, src, dest, possibleLanding, jumper, requiredSpeed, distanceFrom, 1, ai::kJumpDirections - 1))
        return src;

    // try find a point in range to jump from

    // some limitations
    /*if (range > 40.0f)
        range = 40.0f;
    if (range < 0.1f)
        range = 5.0f;*/

    std::vector<WorldPosition> jumpPoints;
    std::vector<WorldPosition> jumpLandings; // the landing found from each of them, same order

    float gx, gy, gz;
    gx = src.getX();
    gy = src.getY();
    gz = src.getZ();

    uint32 tries = 1;
    uint32 successes = 0;
    uint32 attempts = 0;
    float const maxRise = ai::JumpMaxRise(sPlayerbotAIConfig.jumpVSpeed);
    for (; tries < 500 && meter.TimeLeft(); ++tries)
    {
        WorldPosition randomPoint = src;
        Player const* jumperPlayer = jumper && jumper->IsPlayer() ? static_cast<Player const*>(jumper) : nullptr;
        if (randomPoint.GetReachableRandomPointOnGround(jumperPlayer, distanceTo))
        {
            WorldPosition p = randomPoint;
            gx = p.getX();
            gy = p.getY();
            gz = p.getZ();
            ++attempts;
            if (attempts >= 100)
                break;

            // too far under the destination to jump to it from here: no search needed
            if (!ai::JumpCanRiseTo(p.getZ(), dest.getZ(), maxRise))
                continue;

            if (!meter.MaySearch())
                break;

            // point is not reachable
            if (!CanWalkTo(src, p, jumper))
                continue;

            if (CanJumpTo(meter, p, dest, possibleLanding, jumpAngle, jumper, jumper->GetSpeedRate(MOVE_RUN) * sPlayerbotAIConfig.jumpHSpeed, distanceFrom))
            {
                requiredSpeed = jumper->GetSpeedRate(MOVE_RUN) * sPlayerbotAIConfig.jumpHSpeed;
                jumpPoints.push_back(p);
                jumpLandings.push_back(possibleLanding);
            }
            else
                continue;

            if (ai->HasStrategy("debug move", BotState::BOT_STATE_NON_COMBAT))
            {
                jumper->SummonCreature(VISUAL_WAYPOINT, gx, gy, gz, 0, TEMPSUMMON_TIMED_DESPAWN, Milliseconds(10000));
            }
            ++successes;
            if (successes >= 10)
                break;
        }
    }

    if (!jumpPoints.empty())
    {
        WorldPosition closest = src.closestSq(jumpPoints);
        if (ai->HasStrategy("debug move", BotState::BOT_STATE_NON_COMBAT))
        {
            Creature* wpCreature = bot->SummonCreature(15631, closest.getX(), closest.getY(), closest.getZ(), closest.getO(), TEMPSUMMON_TIMED_DESPAWN, Milliseconds(2000));
            if (wpCreature)
                wpCreature->SetObjectScale(0.2f);
        }

        // The landing found for it: searching it again could run out of the turn's time and lose the jump.
        for (size_t i = 0; i < jumpPoints.size(); ++i)
        {
            if (jumpPoints[i] == closest)
            {
                possibleLanding = jumpLandings[i];
                break;
            }
        }
        return closest;
    }

    // the other directions from where at, as far as the try's own-spot searches last
    if (CanJumpFromHere(meter, src, dest, possibleLanding, jumper, requiredSpeed, distanceFrom, 1, ai::kJumpDirections - 1))
        return src;

    sLog.outDetail("%s: GetPossibleJumpStartFor Failed to find jump point!", (jumper->GetName().c_str()));
    return WorldPosition();
}

bool AvoidEliteAction::Execute(Event& event)
{
    Unit* elite = AI_VALUE(Unit*, "dangerous elite");
    if (!elite)
        return false;

    // Straight away from the elite first, then fanning out to the sides.
    WorldPosition const from(elite);
    float const away = from.getAngleTo(WorldPosition(bot));
    float const stepYd = ai::ROAMING_ELITE_AVOID_YD + 15.0f;
    for (float turn : { 0.0f, 0.6f, -0.6f, 1.2f, -1.2f })
    {
        float const x = from.getX() + stepYd * cos(away + turn);
        float const y = from.getY() + stepYd * sin(away + turn);
        float z = bot->GetPositionZ();
        if (SameLevelFloorHeight(bot->GetMap(), x, y, bot->GetPositionZ(), z) &&
            MoveTo(bot->GetMapId(), x, y, z, false, false, false, true))
            return true;
    }
    return false;
}

// #947 (liquid r2/r3): a running unit the reach action would not chase (ai::RunnerChaseNow, the reach action's own read; it answers Stop:
// a bot in the liquid itself is walked out by the reach action and keeps the target) is no pick, in the finish pick, the tank's own
// pick, the tank assist and the DPS tournaments alike: the reach action stops the bot at the edge and drops the order, and the next pick
// would take the same unit again, so a mob that hits the healer was never reached (and the tank built no threat on its other mobs). A bot
// already in position (ranged in range and sight, melee in melee range and sight) is not vetoed: the reach action does not move it, and
// it hits the unit across or at the edge of the pool. Terrain is read for a running unit only.
bool ai::RunnerNotPicked(PlayerbotAI* ai, Player* bot, Unit* unit)
{
    if (!ai || !bot || !unit || !AttackersValue::IsRunningMob(unit))
        return false;
    bool const inLos = bot->IsWithinLOSInMap(unit, LINEOFSIGHT_ALL_CHECKS);
    bool const inPosition = ai->IsRanged(bot)
        ? ai::RangedApproachInPosition(bot->GetDistance(unit), ai->GetRange("spell"), inLos)
        : (inLos && bot->IsWithinMeleeRange(unit));
    // TortoiseBots.Run.RunnerGuard: a runner the bot may not walk to is no pick either.
    return ai::RunnerPickVetoed(inPosition, ai::RunnerChaseNow(bot, unit)) || ai::RunnerGuardStopsWalk(ai, bot, unit);
}
