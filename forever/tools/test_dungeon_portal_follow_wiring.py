#!/usr/bin/env python3
"""Wiring pins: a bot that stands by the dungeon portal its player went through walks in after him.

The rule itself is tested in forever/tools/test_engine_map.cpp.

Run: python3 -m unittest forever/tools/test_dungeon_portal_follow_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
MGR = (ROOT / "forever/src/TbBotMgr.cpp").read_text()


class PortalFollow(unittest.TestCase):
    def test_think_tries_the_portal_before_it_leaves_the_bot_outside(self):
        think = MGR[MGR.index("void BotMgr::Think(Bot& bot, Player* me)"):MGR.index("void BotMgr::FreeThink(")]
        call = think.index("if (!inInstance && FollowThroughPortal(bot, me, master))")
        self.assertLess(call, think.index('reason = "commander in an instance'))
        self.assertIn("bot.portalTriedInstance = 0;", think)

    def test_the_entry_is_the_core_checked_one(self):
        body = MGR[MGR.index("bool BotMgr::FollowThroughPortal("):MGR.index("void BotMgr::Think(Bot& bot, Player* me)")]
        self.assertIn("FollowsThroughPortal(", body)
        self.assertIn("StartEntry(me->GetGUID(), triggerId, ObjectGuid::Empty, false)", body)
        # A bot told to stay (a `.bot` order or a chat one), guarding, or walking a destination of its own is not taken in.
        self.assertIn('verb == "stay"', body)
        self.assertIn("engine::ToldToStay(me)", body)
        self.assertIn("engine::HasPinnedTravelTarget(me)", body)
        self.assertNotIn("TeleportTo", body)


if __name__ == "__main__":
    unittest.main()
