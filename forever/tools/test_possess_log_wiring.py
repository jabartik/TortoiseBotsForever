"""Wiring pins: one server log line when a creature takes a party bot and one when it lets it go.

A Baroness Anastari kill (Possess 17244) left no line saying that any member was ever possessed, so the possess handling
was not proven by the run. The line is glue in PlayerbotAI::UpdateAI that no standalone test can run; logging only.

Run: python3 -m unittest forever/tools/test_possess_log_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SOURCE = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
HEADER = (ROOT / "ai/playerbot/PlayerbotAI.h").read_text()


def body(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class PossessLogWiring(unittest.TestCase):
    def setUp(self):
        self.update = body(SOURCE, "void PlayerbotAI::UpdateAI(uint32 elapsed, bool minimal)", "ObserveMageFightClock();")

    def test_taken_by_a_creature_never_by_a_player(self):
        self.assertIn("ObjectGuid const takenBy = bot->GetCharmerGUID();", self.update)
        self.assertIn("!takenBy.IsEmpty() && !takenBy.IsPlayer()", self.update)

    def test_one_line_per_change_both_ways(self):
        self.assertIn("!= creatureCharmed", self.update)
        self.assertIn("creatureCharmed = !creatureCharmed;", self.update)
        self.assertIn('"TortoiseBots: %s is possessed by creature %u (health %u%%)"', self.update)
        self.assertIn('"TortoiseBots: %s is released (health %u%%)"', self.update)
        self.assertIn("bool creatureCharmed = false;", HEADER)


if __name__ == "__main__":
    unittest.main()
