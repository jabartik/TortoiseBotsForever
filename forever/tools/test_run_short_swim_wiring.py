#!/usr/bin/env python3
"""The run checks a short swim again before launching the queued movement."""
import pathlib
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1] / "src/host"


class ShortSwimWiring(unittest.TestCase):
    def test_plain_run_row_queues_the_checked_swim(self):
        source = (ROOT / "run/TbRunOrders.cpp").read_text()
        self.assertIn("bool ShortRowSwim(", source)
        start = source.index("bool ShortRowSwim(")
        end = source.index("\n}", start)
        gate = source[start:end]
        self.assertIn("ai::PlanStepKind::Move", gate)
        self.assertIn("liquid::ShortSwimClear(lead, row.x, row.y, row.z)", gate)
        self.assertIn("liquid::ShortSwimClear(lead, row.x, row.y, z)", gate)
        move = source[source.index("OrderAnswer DoMove("):]
        self.assertLess(move.index("if (p.direct)"), move.index("ShortRowSwim("))
        self.assertLess(move.index("ShortRowSwim("), move.index("CheckLeadMove("))
        self.assertIn("batch.Back().straightSwim = straightSwim;", move)

    def test_queued_swim_rechecks_water_sight_and_doors(self):
        source = (ROOT / "run/TbRunLiquid.cpp").read_text()
        self.assertIn("bool ShortSwimClear(", source)
        start = source.index("bool ShortSwimClear(")
        end = source.index("\n}", start)
        gate = source[start:end]
        self.assertIn("ShortSwimLine(", gate)
        self.assertIn("LINEOFSIGHT_ALL_CHECKS", gate)
        self.assertIn("!map->FindClosedDoorOnSegment(", gate)
        orders = (ROOT / "TbOrders.cpp").read_text()
        self.assertIn("order.straightSwim = spec.straightSwim;", orders)
        move = orders[orders.index('    if (o.verb == "come")\n    {'):]
        self.assertLess(move.index("ShortSwimClear("), move.index("ai->Reset()"))
        self.assertIn('RunDoorPoint(ai, bot, 0, o.x, o.y, o.z, false, "run swim"', move)


if __name__ == "__main__":
    unittest.main()
