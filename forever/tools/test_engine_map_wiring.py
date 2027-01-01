#!/usr/bin/env python3
"""Wiring pins for a dead party bot left on another map than its real player master.

The pure rule is exercised by forever/tools/test_engine_map.cpp; these pins prove TbBotMgr::Think
computes "the master is a real player still in the bot's group" and passes it into the dead-engine
rule, and passes false when the master is gone.

Run: python3 -m unittest forever/tools/test_engine_map_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def between(src, start, end):
    at = src.index(start)
    return src[at:src.index(end, at)]


class DeadBotOtherMapWiring(unittest.TestCase):
    def test_pure_rule_keeps_dead_engine_for_real_master_in_group(self):
        pure = text("forever/src/host/TbEngineMapPure.h")
        self.assertIn(
            "DeadEngineKeptOnOtherMap(bool dead, bool inInstance, bool partyHere, bool realMasterInGroup)", pure)
        self.assertIn("return dead && ((inInstance && partyHere) || realMasterInGroup);", pure)

    def test_think_passes_real_master_in_group_for_dead_bot_other_map(self):
        mgr = text("forever/src/TbBotMgr.cpp")
        think = between(mgr, "void BotMgr::Think(Bot& bot, Player* me)", "\nvoid BotMgr::")
        cross = between(think, "bool kept = reclaimHeld;", "if (changed)")
        self.assertLess(cross.index("bool const realMasterInGroup ="), cross.index("if (!me->IsAlive() &&"))
        dead = between(cross, "bool const realMasterInGroup =", "else if (!kept && !me->IsInFlight())")
        self.assertIn("master->GetSession()", dead)
        self.assertIn("!master->GetSession()->IsBot()", dead)
        self.assertIn("me->GetGroup()", dead)
        self.assertIn("me->GetGroup()->IsMember(master->GetGUID())", dead)
        self.assertIn("DeadEngineKeptOnOtherMap(true, inInstance, partyHere, realMasterInGroup)", dead)
        self.assertNotIn("DeadEngineKeptOnOtherMap(true, inInstance, partyHere, false)", dead)

    def test_no_master_branch_passes_false(self):
        mgr = text("forever/src/TbBotMgr.cpp")
        think = between(mgr, "void BotMgr::Think(Bot& bot, Player* me)", "\nvoid BotMgr::")
        noMaster = between(think, "if (!master)", "// The hire flow's party")
        self.assertIn(
            "DeadEngineKeptOnOtherMap(!me->IsAlive(), me->GetMap()->Instanceable(), partyHere, false)", noMaster)
        self.assertIn("if (!deadKept)", noMaster)
        self.assertIn("DropBrain(bot);", noMaster)


if __name__ == "__main__":
    unittest.main()
