#!/usr/bin/env python3
"""Holy Shield waits for mana: below AiPlayerbot.MediumMana the protection paladin keeps it for the taunt and stun.

Bench 2026-12-23: twelve Holy Shields of about 240 mana in three minutes on a 1862 bar left the tank at 0 to
26 % mana, out of reach of Judgement (the taunt, about 65) and Hammer of Justice (about 33).

    python3 forever/tools/test_paladin_holy_shield_floor_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
TRIGGERS = (ROOT / "ai/playerbot/strategy/paladin/PaladinTriggers.h").read_text(encoding="utf-8")


class HolyShieldManaFloor(unittest.TestCase):
    def test_the_trigger_waits_below_medium_mana(self):
        start = TRIGGERS.index("class HolyShieldTrigger")
        body = TRIGGERS[start:TRIGGERS.index("\n    };", start)]
        self.assertIn('AI_VALUE2(uint8, "mana", "self target") >= sPlayerbotAIConfig.mediumMana', body)


if __name__ == "__main__":
    unittest.main()
