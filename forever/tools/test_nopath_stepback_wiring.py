#!/usr/bin/env python3
"""The NoPathStepBack refusal note: with the key off (default) a refused move keeps the old refusal text.

Run: python3 -m unittest forever/tools/test_nopath_stepback_wiring.py
"""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parent.parent.parent


class NoPathStepBackWiring(unittest.TestCase):
    def test_the_refusal_note_only_shows_with_the_key_on(self):
        orders = (ROOT / "forever/src/host/run/TbRunOrders.cpp").read_text()
        self.assertEqual(orders.count("PathFactsNote("), 2)
        self.assertEqual(orders.count("if (DungeonRun::Tuning().noPathStepBack && check.pathRead)\n"
                                      "            refusal.text += NoPathBack::PathFactsNote("), 2)
        self.assertIn('#include "runtime/DungeonRunTuning.h"', orders)


if __name__ == "__main__":
    unittest.main()
