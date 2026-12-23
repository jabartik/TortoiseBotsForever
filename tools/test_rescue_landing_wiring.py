"""Codex r5 12-12 (fu/bfd-runcode): a rescue lands on exactly the position the policy read.

The policy reads live hostiles and liquid at (x, y, z) of the rescue order (a party member's spot or a plan point). The executor
(DoRescue, TbRunOrders.cpp) used to re-derive the height with a floor search and teleport to that floor plus 0.5: another floor of the
same column (a platform, a lower level) was then never read. Only an approach skip judges its own floor-adjusted landing. Run:
python3 tools/test_rescue_landing_wiring.py
"""
import os
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as fh:
        return fh.read()


class RescueLandingWiring(unittest.TestCase):
    def body(self):
        text = read("forever/src/host/run/TbRunOrders.cpp")
        start = text.index("OrderAnswer DoRescue(Party const& ctx")
        return text[start:text.index("OrderAnswer DoBring(", start)]

    def test_a_plain_rescue_never_rederives_the_height(self):
        body = self.body()
        self.assertIn("float const floor = p.skip ? GetHeightCompat(map, p.x, p.y, p.z, true, 4.0f) : INVALID_HEIGHT;", body)
        self.assertNotIn("GetHeightCompat(map, p.x, p.y, p.z);", body)
        # The landing is run::facts::RescueLanding (driven by the compiled policy test); a plain rescue passes no floor search.
        self.assertIn("run::facts::RescueLanding(p.skip, floor > INVALID_HEIGHT, floor, p.x, p.y, p.z, swim,", body)
        self.assertIn("lead->NearTeleportTo(p.x, p.y, ground + 0.5f, lead->GetOrientation());", body)

    def test_a_plain_rescue_checks_its_own_landing_for_liquid(self):
        body = self.body()
        # Liquid is read at the point and at the landing through the host's own reads; the verdict and the landing height are
        # run::facts::RescueLanding (the order's z + 0.5 for a plain rescue, the floor + kSkipFloorAboveYd for a skip).
        self.assertIn("liquid::PointRefusedOnMap(map, x, y, z)", body)
        self.assertIn("liquid::SwimPointOnMap(map, x, y, z) != liquid::SwimWay::Refused", body)
        self.assertIn("!= DungeonRun::RescueSpotVerdict::Ok)", body)
        self.assertIn('Refuse("landing"', body)


if __name__ == "__main__":
    unittest.main()
