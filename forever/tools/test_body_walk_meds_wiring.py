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

    def test_a_stored_leg_cannot_replace_the_checked_walk(self):
        code = (HOST / "run" / "TbRunOrders.cpp").read_text(encoding="utf-8")
        clear = code.index('->GetValue<ai::LastMovement&>("last movement")->Get().ClearRoute();')
        self.assertLess(code.index("od::BodyWalkRoutePackVeto(route, packs,"), clear)
        self.assertLess(clear, code.index('batch.Add(bot, "come", true, true);', clear - 200))


if __name__ == "__main__":
    unittest.main()
