#!/usr/bin/env python3
"""Wiring checks for order legs that fly.

A farm plan never offers a zone on another map, a far zone counts as reachable
when the multi-hop taxi route to the nearest known node saves enough walking,
and the order trip flies to that known node.

Run:
  python3 -m unittest forever/tools/test_guild_order_flight_wiring.py
  python3 forever/tools/test_guild_order_flight_wiring.py --mutate   # must FAIL (exit non-zero)
"""
import pathlib
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
MUTATE = False

SOURCES_POLICY = ROOT / "runtime/GuildOrderSourcesPolicy.h"
FARM_CPP = ROOT / "forever/src/host/TbHostGuildOrderFarm.cpp"


def read(path):
    return path.read_text(encoding="utf-8")


class TestGuildOrderFlight(unittest.TestCase):
    def test_cross_continent_zones_are_not_planned_and_far_reach_is_a_known_flight(self):
        farm = read(FARM_CPP)
        # The farm leg walks the bot's own continent: a zone on another map
        # is never planned, so no order is accepted for a zone it cannot
        # reach (the old plan idled until the order's clock ran out).
        self.assertIn("if (slice.mapId != botPos.GetMapId())", farm)
        # The reach test boards the same multi-hop taxi route the travel
        # layer does; a direct edge is not required.
        sources = read(SOURCES_POLICY)
        if MUTATE:
            sources = sources.replace("return in.walkYd - (in.toMasterYd + in.fromLandingYd) >= kFarmFlightSavedYd;",
                                      "return true;")
        self.assertIn("inline bool FarmZoneTravelReachable(FarmZoneTravelInputs const& in)", sources)
        self.assertIn("if (!in.onBotMap || in.walkYd < 0.0f)", sources)
        self.assertIn("return in.walkYd - (in.toMasterYd + in.fromLandingYd) >= kFarmFlightSavedYd;", sources)
        self.assertIn("tbhost::taxi::NodeRoute(bot, botTaxiNode, zoneNode).size() < 2", farm)
        self.assertIn("FarmZoneTravelReachable(reach)", farm)

        # The flight plan flies to the nearest KNOWN node (the destination's
        # own master may never have been visited) over the complete route,
        # and an order trip may land in a zone the bot has outgrown.
        mover = read(ROOT / "ai/playerbot/strategy/actions/MoveToTravelTargetAction.cpp")
        self.assertIn("tbhost::taxi::NearestKnownNode(bot, location.GetMapId()", mover)
        self.assertIn("tbhost::taxi::NodeRoute(bot, fromNode, toNode)", mover)
        self.assertIn('AI_VALUE2(std::string, "manual string", "future travel purpose") == "guild order"', mover)
        self.assertIn("destinationUsable = destZoneLevel &&", mover)
        self.assertIn("orderTrip);", mover)
        # An order trip lands where the rest of the walk avoids the other
        # faction's guarded towns; the plain nearest known node is only the
        # fallback when no such node is known.
        self.assertIn("tbhost::taxi::NearestKnownNodeAvoidingTowns(bot, location.GetMapId()", mover)
        # The boarding master is the nearest node with this team's mount: the
        # map-visible nearest can be the other faction's master at the same
        # hub (Flame Crest), and no plan boards from it.
        self.assertIn("tbhost::taxi::NearestBoardingNode(bot, botLocation.GetMapId()", mover)

        # The farm leg sets its target directly, so it must run the order
        # route gate itself. A walk through ground above the bot's level is
        # flown (or the point refused when no flight exists); the generic
        # pool gate's +5 margin admits the level-60 corridors that killed
        # bots on their way to Feralas/Un'Goro in the w11 run.
        self.assertIn("ai::SharedOrderRouteIsSurvivable(bot, &trip.destination->Point(), blocker)", farm)
        self.assertIn("ai::TravelRouteAreaTooHighForOrder(", farm)
        self.assertIn("OrderTravelWantsFlight(routeSafe, startsAboveLevel, approachReroute || zoneDeathFlight || stallFlight)",
            farm)
        self.assertIn("OrderTravelRefused(routeSafe, planned)", farm)
        self.assertIn("SetTarget(bot, trip, routeRefused)", farm)
        self.assertIn('"[W9] route-blocked bot={} item={} zone={} blocker={}"', farm)
        self.assertIn('"[W9] route-flight bot={} item={} zone={} safe={} start_high={} planned={}"', farm)
        gate = read(ROOT / "ai/playerbot/strategy/actions/ChooseTravelTargetAction.cpp")
        self.assertIn("SharedOrderRouteIsSurvivable", gate)
        self.assertIn("ai::RouteKeepsHighStartWalkOut(orderTrip, startTooHigh,", gate)
        self.assertIn("(orderTrip ? (allowHighStartSameZoneWalk ? 'o' : 's') : 'p')", gate)
        # An order leg inside the bot's own zone uses the pool margin: a
        # level-40 spot in the level-39 bot's zone is the plan's own ground,
        # and no flight can replace that walk (w14 varcus: one zone, four
        # refused searches, noprogress). Other zones keep the strict rule.
        if MUTATE:
            gate = gate.replace("ai::OrderRouteAreaTooHigh(areaLevel, bot->GetLevel(), sameZoneGround)",
                                "ai::TravelRouteAreaTooHighForOrder(areaLevel, bot->GetLevel())")
        self.assertIn("bool const sameZoneTrip = orderTrip && destZoneId != 0;", gate)
        self.assertIn("ai::OrderRouteAreaTooHigh(areaLevel, bot->GetLevel(), sameZoneGround)", gate)
        self.assertIn("ai::OrderRouteAreaTooHigh(level, bot->GetLevel(), nodeSameZoneGround)", gate)
        self.assertIn("bool const nodeSameZoneGround = sameZoneTrip && nodeZoneId == destZoneId;", gate)
        self.assertIn("uint32 startZoneId, uint32 destZoneId, std::string& blocker)", gate)
        self.assertIn("bool OrderRouteAreaTooHigh", read(ROOT / "ai/playerbot/policy/travel/TravelRouteDangerPolicy.h"))

        taxi = read(ROOT / "forever/src/host/TbHostTaxi.cpp")
        self.assertIn("uint32_t NearestBoardingNode(Player const* bot", taxi)
        self.assertIn("uint32_t NearestKnownNodeAvoidingTowns(Player const* bot", taxi)
        self.assertIn("ai::TravelRouteSampleCount(std::sqrt(sq))", taxi)
        self.assertIn("ai::TRAVEL_ROUTE_SAMPLE_RADIUS_YD, false)", taxi)
        self.assertIn("sPlayerbotAIConfig.avoidHostileTowns", taxi)
        # A town-free landing is only taken while its detour over the
        # nearest known node stays inside the cap: a Feralas spot flew past
        # Thalanaar to Cenarion Hold (1,000 yd farther) and the long walk
        # never finished. Past the cap the plain nearest node wins.
        self.assertIn("ai::FlightLandingDetourAcceptable(std::sqrt(nearestSq), std::sqrt(bestSq))", taxi)

        # A fight on the way does not end an order trip, and a death does
        # not park it: the order leg owns when the trip ends, so the walk
        # (or the next flight) resumes after a landing.
        travel = read(ROOT / "ai/playerbot/TravelMgr.cpp")
        self.assertIn("ai::OrderTripHoldsThroughCombat(IsGuildOrderTrip()", travel)
        self.assertIn("bool TravelTarget::IsGuildOrderTrip() const", travel)
        botai = read(ROOT / "ai/playerbot/PlayerbotAI.cpp")
        self.assertIn("errandTarget->IsGuildOrderTrip()", botai)

    def test_plan_time_route_probe_ranks_by_the_graph_and_drops_blocked_zones(self):
        # The plan used to rank zones by straight-line distance and offer
        # route-blocked ones, so every travel pick refused their points until
        # the leg moved to the next blocked zone. The travel pick now probes
        # the same gate SetTarget runs (graph route, or the taxi an order trip
        # boards) on the zone's best safe spots, drops what it cannot enter,
        # and ranks the rest by the journey time of that same route.
        farm = read(FARM_CPP)
        self.assertNotIn("(void)rankByTravelRoute", farm)
        self.assertIn("bool FarmZoneRouteReachable(Player* bot, uint32_t itemId, uint32_t zoneId,", farm)
        self.assertIn("ai::SharedOrderRouteLength(bot, &point, length, blocker, &seconds)", farm)
        self.assertIn("ai::EvaluateFlightPlan(bot, point, true, true, fromNode, toNode, &length, &seconds)", farm)
        self.assertIn("RememberedFarmRouteVerdict(bot, itemId, zoneId, nowMs, reachable, routeYd, routeSeconds)", farm)
        self.assertIn("if (rankByTravelRoute && !plan.zones.empty())", farm)
        self.assertIn("zone.reachable = FarmZoneRouteReachable(bot, itemId, zone.zoneId,", farm)
        self.assertIn("zone.travelSeconds = routeSeconds;", farm)
        self.assertIn("routeSpots[spot.zoneId].push_back({ spot.mapId, spot.x, spot.y, spot.z, score });", farm)
        self.assertIn("unreachable.push_back(zone.reachable ? 0 : 1);", farm)

        gate = read(ROOT / "ai/playerbot/strategy/actions/ChooseTravelTargetAction.cpp")
        self.assertIn("bool ai::SharedOrderRouteLength(Player* bot, WorldPosition* position, float& routeYd,", gate)
        self.assertIn("routeYd = route.getTotalDistance() + head + tail;", gate)
        self.assertIn("routeSeconds = seconds + (head + tail) / std::max(1.0f, context.speed);", gate)

        mover = read(ROOT / "ai/playerbot/strategy/actions/MoveToTravelTargetAction.cpp")
        self.assertIn("uint32_t& plannedFromNode, uint32_t& plannedToNode, float* routeYdOut, float* routeSecondsOut)", mover)
        self.assertIn("tbhost::taxi::NodeRoute(bot, fromNode, toNode)", mover)
        self.assertIn("*routeYdOut = flightYd;", mover)
        self.assertIn("ai::GetTaxiRouteCost(taxiLegsYd);", mover)

        contract = read(ROOT / "runtime/GuildOrderContract.h")
        self.assertIn("float routeYd = -1.0f;", contract)
        self.assertIn("float travelSeconds = -1.0f;", contract)
        sources = read(ROOT / "runtime/GuildOrderSourcesPolicy.h")
        self.assertIn("return a.routeYd < b.routeYd;", sources)


if __name__ == "__main__":
    if "--mutate" in sys.argv:
        MUTATE = True
        sys.argv.remove("--mutate")
    unittest.main()
