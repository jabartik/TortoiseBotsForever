#!/usr/bin/env python3
"""Wiring pins for the dead backstop: a bot left dead in a dungeon copy after its player leaves
releases without an engine brain, and the party backstop no longer requires the master in the copy."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def brace_block(source, start):
    open_at = source.index("{", start)
    depth = 0
    for i in range(open_at, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[open_at:i + 1]
    raise AssertionError("unclosed block")
    return ""


class DeadBackstopWiring(unittest.TestCase):
    def setUp(self):
        mgr = read("forever/src/TbBotMgr.cpp")
        backstop = mgr[mgr.index("void BotMgr::DeadBackstop("):]
        self.backstop = backstop[:backstop.index("\n}\n") + 3]

    def test_missing_brain_falls_through_to_direct_repop(self):
        master_at = self.backstop.index("if (master)")
        master = brace_block(self.backstop, master_at)
        ai_at = master.index("if (PlayerbotAI*")
        ai_block = brace_block(master, ai_at)
        after_ai = master[master.index(ai_block) + len(ai_block):]
        self.assertNotIn("return;", after_ai)
        repop = "WorldPackets::Misc::RepopRequest packet"
        self.assertIn(repop, self.backstop)
        self.assertIn("me->GetSession()->HandleRepopRequest(packet);", self.backstop)
        self.assertLess(master_at, self.backstop.index(repop))

    def test_stay_hold_requires_master_in_the_same_copy(self):
        stay = self.backstop[self.backstop.index("ai->InPlayerLedDungeon()"):]
        condition = stay[:stay.index("PartyPlayerComingToRaise()")]
        self.assertIn("master && master->FindMap() == map", condition)

    def test_party_backstop_no_longer_gates_on_same_instance(self):
        pure = read("forever/src/host/TbBackstopPure.h")
        due = pure[pure.index("inline bool PlayerPartyReleaseDue("):]
        due = due[:due.index("\n}") + 2]
        self.assertNotIn("sameInstance", due)
        for term in ("f.deadMs >= f.limitMs", "f.quietMs >= kPartyQuietMs", "f.masterInGroup",
                     "!f.masterIsBot", "!f.encounter", "!f.raid", "!f.raisePending"):
            self.assertIn(term, due)


if __name__ == "__main__":
    unittest.main()
