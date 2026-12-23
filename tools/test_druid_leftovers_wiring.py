"""Wiring pins: what the druid level-60 review (#210) still adds. Nothing here changes what a bot does.

Run: python3 -m unittest tools/test_druid_leftovers_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


class DruidLeftovers(unittest.TestCase):
    def test_the_tree_form_trigger_asks_whether_the_bot_knows_the_form(self):
        # "Tree of Life Form" is no Forever spell: an override that only reads the aura left the trigger always active.
        triggers = read("ai/playerbot/strategy/druid/DruidTriggers.h")
        start = triggers.index("class TreeFormTrigger")
        self.assertNotIn("IsActive", triggers[start:triggers.index("};", start)])

    def test_barkskin_reads_no_tree_form_aura(self):
        actions = read("ai/playerbot/strategy/druid/DruidActions.h")
        self.assertNotIn('HasAura("tree of life form", bot)', actions)

    def test_the_dropped_tb_talents_name_what_took_their_points(self):
        builds = read("forever/data/waterys/talent-builds.csv")
        for note in ("Blood Frenzy,replaces TB 276 ", "Living Spirit,replaces TB 295 ", "Moonglow,replaces TB 304 "):
            self.assertIn(note, builds)


if __name__ == "__main__":
    unittest.main()
