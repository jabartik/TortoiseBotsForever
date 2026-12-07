// Standalone test for the guild farm-zone pick and its move-on rules
// (runtime/GuildOrderSourcesPolicy.h and runtime/GuildOrderGiveUpPolicy.h).
// No core, no DB: feeds the policies plain zones and counters.
#include "../runtime/GuildOrderGiveUpPolicy.h"
#include "../runtime/GuildOrderSourcesPolicy.h"

#include <cstdio>

using namespace TortoiseBots::GuildOrders;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static FarmZone Zone(uint32_t zoneId, bool onBotMap, double score = 1.0)
{
    FarmZone zone;
    zone.zoneId = zoneId;
    zone.onBotMap = onBotMap;
    zone.score = score;
    return zone;
}

int main()
{
    // A zone with every node spent moves to the next zone that has one up,
    // not just the next entry; no live zone leaves it where it is.
    {
        std::vector<FarmZone> plan(3);
        plan[0].zoneId = 406;
        plan[0].liveNodes = 0;
        plan[1].zoneId = 405;
        plan[1].liveNodes = 0;
        plan[2].zoneId = 440;
        plan[2].liveNodes = 1;
        CHECK(NextLiveZonePick(plan, 1, 406) == 2);
        // Scanning past the only live zone (and skipping the current one)
        // finds nowhere: the leg stays instead of cycling dead zones.
        CHECK(NextLiveZonePick(plan, 2, 440) == plan.size());
        // A node-less skin or drop zone (unknown) never qualifies.
        plan[2].liveNodes = -1;
        CHECK(NextLiveZonePick(plan, 0, 406) == plan.size());
        // A live current zone is skipped even when it is the only live one.
        plan[2].liveNodes = 5;
        CHECK(NextLiveZonePick(plan, 2, 440) == plan.size());
        CHECK(NextLiveZonePick(plan, 0, 406) == 2);
        std::vector<FarmZone> empty;
        CHECK(NextLiveZonePick(empty, 0, 0) == empty.size());
    }

    // ---- the pick ----
    // A listed zone moves to the one after it and wraps at the end.
    CHECK(NextZonePick(true, 0, 0, 3) == 1);
    CHECK(NextZonePick(true, 1, 0, 3) == 2);
    CHECK(NextZonePick(true, 2, 0, 3) == 0);
    // A cleared zone (farm rule moved it, or it ran dry) resumes at the
    // stored index the move left behind.
    CHECK(NextZonePick(false, 0, 1, 3) == 1);
    CHECK(NextZonePick(false, 0, 3, 3) == 0);
    // A one-zone plan keeps the zone; an empty one has nothing to pick.
    CHECK(NextZonePick(true, 0, 0, 1) == 0);
    CHECK(NextZonePick(false, 0, 0, 0) == 0);
    // A close plan cannot ping-pong: the move counter ends the leg once every
    // zone has had its dry pass, so a two-zone A/B never cycles A->B->A.
    // (Wave B, Alendoor: Stonetalon 406 ran dry, the leg moved to Ashenvale
    // 331, then the plan was left instead of walking back.)
    CHECK(!SearchZoneMovesExhaustPlan(1, 2));
    CHECK(SearchZoneMovesExhaustPlan(2, 2));
    // A one-zone plan is not a rotation: its own wrap re-arms the same zone,
    // and only the worked-hour verdict may end it.
    CHECK(!SearchZoneMovesExhaustPlan(8, 1));
    CHECK(!SearchZoneMovesExhaustPlan(3, 0));

    // ---- the death move ----
    // A death move prefers lower ground and never returns to a zone it
    // already left for deaths; with every other zone left, it has no pick.
    {
        auto deathZone = [](uint32_t zoneId, int32_t level, bool safe = true, bool reachable = true)
        {
            FarmZone zone = Zone(zoneId, true);
            zone.zoneLevel = level;
            zone.safe = safe;
            zone.reachable = reachable;
            return zone;
        };
        std::vector<FarmZone> plan{
            deathZone(1, 10),
            deathZone(2, 20),
            deathZone(3, 15, false),
        };
        uint32_t none[1] = { 0 };
        // The lowest safe ground, whichever order the plan listed it in.
        CHECK(DeathMoveZonePick(plan, 99, none, 0) == 0);
        // The zone the deaths left is never offered again.
        uint32_t leftOne[1] = { 1 };
        CHECK(DeathMoveZonePick(plan, 1, leftOne, 1) == 1);
        // An unsafe zone never beats a safe one, whatever its level.
        uint32_t leftTwo[2] = { 1, 2 };
        CHECK(DeathMoveZonePick(plan, 2, leftTwo, 2) == 2);
        // Every other zone left for deaths: no pick, the leg ends.
        uint32_t leftAll[3] = { 1, 2, 3 };
        CHECK(DeathMoveZonePick(plan, 3, leftAll, 3) == plan.size());
        // The current zone is skipped even when it is unknown to the history.
        CHECK(DeathMoveZonePick(plan, 1, none, 0) == 1);
        // An unknown-level zone never wins the safer-ground key.
        std::vector<FarmZone> mixed{ deathZone(4, 0), deathZone(5, 30) };
        CHECK(DeathMoveZonePick(mixed, 99, none, 0) == 1);
        // A zone the travel layer cannot serve now ranks behind one it can.
        std::vector<FarmZone> far{ deathZone(6, 10, true, false), deathZone(7, 30, true, true) };
        CHECK(DeathMoveZonePick(far, 99, none, 0) == 1);
        // FarmZoneSafe grades the zone's own ground: a level 19 bot must not
        // be planned into Wetlands (24), Riverglades (39) or the Plaguelands
        // (53), while Stonetalon (19) is ground it can stand on.
        CHECK(!FarmZoneSafe(24, 19));
        CHECK(!FarmZoneSafe(39, 19));
        CHECK(!FarmZoneSafe(53, 19));
        CHECK(FarmZoneSafe(19, 19));
        CHECK(FarmZoneSafe(12, 19));
    }

    // ---- move-on rules ----
    // A zone is left after three consecutive failed searches there.
    CHECK(!SearchFailsMoveZone(2));
    CHECK(SearchFailsMoveZone(3));

    // Three deaths in the zone, or an hour without a new item, move it. The
    // death count is what happened since the zone last paid (a gain resets it
    // at the caller), so no gathered-zone exemption stays on the rule.
    CHECK(ClassifyZoneMove(0, 0) == ZoneMoveTrigger::None);
    CHECK(ClassifyZoneMove(kZoneMoveWorkedSeconds - 1, 2) == ZoneMoveTrigger::None);
    CHECK(ClassifyZoneMove(0, kZoneMoveDeaths) == ZoneMoveTrigger::Deaths);
    CHECK(ClassifyZoneMove(kZoneMoveWorkedSeconds, 0) == ZoneMoveTrigger::NoProgress);

    // ---- where the local node search runs ----
    // The planned zone owns the 150-yard node search: while the order works
    // another zone the trip there owns the bot, so a node in sight cannot pull
    // it off the route. An unplanned row (0) keeps the search free.
    CHECK(FarmZoneOwnsLocalGather(406, 406));
    CHECK(!FarmZoneOwnsLocalGather(406, 405));
    CHECK(!FarmZoneOwnsLocalGather(357, 16));
    CHECK(FarmZoneOwnsLocalGather(0, 16));

    // ---- why a zone moved ----
    // The deaths/no-progress rules win over a plan re-rank; a cleared zone id
    // is the failed-search streak; a zone the plan no longer lists is the
    // plan's verdict.
    CHECK(FarmZoneMoveReason(0, false, false, ZoneMoveTrigger::None) == OrderReason::ZoneSearch);
    CHECK(FarmZoneMoveReason(406, false, false, ZoneMoveTrigger::None) == OrderReason::ZonePlan);
    CHECK(FarmZoneMoveReason(406, true, true, ZoneMoveTrigger::None) == OrderReason::ZonePlan);
    CHECK(FarmZoneMoveReason(406, true, false, ZoneMoveTrigger::Deaths) == OrderReason::ZoneDeaths);
    CHECK(FarmZoneMoveReason(0, false, false, ZoneMoveTrigger::NoProgress) == OrderReason::ZoneNoProgress);
    CHECK(FarmZoneMoveReason(406, true, false, ZoneMoveTrigger::NoNodes) == OrderReason::ZoneNoNodes);
    CHECK(std::string(ReasonToken(OrderReason::ZoneNoNodes)) == "no-nodes");
    CHECK(StateForReason(OrderReason::ZoneNoNodes) == OrderState::Working);
    {
        OrderReason parsed = OrderReason::None;
        CHECK(ParseReason("no-nodes", parsed));
        CHECK(parsed == OrderReason::ZoneNoNodes);
    }

    // Deaths off the planned zone are approach deaths: three there change the
    // approach (a flight or another road), while the same count inside the
    // zone is the ordinary zone move.
    CHECK(!ApproachDeathsMoveRoute(0, false));
    CHECK(!ApproachDeathsMoveRoute(kZoneMoveDeaths - 1, false));
    CHECK(ApproachDeathsMoveRoute(kZoneMoveDeaths, false));
    CHECK(!ApproachDeathsMoveRoute(kZoneMoveDeaths, true));
    CHECK(!ApproachDeathsMoveRoute(kZoneMoveDeaths + 5, true));

    // The count continues while the bot is off the zone, whatever the place:
    // a road long enough to hold two ambushes would otherwise never reach
    // three. Inside the zone a distant death starts the count over.
    CHECK(OrderDeathContinuesCount(false, false));
    CHECK(OrderDeathContinuesCount(false, true));
    CHECK(OrderDeathContinuesCount(true, true));
    CHECK(!OrderDeathContinuesCount(true, false));

    // ---- death place ----
    // The order's death count groups by place: the same camp on the road to
    // the plan counts like one inside the zone, a distant death starts over.
    {
        uint32_t const nowMs = 10u * 60u * 1000u;
        CHECK(SameOrderDeathPlace(1, 100.0f, 200.0f, nowMs - 60u * 1000u, 1, 120.0f, 230.0f, nowMs));
        CHECK(SameOrderDeathPlace(1, -7000.0f, -4000.0f, nowMs - 60u * 1000u, 1, -7000.0f, -4000.0f, nowMs));
        // Another hunting ground (beyond the 300 yd radius).
        CHECK(!SameOrderDeathPlace(1, 100.0f, 200.0f, nowMs - 60u * 1000u, 1, 700.0f, 200.0f, nowMs));
        // Another map, or the window has passed.
        CHECK(!SameOrderDeathPlace(1, 100.0f, 200.0f, nowMs - 60u * 1000u, 2, 100.0f, 200.0f, nowMs));
        CHECK(!SameOrderDeathPlace(1, 100.0f, 200.0f, nowMs - kOrderDeathPlaceWindowMs - 1u, 1, 100.0f, 200.0f, nowMs));
        // No previous place (the counter was reset): a fresh count.
        CHECK(!SameOrderDeathPlace(0, 0.0f, 0.0f, 0u, 1, 100.0f, 200.0f, nowMs));
        // Map 0 is the Eastern Kingdoms, a real place: the Flame Crest
        // graveyard loop (deaths at ~2115,-7493) and the Jangolode Mine camp
        // both sit there, and reading map 0 as "no previous place" pinned
        // their death count at 1 forever.
        CHECK(SameOrderDeathPlace(0, 2115.28f, -7493.53f, nowMs - 60u * 1000u, 0, 2116.00f, -7494.00f, nowMs));
        CHECK(SameOrderDeathPlace(0, -1442.49f, -9922.90f, nowMs - 60u * 1000u, 0, -1442.49f, -9922.90f, nowMs));
        CHECK(!SameOrderDeathPlace(0, 2115.28f, -7493.53f, nowMs - 60u * 1000u, 0, 2515.28f, -7493.53f, nowMs));
        // WorldTimer wraps: a counter 100 ms before the wrap and a death just
        // after it are one place.
        uint32_t const nearWrap = UINT32_MAX - 50u;
        CHECK(SameOrderDeathPlace(1, 100.0f, 200.0f, nearWrap, 1, 100.0f, 200.0f, 40u));
    }

    // ---- order-lifetime death ground ----
    // A death count resets on every zone or route move, so the picker keeps
    // the places the leg died for the order's lifetime and refuses them. The
    // ring is the camp, not the exact point: the node fifty yards from the
    // death is the same hunting ground.
    {
        OrderLegDeathSpots leg;
        AddOrderLegDeathSpot(leg, 3858, 1, 4759.0f, -6787.0f);
        CHECK(leg.count == 1);
        AddOrderLegDeathSpot(leg, 3858, 1, 4820.0f, -6730.0f);
        CHECK(leg.count == 1);
        CHECK(OrderLegDeathSpotNear(leg, 3858, 1, 4780.0f, -6800.0f));
        CHECK(!OrderLegDeathSpotNear(leg, 3858, 1, 5400.0f, -6787.0f));
        // Another map is another ground; another item another leg.
        CHECK(!OrderLegDeathSpotNear(leg, 3858, 0, 4759.0f, -6787.0f));
        CHECK(!OrderLegDeathSpotNear(leg, 3859, 1, 4759.0f, -6787.0f));
        // Only the latest places are held: the camp that killed the bot on
        // this leg is always refused, the oldest of five gives way.
        AddOrderLegDeathSpot(leg, 3858, 1, 6000.0f, -6787.0f);
        AddOrderLegDeathSpot(leg, 3858, 1, 7000.0f, -6787.0f);
        AddOrderLegDeathSpot(leg, 3858, 1, 8000.0f, -6787.0f);
        AddOrderLegDeathSpot(leg, 3858, 1, 9000.0f, -6787.0f);
        CHECK(leg.count == kOrderLegDeathSpots);
        CHECK(!OrderLegDeathSpotNear(leg, 3858, 1, 4759.0f, -6787.0f));
        CHECK(OrderLegDeathSpotNear(leg, 3858, 1, 9000.0f, -6787.0f));
        // The row farms another item now: the old leg's ground says nothing.
        AddOrderLegDeathSpot(leg, 100, 1, 9000.0f, -6787.0f);
        CHECK(leg.itemId == 100);
        CHECK(leg.count == 1);
    }

    // ---- cross-sea filter ----
    {
        std::vector<FarmZone> zones{ Zone(1, false), Zone(2, true), Zone(3, false), Zone(4, true) };
        DropCrossSeaFarmZones(zones);
        CHECK(zones.size() == 2);
        CHECK(zones[0].zoneId == 2);
        CHECK(zones[1].zoneId == 4);
    }
    {
        // With no zone on the bot's map the plan is left alone (the caller
        // refuses the trip, it does not silently empty the plan).
        std::vector<FarmZone> zones{ Zone(1, false), Zone(2, false) };
        DropCrossSeaFarmZones(zones);
        CHECK(zones.size() == 2);
    }
    {
        // A same-map plan keeps every zone, order untouched.
        std::vector<FarmZone> zones{ Zone(5, true), Zone(6, true) };
        DropCrossSeaFarmZones(zones);
        CHECK(zones.size() == 2);
        CHECK(zones[0].zoneId == 5);
    }

    if (failures)
        std::printf("%d farm-zone checks failed\n", failures);
    return failures ? 1 : 0;
}
