#!/usr/bin/env python3
"""Wiring pins for #102: the host catch-up holds a bot that is itself on a flight path.

The catch-up teleport in BotMgr::Think held for a master in flight but not for a bot on its own taxi flight, so a
refused teleport could still end the flight and drop the bot beside its master. A bot in flight is now held with
the reason "bot in flight" before any teleport. `.bot summon` already refused a caller in flight through its own
check and the shared teleport's flight refusal, so it is left unchanged.
"""
import os
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
MGR = ROOT / "forever" / "src" / "TbBotMgr.cpp"
SUMMON = ROOT / "forever" / "src" / "host" / "player" / "TbPlayerCmd.cpp"
H4 = ROOT / "forever" / "src" / "host" / "TbH4.cpp"


class BotInFlightHold(unittest.TestCase):
    def test_the_catch_up_holds_a_bot_in_flight(self):
        mgr = MGR.read_text(encoding="utf-8")
        branch = 'else if (me->IsInFlight())\n            reason = "bot in flight";'
        self.assertIn(branch, mgr, "the catch-up does not hold a bot on a flight path")
        self.assertLess(mgr.index(branch), mgr.index("me->TeleportTo(landing)"),
                        "the flight hold must come before the catch-up teleport")

    def test_master_in_flight_hold_is_kept(self):
        mgr = MGR.read_text(encoding="utf-8")
        self.assertIn('else if (master->IsInFlight())\n            reason = "master in flight";', mgr)

    def test_cross_map_cleanup_waits_for_taxi_landing(self):
        mgr = MGR.read_text(encoding="utf-8")
        blocked = mgr[mgr.index("        if (wanted)\n"):mgr.index("    // The engine: once")]
        cross_map = blocked[blocked.index("if (!sameMap)\n"):]
        self.assertRegex(cross_map, r"else if \(!kept && !me->IsInFlight\(\)\)\s*\{[^{}]+"
                                    r"\{[^{}]+\{\s*me->GetMotionMaster\(\)->Clear\(\);")

    def test_owner_logout_keeps_the_taxi_flight(self):
        source = MGR.read_text(encoding="utf-8")
        start = source.index("void BotMgr::DetachFromMaster(")
        detach = source[start:source.index("\n}\n", start)]
        self.assertRegex(detach, r"if \(!me->IsInFlight\(\)\)\s+me->GetMotionMaster\(\)->Clear\(\);")

    def test_summon_keeps_its_own_flight_refusals(self):
        # Side finding: `.bot summon` refuses the caller in flight and the shared teleport refuses either side in flight.
        cmd = SUMMON.read_text(encoding="utf-8")
        self.assertIn('if (player->IsInFlight())\n    {\n        Refuse(player, "summon", "in-flight"', cmd)
        h4 = H4.read_text(encoding="utf-8")
        self.assertIn("source->IsInFlight() || dest->IsInFlight()", h4)


if __name__ == "__main__":
    unittest.main()
