#!/usr/bin/env python3
"""A torch row no brazier still needs is not paused for full bags: the host asks before its bag check (#1265).

Run: python3 -m unittest forever/tools/test_1265_torch_row_bags_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
RUN = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()


class TorchRowBagsWiring(unittest.TestCase):
    def test_a_row_the_policy_passes_skips_the_bag_check(self):
        start = RUN.index("bool BagsFullForStep(")
        body = RUN[start:RUN.index("\n}\n", start)]
        ask = "if (DungeonRun::TorchRowNotNeeded(rec.run, step))\n        return false;"
        self.assertIn(ask, body)
        self.assertLess(body.index(ask), body.index("CanStoreNewItem("))


if __name__ == "__main__":
    unittest.main()
