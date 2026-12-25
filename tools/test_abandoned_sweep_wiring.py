"""Both sweeps of forever/src/host/TbHostAbandoned.cpp wait for a player who logged out (the rule itself is in
tools/test_abandoned_instance_policy.cpp). A host file with a Player cannot be a standalone test, so the two calls that
carry the rule are pinned here: a player who lost his connection finds his party again, in a dungeon too.

Run: python3 -m unittest tools/test_abandoned_sweep_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "forever/src/host/TbHostAbandoned.cpp").read_text()

WAIT = "OrphanGraceSec(GroupHasAnyRealPlayer(bot->GetGroup()), graceSec, manager.MasterGraceSeconds())"


def sweep(name):
    start = SOURCE.index("void " + name + "(std::uint32_t diff)")
    return " ".join(SOURCE[start:SOURCE.index("\n}\n", start)].split())


class AbandonedSweepWiringTest(unittest.TestCase):
    def test_the_instance_sweep_waits_for_a_logged_out_player(self):
        body = sweep("SweepAbandonedInstances")
        self.assertEqual(body.count("GraceElapsed("), 1)
        self.assertIn("if (!GraceElapsed(it->second, now, " + WAIT + ")) continue;", body)
        self.assertLess(body.index(WAIT), body.index("Evacuate(bot, bot->GetMapId());"))

    def test_the_orphaned_party_sweep_waits_for_a_logged_out_player(self):
        body = sweep("SweepOrphanedBotGroups")
        self.assertEqual(body.count("GraceElapsed("), 1)
        self.assertIn("std::uint32_t const waitSec = " + WAIT + ";", body)
        self.assertIn("if (!GraceElapsed(it->second, now, waitSec)) continue;", body)
        self.assertLess(body.index(WAIT), body.index("bot->RemoveFromGroup();"))


if __name__ == "__main__":
    unittest.main()
