"""Balance: Starfire while Eclipse charges (408255) are stored, no Starfire on a clock and no "nature eclipse" row;
Wrath stays the filler. The charge aura is read by id: the talent passive is also called Eclipse.

Run: python3 -m unittest tools/test_balance_eclipse_wiring.py
"""
import pathlib
import unittest

DRUID = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/druid"


class BalanceEclipseWiringTest(unittest.TestCase):
    def test_rows(self):
        text = (DRUID / "BalanceDruidStrategy.cpp").read_text()
        self.assertRegex(text, r'"eclipse charges",\s*NextAction::array\(0, new NextAction\("starfire", ACTION_HIGH \+ 3\)')
        for gone in ('"arcane eclipse"', '"nature eclipse"', '"very often"'):
            self.assertNotIn(gone, text)
        self.assertIn('new NextAction("wrath filler", ACTION_IDLE)', text)

    def test_raid_kit_keeps_wrath_as_the_filler(self):
        text = (DRUID / "BalanceDruidStrategy.cpp").read_text()
        self.assertNotIn("BalanceDruidRaidStrategy::GetDefaultCombatActions", text)
        header = (DRUID / "BalanceDruidStrategy.h").read_text()
        raid = header[header.index("class BalanceDruidRaidStrategy"):]
        self.assertNotIn("NextAction** GetDefaultCombatActions() override;", raid)

    def test_trigger_reads_the_charge_aura(self):
        self.assertIn('creators["eclipse charges"] = [](PlayerbotAI* ai) { return new EclipseChargesTrigger(ai); };',
                      (DRUID / "DruidAiObjectContext.cpp").read_text())
        header = (DRUID / "DruidTriggers.h").read_text()
        body = header[header.index("class EclipseChargesTrigger"):]
        body = body[:body.index("\n    };")]
        self.assertIn("return bot->HasAura(408255);", body)


if __name__ == "__main__":
    unittest.main()
