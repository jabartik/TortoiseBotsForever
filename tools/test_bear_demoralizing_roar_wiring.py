"""The bear also puts Demoralizing Roar on an elite (bosses included) that lacks it, not only on 3+ mobs.

Run: python3 -m unittest tools/test_bear_demoralizing_roar_wiring.py
"""
import pathlib
import unittest

DRUID = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/druid"


class BearDemoralizingRoarWiringTest(unittest.TestCase):
    def test_bear_row_and_trigger(self):
        text = (DRUID / "TankFeralDruidStrategy.cpp").read_text()
        start = text.index("void TankFeralDruidStrategy::InitCombatTriggers")
        body = text[start:text.index("\n}", start)]
        self.assertRegex(body, r'"demoralizing roar on elite",\s*NextAction::array\(0, '
                               r'new NextAction\("demoralizing roar", ACTION_HIGH \+ 2\)')
        context = (DRUID / "DruidAiObjectContext.cpp").read_text()
        self.assertIn('creators["demoralizing roar on elite"] = [](PlayerbotAI* ai) '
                      '{ return new DemoralizingRoarOnEliteTrigger(ai); };', context)
        triggers = (DRUID / "DruidTriggers.cpp").read_text()
        start = triggers.index("bool DemoralizingRoarOnEliteTrigger::IsActive")
        body = triggers[start:triggers.index("\n}", start)]
        self.assertIn("DebuffTrigger::IsActive()", body)
        self.assertIn("creature->IsElite()", body)
        self.assertIn('ai->GetAura("demoralizing shout", target)', body)
        self.assertIn("!ShoutCoversRoar(", body)


if __name__ == "__main__":
    unittest.main()
