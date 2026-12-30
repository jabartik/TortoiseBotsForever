"""Body pull, review round 6: the host glue and the policy text that the standalone tests cannot reach.

The pure rules are pinned by tools/test_run_hold_policy.cpp (lifted hold replays its stand-return token) and
forever/tools/test_run_orders.cpp (complete navmesh route, 1 yd endpoint tolerance). These pins keep the host code calling
them, and every new rule behind the body-pull row's flag (StandPullBody / kPlanFlagStandPullBody)."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ORDERS = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
RUN_ORDERS = (ROOT / "forever/src/host/run/TbRunOrders.cpp").read_text()
FACTS_PURE = (ROOT / "forever/src/host/run/TbRunFactsPure.h").read_text()
HOLD_PURE = (ROOT / "forever/src/host/run/TbRunHoldPure.h").read_text()
ORDERS_PURE = (ROOT / "forever/src/host/run/TbRunOrdersPure.h").read_text()


def body(text, start, end="\n}\n"):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class BodyPullRound6WiringTest(unittest.TestCase):
    def test_lifted_hold_replays_the_stand_return_token_on_body_rows_only(self):
        # finding 1: the replayed order carries the walk's token (RememberRunHold -> hold.spec), gated by the body row
        remember = body(ORDERS, "void RememberRunHold(Player* bot, Order const& o)", "\n}\n")
        self.assertIn("hold.spec.standReturnToken = run::LiftedHoldReplayToken(DungeonRun::StandReturnBodyRow(runRec->run), hold.standReturnToken);", remember)
        self.assertIn("inline std::uint32_t LiftedHoldReplayToken(bool bodyRow, std::uint32_t token)", HOLD_PURE)
        self.assertIn("return bodyRow ? token : 0;", HOLD_PURE)
        # the executor still drops a come/follow whose walk is no longer live (the token the replay now carries)
        self.assertIn('(o.verb == "come" || o.verb == "follow") && o.standReturnToken != 0 && !StandReturnMoveLiveFor(bot, o.standReturnToken)', ORDERS)

    def test_route_must_be_a_plain_navmesh_path(self):
        # finding 2: a shortcut, incomplete, no-path or not-using-path route is refused before the pack check
        walk = body(RUN_ORDERS, "if (bodyWalk)\n    {", "if (corpseWalk)")
        self.assertIn("od::BodyWalkPathUsable(check.facts.pathType)", walk)
        self.assertLess(walk.index("od::BodyWalkPathUsable("), walk.index("od::BodyWalkRouteComplete("))
        self.assertLess(walk.index("od::BodyWalkRouteComplete("), walk.index("readAt(route.front())"))
        self.assertIn("inline bool BodyWalkPathUsable(std::uint32_t pathType)", ORDERS_PURE)
        self.assertIn("(pathType & (kShortcut | kIncomplete | kNoPath | kNotUsingPath)) == 0", ORDERS_PURE)

    def test_route_end_meets_the_body_walk_arrival_tolerance(self):
        # finding 2: the endpoint tolerance is the walk's own arrival (1 yd), not the plain 3 yd
        walk = body(RUN_ORDERS, "if (bodyWalk)\n    {", "if (corpseWalk)")
        self.assertIn("check.point.z, DungeonRun::kStandPullStepOffArriveYd))", walk)
        self.assertNotIn("check.point.z, DungeonRun::kArriveYd))", walk)

    def test_patrol_scan_reaches_the_tank_offset_from_the_stand(self):
        # finding 4: a body-pull row's scan grows by the lead-to-stand displacement (the step-off is measured from the stand)
        scan = body(FACTS_PURE, "inline float StandPatrolScanYd(const Facts& f, const DungeonRun::Run& r)", "\n}\n")
        self.assertIn("ai::PlanStep const* const cur = DungeonRun::Current(r)", scan)
        self.assertIn("(cur->flags & ai::kPlanFlagStandPullBody)", scan)
        self.assertIn("DungeonRun::StandPullStand(r, *cur)", scan)
        self.assertIn("range += Dist3(f.leadX, f.leadY, f.leadZ, stand->x, stand->y, stand->z);", scan)
        # the displacement is added after every widen term, so it reaches all of them
        self.assertLess(scan.index("widen(u.x, u.y, u.z);"), scan.index("range += Dist3("))
        self.assertLess(scan.index("range += Dist3("), scan.index("return range;"))


if __name__ == "__main__":
    unittest.main()
