#!/usr/bin/env python3
"""Wiring pin for custom formation on a bot that has no master.

A masterless bot in a group (a free bot following its bot group leader, or a bot-led run member) has a
follow target but no master. The custom formation reads the leader's facing to place the slot; without a
master pointer check it dereferences null. The fallback branch is the same one used when the follow
target is not safe or is out of range.

Run: python3 -m unittest forever/tools/test_hunt_values_a_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
FORMATIONS = ROOT / "ai/playerbot/strategy/values/Formations.cpp"


def body(text, signature):
    start = text.index(signature)
    brace = text.index("{", start)
    depth = 0
    for pos in range(brace, len(text)):
        if text[pos] == "{":
            depth += 1
        elif text[pos] == "}":
            depth -= 1
            if depth == 0:
                return text[start:pos + 1]
    raise AssertionError(signature)


class CustomFormationWithoutMasterWiring(unittest.TestCase):
    def test_custom_formation_checks_the_master_before_reading_its_facing(self):
        text = FORMATIONS.read_text(encoding="utf-8")
        ctor = body(text, "CustomFormation(PlayerbotAI* ai)")
        orientation = ctor.index("GetOrientation()")
        before = ctor[:orientation]
        self.assertTrue("!master" in before or "!ai->GetMaster()" in before,
                        "CustomFormation must fall back when the bot has no master")
        self.assertNotIn("ai->GetMaster()->GetOrientation()", ctor)


if __name__ == "__main__":
    unittest.main()
