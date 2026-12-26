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

    def test_frost_flamestrike_checks_the_opener_before_the_pack(self):
        triggers = (AI / "strategy/triggers/GenericTriggers.cpp").read_text()
        start = triggers.index("bool AoeTrigger::IsActive()")
        body = triggers[start:triggers.index("\n}\n", start)]
        self.assertLess(body.index("if (!AreaOpenerReady())"), body.index("TankAreaPack(ai, countSpell)"))

    def test_tankless_and_linked_death_fights_use_the_existing_area_rules(self):
        values = (AI / "strategy/values/AoeValues.cpp").read_text()
        start = values.index("AreaPackPlan TankAreaPackValue::Calculate()")
        body = values[start:values.index("\n}\n", start)]
        self.assertIn("for (Player* member : LiveGroupMembers(group))", body)
        self.assertIn("member->IsAlive() && ai->IsSafe(member) && ai->IsTank(member)", body)
        self.assertIn("UsesTankAreaPack(true, false, hasLivingTank, enemies.size())", body)
        self.assertIn("if (ScanBossLinkedDeath(ai, bot).active)\n        return {};", body)


if __name__ == "__main__":
    unittest.main()
