"""Sniper Shot waits for the two faster shots.

A 4 s cast is the weakest shot per second of casting. Aimed Shot has its own cooldown (6 s, shared with
Multi-Shot), so Sniper Shot sits below both Aimed Shot and Arcane Shot and above Steady Shot.

Run: python3 -m unittest tools/test_hunter_sniper_order_wiring.py
"""
import pathlib
import re
import unittest

HUNTER = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/hunter"
BASE = (HUNTER / "HunterStrategy.cpp").read_text()
MM = (HUNTER / "MarksmanshipHunterStrategy.cpp").read_text()


def priority(text, action):
    match = re.search(r'NextAction\("%s", ACTION_NORMAL(?: ([+-]) ([0-9.]+)f?)?\)' % action, text)
    assert match, action
    if not match.group(1):
        return 0.0
    return float(match.group(2)) * (1 if match.group(1) == "+" else -1)


class SniperShotOrderWiring(unittest.TestCase):
    def test_sniper_is_below_aimed_and_arcane_and_above_steady(self):
        sniper = priority(MM, "sniper shot")
        self.assertLess(sniper, priority(BASE, "aimed shot"))
        self.assertLess(sniper, priority(BASE, "arcane shot"))
        self.assertGreater(sniper, priority(BASE, "steady shot"))

    def test_the_comment_no_longer_denies_the_aimed_shot_cooldown(self):
        self.assertNotIn("Aimed has no", MM)


if __name__ == "__main__":
    unittest.main()
