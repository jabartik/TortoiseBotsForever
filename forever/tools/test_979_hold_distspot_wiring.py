"""Wiring pin for TBF #979: a party attacker read on a hold step carries its distance from the hold's spot.

The hold guard (`runtime/DungeonRunPolicy.h` GuardEligible, HoldGuardTarget) picks only a unit whose `distSpot` is
within the hold's radius; -1 (not read) is always refused. The glue's `addAttackers` builds `partyAttackers` and must
set `distSpot` on a hold step, using the same 3D read as the patrollers (`TbRunFactsPure.h`, `fromPoint`) and the hold
area (`InHoldArea`, `ai::PlanDistance`). The pure side cannot reach this lambda, so the pin reads the glue source.

Run: python3 -m unittest forever/tools/test_979_hold_distspot_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SRC = ROOT / "forever" / "src"


def block(source, marker, end_marker):
    start = source.index(marker)
    end = source.index(end_marker, start)
    return source[start:end]


class PartyAttackersCarryTheHoldDistance(unittest.TestCase):
    def setUp(self):
        self.glue = (SRC / "host" / "run" / "TbRunFacts.cpp").read_text()
        self.lam = block(self.glue, "auto addAttackers = [&](Unit* victim", "f.partyAttackers.push_back(u);")

    def test_the_lambda_sets_distSpot_on_a_hold_step(self):
        # The current step is read the way the consumer reads it (Current, as InHoldArea does), and only a Hold step sets the distance.
        self.assertIn("DungeonRun::Current(c.rec->run)", self.lam)
        self.assertNotIn("FactStep", self.lam)
        self.assertIn("hold->kind == ai::PlanStepKind::Hold", self.lam)
        self.assertIn("u.distSpot = fx::Dist3(u.x, u.y, u.z, hold->x, hold->y, hold->z);", self.lam)

    def test_the_distance_is_set_after_the_position_is_read(self):
        # distSpot is computed from u.x/u.y/u.z, so it must come after they are filled in.
        self.assertLess(self.lam.index("u.z = attacker->GetPositionZ();"), self.lam.index("u.distSpot ="))

    def test_a_non_hold_step_keeps_the_default(self):
        # Every other step leaves distSpot at its -1 default: the assignment exists only inside the Hold branch.
        assign = self.lam.index("u.distSpot =")
        self.assertIn("if (ai::PlanStep const* const hold", self.lam[:assign])
        self.assertNotIn("distSpot = -1", self.lam)

    def test_the_hold_radius_check_still_reads_distSpot(self):
        # The consumer this feeds: GuardEligible refuses a hold-bounded pick with distSpot < 0 or beyond the radius.
        policy = (ROOT / "runtime" / "DungeonRunPolicy.h").read_text()
        self.assertIn("if (holdRadius > 0.0f && (u.distSpot < 0.0f || u.distSpot > holdRadius))", policy)


if __name__ == "__main__":
    unittest.main()
