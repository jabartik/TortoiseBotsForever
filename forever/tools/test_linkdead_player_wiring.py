#!/usr/bin/env python3
"""A real player whose client died stays in the world for a minute: a run reads him as offline, so it sends no new pull
(DungeonRun::PlayerHoldNote). Source pins only.
Run: python3 -m unittest forever/tools/test_linkdead_player_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


class LinkdeadPlayerWiringTest(unittest.TestCase):
    def test_both_player_reads_ask_for_the_connection(self):
        facts = (ROOT / "forever/src/host/run/TbRunFacts.cpp").read_text()
        self.assertIn("p.online = bot->IsInWorld() && !bot->GetSession()->PlayerDisconnected();", facts)
        self.assertIn('#include "WorldSession.h"', facts)
        run = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
        self.assertIn("p.online = member->IsInWorld() && !member->GetSession()->PlayerDisconnected();", run)
        self.assertIn('#include "WorldSession.h"', run)


if __name__ == "__main__":
    unittest.main()
