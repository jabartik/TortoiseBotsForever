"""Body pull, bp-strat180-r2-1217: a body row's step-off point is judged on the navmesh, and the refusal says where the way ended.

The pure rules are pinned by forever/tools/test_run_orders.cpp (StepOffOnMesh, BodyWalkUnreadTail).
These checks cover the shared path query, the plain-row switch and fallback, and the body walk's refusal text."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
FACTS = (ROOT / "forever/src/host/run/TbRunFacts.cpp").read_text()
RUN_ORDERS = (ROOT / "forever/src/host/run/TbRunOrders.cpp").read_text()
ORDERS_PURE = (ROOT / "forever/src/host/run/TbRunOrdersPure.h").read_text()


def body(text, start, end="\n}\n"):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class BodyPullStepOffMeshWiringTest(unittest.TestCase):
    def test_plain_switch_off_keeps_the_original_point_and_trace_without_path_queries(self):
        read = body(FACTS, "bool ReadStepOffPoint(Player* lead,")
        gate = body(FACTS, "bool const plainMesh =", ";")
        self.assertIn("!bodyRow && DungeonRun::Tuning().stepOffOnMesh && !c.rec->raid &&", gate)
        self.assertIn("!IsPlayerLed(*c.rec) && c.map && c.map->IsDungeon() && !c.map->IsRaid()", gate)
        self.assertIn("GetHeightCompat(map, px, py, stand.z + 5.0f)", read)
        self.assertIn("if (bodyRow || plainMesh)", read)
        mesh = body(read, "        if (bodyRow || plainMesh)\n", "\n        }\n")
        self.assertEqual(mesh.count("++pathQueries;"), 1)
        self.assertLess(read.index("if (!seesUnit(px, py, ground))"), read.index(mesh))
        self.assertIn("return take(p, x, y, z);", read[read.index(mesh) + len(mesh):])
        self.assertIn("bool const found = picked || (plainMesh && o.stepOffKnown);\n    finish(found, taken);", read)
        self.assertIn("found ? \"point found\" : \"no point\", rejects.c_str()", read)

    def test_plain_mesh_keeps_first_sighted_point_if_no_walkable_point_passes(self):
        read = body(FACTS, "bool ReadStepOffPoint(Player* lead,")
        self.assertIn("if (plainMesh && pathQueries - pathsBefore >= 6)\n            return true;", read)
        self.assertIn("if (plainMesh && pathQueries == pathsBefore)\n            take(p, px, py, ground);", read)
        self.assertIn("float const fromStand = ai::PlanDistance(x, y, z, stand.x, stand.y, stand.z);", read)
        self.assertIn("!orders::PlainStepOffCanWalk(fromStand, fromLead, DungeonRun::kStandPullStepOffYd,", read)

    def test_step_off_search_shares_the_body_rows_navmesh_check(self):
        read = body(FACTS, "bool ReadStepOffPoint(Player* lead,", "\n}\n")
        # plain rows keep the old bound; a body row stops at kBodyPullStepOffYd
        self.assertIn("float const limitYd = bodyRow ? DungeonRun::kBodyPullStepOffYd : DungeonRun::kStandPullStepOffSearchYd;", read)
        # the body bound is 3D from the stand
        self.assertIn("if (bodyRow && ai::PlanDistance(px, py, ground, stand.x, stand.y, stand.z) > DungeonRun::kBodyPullStepOffYd)", read)
        # Both rows use the same path query and pass their own search limit to the endpoint checks.
        self.assertEqual(read.count("PathGenerator path(lead);"), 1)
        self.assertLess(read.index("if (bodyRow || plainMesh)"), read.index("PathGenerator path(lead);"))
        self.assertLess(read.index("PathGenerator path(lead);"), read.index("orders::StepOffOnMesh("))
        self.assertIn("PathCalculateCompat(path, G3D::Vector3(stand.x, stand.y, stand.z), G3D::Vector3(px, py, ground), false);", read)
        self.assertIn("startPos.loadMapAndVMaps(goalPos, lead->GetInstanceId());", read)
        self.assertIn("DungeonRun::kStandPullStepOffArriveYd", read)
        # every verdict: Skip goes on, Snap re-tests sight from the path's end and stores that end, Accept stores the point
        self.assertIn("case orders::StepOffMeshPick::Skip:\n                return reject(p, \"path\", yd);", read)
        self.assertIn("if (ai::PlanDistance(end.x, end.y, end.z, stand.x, stand.y, stand.z) > limitYd)", read)
        # the shared sight lambda: current sight to the unit, and for an ahead probe also the blocked ahead sample; each ray counted
        self.assertIn("auto const seesUnit = [&](float cx, float cy, float cz)", read)
        self.assertIn("if (!IsInLineOfSightCompat(map, cx, cy, cz + 2.0f, ux, uy, uz + 2.0f))", read)
        self.assertIn("return IsInLineOfSightCompat(map, cx, cy, cz + 2.0f, o.aheadBlockX, o.aheadBlockY, o.aheadBlockZ + 2.0f);", read)
        self.assertEqual(read.count("++losQueries;"), 2)
        self.assertIn("if (!seesUnit(px, py, ground))", read)
        self.assertIn("if (!seesUnit(end.x, end.y, end.z))", read)
        # review round 1: the snapped end must still be dry, and a displaced Accept endpoint must see the unit too
        self.assertIn("if (liquid::PointRefusedOnMap(map, end.x, end.y, end.z))", read)
        self.assertLess(read.index("case orders::StepOffMeshPick::Snap:"),
                        read.index("if (liquid::PointRefusedOnMap(map, end.x, end.y, end.z))"))
        self.assertLess(read.index("if (liquid::PointRefusedOnMap(map, end.x, end.y, end.z))"), read.index("x = end.x;"))
        # review MEDIUMs: a snapped end inside the tank's arrival tolerance is no step it can take, so keep searching;
        # A displaced Accept endpoint must also pass the search limit and dry-ground checks.
        snap = read[read.index("case orders::StepOffMeshPick::Snap:"):read.index("case orders::StepOffMeshPick::Accept:")]
        self.assertIn("lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ()) <=", snap)
        self.assertIn("DungeonRun::kStandPullStepOffArriveYd)", snap)
        self.assertIn("if (!seesUnit(end.x, end.y, end.z))", snap)
        self.assertLess(snap.index("kStandPullStepOffArriveYd"), snap.index("if (!seesUnit(end.x, end.y, end.z))"))
        self.assertLess(snap.index("if (!seesUnit(end.x, end.y, end.z))"), snap.index("x = end.x;"))
        accept = read[read.index("case orders::StepOffMeshPick::Accept:"):]
        self.assertIn("float const edx = end.x - px, edy = end.y - py, edz = end.z - ground;", accept)
        self.assertIn("if (edx * edx + edy * edy + edz * edz > 0.0001f)", accept)
        self.assertIn("ai::PlanDistance(end.x, end.y, end.z, stand.x, stand.y, stand.z) > limitYd", accept)
        self.assertIn("liquid::PointRefusedOnMap(map, end.x, end.y, end.z)", accept)
        self.assertIn("if (!seesUnit(end.x, end.y, end.z))", accept)
        self.assertIn("x = end.x;", read)
        self.assertIn("o.stepOffX = x;", read)
        # the counters: a path query and a sight query are both counted on the report
        self.assertIn("++pathQueries;", read)

    def test_body_flag_comes_from_the_pull_row_and_reaches_the_read(self):
        self.assertIn('#include "host/run/TbRunOrdersPure.h"', FACTS)
        # review MEDIUM: the policy's own predicate (player-led runs and rows with no fight point are plain rows here too)
        self.assertIn("bool const bodyRow = sightStand && DungeonRun::StandReturnBodyRow(rec.run);", FACTS)
        self.assertNotIn("sightRow->flags", FACTS)
        self.assertIn("[&c, sightStand, bodyRow, row](std::uint64_t handle, bool wantLos, fx::StandPullUnitObs& o)", FACTS)
        self.assertIn("bool const aheadProbe = bodyRow && o.losStand && DungeonRun::Tuning().bodyPullAfterLap &&", FACTS)
        self.assertIn("!o.losStandAhead && o.aheadBlockMs > 0 &&\n"
                      "                        !o.aheadBlockLead;", FACTS)
        step_off = body(FACTS, "if (!o.losStand || aheadProbe)", "\n                    }")
        self.assertIn("ReadStepOffPoint(c.lead, *sightStand, creature->GetPositionX(), creature->GetPositionY(),", step_off)
        self.assertIn("creature->GetPositionZ(), bodyRow, aheadProbe, plainMesh, o,", step_off)
        self.assertIn("c.R().losQueries, c.R().pathQueries, handle, row ? row->flags : 0u);", step_off)
        # round 2: a body row's search turns -12 then +12 deg once the straight ray found nothing, and traces the read
        read2 = body(FACTS, "bool ReadStepOffPoint(Player* lead,", "\n}\n")
        self.assertIn("fx::ScanStepOffProbes(stand.x, stand.y, dx, dy, limitYd, bodyRow,", read2)
        self.assertNotIn("continue;", read2)
        self.assertIn("step-off read unit=%llx flags=0x%x", read2)
        self.assertIn("step-off point unit=%llx", read2)
        pure = (ROOT / "forever/src/host/run/TbRunFactsPure.h").read_text()
        self.assertIn("{0.0f, -kStepOffProbeTurnDeg, kStepOffProbeTurnDeg}", pure)
        self.assertIn("a < (bodyRow ? 3 : 1)", pure)

    def test_pure_helpers_are_declared_with_the_accept_snap_skip_rule(self):
        self.assertIn("enum class StepOffMeshPick : std::uint8_t", ORDERS_PURE)
        self.assertIn("inline StepOffMeshPick StepOffOnMesh(std::uint32_t pathType, std::size_t vertices", ORDERS_PURE)
        self.assertIn("if (vertices < 2 || !BodyWalkPathUsable(pathType))", ORDERS_PURE)
        self.assertIn("BodyWalkRouteComplete(vertices, endX, endY, endZ, candX, candY, candZ, arriveYd - 0.25f)", ORDERS_PURE)
        self.assertIn("if (std::sqrt(dx * dx + dy * dy) <= 2.0f && std::fabs(endZ - candZ) <= 1.5f)", ORDERS_PURE)
        self.assertIn("inline std::string BodyWalkUnreadTail(", ORDERS_PURE)

    def test_refusal_keeps_its_code_and_names_where_the_way_ended(self):
        walk = body(RUN_ORDERS, "if (bodyWalk)\n    {", "if (corpseWalk)")
        self.assertIn('Refuse("unread", NameOf(bot) + "\'s way to its body-pull step-off point is not read in full" +', walk)
        self.assertIn("od::BodyWalkUnreadTail(check.way.size(), wayEnd.x, wayEnd.y, wayEnd.z, check.point.x, check.point.y, check.point.z));", walk)
        self.assertNotIn("is not read in full.\");", RUN_ORDERS)
        # the route-complete gate itself is unchanged (round 6 pins it too)
        self.assertIn("check.point.z, DungeonRun::kStandPullStepOffArriveYd))", walk)


if __name__ == "__main__":
    unittest.main()
