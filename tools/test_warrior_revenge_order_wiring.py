"""Protection row order: a usable Revenge (5 rage, short window) goes before Sunder Armor; the
pack rows (Thunder Clap, Demoralizing Shout) stay above it.

Run: python3 -m unittest tools/test_warrior_revenge_order_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
WARRIOR = ROOT / "ai/playerbot/strategy/warrior"


class RevengeOrderWiringTest(unittest.TestCase):
    def test_revenge_sits_above_sunder_and_below_the_pack_rows(self):
        text = (WARRIOR / "ProtectionWarriorStrategy.cpp").read_text()
        start = text.index("void ProtectionWarriorStrategy::InitCombatTriggers")
        body = text[start:text.index("\n}", start)]
        rows = {action: float(plus) for action, plus in re.findall(
            r'NextAction::array\(0, new NextAction\("([^"]+)", ACTION_HIGH \+ ([\d.]+)f?\)', body)}
        self.assertGreater(rows["revenge"], rows["sunder armor"])
        self.assertGreater(rows["sunder armor"], rows["shield slam"])
        self.assertGreater(rows["demoralizing shout"], rows["revenge"])
        self.assertGreater(rows["thunder clap"], rows["revenge"])


if __name__ == "__main__":
    unittest.main()
