"""Mage area-spell fight clock wiring (#1265).

Run: python3 -m unittest tools/test_mage_fight_clock_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
AI = ROOT / "ai/playerbot"
MAGE = AI / "strategy/mage"


class MageFightClockWiringTest(unittest.TestCase):
    def test_gates_read_the_fight_clock_not_combat_start_time(self):
        for name in ("MageActions.h", "MageTriggers.h"):
            text = (MAGE / name).read_text()
            self.assertNotIn("GetCombatStartTime", text, name)
            self.assertIn("MageAreaOpenerOver()", text, name)

    def test_clock_is_touched_on_engage_and_in_combat_ticks(self):
        text = (AI / "PlayerbotAI.cpp").read_text()
        self.assertRegex(text, r"void PlayerbotAI::OnCombatStarted\(\)\s*\{\s*TouchMageFightClock\(\);")
        self.assertRegex(text, r"BOT_STATE_COMBAT\]\)\s*TouchMageFightClock\(\);\s*currentEngine->DoNextAction")

    def test_pull_orders_do_not_restart_the_fight_clock(self):
        # Pull orders keep restamping "combat start time" (the pull window reads it);
        # the fight clock is never written there.
        text = (AI / "strategy/actions/PullActions.cpp").read_text()
        self.assertNotIn("mageFightClock_", text)
        self.assertNotRegex(text, r"MageFightClock")

    def test_frost_pack_row_sits_between_window_and_flamestrike(self):
        text = (MAGE / "FrostMageStrategy.cpp").read_text()
        m = re.search(r'"ranged pack aoe",\s*NextAction::array\(0, new NextAction\("blizzard", ACTION_HIGH \+ 1\.5f\)', text)
        self.assertIsNotNone(m)
        self.assertRegex(text, r'"ranged medium aoe after opener",\s*NextAction::array\(0, new NextAction\("flamestrike", ACTION_HIGH \+ 1\)')
        self.assertRegex(text, r'"flamestrike window",\s*NextAction::array\(0, new NextAction\("blizzard", ACTION_HIGH \+ 2\)')

    def test_fire_and_arcane_unchanged(self):
        for name in ("FireMageStrategy.cpp", "ArcaneMageStrategy.cpp"):
            self.assertNotIn("ranged pack aoe", (MAGE / name).read_text(), name)

    def test_pack_trigger_registered_with_policy_constant(self):
        self.assertIn('creators["ranged pack aoe"]', (MAGE / "MageAiObjectContext.cpp").read_text())
        self.assertIn("AoeTrigger(ai, kFrostBlizzardPackTargets)", (MAGE / "MageTriggers.h").read_text())


if __name__ == "__main__":
    unittest.main()
