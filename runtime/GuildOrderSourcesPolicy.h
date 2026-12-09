#pragma once

#include "GuildOrderContract.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Pure rules for guild-order source finding: which sources a bot may use for
// an item and how its farm zones rank. Header-only and free of core types so
// the rules stay unit tested on their own
// (tools/test_guild_order_sources_policy.cpp); ai/playerbot/GuildOrderSources.h
// feeds them plain values from the loot templates and the spawn cache.
namespace TortoiseBots
{
namespace GuildOrders
{

// Sources above the bot's level stop counting. A +3 mob is already red-ish
// for a fresh bot; anything higher is a corpse run, not a farm.
inline constexpr uint32_t kSourceLevelMargin = 3;

// Herb and ore trips start at level 10, like the bots' own gathering trips:
// below that every errand is a walk through mobs the bot cannot fight.
inline constexpr uint32_t kGatherTripMinLevel = 10;

// A solo bot never plans elite, rare-elite or boss creatures as a farm
// source (creature_template rank 1-3). Rare (non-elite) creatures (rank 4)
// fight like normal mobs, so they stay allowed.
inline bool CreatureRankExcludedFromSoloFarm(uint32_t rank)
{
    return rank == 1 || rank == 2 || rank == 3;
}
// A solo farm leg never walks into an instance: the travel search only
// serves points on the bot's own map at a survivable area level, so a
// planned dungeon zone only buys empty searches. Instance maps are read
// from the map entry at the call site; the rule itself stays unit tested.
// Map ids 0/1/530/571 are the open-world continents; everything else
// (dungeons, raids, battlegrounds) is not a farm zone.
inline bool FarmZoneMapSoloWalkable(uint32_t mapId)
{
    return mapId == 0 || mapId == 1 || mapId == 530 || mapId == 571;
}

// The plan names real zone ground, never a sub-area id and never a transit
// bridge. A sub-area resolves to its parent zone so the leg, the zone memory
// and the zone level all describe the same ground; a walk-bridge zone
// (Riverglades) is crossed on foot to reach other ground, not farmed, and a
// plan that emitted it rotated inside one area under a second id.
inline uint32_t NormalizeFarmZoneId(uint32_t areaId, uint32_t parentAreaId, bool walkBridgeZone)
{
    if (!areaId)
        return 0;
    if (walkBridgeZone)
        return 0;
    return parentAreaId ? parentAreaId : areaId;
}

// Drops below this chance never look farmable: rare world drops would
// otherwise win zones by spawn count while the bot grinds hundreds of kills.
inline constexpr float kMinFarmDropChancePct = 1.0f;

// A creature's drop is a farm source only at a real chance: a 1% trade good
// would need a hundred kills per item and lose to every node or skin of the
// same item. Quest rows are filtered while the table is read.
inline constexpr float kMinCreatureDropChancePct = 3.0f;

inline bool CreatureDropChanceFarmable(float chancePct)
{
    return chancePct >= kMinCreatureDropChancePct;
}

// A drop source has no skill gate, only a kill gate: the mob must not be more
// than two levels above the bot. Mobs far below it stay usable; the zone
// order puts the lowest such zone first because its ground is safer.
inline constexpr uint32_t kDropLevelMargin = 2;

inline bool DropSourceLevelFits(uint32_t sourceLevel, uint32_t botLevel)
{
    return sourceLevel > 0 && sourceLevel <= botLevel + kDropLevelMargin;
}

// A drop-order bot hunts its own creatures around the spot it was sent to:
// the free grind's 60 yd candidate scan only sees mobs that wandered close,
// while a spawn point's creatures can stand this far out. The zone dwell and
// the hunt target read the same reach, so the leg does not abandon a spot
// the bot is still working.
inline constexpr float kOrderDropHuntYd = 80.0f;

// Skinning skill needed for a mob level. Mirrors the core rule the loot code
// already copies (LootObjectStack.cpp), so the plan never promises a skin
// the skin-after-loot chain would refuse for lack of skill.
inline uint32_t SkinningSkillForMobLevel(uint32_t mobLevel)
{
    if (mobLevel <= 10)
        return 1;
    if (mobLevel < 20)
        return (mobLevel - 10) * 10;
    return mobLevel * 5;
}

// A source counts when its level fits the bot's window. Source level for a
// mob is its template max level; for a node its zone's
// (nodes keep no mob band).
inline bool SourceLevelFits(uint32_t sourceLevel, uint32_t botLevel)
{
    return sourceLevel > 0 && sourceLevel <= botLevel + kSourceLevelMargin;
}

// Fallback window for the travel leg's second tier: one level past the plan
// (+4), the standing cap the bot's own grind orders obey. The planner keeps
// the stricter +3 for its verdicts and zones; the leg only reaches here when
// the planned entries yield no spot in the planned zone, so a red mob one
// level up beats cycling zones past a farmable source.
inline constexpr uint32_t kFallbackLevelMargin = 4;

inline bool FallbackSourceLevelFits(uint32_t sourceLevel, uint32_t botLevel)
{
    return sourceLevel > 0 && sourceLevel <= botLevel + kFallbackLevelMargin;
}

// A creature the bot cannot attack is no farm source: the grind gate
// (GrindTravelDestination::IsActive) would refuse it as inactive, so the
// plan must not name it. Neutral creatures (boars, sheep) stay farmable: a
// bot may start a fight the order chose for it, and only a friendly creature
// is refused. The verdict is the faction-template reaction between the bot's
// own template and the creature's - the same rule the grind reads, minus the
// live unit (reputation at-war, contested-PvP guards) it cannot see at plan
// time. Plain values in, so the core lookups stay at the call site and the
// rule stays unit tested.
struct FactionTemplateMasks
{
    uint32_t faction = 0;
    uint32_t ourMask = 0;
    uint32_t hostileMask = 0;
    uint32_t friendMask = 0;
    uint32_t enemyFaction[4] = { 0, 0, 0, 0 };
    uint32_t friendFaction[4] = { 0, 0, 0, 0 };
};

// Mirror of the core reaction read (PlayerbotAI::GetFactionReaction, copied
// from the reputation code): hostile when the mask pairs or either side's
// enemy list says so.
inline bool FactionTemplatesHostile(FactionTemplateMasks const& bot, FactionTemplateMasks const& prey)
{
    if (prey.ourMask & bot.hostileMask)
        return true;
    for (uint32_t enemy : bot.enemyFaction)
        if (enemy && enemy == prey.faction)
            return true;
    if (bot.ourMask & prey.hostileMask)
        return true;
    for (uint32_t enemy : prey.enemyFaction)
        if (enemy && enemy == bot.faction)
            return true;
    return false;
}

// Friendly when the mask pairs or either side's friend list says so. The
// core checks hostility first, so a creature both listed friendly and
// hostile still reads hostile; callers only use this to refuse a friendly
// one.
inline bool FactionTemplatesFriendly(FactionTemplateMasks const& bot, FactionTemplateMasks const& prey)
{
    if (bot.faction != 0 && bot.faction == prey.faction)
        return true;
    if (prey.ourMask & bot.friendMask)
        return true;
    for (uint32_t friendFaction : bot.friendFaction)
        if (friendFaction && friendFaction == prey.faction)
            return true;
    if (bot.ourMask & prey.friendMask)
        return true;
    for (uint32_t friendFaction : prey.friendFaction)
        if (friendFaction && friendFaction == bot.faction)
            return true;
    return false;
}

// The order-prey gate: a creature a bot may attack for an order. Hostile and
// neutral are both allowed (a boar or sheep never attacks first, but the bot
// chose it), only a friendly creature is refused. The core checks hostility
// before friendship, so a creature both listed stays hostile and allowed.
inline bool FactionTemplatesAttackable(FactionTemplateMasks const& bot, FactionTemplateMasks const& prey)
{
    return FactionTemplatesHostile(bot, prey) || !FactionTemplatesFriendly(bot, prey);
}

// Zone score: spawns x chance. A zone with twice the mobs at half the chance
// pays the same per walk, so both rank equal and the tie-break decides.
inline double ZoneScore(uint32_t spawns, float chancePct)
{
    return double(spawns) * double(chancePct);
}

// A failed farm-leg travel attempt is remembered per target point, not per
// zone: one mesh hole where a zone's spawn sample sat says nothing about the
// zone's other farm spots, and the travel pick tries those next. A zone stays
// out of the plan only once this many different target points in it failed
// inside the window. Stamps are server uptime ms, 0 = never failed; uint32
// wrap keeps the subtraction meaningful.
inline constexpr uint32_t kFarmZoneUnreachableMs = 30 * 60 * 1000;
inline constexpr size_t kFarmZoneFailedTargets = 2;

// Target points within this many yards count as the same target: the travel
// pick's approach point for one spawn moves a few yards between picks.
inline constexpr float kFarmZoneTargetCellYd = 10.0f;

inline bool FarmZoneFailureFresh(uint32_t failedAtMs, uint32_t nowMs)
{
    return failedAtMs != 0 && nowMs - failedAtMs < kFarmZoneUnreachableMs;
}

struct FarmZoneTargetPoint
{
    uint32_t mapId = 0;
    int32_t cellX = 0, cellY = 0, cellZ = 0;

    bool operator==(FarmZoneTargetPoint const& other) const
    {
        return mapId == other.mapId && cellX == other.cellX && cellY == other.cellY &&
            cellZ == other.cellZ;
    }
};

inline FarmZoneTargetPoint FarmZoneTargetPointAt(uint32_t mapId, float x, float y, float z)
{
    auto cell = [](float value) { return int32_t(std::floor(value / kFarmZoneTargetCellYd)); };
    FarmZoneTargetPoint point;
    point.mapId = mapId;
    point.cellX = cell(x);
    point.cellY = cell(y);
    point.cellZ = cell(z);
    return point;
}

struct FarmZoneTargetFailure
{
    FarmZoneTargetPoint point;
    uint32_t failedAtMs = 0;
};

// Distinct target points of one zone whose last failure is still inside the
// window: repeats at the same point are one target, not two.
inline size_t FarmZoneFailedTargets(std::vector<FarmZoneTargetFailure> const& failures, uint32_t nowMs)
{
    size_t distinct = 0;
    for (size_t i = 0; i < failures.size(); ++i)
    {
        if (!FarmZoneFailureFresh(failures[i].failedAtMs, nowMs))
            continue;
        bool repeat = false;
        for (size_t j = 0; j < i; ++j)
            repeat = repeat || (failures[j].point == failures[i].point &&
                FarmZoneFailureFresh(failures[j].failedAtMs, nowMs));
        if (!repeat)
            ++distinct;
    }
    return distinct;
}

// The zone is left out of the plan: at least two different targets in it
// could not be walked to inside the window.
inline bool FarmZoneSkipped(std::vector<FarmZoneTargetFailure> const& failures, uint32_t nowMs)
{
    return FarmZoneFailedTargets(failures, nowMs) >= kFarmZoneFailedTargets;
}

// Record one failed target point: the point keeps its latest stamp, repeats
// refresh it, and stamps older than the window drop out on the way.
inline void RecordFarmZoneTargetFailure(std::vector<FarmZoneTargetFailure>& failures,
    FarmZoneTargetPoint const& point, uint32_t nowMs)
{
    if (!nowMs)
        return;
    for (size_t i = 0; i < failures.size();)
    {
        if (!FarmZoneFailureFresh(failures[i].failedAtMs, nowMs))
            failures.erase(failures.begin() + i);
        else
            ++i;
    }
    for (FarmZoneTargetFailure& failure : failures)
    {
        if (failure.point == point)
        {
            failure.failedAtMs = nowMs;
            return;
        }
    }
    failures.push_back(FarmZoneTargetFailure{ point, nowMs });
}

// A plan-time route verdict, remembered per order and per bot start cell: the
// travel pick rebuilds the plan on every leg pass, and an unchanged bot would
// otherwise re-run the taxi route (a Dijkstra) for the same zone each time.
// The verdict only holds where it was measured: a bot that walked into a new
// 200-yard cell asks again, and a blocked verdict is short-lived because a
// learned taxi node, money or the destination area can open the route.
inline constexpr uint32_t kFarmRouteProbeReachableMs = 5 * 60 * 1000;
inline constexpr uint32_t kFarmRouteProbeBlockedMs = 60 * 1000;
inline constexpr float kFarmRouteProbeCellYd = 200.0f;

struct FarmRouteProbe
{
    uint32_t itemId = 0;      // the order's farm item
    uint32_t zoneId = 0;
    uint32_t mapId = 0;       // the bot's start map
    int32_t cellX = 0, cellY = 0; // the bot's 200-yard start cell
    uint32_t checkedAtMs = 0;
    float routeSeconds = -1.0f; // the measured journey time, -1 when no route was read
    float routeYd = -1.0f; // the measured journey, -1 when no route was read
    bool reachable = false;
};

inline int32_t FarmRouteProbeCell(float value)
{
    return int32_t(std::floor(value / kFarmRouteProbeCellYd));
}

inline bool FarmRouteProbeFresh(FarmRouteProbe const& probe, uint32_t nowMs)
{
    if (probe.checkedAtMs == 0)
        return false;
    uint32_t const ttl = probe.reachable ? kFarmRouteProbeReachableMs : kFarmRouteProbeBlockedMs;
    return nowMs - probe.checkedAtMs < ttl;
}

inline bool FarmRouteProbeMatches(FarmRouteProbe const& probe, uint32_t itemId, uint32_t zoneId,
    uint32_t mapId, int32_t cellX, int32_t cellY)
{
    return probe.itemId == itemId && probe.zoneId == zoneId && probe.mapId == mapId &&
        probe.cellX == cellX && probe.cellY == cellY;
}

// The travel layer's navmesh verdict names a zone the leg cannot serve: a
// mesh hole (nopath) or a partial path (incomplete). A complete path whose
// dispatch still failed is a movement problem, and crossmap was never probed,
// so neither says anything about the zone.
inline bool TravelPathUnreachable(std::string const& pathTag)
{
    return pathTag == "incomplete" || pathTag == "nopath";
}

inline bool FarmZoneSafe(int32_t zoneLevel, uint32_t botLevel)
{
    return zoneLevel > 0 && uint32_t(zoneLevel) <= botLevel;
}

// The ground a farm zone is graded on: the zone's own level, never the source
// creature's. A source-level fallback graded Mount Hyjal (616, no validated
// zone level row) by its level-57 prey and sent level-60 bots into a level-70
// zone whose 4.x graveyards do not release: Prayercrest died fourteen times
// for one Runecloth. An unknown zone level is unsafe ground, not a guess.
struct FarmGroundVerdict
{
    int32_t level = 0; // the zone level, 0 when unknown
    bool safe = false;
};

inline FarmGroundVerdict FarmGroundSafety(int32_t zoneGroundLevel, uint32_t botLevel)
{
    FarmGroundVerdict out;
    out.level = zoneGroundLevel > 0 ? zoneGroundLevel : 0;
    out.safe = FarmZoneSafe(out.level, botLevel);
    return out;
}

// A gather node with hostile creatures this close is guarded: a solo bot that
// walks in pulls them all while it stands still for the cast.
inline constexpr float kNodeGuardRadiusYd = 15.0f;

// One hostile creature near a node, as the guard rule sees it.
struct NodeGuard
{
    uint32_t level = 0;
    bool elite = false;
};

// Guarded when an elite or a creature above the bot's level stands by the
// node, or two creatures within three levels of it: a pack the bot would
// fight at once. Lone lower mobs are the normal cost of a node.
template <typename Guards>
inline bool NodeGuarded(Guards const& guards, uint32_t botLevel)
{
    uint32_t close = 0;
    for (NodeGuard const& g : guards)
    {
        if (g.elite || g.level > botLevel)
            return true;
        if (g.level + 3 >= botLevel && ++close >= 2)
            return true;
    }
    return false;
}

// ---- Farm spots: where an item's sources cluster, scored per bot ----------
// The world is cut into square cells; one cell's order sources make a spot.
inline constexpr float kFarmSpotCellYd = 80.0f;
// Travel is costed in minutes at a walking pace and every visit pays a fixed
// search time, so a rich spot a little further out beats a lone node nearby,
// while a spot across the continent never beats a decent one close by.
inline constexpr float kFarmSpotYdPerMinute = 420.0f;
inline constexpr float kFarmSpotVisitMinutes = 1.5f;

// The hostile ring counted around a spot at planning time. A herb or ore spot
// is worked standing still for the cast, so its danger is the whole camp it
// sits in: the same 300-yd hunting ground the death rule uses
// (kOrderDeathPlaceYd in GuildOrderGiveUpPolicy.h), not only the pulls that
// reach the node. A drop or skin spot is a hunt where the creatures around it
// are the order's work, so its ring stays the pull reach.
inline constexpr float kFarmSpotCampDangerYd = 300.0f;
inline constexpr float kFarmSpotPullDangerYd = 40.0f;

// Which ring the plan counts for an item: a herb or ore item's sources are
// nodes, a drop or skin item's are creatures.
inline float FarmSpotDangerRingYd(uint8_t sourceFlags)
{
    return (sourceFlags & (SourceHerb | SourceOre)) ? kFarmSpotCampDangerYd : kFarmSpotPullDangerYd;
}

// Expected items per minute of a spot: its expected yield per visit (the sum
// of each spawn's chance, 0..1) over the walk there and the visit itself.
inline float FarmSpotScore(float expectedYield, float distanceYd)
{
    if (expectedYield <= 0.0f)
        return 0.0f;
    float const minutes = (distanceYd > 0.0f ? distanceYd : 0.0f) / kFarmSpotYdPerMinute + kFarmSpotVisitMinutes;
    return expectedYield / minutes;
}

// One hostile creature spawn around a spot, from the world's spawn table.
struct SpotGuard
{
    uint32_t level = 0;
    bool elite = false;
};

// A spot a solo bot should not farm: an elite spawns there, two or more
// creatures stand at or above its level, or the hostile creatures there average
// more than a level above it. A solo gatherer stands still for a cast, so a
// couple of mobs it cannot outmatch pull it apart; lower mobs are the normal
// cost of a farm spot.
template <typename Guards>
inline bool FarmSpotDangerous(Guards const& guards, uint32_t botLevel)
{
    uint32_t atOrAbove = 0;
    uint32_t count = 0;
    uint32_t levelSum = 0;
    for (SpotGuard const& g : guards)
    {
        if (g.elite)
            return true;
        if (g.level >= botLevel && ++atOrAbove >= 2)
            return true;
        ++count;
        levelSum += g.level;
    }
    return count > 0 && levelSum > (botLevel + 1) * count;
}

// Whether the order leg can get to a planned farm zone: the leg walks the
// bot's own continent, so a zone elsewhere is never reachable. A near zone is
// walked; a far one needs a flight whose destination node is known (the
// boarding master is learned on the spot), the taxi graph joins the bot's
// master to it, and the landing saves a long walk.
inline constexpr float kFarmWalkReachYd = 1500.0f;
inline constexpr float kFarmFlightSavedYd = 500.0f;

struct FarmZoneTravelInputs
{
    bool onBotMap = false;          // the zone has spawns on the bot's map
    float walkYd = -1.0f;           // nearest spawn on the bot's map; < 0 = none
    bool destinationKnown = false;  // the bot's taxi mask knows the zone node
    bool routeFound = false;        // the taxi graph joins the bot's master to it
    float toMasterYd = 0.0f;        // walk from the bot to its nearest master
    float fromLandingYd = 0.0f;     // walk from the landing node to the zone spot
};

inline bool FarmZoneTravelReachable(FarmZoneTravelInputs const& in)
{
    if (!in.onBotMap || in.walkYd < 0.0f)
        return false;
    if (in.walkYd < kFarmWalkReachYd)
        return true;
    if (!in.destinationKnown || !in.routeFound)
        return false;
    return in.walkYd - (in.toMasterYd + in.fromLandingYd) >= kFarmFlightSavedYd;
}

// A zone whose item nodes are all spent or pooled away pays nothing until one
// respawns, while a live node pays on arrival. Journeys that fall in the same
// bucket count as similar: there the live count ranks first, and a trip long
// enough to cross a bucket still wins on its own. Bucketing, not a pairwise
// tolerance, keeps the plan comparator a strict weak ordering.
inline constexpr float kFarmLiveJourneyBucketSeconds = 10 * 60.0f;

inline uint32_t FarmLiveJourneyBucket(float travelSeconds)
{
    return travelSeconds > 0.0f ? uint32_t(travelSeconds / kFarmLiveJourneyBucketSeconds) : 0;
}

// Farm-zone plan order: zones on the bot's map first, then a zone it can
// survive, then the ones the travel layer can serve now (a near zone walks, a
// far one flies), then the shortest journey there. The journey is the
// node-graph route's own time when the travel pick probed one: walking,
// flights, boats and portals priced with this bot's fare, faction and level,
// so a zone a short flight away outranks one whose straight line is short but
// whose opening is a long walk. Without a measured time the probe's route
// length stands in, then the straight line to the nearest spawn. A zone with
// no spawn on the bot's map has no distance and ranks after every same-map
// zone, by score among the rest.
// The journey has to deliver a node that is there: within one journey bucket
// a zone with a live node (and more of them) ranks before one whose nodes are
// all waiting on a respawn. A far longer trip still loses its bucket to a
// nearer zone, where a respawn will have come up before the walk is over.
// The zone level is a property of the ground, not of the walk: ranking it
// before the journey sent a level 30 bot from Thousand Needles to Darkshore
// (level 15) for Briarthorn while a spawn stood 6,600 yd away, and a level 24
// bot from Ashenvale to Darkshore to mine copper standing 37 yd from it.
inline bool FarmZoneBefore(FarmZone const& a, FarmZone const& b)
{
    if (a.onBotMap != b.onBotMap)
        return a.onBotMap;
    if (a.onBotMap)
    {
        // A zone the bot can survive: the level gate and the dangerous ground
        // around every spot both set `safe`.
        if (a.safe != b.safe)
            return a.safe;
        // A zone the travel layer can serve now (a far one needs a taxi route)
        // is workable; one it cannot serve waits behind.
        if (a.reachable != b.reachable)
            return a.reachable;
        // The journey's measured time decides first: a short flight beats a
        // long walk the straight line hides, and an unknown time never wins
        // this key.
        bool const aTimed = a.travelSeconds >= 0.0f;
        bool const bTimed = b.travelSeconds >= 0.0f;
        if (aTimed != bTimed)
            return aTimed;
        if (aTimed)
        {
            // Same journey bucket: nodes that are up now pay on arrival, so
            // the live count takes the nearer spawn's place. Dead zones and
            // zones with no node rows (unknown) both fall through.
            uint32_t const aBucket = FarmLiveJourneyBucket(a.travelSeconds);
            uint32_t const bBucket = FarmLiveJourneyBucket(b.travelSeconds);
            if (aBucket != bBucket)
                return aBucket < bBucket;
            if (a.liveNodes >= 0 && b.liveNodes >= 0 && a.liveNodes != b.liveNodes)
                return a.liveNodes > b.liveNodes;
            if (a.travelSeconds != b.travelSeconds)
                return a.travelSeconds < b.travelSeconds;
        }
        // No journey time measured: the route length the travel pick probed
        // is the next best journey signal.
        if (!aTimed && (a.routeYd >= 0.0f || b.routeYd >= 0.0f))
        {
            if (a.routeYd < 0.0f || b.routeYd < 0.0f)
                return a.routeYd >= 0.0f;
            if (a.routeYd != b.routeYd)
                return a.routeYd < b.routeYd;
        }
        // The spawn nearest the bot breaks a tie: the leg's clock runs while
        // it walks, so a nearer safe zone is usable where a lower-level one
        // across the continent is not. No spawn on the map (unknown distance)
        // never wins this key.
        if (a.distanceSq != b.distanceSq)
        {
            if (a.distanceSq < 0.0f || b.distanceSq < 0.0f)
                return a.distanceSq >= 0.0f;
            return a.distanceSq < b.distanceSq;
        }
        // Two zones equally close: the best spot's expected items per minute,
        // its own walk included, takes the richer one to the nearer spawn.
        if (a.spotScore != b.spotScore)
            return a.spotScore > b.spotScore;
        // Same distance and yield: the lower-level ground keeps the bot alive.
        // An unknown level never wins this key.
        if (a.zoneLevel != b.zoneLevel)
        {
            if (a.zoneLevel == 0 || b.zoneLevel == 0)
                return a.zoneLevel != 0;
            return a.zoneLevel < b.zoneLevel;
        }
    }
    if (a.score != b.score)
        return a.score > b.score;
    return a.zoneId < b.zoneId;
}

// A farm plan never picks a zone across the sea while one on the bot's map
// exists: the order leg walks its own continent, and a cross-sea pick only
// buys an empty trip. Zones keep their plan order. A plan with no zone on the
// bot's map is left as it is: the caller then decides whether the leg can
// reach the other continent at all.
inline void DropCrossSeaFarmZones(std::vector<FarmZone>& zones)
{
    bool anyOnBotMap = false;
    for (FarmZone const& zone : zones)
        anyOnBotMap = anyOnBotMap || zone.onBotMap;
    if (!anyOnBotMap)
        return;
    size_t kept = 0;
    for (FarmZone const& zone : zones)
        if (zone.onBotMap)
            zones[kept++] = zone;
    zones.resize(kept);
}

// Drop the zones whose last travel attempt failed on the mesh; `unreachable`
// is index-parallel to `zones`. When every zone is flagged the plan keeps
// them: an empty plan reads as nosource and would end the order, while the
// travel layer's own retry and teleport may still get there. No zone is
// added, so the search stays inside the planner's existing limits.
inline void DropUnreachableFarmZones(std::vector<FarmZone>& zones,
    std::vector<uint8_t> const& unreachable)
{
    if (zones.size() != unreachable.size())
        return;
    bool anyReachable = false;
    for (uint8_t flagged : unreachable)
        anyReachable = anyReachable || !flagged;
    if (!anyReachable)
        return;
    size_t kept = 0;
    for (size_t i = 0; i < zones.size(); ++i)
        if (!unreachable[i])
            zones[kept++] = zones[i];
    zones.resize(kept);
}

// A drop row is usable for the farm plan when it is not a quest row and its
// chance clears the minimum. chancePct is the row's own percent (reference
// rows are resolved to their members before this check).
inline bool DropChanceFarmable(float chancePct, bool needsQuest)
{
    return !needsQuest && chancePct >= kMinFarmDropChancePct;
}

// Share of one member of an equal-chanced loot group: the rows carry chance
// 0 in the database, so each member rolls an even split of the group.
inline float EqualShareChance(uint32_t memberCount)
{
    return memberCount == 0 ? 0.0f : 100.0f / float(memberCount);
}

// A reference row gates its members by its own chance; an equal-chanced
// reference row carries chance 0, so its members gate by the equal share.
inline float ReferenceGate(float rowChancePct, float equalSharePct)
{
    float gate = rowChancePct > 0.0f ? rowChancePct : equalSharePct;
    return gate >= 100.0f ? 1.0f : gate / 100.0f;
}

// Chance of one member row: an explicit chance wins, otherwise the equal
// share of its group.
inline float MemberChance(float rowChancePct, float equalSharePct)
{
    return rowChancePct > 0.0f ? rowChancePct : equalSharePct;
}

// Verdict precedence when nothing is usable. A bot that is simply too young
// for herb/ore hears that first; then the skill failure (missing profession
// beats too-low skill); then level range; a sub-chance source never upgrades
// NoSource to NoRange. When the skill failure comes only from a fallback
// source while an unskilled source failed range, range wins: the bot could
// use the drop if it were in range, so the skill is not the blocker. Elite
// sources are invisible to the planner; when every source is elite the bot
// hears that instead of nosource.
inline OrderReason OrderVerdict(bool lowGatherLevel, uint8_t skillFail, bool sawInRange, bool sawAny,
    bool unskilledRangeFail = false, bool sawElite = false)
{
    if (!sawAny)
        return sawElite ? OrderReason::Elite : OrderReason::NoSource;
    if (lowGatherLevel)
        return OrderReason::LowLevel;
    if (!sawInRange && unskilledRangeFail)
        return OrderReason::NoRange;
    if (skillFail == 2)
        return OrderReason::NoSkill;
    if (skillFail == 1)
        return OrderReason::LowSkill;
    if (sawInRange)
        return OrderReason::NoSource;
    return OrderReason::NoRange;
}

// Craft recipe gate: the planner only promises a craft the bot itself can
// cast. `knowsRecipe` is the shared spell scan (FindCraftSpellFor) read as
// a bool, so the verdict never disagrees with the craft action.
inline OrderReason CraftRecipeVerdict(bool knowsRecipe)
{
    return knowsRecipe ? OrderReason::None : OrderReason::NoRecipe;
}

// Expected kills or gathers for an amount at the best source's chance.
// Skinning chances count per kill, drop chances per kill, node chances per
// gather. A zero chance never yields the item, so it estimates unbounded.
inline double ExpectedKills(uint32_t amount, float chancePct)
{
    if (chancePct <= 0.0f)
        return 1e9;
    return double(amount) / (double(chancePct) / 100.0);
}

// Easy is an evening's farm (about 30 kills), medium several sessions, hard
// a long grind. At a typical 40 % skinning chance Light Leather x10 needs 25
// kills (easy) while Golden Pearl x5 at 0.22 % needs over two thousand (hard);
// Copper Ore x20 at 100 % per vein needs 20 gathers (easy) but x200 crosses
// into medium.
inline constexpr double kDifficultyEasyMaxKills = 30.0;
inline constexpr double kDifficultyMediumMaxKills = 200.0;

inline OrderDifficulty EstimateDifficulty(double expectedKills)
{
    if (expectedKills <= kDifficultyEasyMaxKills)
        return OrderDifficulty::Easy;
    if (expectedKills <= kDifficultyMediumMaxKills)
        return OrderDifficulty::Medium;
    return OrderDifficulty::Hard;
}

// Whether an order-mode travel info skips the leisure IsPossible gates for
// this destination: only order sources of the carried item skip them.
inline bool OrderModeSkipsGates(bool orderMode, bool isOrderSource)
{
    return orderMode && isOrderSource;
}

// Whether the outgrown-zone leisure floor applies to a travel point: order
// mode plans its zone by the level + 3 rule, which may sit below the floor.
inline bool OutgrownFloorApplies(bool orderMode)
{
    return !orderMode;
}

// Whether the pick's 10 % far-partition skip applies: an order leg farms a
// planned zone, so it takes the nearest servable point instead of wandering
// to a farther band for variety.
inline bool FarPartitionSkipApplies(bool orderMode)
{
    return !orderMode;
}

} // namespace GuildOrders
} // namespace TortoiseBots
