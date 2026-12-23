#!/usr/bin/env python3
"""The body pull's walk: a cancelled replay keeps the tank held, and the walk walked is the walk that was checked."""
import pathlib
import unittest

HOST = pathlib.Path(__file__).resolve().parents[1] / "src" / "host"


class BodyWalk(unittest.TestCase):
    def test_a_stale_replay_leaves_a_hold(self):
        code = (HOST / "TbOrders.cpp").read_text(encoding="utf-8")
        at = code.index('if (staleStandReturn && order.fromRun && order.verb == "come" && !ai->HasActiveMovementStrategy())')
        block = code[at:at + 400]
        for line in ("WriteStay(ai,", 'ai->SetMovementStrategy("stay");', "ai->SetRunHoldActive(true);", "RememberLeadStand(bot);"):
            self.assertIn(line, block)


if __name__ == "__main__":
    unittest.main()
