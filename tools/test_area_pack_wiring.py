"""Check that the three rotations aim, probe and cast the ground spells through the tank-pack plan."""

import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
AI = ROOT / "ai/playerbot"


class AreaPackWiringTest(unittest.TestCase):
    def test_ground_rows_use_the_tank_pack(self):
        triggers = (AI / "strategy/triggers/GenericTriggers.cpp").read_text()
        actions = (AI / "strategy/actions/GenericSpellActions.cpp").read_text()
        self.assertIn("TankAreaPack(ai, countSpell)", triggers)
        self.assertIn("TankAreaPack(ai,", actions)
        self.assertIn("ai->CanCastSpell(spellId, point.x, point.y, point.z", actions)
        self.assertIn("ai->CastSpell(spellId, point.x, point.y, point.z", actions)

    def test_run_trace_emits_the_refusal(self):
        trace = (ROOT / "runtime/RunTrace.cpp").read_text()
        self.assertIn('e.ev = "area_refused"', trace)
        self.assertIn("elapsedMs_ - track.lastAreaRefusalMs < 2000", trace)


if __name__ == "__main__":
    unittest.main()
