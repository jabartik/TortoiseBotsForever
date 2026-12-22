"""Disengage is a threat drop: like Feint its row carries ACTION_THREAT_NONE, so the party threat back-off (ThreatStrategy.cpp,
which vetoes single-target actions at high threat) never blocks it exactly when it is needed. Every real cast is bound by the
spell's own cooldown (the action's ready check) and the trigger's living-tank rule."""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
HUNTER = (ROOT / "ai/playerbot/strategy/hunter/HunterActions.h").read_text()
ROGUE = (ROOT / "ai/playerbot/strategy/rogue/RogueActions.h").read_text()


def class_text(text, name):
    m = re.search(r"class %s\b" % name, text)
    i = text.index("{", m.start())
    return text[m.start():text.index("\n    };", i)]


class DisengageThreatTypeTest(unittest.TestCase):
    def test_disengage_is_not_a_threat_event(self):
        text = class_text(HUNTER, "CastDisengageAction")
        self.assertIn("ACTION_THREAT_NONE", text)
        self.assertIn("IsSpellReady(bot, rankId)", text)

    def test_feint_keeps_the_same_type(self):
        self.assertIn("ACTION_THREAT_NONE", ROGUE[ROGUE.index("class CastFeintAction"):ROGUE.index("class CastFeintAction") + 3000])


if __name__ == "__main__":
    unittest.main()
