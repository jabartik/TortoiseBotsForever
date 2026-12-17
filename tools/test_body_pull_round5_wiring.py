"""Body pull, review round 5: the host glue and the policy text that the standalone tests cannot reach.

The pure rules are pinned by tools/test_run_hold_policy.cpp (stand-return claim), forever/tools/test_run_orders.cpp (route
completeness and roam bound) and tools/test_dungeon_run_policy.cpp (stale stays, off-anchor party, patrol scan reach). These pins
keep the host code calling them, and every new rule behind the body-pull row's flag (StandPullBody / kPlanFlagStandPullBody)."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
RUN_ORDERS = (ROOT / "forever/src/host/run/TbRunOrders.cpp").read_text()
RUN_FACTS = (ROOT / "forever/src/host/run/TbRunFacts.cpp").read_text()
FACTS_PURE = (ROOT / "forever/src/host/run/TbRunFactsPure.h").read_text()
POLICY = (ROOT / "runtime/DungeonRunPolicy.h").read_text()
API_GEN = (ROOT / "runtime/DungeonRunApi.gen.h").read_text()


def body(text, start, end="\n}\n"):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class BodyPullRound5WiringTest(unittest.TestCase):
    def test_route_must_be_complete_before_the_pack_check(self):
        # finding 3: an empty or prefix way is refused, never replaced by a straight segment from the bot to the point
        walk = body(RUN_ORDERS, "if (bodyWalk)\n    {", "if (corpseWalk)")
        self.assertIn("od::BodyWalkRouteComplete(check.way.size()", walk)
        # round 6 (finding 2): the endpoint tolerance is the body walk's own arrival (1 yd), not the plain 3 yd
        self.assertIn("check.point.z, DungeonRun::kStandPullStepOffArriveYd))", walk)
        self.assertLess(walk.index("od::BodyWalkRouteComplete("), walk.index("readAt(route.front())"))
        self.assertNotIn("route = { from, to };", RUN_ORDERS)

    def test_no_route_vertex_may_leave_the_tank_roam_bound(self):
        # finding 4: any vertex beyond ai::kStandPullTankRoamYd from the firing stand refuses the walk
        walk = body(RUN_ORDERS, "if (bodyWalk)\n    {", "if (corpseWalk)")
        self.assertIn("DungeonRun::StandPullStand(*walkRun, *bodyStep)", walk)
        self.assertIn("od::BodyWalkVertexInRoam(q.x, q.y, q.z, firingStand->x, firingStand->y, firingStand->z,", walk)
        self.assertIn("ai::kStandPullTankRoamYd", walk)
        self.assertLess(walk.index("od::BodyWalkRouteComplete("), walk.index("od::BodyWalkVertexInRoam("))
        self.assertLess(walk.index("od::BodyWalkVertexInRoam("), walk.index("readAt(route.front())"))

    def test_member_is_parked_only_by_a_stay_at_the_fight_point(self):
        # finding 2 (host): the member's own stay point is read from its "stay" position on its own map
        facts = body(RUN_FACTS, "m.staying = memberAi && memberAi->HasStrategy(\"stay\"", "m.healthPct = e.healthPct;")
        self.assertIn('memberPos.find("stay")', facts)
        self.assertIn("memberStay->second.mapId == bot->GetMapId()", facts)
        self.assertIn("m.stayKnown = true;", facts)
        # finding 2 (policy): the hold loop counts a member parked only by that stay, and issues a fresh one otherwise
        # (the PLACE/HOLD block lives in BodyPullPartyHold since the scan's claim; the stand's no-sight check calls it)
        hold = body(POLICY, "inline bool BodyPullPartyHold(", "\n}\n\n")
        self.assertIn("StandFightBackStayAtFightPoint(m, st, fight)", hold)
        self.assertNotIn("if (m.staying)\n", hold)
        self.assertIn("bool StandFightBackStayAtFightPoint(", POLICY)

    def test_patrol_scan_is_sized_from_the_row_allowance(self):
        # finding 6: the scan's step-off term is the row's own allowance (body 18 yd, plain 8 yd), not the plain constant
        scan = body(FACTS_PURE, "inline float StandPatrolScanYd(const Facts& f, const DungeonRun::Run& r)", "// And the plain pull's")
        self.assertIn("DungeonRun::StandPullStepOffAllowanceYd(r);", scan)
        self.assertNotIn("DungeonRun::kStandPullStepOffYd;", scan)
        self.assertIn("TB_RUN_FN float StandPullStepOffAllowanceYd(const Run& r)", POLICY)
        self.assertIn("StandPullStepOffAllowanceYd(const Run& r);", API_GEN)

    def test_off_anchor_body_walk_never_gathers_the_party(self):
        # finding 5: during the body walk, an off-anchor tank with a member not at the fight point pauses the tank alone; the
        # party-wide gather is not reached. The block is behind the body-pull row (standBody = StandPullBody).
        block = body(POLICY, "if (standBody && !bodyAtFight && anchor == AnchorState::Off && !HasActiveSummonRouteReturn(r))",
                     "if (r.phase != Phase::Gather)")
        self.assertIn("Pause(r, \"body pull: the tank is off the way back to", block)
        self.assertIn("r.bodyWalkGuid = 0;", block)
        self.assertNotIn("SendGather", block)


if __name__ == "__main__":
    unittest.main()
