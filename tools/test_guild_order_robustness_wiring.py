"""Wiring of the guild order robustness rules (audit w23, order 952).

The pure rules of each fix live in runtime/ policies and have their own unit
tests. These checks are about the call sites in the host and engine code: the
travel watchdog must be inside the arming path, the bag baseline must be seeded
when a zone is picked (not on arrival, which swallowed the first gain), the
zone death move must leave a flight note behind, and the delivery walk cap must
run outside the moving gate in TbBotMgr or it never runs at all.
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
FARM = (ROOT / "forever/src/host/TbHostGuildOrderFarm.cpp").read_text()
STORE = (ROOT / "forever/src/host/TbHostGuildOrders.cpp").read_text()
DELIVER = (ROOT / "forever/src/host/TbHostGuildOrderDeliver.cpp").read_text()
DELIVER_H = (ROOT / "forever/src/host/TbHostGuildOrderDeliver.h").read_text()
ORDER_H = (ROOT / "forever/src/host/TbHostGuildOrderFarm.h").read_text()
BOTMGR = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
BOARD = (ROOT / "ai/playerbot/strategy/actions/MoveToTravelTargetAction.cpp").read_text()
CONFIG = (ROOT / "ai/playerbot/PlayerbotAIConfig.cpp").read_text()


def between(text, start, end):
    begin = text.index(start)
    return text[begin:text.index(end, begin)]


def set_target():
    return between(FARM, "bool SetTarget(Player* bot, Trip& trip, bool& routeRefused)",
        "void ClearSpot(Trip& trip)")


def step_travel():
    return between(FARM, "bool StepTravel(Player* bot", "void ClearTrip(Player* bot)")


def arrival_block():
    return between(FARM, "bool const inZone = zoneId != 0", "uint32_t const workedSec")


def death_move():
    return between(FARM, "bool DeathMovesFarmZone(Player* bot", "void RestoreLiftedFollow(Player* bot)")


def set_zone():
    return between(STORE, "void FarmStoreSetZone(", "void FarmStoreNoteZoneGathered(")


def zone_gathered():
    return between(STORE, "void FarmStoreNoteZoneGathered(", "void FarmStoreNoteSearchFailed(")


def search_failed():
    return between(STORE, "void FarmStoreNoteSearchFailed(", "void NoteSearchFailed(")


def delivery_set_target():
    return between(DELIVER, "SetTargetOutcome SetTarget(", "bool StepTravel(Player* bot")


def delivery_watch():
    return between(DELIVER, "bool TickDeliveryWatch(Player* bot)", "} // namespace guild_order_deliver")


def boarding():
    return between(BOARD, "static bool TryBoardFlightToTarget(", "// A pool bot whose travel move found no route")


def step_farm_item():
    return between(STORE, "bool StepFarmItem(Player* bot", "// Junk fishing pools carry herbs too")


class FarmTravelWatchdogTest(unittest.TestCase):
    """Fix 1: an armed trip that stops moving is re-planned and then retired."""

    def test_watchdog_inside_arming_path(self):
        travel = step_travel()
        self.assertIn("FarmTravelStalled(true, trip.lastMoveMs, nowMs)", travel)
        self.assertIn("kFarmTravelStallMoveYd", travel)
        self.assertIn("FarmTravelStallMovesZone(trip.travelStalls)", travel)
        self.assertIn("trip.lastMoveX = botPos.getX();", travel)
        self.assertIn("trip.lastMoveY = botPos.getY();", travel)

    def test_stall_replans_as_flight(self):
        travel = step_travel()
        self.assertIn("trip.forceFlight = true;", travel)
        self.assertIn('"[W9] farm-travel-stall', travel)
        self.assertIn("tbhost::taxi::NearestFlightMaster(bot, 60.0f)", travel)

    def test_force_flight_reaches_the_plan(self):
        target = set_target()
        self.assertIn("bool const stallFlight = trip.forceFlight;", target)
        self.assertRegex(target, r"OrderTravelWantsFlight\(routeSafe, startsAboveLevel,\s*"
            r"approachReroute \|\| zoneDeathFlight \|\| stallFlight\)")
        self.assertIn("trip.forceFlight = false;", target)

    def test_arrived_spot_never_stalls(self):
        travel = step_travel()
        self.assertIn("point.sqDistance2d(botPos) <= kArriveYd * kArriveYd", travel)

    def test_boarding_node_slack_leaves_the_npc_gate(self):
        board = boarding()
        self.assertIn("kFlightBoardNodeSlackYd", board)
        self.assertNotIn("distance(masterPos) > INTERACTION_DISTANCE", board)
        self.assertLess(board.index("if (botLocation.distance(masterPos) > kFlightBoardNodeSlackYd)"),
            board.index("bot->GetNPCIfCanInteractWith(guid"))
        self.assertEqual(BOARD.count("kFlightBoardNodeSlackYd"), 2)


class UnknownGroundTest(unittest.TestCase):
    """Fix 2: the source level never grades the ground a bot has to survive."""

    def test_planner_uses_ground_verdict(self):
        self.assertIn("FarmGroundSafety(int32_t(accum.groundLevel), botLevel)", FARM)
        self.assertNotIn("accum.groundLevel > 0 ? accum.groundLevel : accum.level", FARM)

    def test_broken_zone_excluded_by_default(self):
        self.assertIn('"AiPlayerbot.ExcludedZoneIds", "16593,616"', CONFIG)


class ZoneDeathFlightTest(unittest.TestCase):
    """Fix 3: a zone move made by the death rule flies out of the killing ground."""

    def test_death_move_notes_the_next_zone(self):
        move = death_move()
        note = move.index("NoteZoneDeathFlight(botGuidLow, itemId, nextZone, nowMs);")
        self.assertLess(note, move.index("SetFarmZone(botGuidLow, nextZone"))

    def test_flight_cleared_on_arrival(self):
        self.assertIn("ClearZoneDeathFlight(botGuidLow);", arrival_block())
        self.assertIn("ClearZoneDeathFlight(botGuidLow);",
            between(FARM, "void ForgetTrip(uint32_t botGuidLow)", "} // namespace guild_order_farm"))

    def test_note_is_keyed_by_item_and_zone(self):
        self.assertRegex(FARM, r"bool ZoneDeathFlightActive\(uint32_t botGuidLow, uint32_t itemId, "
            r"uint32_t zoneId, uint32_t nowMs\)")


class ZoneProgressResetTest(unittest.TestCase):
    """Fix 4: every gain restarts the zone clocks; a same-zone pick keeps the deaths."""

    def test_gain_resets_counters(self):
        gathered = zone_gathered()
        for field in ("workedSinceNewItemSec", "workedNoGainSec", "searchFailsInZone"):
            self.assertIn(f"record.{field} = 0;", gathered)
        self.assertNotIn("record.farmZoneGathered)\n        return", gathered)

    def test_same_zone_pick_keeps_death_count(self):
        zone = set_zone()
        self.assertIn("if (zoneChanged)", zone)
        self.assertRegex(zone, r"if \(zoneChanged\)\s*\{\s*record\.deathsInZone = 0;")

    def test_same_zone_rearm_clears_deaths_explicitly(self):
        move = death_move()
        self.assertGreaterEqual(move.count("ClearFarmRoadDeaths(botGuidLow, zoneId);"), 2)

    def test_bag_baseline_seeded_when_zone_picked(self):
        self.assertRegex(FARM, r"trip\.zoneId = nextZone;\s+trip\.lastCount = bagCount;")
        self.assertRegex(FARM, r"trip\.zoneId = zoneId;\s+trip\.lastCount = bagCount;")

    def test_arrival_does_not_snapshot_the_baseline(self):
        # The first in-zone tick must compare against the pick-time count, or
        # an item looted on the way there is swallowed as the baseline.
        self.assertRegex(FARM, r"if \(!trip\.zoneSinceMs\)\s*\{\s*trip\.zoneSinceMs = nowMs;\s*"
            r"trip\.routeRefusals = 0;\s*if \(bagCount > trip\.lastCount\)")


class DropDwellGraceTest(unittest.TestCase):
    """Fix 5: a drop or skin spot's first empty dwells are waited out."""

    def test_dwell_site_passes_zone_time(self):
        self.assertRegex(step_travel(), r"NoteSearchFailed\(botGuidLow, zoneId,\s*"
            r"trip\.drop \|\| trip\.skin, zoneDwellSec\)")

    def test_store_gates_the_count(self):
        self.assertIn("SearchFailsMoveZoneGated(record.searchFailsInZone, gathered, dropOrSkin, zoneDwellSec,",
            search_failed())
        self.assertIn("arrivedInZone, travelStuck)", search_failed())
        self.assertNotIn("if (SearchFailsMoveZone(record.searchFailsInZone, gathered))", search_failed())


class DeliveryRobustnessTest(unittest.TestCase):
    """Fix 6: a rerouted walk without a flight mails from here, and the cap runs."""

    def test_rerouted_walk_without_plan_hands_over(self):
        target = delivery_set_target()
        self.assertIn("if (trip.rerouteFlight && !planned)", target)
        self.assertIn("return SetTargetOutcome::HandOver;", target)

    def test_handover_outcome_ends_the_walk(self):
        self.assertIn("SetTargetOutcome::HandOver", between(DELIVER,
            "if (placed == SetTargetOutcome::RouteRefused)", "outReason = \"walking\";"))

    def test_death_log_carries_the_real_count(self):
        self.assertIn("&deathCount);", DELIVER)
        self.assertIn("trip.itemId, deathCount);", DELIVER)

    def test_watch_runs_outside_the_moving_gate(self):
        self.assertIn("bool TickDeliveryWatch(Player* bot);", DELIVER_H)
        self.assertLess(BOTMGR.index("TickDeliveryWatch(me)"), BOTMGR.index("TickBotOrder(me)"))
        watch = delivery_watch()
        self.assertIn("DeliveryWalkExpired(walk.walkedSec)", watch)
        self.assertIn("NoteDeliveryWalkOverdue(botGuidLow)", watch)
        self.assertIn("ClearTrip(bot);", watch)

    def test_overdue_row_is_nudged(self):
        self.assertIn("record.deliverNow = true;", between(STORE,
            "bool DeliveryStoreNoteWalkOverdue(", "void ForgetDeliveryStoreWatch("))


class RoundTwoTravelRecoveryTest(unittest.TestCase):
    """Fix 1: a stalled flight point, a refused road and a jumping plan."""

    def test_stalled_flight_point_is_retired_at_once(self):
        travel = step_travel()
        self.assertIn("bool const flightPoint = trip.flightPlanned || trip.stallFlightTried;", travel)
        self.assertIn("trip.tried.insert(trip.pointIndex);", travel)
        self.assertIn("trip.stallFlightTried = true;", travel)
        self.assertRegex(travel, r"NoteSearchFailed\(botGuidLow, zoneId,\s*"
            r"trip\.drop \|\| trip\.skin, zoneDwellSec, arrivedInZone, true\);")
        # The point is retired after the first stall, before the three-stall
        # walk ladder can spend two more minutes at the same master.
        self.assertLess(travel.index("if (flightPoint)"),
            travel.index("FarmTravelStallMovesZone(trip.travelStalls)"))

    def test_the_stall_clock_stops_in_combat(self):
        self.assertRegex(step_travel(),
            r"if \(bot->IsInCombat\(\)\)\s*trip\.lastMoveMs = 0;")

    def test_one_route_refusal_asks_for_a_flight_before_moving_the_zone(self):
        travel = step_travel()
        refusal = travel[travel.index("else if (routeRefused)"):]
        self.assertIn("++trip.routeRefusals;", refusal)
        self.assertIn("if (trip.routeRefusals > 1)", refusal)
        self.assertIn("trip.forceFlight = true;", refusal)
        self.assertLess(refusal.index("if (trip.routeRefusals > 1)"),
            refusal.index("else\n                trip.forceFlight = true;"))
        # A zone change spends the count; a same-zone arrival does too.
        self.assertGreaterEqual(travel.count("trip.routeRefusals = 0;"), 2)

    def test_the_repick_after_a_failed_search_skips_the_zone_left(self):
        travel = step_travel()
        self.assertIn("NextFarmZonePick(plan.zones,", travel)
        self.assertIn("row->farmZoneLeftId);", travel)

    def test_the_planner_normalizes_area_ids_and_rejects_bridges(self):
        self.assertIn("NormalizeFarmZoneId(rawAreaId,", FARM)
        self.assertIn("sPlayerbotAIConfig.IsWalkBridgeZone(rawAreaId)", FARM)

    def test_boarding_stage_uses_the_loaded_npc_and_names_its_failure(self):
        self.assertIn("tbhost::taxi::FlightMasterAtNode(bot, planFrom, stageMapId", BOARD)
        # ai/ has no TC_LOG_INFO; the line is a printf-format sLog line.
        self.assertIn('"[W9] flight-board-fail bot=%s node=%u dist=%d at_master=%d why=%s"', BOARD)
        self.assertIn("sLog.outString(", BOARD)
        self.assertNotIn('TC_LOG_INFO("tortoisebots",\n        "[W9] flight-board-fail', BOARD)
        self.assertIn('"flight board fail node"', BOARD)
        self.assertIn("NoteFlightBoardFail(ai, bot, fromNode,", boarding())

    def test_the_working_arm_is_logged(self):
        self.assertIn('"[W9] order-arm bot={} item={} zone={}"', STORE)
        self.assertLess(STORE.index("SetOrderWorking(rec.botGuidLow, true);"),
            STORE.index("[W9] order-arm"))


class RecoveryTravelTest(unittest.TestCase):
    """Fix 7: a recovering bot travels only when staying is the risk."""

    def test_step_farm_item_gates_travel(self):
        step = step_farm_item()
        self.assertIn("OrderRecoveryMayTravel(resurrectionSickness, leavingFarmZone, escapingDeathSpot)",
            step)
        self.assertIn("ai->IsDeathSpotAvoided(bot->GetMapId(),", step)
        self.assertIn("tbhost::guild_order_farm::BotFarmZoneId(bot) != row->farmZoneId", step)

    def test_recovers_in_place_without_a_reason(self):
        step = step_farm_item()
        self.assertRegex(step, r"if \(row && row->farmZoneId &&\s*"
            r"OrderRecoveryMayTravel\(")


if __name__ == "__main__":
    unittest.main()
