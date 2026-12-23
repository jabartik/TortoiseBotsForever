#!/usr/bin/env python3
"""Findings of an outside review on the 1.0 batch: what the host must do, pinned in its source."""
import pathlib
import unittest

SRC = pathlib.Path(__file__).resolve().parents[1] / "src"
ROOT = SRC.parents[1]


def text(path):
    return (ROOT / path).read_text(encoding="utf-8")


class Review(unittest.TestCase):
    def test_a_living_player_is_no_wipe(self):
        run = text("forever/src/host/run/TbRun.cpp")
        self.assertIn("uint32(f->alive), playerAlive);", run)
        self.assertIn("f->players.begin(), f->players.end()", run)

    def test_a_run_end_gives_roles_back_without_moving(self):
        run = text("forever/src/host/run/TbRun.cpp")
        self.assertIn('RestoreStartRoles(rec.roleChanges, "run end", true);', run)
        orders = text("forever/src/host/TbOrders.cpp")
        self.assertIn("SetBotRole(bot, role, code, detail, !keepMovement);", orders)
        self.assertIn('if (follow)\n        ai->SetMovementStrategy("follow");', orders)


if __name__ == "__main__":
    unittest.main()
