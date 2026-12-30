#pragma once

// Magma guard for bot movement (RFC r3-19z20, step 22: the lead tank's idle
// "formation station" walk ended in the trogg-cave lava basin and the party
// followed it in; 5 deaths). The core hurts a player standing in magma with a
// flat 605-610 fire tick (Player::UpdateTerainEnvironmentFlags sets
// ENVIRONMENT_FLAG_IN_MAGMA, the mirror timer calls
// EnvironmentalDamage(DAMAGE_LAVA, EnvironmentalDamage.Min..Max)), which kills
// a level-16 bot on its first or second tick. The navmesh calls a shallow
// basin floor plain ground, so the path finder walks straight in.
//
// This header owns the pure rules, MovementAction::MoveTo2 and the formation
// station trigger own the terrain query, so the rules stay testable in
// tools/test_magma_hazard_policy.cpp. No core includes: the core's liquid
// values are mirrored below and pinned with static_asserts where the core
// headers are in scope (MovementActions.cpp).
//
// Magma only. Slime does no damage in this core (Player.cpp, the DAMAGE_SLIME
// tick is commented out), and refusing it would strand bots in Undercity.
// The swim hand-off is the exception (IsSlimeHazard, ClassifyLiquidHazard
// below): a hand-off route is a swim the route filter (SwimPathFits) already
// refuses through slime, so the hand-off samples every leg for slime exactly
// as for magma instead of taking it.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ai
{
    // GridMapDefines.h: MAP_LIQUID_TYPE_MAGMA (a type_flags bit).
    constexpr std::uint32_t kMagmaLiquidTypeFlag = 0x01;
    // GridMapDefines.h: MAP_LIQUID_TYPE_SLIME (a type_flags bit). Slime counts in the
    // DispatchMovement restore gate (a clamp sunk in slime needs a confirmed floor too)
    // and in the swim hand-off route guard (LiquidHazard); ordinary route refusal stays magma-only.
    constexpr std::uint32_t kSlimeLiquidTypeFlag = 0x04;
    // GridMapDefines.h GridMapLiquidStatus: LIQUID_MAP_WATER_WALK,
    // LIQUID_MAP_IN_WATER, LIQUID_MAP_UNDER_WATER.
    constexpr std::uint32_t kLiquidStatusWaterWalk = 0x02;
    constexpr std::uint32_t kLiquidStatusInWater = 0x04;
    constexpr std::uint32_t kLiquidStatusUnderWater = 0x08;

    // Spacing (yards) of the samples taken between two path points: the
    // magma lip in Ragefire Chasm is a few yards wide, a path corner can sit
    // either side of it.
    constexpr float kMagmaSampleStepYd = 2.0f;

    // At most this many samples between path points per route check; past it
    // only the path points themselves are looked at (the nearest 2 * 48 =
    // 96 yd of the route keep the 2 yd spacing). Worst case per MoveTo2: 1
    // lookup for the end point, 1 for the bot's own spot, 48 between points
    // and 1 per path point (ClipPath has already ended the route within
    // ReactDistance of its start); each lookup is one getLiquidStatus (a vmap
    // liquid query plus a static height query).
    constexpr std::size_t kMagmaMaxInteriorSamples = 48;

    // How long (seconds) a refused magma destination stays refused for a bot
    // without a new look, and the grid (yards) its point is rounded to.
    constexpr std::int64_t kMagmaRefusalSeconds = 10;
    constexpr float kMagmaRefusalGridYd = 2.0f;
    // A refused route is refused from memory only while the bot is still in
    // the same cell of this size: from anywhere else (a knockback to the safe
    // side, a step) the route is looked at again at once.
    constexpr float kMagmaRefusalOriginGridYd = 4.0f;

    // The core's rule for "in magma" (Player::UpdateTerainEnvironmentFlags):
    // the liquid there is magma and the point is under it, in it, or just on
    // its surface. `typeFlags` is GridMapLiquidData::type_flags, `status` the
    // GridMapLiquidStatus that getLiquidStatus returned.
    inline bool IsMagmaHazard(std::uint32_t typeFlags, std::uint32_t status)
    {
        if (!(typeFlags & kMagmaLiquidTypeFlag))
            return false;
        return (status & (kLiquidStatusUnderWater | kLiquidStatusInWater | kLiquidStatusWaterWalk)) != 0;
    }

    // The same rule for slime (round 2, Codex HIGH 2026-10-25): the liquid
    // there is slime and the point is under it, in it, or just on its
    // surface. The swim hand-off routes use it (see above), and so does the
    // DispatchMovement restore gate: a clamp sunk in slime is no safer a floor
    // signal than one sunk in magma, so the stair-workaround restore needs a
    // confirmed floor there as well. Ordinary route refusal stays magma-only.
    inline bool IsSlimeHazard(std::uint32_t typeFlags, std::uint32_t status)
    {
        if (!(typeFlags & kSlimeLiquidTypeFlag))
            return false;
        return (status & (kLiquidStatusUnderWater | kLiquidStatusInWater | kLiquidStatusWaterWalk)) != 0;
    }

    // One sampled guard's per-sample verdict: magma always, slime too when
    // `withSlime` (the 0x81, 0x1 and swim-out hand-off routes); ordinary moves
    // pass false and see exactly what IsMagmaHazard saw. Magma wins when both
    // bits are set (one liquid type per point in practice).
    enum class LiquidHazard
    {
        None,
        Magma,
        Slime,
    };

    inline LiquidHazard ClassifyLiquidHazard(std::uint32_t typeFlags, std::uint32_t status, bool withSlime)
    {
        if (IsMagmaHazard(typeFlags, status))
            return LiquidHazard::Magma;
        if (withSlime && IsSlimeHazard(typeFlags, status))
            return LiquidHazard::Slime;
        return LiquidHazard::None;
    }

    // Where the guard applies: bots on an instance map (dungeon or raid,
    // Map::IsDungeon). The movement layer runs for every bot on the server;
    // the open world keeps its old movement (no added terrain queries for the
    // random population, no refused grind or quest targets).
    inline bool MagmaGuardApplies(bool mapIsInstance)
    {
        return mapIsInstance;
    }

    // Instance maps whose liquid data carries magma: the .map MLIQ chunk (type
    // flag 0x01, or liquid entry 3 "Magma") on terrain, or the WMO liquid the
    // vmap query answers (the core's getLiquidStatus asks the vmaps first).
    // Only here, or on a map learned below, does the follow/chase guard spend
    // a terrain query at all. False positives only cost (the samples come back
    // dry). A map whose lava neither query can see (Dragonmaw Retreat 816, no
    // liquid in its .map tiles) gains nothing from the guard, so it is not
    // listed.
    // Data: a scan of the shipped data/maps found ADT magma on 808 only
    // (Hateforge Quarry); 389 (Ragefire Chasm, RFC first-bridge deaths
    // 2026-11-13, magma in the guard's own logs) and the classic lava
    // instances are listed from their lava. 249 (Onyxia's Lair) has no .map
    // tiles at all; its lair WMO group's vmap liquid is LiquidType 3 "Magma",
    // which is what the guard's query reads there. A map added later is
    // learned from its own liquid data by the caller instead
    // (MagmaRouteCheckAllowed below).
    inline bool MagmaMapLiquidListed(std::uint32_t mapId)
    {
        switch (mapId)
        {
            case 229:  // Blackrock Spire
            case 230:  // Blackrock Depths
            case 249:  // Onyxia's Lair
            case 389:  // Ragefire Chasm
            case 409:  // Molten Core
            case 469:  // Blackwing Lair
            case 808:  // Hateforge Quarry (Turtle)
                return true;
            default:
                return false;
        }
    }

    // #1265 (The Shaper's Terrace step 119): a route a bot standing in magma walks out by. DispatchMovement refused every lowered wet
    // waypoint more than 3 yd from the bot's own spot although the route check had allowed the whole way out, so a bot in a 17 yd pool was
    // refused every move and died. The way out is the LEADING wet run of the route: wet waypoints from its start until the first waypoint
    // whose launched z is dry. `dryWaypointSeen`: such a waypoint came before this one. A wet waypoint after a dry one is a new entry
    // (refused), and so is a wet LAST waypoint (a route that never leaves the magma). A bot that stands dry never walks out.
    inline bool WalkingOutOfMagma(bool botInMagma, bool dryWaypointSeen, bool lastWaypoint)
    {
        return botInMagma && !dryWaypointSeen && !lastWaypoint;
    }

    // Whether the follow/chase guards run on a map at all: the maps above, or
    // any map where a move's own magma check has already answered magma
    // (`mapSeenMagma` is the caller's per-map flag, set by MoveTo2's end-point
    // and route checks and by the melee ring). Elsewhere they cost nothing,
    // terrain queries included; a lava map missing from the list is learned by
    // a move order before the guard needs it, so it is never unguarded for a
    // check that costs per tick.
    inline bool MagmaRouteCheckAllowed(bool mapListed, bool mapSeenMagma)
    {
        return mapListed || mapSeenMagma;
    }

    // The follow/chase guard's per-bot re-check clock: the slot or goal last
    // checked is re-checked when it moved kMagmaRecheckYd or more, or when
    // kMagmaRecheckMs passed (the route starts at the bot, which may have
    // moved, and the world changes under a held bot).
    constexpr float kMagmaRecheckYd = 2.0f;
    constexpr std::uint32_t kMagmaRecheckMs = 1000;

    // `have`: a verdict was stored. `nowMs`/`lastMs` are WorldTimer::getMSTime()
    // values (uint32, wrap-safe).
    inline bool MagmaRecheckDue(bool have, float x, float y, float lastX, float lastY,
        std::uint32_t nowMs, std::uint32_t lastMs)
    {
        if (!have)
            return true;
        if (static_cast<std::uint32_t>(nowMs - lastMs) >= kMagmaRecheckMs)
            return true;
        float const dx = x - lastX;
        float const dy = y - lastY;
        return dx * dx + dy * dy >= kMagmaRecheckYd * kMagmaRecheckYd;
    }

    // A bot's memory of the last destination the guard refused: the same
    // destination (same map, same 2 yd cell) is refused again without terrain
    // queries until `until` (wall-clock seconds).
    // A route refusal also keeps the bot's origin cell (`hasOrigin`): the
    // memory then holds only while the bot is still there. An end point in
    // magma is refused from anywhere (no origin).
    struct MagmaRefusal
    {
        bool set = false;
        std::uint32_t mapId = 0;
        std::int32_t cellX = 0, cellY = 0, cellZ = 0;
        bool hasOrigin = false;
        std::int32_t originX = 0, originY = 0, originZ = 0;
        std::int64_t until = 0;
    };

    inline std::int32_t MagmaGridCell(float v, float grid)
    {
        if (v != v)
            return 0;
        return static_cast<std::int32_t>(std::floor(v / grid));
    }

    inline std::int32_t MagmaRefusalCell(float v)
    {
        return MagmaGridCell(v, kMagmaRefusalGridYd);
    }

    // An end point in magma: refused from anywhere.
    inline MagmaRefusal MagmaRefusalFor(std::uint32_t mapId, float x, float y, float z, std::int64_t now)
    {
        MagmaRefusal r;
        r.set = true;
        r.mapId = mapId;
        r.cellX = MagmaRefusalCell(x);
        r.cellY = MagmaRefusalCell(y);
        r.cellZ = MagmaRefusalCell(z);
        r.until = now + kMagmaRefusalSeconds;
        return r;
    }

    // A route into magma: refused from this origin only.
    inline MagmaRefusal MagmaRouteRefusalFor(std::uint32_t mapId, float x, float y, float z,
        float fromX, float fromY, float fromZ, std::int64_t now)
    {
        MagmaRefusal r = MagmaRefusalFor(mapId, x, y, z, now);
        r.hasOrigin = true;
        r.originX = MagmaGridCell(fromX, kMagmaRefusalOriginGridYd);
        r.originY = MagmaGridCell(fromY, kMagmaRefusalOriginGridYd);
        r.originZ = MagmaGridCell(fromZ, kMagmaRefusalOriginGridYd);
        return r;
    }

    // Whether a move from (fromX, fromY, fromZ) to (mapId, x, y, z) at `now`
    // is refused from memory.
    inline bool MagmaRefusalActive(MagmaRefusal const& r, std::uint32_t mapId, float x, float y, float z,
        float fromX, float fromY, float fromZ, std::int64_t now)
    {
        if (!(r.set && now < r.until && r.mapId == mapId &&
                r.cellX == MagmaRefusalCell(x) && r.cellY == MagmaRefusalCell(y) && r.cellZ == MagmaRefusalCell(z)))
            return false;
        if (!r.hasOrigin)
            return true;
        return r.originX == MagmaGridCell(fromX, kMagmaRefusalOriginGridYd) &&
            r.originY == MagmaGridCell(fromY, kMagmaRefusalOriginGridYd) &&
            r.originZ == MagmaGridCell(fromZ, kMagmaRefusalOriginGridYd);
    }

    // A follower's follow slot, or a chaser's chase goal, whose MOVE point is
    // magma (the core lowers a server-moved point with
    // UpdateAllowedPositionZ, so over a thin floor above liquid it answers
    // liquid level - 2), or a route to it that walks into magma after dry
    // ground: the engine's follow or chase move is not taken. Neither
    // generator samples the terrain, and both goals come off the navmesh,
    // which calls a shallow lava shelf plain ground (RFC first-bridge deaths
    // 2026-11-13: the Ragefire Chasm follow slot landed on a shelf 0.1-0.4 yd
    // under the lava surface, 605 a tick). The movement layer then walks a
    // dry navmesh point instead of holding (MovementActions.cpp,
    // ai::MagmaAtMoveZ / DryNavmeshPoint) and holds only when none exists. A
    // bot already standing in magma is never held there: it walks out first,
    // so its own spot is not a reason to hold and the caller leaves the goal
    // alone.
    inline bool FollowSlotHolds(bool guard, bool slotInMagma, bool routeInMagma)
    {
        if (!guard)
            return false;
        return slotInMagma || routeInMagma;
    }

    // What the follow guard's fallback does when no dry navmesh point exists
    // (MovementActions.cpp, HoldFollowOutOfMagma; the dry-point walk runs
    // before this plan).
    enum class MagmaFollowAction
    {
        FollowUpstream,  // the slot is dry: the native follow runs untouched
        HoldOnTarget,    // the slot is wet, the target dry: follow the target itself (distance 0)
        HoldInPlace,     // the slot and the target's own spot are wet: stop here
        RestoreFollow,   // the slot cleared after a module walk or a distance-0 follow: re-dispatch the native follow at the caller's distance
    };

    // `engaged`: a HoldOnTarget re-pointed the running follow at distance 0.
    // The engine follow keeps its distance through the
    // FOLLOW_MOTION_TYPE early return, so clearing the slot alone would leave
    // the follower parked on the master (round 4 regression): the caller must
    // send a fresh MoveFollow with the original distance and angle.
    inline MagmaFollowAction PlanMagmaFollow(bool slotInMagma, bool targetInMagma, bool engaged)
    {
        if (!slotInMagma)
            return engaged ? MagmaFollowAction::RestoreFollow : MagmaFollowAction::FollowUpstream;
        return targetInMagma ? MagmaFollowAction::HoldInPlace : MagmaFollowAction::HoldOnTarget;
    }

    // A commander task's walk nudge (a plain core MovePoint to its standing
    // point, BotCommands NudgeTaskWalk) on an instance map waits while the
    // bot's magma refusal memory on this map is still in its window, or when the
    // standing point itself is in magma: otherwise the nudge walks the bot
    // where MoveTo2 refused to. The memory alone decides, not the last try's
    // fail reason: MoveTo2 resets that reason on every try (the action log's
    // note), so a later try that failed otherwise cleared it, and the nudge then
    // walked across the magma (Codex review 2026-10-23).
    inline bool MagmaNudgeBlocked(bool guardApplies, MagmaRefusal const& r, std::uint32_t mapId,
        std::int64_t now, bool standInMagma)
    {
        if (!guardApplies)
            return false;
        if (standInMagma)
            return true;
        return r.set && r.mapId == mapId && now < r.until;
    }

    struct MagmaPoint
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
    };

    // The point the core chase generator is handed: `distance` from the target
    // at `angle` off the target's facing (TargetedMovementGenerator's
    // m_fOffset/m_fAngle, the pair ChaseTo passes to MoveChase; the generator
    // adds both bounding radii to the offset, so the caller passes that
    // effective distance). A zero distance is a melee chase: the core picks an
    // attack point on the melee ring below and ignores the angle. The magma
    // guard must plan against THIS point: a point derived from the bot's side
    // of the target is dry while an angled or behind slot at the same distance
    // sits in the lava.
    inline MagmaPoint ChaseGoalPoint(float targetX, float targetY, float targetOrientation, float distance,
        float angle)
    {
        MagmaPoint goal;
        goal.x = targetX;
        goal.y = targetY;
        if (!(distance > 0.0f))
            return goal;
        float const slot = targetOrientation + angle;
        goal.x = targetX + distance * std::cos(slot);
        goal.y = targetY + distance * std::sin(slot);
        return goal;
    }

    // A zero-offset (melee) chase has no angle to check: the core asks
    // Unit::GetRandomAttackPoint for a point between the two bounding radii and
    // the target radius plus the attacker's combat reach (GetMeleeReach) out
    // from the target, at the attacker's bearing plus a random spread. Any
    // bearing of that ring can be picked, so the guard samples it at eight
    // fixed world bearings on the outer radius, the farthest the core can go.
    // Accepted limit: one point per bearing and only on the outer radius. A
    // lava sliver between two sample bearings, and an inner point (the core
    // may draw as close as the two bounding radii) that the outer sample
    // misses, go unchecked; sampling the spokes and the inner ring would cost
    // a route calculation per bearing.
    constexpr int kMeleeRingSamples = 8;
    constexpr float kTwoPi = 6.28318530717958647692f;

    inline float MeleeRingAngle(int index)
    {
        return static_cast<float>(index) * (kTwoPi / static_cast<float>(kMeleeRingSamples));
    }

    inline MagmaPoint MeleeRingPoint(float targetX, float targetY, float radius, int index)
    {
        MagmaPoint point;
        float const angle = MeleeRingAngle(index);
        point.x = targetX + radius * std::cos(angle);
        point.y = targetY + radius * std::sin(angle);
        return point;
    }

    enum class MeleeRingStep
    {
        KeepRandom,  // no bearing is magma: the core keeps its random pick
        ChaseAngle,  // mixed: chase the dry bearing nearest the bot
        Hold,        // every bearing is magma: do not chase at all
    };

    struct MeleeRingPlan
    {
        MeleeRingStep step = MeleeRingStep::KeepRandom;
        int index = 0;       // the dry bearing to chase (ChaseAngle)
        float angle = 0.0f;  // that bearing, world radians around the target
    };

    // `inMagma` holds the eight ring samples' verdict; `botBearing` is the
    // world bearing from the target to the bot (WorldObject::GetAngle). All
    // dry: keep whatever the core would pick. All wet: hold, a random pick is
    // a lava death. Mixed: the dry bearing nearest the bot's own, so the chase
    // stays on the side the bot already stands on instead of crossing the
    // target.
    inline MeleeRingPlan PlanMeleeRing(bool const (&inMagma)[kMeleeRingSamples], float botBearing)
    {
        MeleeRingPlan plan;
        botBearing = std::fmod(botBearing, kTwoPi);
        if (botBearing < 0.0f)
            botBearing += kTwoPi;
        int dry = 0;
        for (int i = 0; i < kMeleeRingSamples; ++i)
            if (!inMagma[i])
                ++dry;
        if (dry == kMeleeRingSamples)
            return plan;
        if (dry == 0)
        {
            plan.step = MeleeRingStep::Hold;
            return plan;
        }
        plan.step = MeleeRingStep::ChaseAngle;
        float best = -1.0f;
        for (int i = 0; i < kMeleeRingSamples; ++i)
        {
            if (inMagma[i])
                continue;
            float delta = std::fabs(MeleeRingAngle(i) - botBearing);
            if (delta > kTwoPi / 2.0f)
                delta = kTwoPi - delta;
            if (best < 0.0f || delta < best)
            {
                best = delta;
                plan.index = i;
                plan.angle = MeleeRingAngle(i);
            }
        }
        return plan;
    }

    // The verdict on a route. `cut` true: it walks into magma after dry
    // ground (MoveTo2 then refuses the whole move and dispatches nothing);
    // `keepPoints`, `addPoint` and `point` say where the dry part ends (the
    // first `keepPoints` path points, then the last dry sample between two
    // path points when `addPoint`), for the log and the tests.
    struct MagmaPathCut
    {
        bool cut = false;
        std::size_t keepPoints = 0;
        bool addPoint = false;
        MagmaPoint point;
    };

    // How many samples lie strictly between two path points `length` yards
    // apart, at most kMagmaSampleStepYd apart.
    inline std::size_t MagmaInteriorSamples(float length)
    {
        if (!(length > kMagmaSampleStepYd))
            return 0;
        return static_cast<std::size_t>(std::ceil(length / kMagmaSampleStepYd)) - 1;
    }

    // How far (yards) the interior-sample budget reaches at full density:
    // kMagmaMaxInteriorSamples samples at kMagmaSampleStepYd spacing. A route
    // longer than this needs more interior samples than the budget holds, past
    // which only the path points are looked at. The swim hand-off refuses such
    // a route (Codex HIGH 2026-10-25) instead of checking it sparsely; other
    // callers keep the shared budget as is.
    constexpr float kMagmaFullSampleCoveredYd = kMagmaMaxInteriorSamples * kMagmaSampleStepYd;

    // Whether the route `line` (first point the bot's spot) is too long to
    // check at the guard's full density: its total length exceeds what the
    // interior-sample budget covers, past which only path points are looked
    // at, so slime/magma between two safe late waypoints would be missed.
    inline bool MagmaRouteTooLongToCheck(std::vector<MagmaPoint> const& line)
    {
        float total = 0.0f;
        for (std::size_t i = 1; i < line.size(); ++i)
        {
            float const dx = line[i].x - line[i - 1].x;
            float const dy = line[i].y - line[i - 1].y;
            float const dz = line[i].z - line[i - 1].z;
            total += std::sqrt(dx * dx + dy * dy + dz * dz);
            if (total > kMagmaFullSampleCoveredYd)
                return true;
        }
        return false;
    }

    // The route from `start` (the bot) along `path`, sampled at each path
    // point and every kMagmaSampleStepYd between them (at most
    // `maxInteriorSamples` of those, nearest the bot first), is cut at its
    // first magma sample. A bot already standing in magma walks out first:
    // the leading run of magma samples is not a cut (only magma after dry
    // ground is). A route that never leaves magma is no cut either (the
    // destination check refuses a magma end point before this runs).
    template <typename InMagma>
    MagmaPathCut CutPathBeforeMagma(MagmaPoint const& start, std::vector<MagmaPoint> const& path, InMagma inMagma,
        std::size_t maxInteriorSamples = kMagmaMaxInteriorSamples)
    {
        MagmaPathCut result;
        std::size_t budget = maxInteriorSamples;
        bool dry = !inMagma(start);
        MagmaPoint lastSafe = start;
        MagmaPoint prev = start;
        for (std::size_t i = 0; i < path.size(); ++i)
        {
            MagmaPoint const& next = path[i];
            float const dx = next.x - prev.x, dy = next.y - prev.y, dz = next.z - prev.z;
            float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
            std::size_t const interior = MagmaInteriorSamples(length);
            std::size_t const taken = interior < budget ? interior : budget;
            budget -= taken;
            for (std::size_t k = 0; k <= taken; ++k)
            {
                bool const atPoint = k == taken;
                MagmaPoint sample = next;
                if (!atPoint)
                {
                    float const t = static_cast<float>(k + 1) / static_cast<float>(interior + 1);
                    sample.x = prev.x + dx * t;
                    sample.y = prev.y + dy * t;
                    sample.z = prev.z + dz * t;
                }
                if (inMagma(sample))
                {
                    if (dry)
                    {
                        result.cut = true;
                        result.keepPoints = i;
                        // The last safe sample is a path point already kept
                        // (or the bot's own spot) unless it lies inside this
                        // segment.
                        result.addPoint = k > 0;
                        result.point = lastSafe;
                        return result;
                    }
                    continue;
                }
                dry = true;
                lastSafe = sample;
            }
            prev = next;
        }
        return result;
    }

    // #1265: every stretch of magma on a route walked from `start` (dry or already in it), measured along the route with the same samples as
    // CutPathBeforeMagma. A stretch runs to the first dry sample after it, or the route's end. All of them count: a short lip in front of a pool
    // is not the whole route.
    struct MagmaStretches
    {
        bool found = false;
        float longestYd = 0.0f;
        float sumYd = 0.0f;
        bool endsWet = false;   // the route's last sample is in it
        MagmaPoint at;      // the first sample of the longest stretch
        std::vector<MagmaPoint> edges;  // the first and the last sample of every stretch
    };

    template <typename InMagma>
    MagmaStretches RouteMagmaStretches(MagmaPoint const& start, std::vector<MagmaPoint> const& path, InMagma inMagma,
        std::size_t maxInteriorSamples = kMagmaMaxInteriorSamples)
    {
        MagmaStretches result;
        std::size_t budget = maxInteriorSamples;
        MagmaPoint prev = start;
        float travelled = 0.0f;
        bool inStretch = inMagma(start);
        float begin = 0.0f, yd = 0.0f;
        MagmaPoint first = start, last = start;
        auto const close = [&]()
        {
            result.edges.push_back(first);
            result.edges.push_back(last);
            result.sumYd += yd;
            if (!result.found || yd > result.longestYd)
            {
                result.longestYd = yd;
                result.at = first;
            }
            result.found = true;
            inStretch = false;
        };
        for (std::size_t i = 0; i < path.size(); ++i)
        {
            MagmaPoint const& next = path[i];
            float const dx = next.x - prev.x, dy = next.y - prev.y, dz = next.z - prev.z;
            float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
            std::size_t const interior = MagmaInteriorSamples(length);
            std::size_t const taken = interior < budget ? interior : budget;
            budget -= taken;
            for (std::size_t k = 0; k <= taken; ++k)
            {
                bool const atPoint = k == taken;
                MagmaPoint sample = next;
                float t = 1.0f;
                if (!atPoint)
                {
                    t = static_cast<float>(k + 1) / static_cast<float>(interior + 1);
                    sample.x = prev.x + dx * t;
                    sample.y = prev.y + dy * t;
                    sample.z = prev.z + dz * t;
                }
                float const at = travelled + length * t;
                if (inMagma(sample))
                {
                    if (!inStretch)
                    {
                        inStretch = true;
                        begin = at;
                        first = sample;
                    }
                    last = sample;
                    yd = at - begin;
                }
                else if (inStretch)
                {
                    yd = at - begin; // to the first dry sample
                    close();
                }
            }
            travelled += length;
            prev = next;
        }
        if (inStretch)
        {
            result.endsWet = true;
            close();
        }
        return result;
    }

    // ---- the one rule of a walk through magma (#1265) ----
    // The same function decides whether a walk may START and whether a walk under way may GO ON, over the route that is walked: a walk whose
    // magma ahead is at most its limit and that ends on dry ground is finished, never turned back in the middle (turning back and starting again
    // had no end). The limit is 4 yd for a chase and any other walk, 15 yd for following the leader (a stream on his way) when the bot has the
    // health for it.
    constexpr float kMagmaChaseCrossYd = 4.0f;
    constexpr float kMagmaFollowCrossYd = 15.0f;
    // ForeverCore's lava tick: a tenth of the player's maximum health, once a second (Player::UpdateMirrorTimers, FIRE_TIMER).
    constexpr float kMagmaTickHealthShare = 0.10f;

    // `underWay`: the walk is being judged while the bot walks it. Its samples start at another phase than the start's did, so one sample step
    // more is allowed: the same walk must not pass at the start and fail at the first contact.
    inline bool MagmaWalkAllowed(MagmaStretches const& ahead, float limitYd, bool underWay)
    {
        return !ahead.endsWet && ahead.sumYd <= limitYd + (underWay ? kMagmaSampleStepYd : 0.0f);
    }

    // The speed a follow really moves at, for the health it costs: the core's follow copies the leader's walking
    // (FollowMovementGenerator, init.SetWalk(target->IsWalking())), and a walking follower takes almost three times the ticks of a running one.
    inline float MagmaFollowSpeed(bool leaderWalks, bool botWalks, float walkYdS, float runYdS)
    {
        return leaderWalks || botWalks ? walkYdS : runYdS;
    }

    // The follow rule: the walk rule with the follow limit, and the health to pay for it: the expected damage of the magma ahead is below half
    // of the present health to start, and below the present health to go on (he is in it: going back costs too).
    inline bool MagmaFollowAllowed(MagmaStretches const& ahead, float speedYdS, std::uint32_t health, std::uint32_t maxHealth, bool underWay)
    {
        if (!MagmaWalkAllowed(ahead, kMagmaFollowCrossYd, underWay))
            return false;
        if (!ahead.found)
            return true;
        if (!(speedYdS > 0.1f))
            return false;
        float const expected = ahead.sumYd / speedYdS * kMagmaTickHealthShare * static_cast<float>(maxHealth);
        return expected < static_cast<float>(health) * (underWay ? 1.0f : 0.5f);
    }

    // The retry cap: a walk the rule refuses at its first contact is turned back by the leave-the-magma reaction, and the same walk may be
    // ordered again. After three turn-backs at the same place within 60 s no walk into that magma is started for 30 s.
    constexpr int kMagmaTurnBackMax = 3;
    constexpr std::uint32_t kMagmaTurnBackWindowMs = 60000;
    constexpr std::uint32_t kMagmaTurnBackRestMs = 30000;
    constexpr float kMagmaTurnBackPlaceYd = 10.0f;

    struct MagmaTurnBacks
    {
        int count = 0;
        bool resting = false;
        std::uint32_t mapId = 0;
        float x = 0.0f, y = 0.0f;
        std::uint32_t firstMs = 0, restMs = 0;

        bool Near(std::uint32_t map, float px, float py) const
        {
            return map == mapId && (px - x) * (px - x) + (py - y) * (py - y) <= kMagmaTurnBackPlaceYd * kMagmaTurnBackPlaceYd;
        }
        bool Resting(std::uint32_t nowMs) const { return resting && nowMs - restMs < kMagmaTurnBackRestMs; }
        // A walk whose magma is at (px, py) is not started while its place rests.
        bool Bars(std::uint32_t nowMs, std::uint32_t map, float px, float py) const { return Resting(nowMs) && Near(map, px, py); }
        // A route is barred by any of its wet stretches, entered from either end, not only by the longest one.
        bool Bars(std::uint32_t nowMs, std::uint32_t map, MagmaStretches const& route) const
        {
            for (MagmaPoint const& edge : route.edges)
                if (Bars(nowMs, map, edge.x, edge.y))
                    return true;
            return false;
        }
        // The leave-the-magma reaction took the bot back from (px, py): once per exit it starts. True when this one starts the rest.
        bool Note(std::uint32_t nowMs, std::uint32_t map, float px, float py)
        {
            if (Resting(nowMs))
                return false;
            resting = false;
            if (count == 0 || !Near(map, px, py) || nowMs - firstMs > kMagmaTurnBackWindowMs)
            {
                count = 0;
                mapId = map;
                x = px;
                y = py;
                firstMs = nowMs;
            }
            if (++count < kMagmaTurnBackMax)
                return false;
            count = 0;
            resting = true;
            restMs = nowMs;
            return true;
        }
    };

    // The follow outside the instance guard, by what lies at the follow slot and on the way (the follow action reads both):
    enum class MagmaFollowStep
    {
        Native,     // the core follow as before
        Keep,       // in the magma on a walk the follow already re-pointed: that walk goes on
        Beside,     // the slot is in it: walk to the dry point beside the leader instead
        Wait,       // no way the rule takes: stand on dry ground until there is one
    };

    // `refused`: the walk rule (or a resting place) refuses the way to the goal, the slot or the point beside the leader.
    inline MagmaFollowStep PlanFollowAtMagma(bool botWet, bool engaged, bool slotWet, bool besideFound, bool refused)
    {
        if (botWet && engaged)
            return MagmaFollowStep::Keep;
        if ((slotWet && !besideFound) || (!botWet && refused))
            return botWet ? MagmaFollowStep::Native : MagmaFollowStep::Wait;
        return slotWet ? MagmaFollowStep::Beside : MagmaFollowStep::Native;
    }

    // The nearest dry floor beside the leader, for a follow slot that is in the magma: rings of 1 to 4 yd, eight bearings, the slot's side first.
    // `floorAt(x, y, z)` answers whether there is floor on the leader's level there (and its height), `wetAt(x, y, z)` whether it is in magma.
    template <typename FloorAt, typename WetAt>
    bool FindDryBesideLeader(float leaderX, float leaderY, float leaderZ, float slotBearing, FloorAt floorAt, WetAt wetAt, float& x, float& y,
        float& z)
    {
        static constexpr int kTurns[8] = { 0, 1, -1, 2, -2, 3, -3, 4 };
        for (float radius = 1.0f; radius <= 4.0f; radius += 1.0f)
            for (int turn : kTurns)
            {
                float const angle = slotBearing + static_cast<float>(turn) * (kTwoPi / 8.0f);
                float const px = leaderX + radius * std::cos(angle);
                float const py = leaderY + radius * std::sin(angle);
                float pz = leaderZ;
                if (!floorAt(px, py, pz) || wetAt(px, py, pz))
                    continue;
                x = px;
                y = py;
                z = pz;
                return true;
            }
        return false;
    }

    // The melee chase holds when the key is on, the bot stands dry and the walk rule refuses the chase's route (more than
    // kMagmaChaseCrossYd of magma, or an end in it). Key off: never (the chase decides as before).
    inline bool MagmaChaseRouteHeld(bool keyOn, bool botDry, MagmaStretches const& magma)
    {
        return keyOn && botDry && !MagmaWalkAllowed(magma, kMagmaChaseCrossYd, false);
    }

    // Where the melee chase route is read at all: on a map that has magma, and there with the key on in instances (MagmaGuardApplies), for a bot
    // that has just walked out of a liquid (`personal`, RunnerLiquidPolicy.h ExitLatch::ChaseGuardOn) on every map: outdoor lava kills as fast.
    inline bool MagmaChaseRouteReadApplies(bool personal, bool mapIsInstance, bool mapHasMagma)
    {
        return mapHasMagma && (personal || MagmaGuardApplies(mapIsInstance));
    }

    // DispatchMovement rewrites each path point with UpdateAllowedPositionZ; over a thin floor above WMO
    // magma the core answers liquid level - 2 (GetWaterOrGroundLevel, swim=true, on LIQUID_MAP_ABOVE_WATER),
    // which is inside the magma (Dragonmaw Retreat r39s2/r41s2, specs/dmr-step453.md). Keep the navmesh
    // floor then — but only when the core's COLLISION (vmap) height query confirms a real floor at the
    // navmesh point (round 1): a bridged/eroded navmesh point over an open hole reads dry but has no
    // floor, so restoring its z would float the bot; a polygon a little above open lava reads dry but
    // the bot would walk on the lava surface.
    inline bool KeepNavmeshZOverMagma(bool guardApplies, bool lowered, bool clampedInMagma, bool navmeshInMagma,
        bool floorConfirmed)
    {
        return guardApplies && lowered && clampedInMagma && !navmeshInMagma && floorConfirmed;
    }
    // The crypt-stair large-drop workaround (MovementActions.cpp) keeps the
    // navmesh z whenever the clamp dropped more than kMaxWaypointDrop. It keeps
    // that behaviour only when the ORIGINAL clamp is neither in magma nor in
    // slime: a big drop into either means the navmesh point may itself sit
    // over a hole or an open liquid pool, so only the confirmed-floor path
    // may restore. Pure, so the policy test owns the table.
    inline bool KeepStairNavmeshZ(bool lowered, bool bigDrop, bool clampedInMagmaOrSlime)
    {
        return lowered && bigDrop && !clampedInMagmaOrSlime;
    }

    // The core moves a bot (a server-moved player) to the point its
    // UpdateAllowedPositionZ clamp answers, and over a thin floor above
    // liquid that clamp is liquid level - 2 (GetWaterOrGroundLevel, swim=true),
    // inside the magma, while the navmesh floor the leader walks is 2 yd up.
    // A dry navmesh z more than this far above the clamp is the floor the
    // move is sent at instead (RFC first-bridge deaths 2026-11-14: the
    // follower died at surface - 2 while the leader walked the same x/y 2 yd
    // above); nearer is no floor a bot can stand on, so the move is refused.
    constexpr float kMagmaDryFloorAboveYd = 1.0f;

    // The verdict on a point the core will clamp before it moves the bot
    // there: DispatchMovement's per-point check and MoveTo2's end-point one.
    enum class MagmaMoveZPlan
    {
        Move,          // the clamp is dry: dispatch it
        KeepNavmeshZ,  // the clamp sank into magma, the navmesh z is dry and above: send that z
        Refuse,        // the clamp sank and the navmesh z is no rescue: refuse the move
    };

    // `moveInMagma`: the clamped point is in magma; `navmeshDry`: the point at
    // the navmesh z is dry; `navmeshZ`/`moveZ`: the two heights.
    inline MagmaMoveZPlan PlanMagmaMoveZ(bool guardApplies, bool moveInMagma, bool navmeshDry,
        float navmeshZ, float moveZ)
    {
        if (!guardApplies || !moveInMagma)
            return MagmaMoveZPlan::Move;
        if (navmeshDry && navmeshZ - moveZ > kMagmaDryFloorAboveYd)
            return MagmaMoveZPlan::KeepNavmeshZ;
        return MagmaMoveZPlan::Refuse;
    }
}
