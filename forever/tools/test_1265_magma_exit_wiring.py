"""Wiring pins for the magma trap fix (#1265, The Shaper's Terrace step 119): bots that stand in magma were refused every move out.

A1: the run's own exit walk (LiquidExitTick) is judged by the exit rule in the host's move judge (ExitPrefix: one wet prefix up to 30 yd,
damaging samples only), and only that order, and only while the mover's own spot is damaging. Every other order keeps the step rules.

Run: python3 -m unittest forever/tools/test_1265_magma_exit_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
ORDERS = ROOT / "forever" / "src" / "host" / "run" / "TbRunOrders.cpp"
LIQUID_H = ROOT / "forever" / "src" / "host" / "run" / "TbRunLiquid.h"
POLICY = ROOT / "runtime" / "DungeonRunPolicy.h"
MOVEMENT = ROOT / "ai" / "playerbot" / "strategy" / "actions" / "MovementActions.cpp"


def body(text, start, end):
    at = text.index(start)
    return text[at:text.index(end, at)]


class ExitWayIsJudgedByTheExitRule(unittest.TestCase):
    def test_check_lead_move_takes_the_exit_judge_only_for_the_exit_order_and_a_wet_mover(self):
        text = ORDERS.read_text()
        check = body(text, "MoveCheck CheckLeadMove(", "// ---- queueing ----")
        self.assertIn("bool keepWay = false, bool exitOrder = false", check)
        self.assertIn("bool const exitWay = exitOrder && liquid::ExitPointWetOnMap(map, ox, oy, oz);", check)
        # the exit judge is the first branch of the route judge, the swim and wade judges follow it
        route = body(check, "if (exitWay)\n", "else if (swim)")
        self.assertIn("liquid::PathExitRefused(way, way.size(), exitWet, &where)", route)
        # the wet destination test and the "already at the point" test read the exit rule too
        self.assertEqual(check.count("exitWay ? liquid::ExitPointWetOnMap(map, point.x, point.y, point.z)"), 2)

    def test_the_move_and_the_walk_name_the_exit_order_by_the_run_state(self):
        text = ORDERS.read_text()
        self.assertEqual(text.count("DungeonRun::IsLiquidExitOrder(ctx.runRec->run, order)"), 2)
        self.assertIn("CheckLeadMove(lead, wanted, ctx.fromRun, gather, wade, swim, false, exitOrder)", text)
        self.assertIn("CheckLeadMove(bot, wanted, ctx.fromRun, false, wade, swim, corpseWalk || bodyWalk, exitOrder)", text)
        # a player's order is never the exit order
        self.assertEqual(text.count("bool const exitOrder = ctx.fromRun &&"), 2)

    def test_the_step_rules_keep_their_10_yd_prefix(self):
        self.assertIn("constexpr float kStartPrefixMaxYd = 10.0f;", LIQUID_H.read_text())
        self.assertIn("constexpr float kExitPrefixMaxYd = 30.0f;", LIQUID_H.read_text())

    def test_the_policy_compares_the_exit_order_without_its_stay_range(self):
        policy = POLICY.read_text()
        fn = body(policy, "TB_RUN_FN bool IsLiquidExitOrder(", "}\n")
        self.assertIn("WithoutStayRange(order) == WithoutStayRange(r.liquidExitOrder)", fn)

    def test_the_exit_walk_goes_out_with_its_arrival_range(self):
        policy = POLICY.read_text()
        tick = body(policy, "inline bool LiquidExitTick(", "// The lead bot's body is a gather point")
        self.assertIn("WithStayRange(MoveOrder(x, y, z, false), kLiquidExitArriveYd)", tick)
        self.assertIn("WithStayRange(WalkOrder(wetMember->name, tx, ty, tz), kLiquidExitArriveYd)", tick)
        self.assertIn("constexpr float kLiquidExitArriveYd = 0.5f;", policy)
        self.assertIn("constexpr std::uint32_t kLiquidExitRefusedMs = 1000;", policy)


class DispatcherKeepsTheWayOut(unittest.TestCase):
    """A2: the dispatcher walks a bot in magma out by the leading wet run of the route the route check allowed."""

    def test_dispatch_movement_asks_the_leading_wet_run_not_three_yards(self):
        text = MOVEMENT.read_text()
        loop = body(text, "bool const leadingWetTracked", "// dmn-r9c:")
        self.assertIn("ai::WalkingOutOfMagma(botInMagma, dryWaypointSeen, i + 1 == pointPath.size())", loop)
        # the bot's own spot is read once, up front, and only on a map where magma can be
        self.assertIn("dispatchMagmaGuard && !bot->GetTransport() && MagmaGuardOn(bot)", loop)
        # the leading run ends at the first waypoint whose launched z is dry
        self.assertIn("dryWaypointSeen = !WorldPosition(bot->GetMapId(), p.x, p.y, p.z).isInMagma(dispatchTerrain);", loop)

    def test_a_lone_wet_goal_keeps_the_three_yard_rule(self):
        text = MOVEMENT.read_text()
        single = body(text, "static bool DispatchPointMagmaChecked(", "// The follow slot / chase goal")
        self.assertIn("dx * dx + dy * dy <= kMagmaWalkOutYd * kMagmaWalkOutYd", single)

    def test_the_rule_is_in_the_policy_header(self):
        policy = (ROOT / "ai" / "playerbot" / "MagmaHazardPolicy.h").read_text()
        self.assertIn("inline bool WalkingOutOfMagma(bool botInMagma, bool dryWaypointSeen, bool lastWaypoint)", policy)


if __name__ == "__main__":
    unittest.main()
