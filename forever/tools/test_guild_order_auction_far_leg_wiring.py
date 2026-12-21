#!/usr/bin/env python3
"""Wiring test: a guild order's auction leg is offered and travelled to from anywhere.

A craft order's reagent leg used to be offered only when an auctioneer already
stood within 300 yards: a bot out in the world fell through to a sub-order or
the need list without the auction house ever being tried. The leg must price
the market through the bot's own house before the trip, and fly the bot to a
counter when none stands in reach.

Run:
  python3 -m unittest forever/tools/test_guild_order_auction_far_leg_wiring.py
  python3 forever/tools/test_guild_order_auction_far_leg_wiring.py --mutate   # must FAIL
"""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
MUTATE = False
MUTATED_ORDERS = None
ORDERS = "forever/src/host/TbHostGuildOrders.cpp"
AUCTION = "forever/src/host/TbHostAuction.cpp"
TRAVEL = "forever/src/host/travel/TbTravelCore.cpp"


def read(rel):
    if rel == ORDERS and MUTATED_ORDERS is not None:
        return MUTATED_ORDERS
    with open(os.path.join(ROOT, rel), "r", encoding="utf-8") as f:
        return f.read()


def member_body(text, signature):
    start = text.index(signature)
    end = text.index("\n    }", start)
    return text[start:end]


def function_body(text, signature):
    start = text.index(signature)
    end = text.index("\n}", start)
    return text[start:end]


class TestGuildOrderAuctionFarLeg(unittest.TestCase):
    def test_probe_prices_the_market_without_a_counter_in_reach(self):
        orders = read(ORDERS)
        check = member_body(orders, "bool CanBuyOnAuction(")
        # A far bot is priced through its own house, and only a bot that can
        # neither walk nor fly to a counter refuses the leg.
        self.assertIn("if (!auctioneer && !MayFlyToAuctioneer(bot))", check)
        self.assertIn("QueryMarketByItemId(bot, auctioneer, itemId)", check)
        self.assertNotIn("if (!auctioneer)\n            return false;", check)

    def test_counter_trip_flies_before_the_walk_cap(self):
        orders = read(ORDERS)
        reach = member_body(orders, "static CounterResult ReachCounter(")
        self.assertIn("TeleportToAuctioneer(bot)", reach)
        self.assertLess(reach.index("TeleportToAuctioneer(bot)"),
                        reach.index("AuctionLegTravelCapped"))
        # One flight per visit, and the rule only moves a bot that may move.
        self.assertIn("mem.visit.teleported", reach)
        fly = function_body(orders, "bool MayFlyToAuctioneer(")
        for gate in ("CanTeleportNow(", "GroupedWithRealPlayer(bot)", "OrderBotMayFly(bot)",
                     "NearestAuctioneerSpawn(",
                     "BotFactionGroupMask(bot)"):
            self.assertIn(gate, fly)
        trip = function_body(orders, "bool TeleportToAuctioneer(")
        self.assertIn("TeleportTo(spawn.mapId, spawn.x, spawn.y, spawn.z, spawn.o)", trip)

    def test_counter_trip_does_not_steal_a_pinned_travel_journey(self):
        orders = read(ORDERS)
        trip = function_body(orders, "bool TeleportToAuctioneer(")
        guard = "HasPinnedTravelTarget(bot)"
        self.assertIn(guard, trip)
        self.assertLess(trip.index(guard), trip.index("DropTravelTarget(bot)"))
        self.assertLess(trip.index(guard), trip.index("bot->TeleportTo("))

    def test_pinned_probe_holds_the_auction_leg_instead_of_dropping_the_ladder(self):
        orders = read(ORDERS)
        check = member_body(orders, "bool CanBuyOnAuction(")
        pin = check.index("HasPinnedTravelTarget(bot)")
        branch = check[pin:]
        branch = branch[:branch.index(";") + 1]
        # Pinned travel owns the tick: the probe must offer the leg (true) so
        # the ladder stays on BuyAh and StepBuy/StepRelist answer "walking".
        # Returning false here would drop the ladder to a non-auction source
        # for that pass if the guard ever fires.
        self.assertIn("return true;", branch)
        self.assertNotIn("return false", branch)

    def test_market_query_falls_back_to_the_bot_house(self):
        auction = read(AUCTION)
        query = function_body(auction, "std::vector<AhListingView> QueryMarketByItemId(")
        self.assertIn("sAuctionMgr->GetAuctionsMap(bot->GetFaction())", query)

    def test_auctioneer_spawns_are_cached_with_their_house(self):
        travel = read(TRAVEL)
        self.assertIn("AuctionHouseSpawnData().push_back", travel)
        self.assertIn("GetAuctionHouseEntry(info.faction, &houseId)", travel)

    def test_pinned_travel_suspends_auction_work_and_visit_clocks(self):
        orders = read(ORDERS)
        tick = function_body(orders, "void TickBotOrder(Player* bot)")
        pin = tick.index("HasPinnedTravelTarget(bot)")
        self.assertLess(pin, tick.index("AuctionBuy().NoteAuctionLegLeft(botGuidLow);"))
        self.assertLess(pin, tick.index("DecideOrderStep(in)"))
        self.assertIn("AuctionBuy().SuspendForPinnedTravel(botGuidLow, true", tick)
        self.assertIn("AuctionBuy().SuspendForPinnedTravel(botGuidLow, false", tick)

        clock = function_body(orders, "void TickOrderWorkClock(Player* bot, uint32_t elapsedMs)")
        self.assertIn("HasPinnedTravelTarget(bot)", clock)

        reach = member_body(orders, "static CounterResult ReachCounter(")
        self.assertIn("HasPinnedTravelTarget(bot)", reach)
        self.assertIn("DecideAuctionCounter(facts)", reach)
        self.assertLess(reach.index("DecideAuctionCounter(facts)"), reach.index("TeleportToAuctioneer(bot)"))
        self.assertLess(reach.index("DecideAuctionCounter(facts)"), reach.index("MovePoint("))
        self.assertIn("AuctionCounterAction::Suspended", reach)
        self.assertIn("UpdatePinnedClock(mem.visit, true, nowMs)", reach)

        buy = member_body(orders, "bool StepBuyOnAuction(")
        self.assertIn("HasPinnedTravelTarget(bot)", buy)
        self.assertLess(buy.index("HasPinnedTravelTarget(bot)"), buy.index("ReachCounter("))
        relist = member_body(orders, "bool StepRelistOnAuction(")
        self.assertIn("HasPinnedTravelTarget(bot)", relist)
        self.assertLess(relist.index("HasPinnedTravelTarget(bot)"), relist.index("ReachCounter("))

    def test_auction_pin_policy_builds_and_passes(self):
        gxx = shutil.which("g++")
        if not gxx:
            self.skipTest("no g++")
        with tempfile.TemporaryDirectory(prefix="guild-order-auction-policy-") as tmp:
            exe = os.path.join(tmp, "test_guild_order_auction_policy")
            built = subprocess.run(
                [gxx, "-std=c++17", "-O1", "-Wall", "-Wextra",
                 os.path.join(ROOT, "tools", "test_guild_order_auction_policy.cpp"), "-o", exe],
                capture_output=True, text=True, timeout=180)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([exe], capture_output=True, text=True, timeout=60)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            self.assertIn("guild order auction policy: all tests passed", ran.stdout)

if __name__ == "__main__":
    if "--mutate" in sys.argv:
        MUTATE = True
        sys.argv.remove("--mutate")
        # The mutation the check exists for: the leg keeps waiting out the
        # walk budget instead of flying to a counter it never reaches.
        text = open(os.path.join(ROOT, ORDERS), encoding="utf-8").read()
        MUTATED_ORDERS = text.replace(
            "if (!mem.visit.teleported && TeleportToAuctioneer(bot))", "if (false)")
    unittest.main()
