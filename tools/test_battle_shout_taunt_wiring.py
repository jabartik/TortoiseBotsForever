"""The Protection warrior's "battle shout taunt" row casts Battle Shout, a self buff: its target is the warrior itself. The
row used to inherit the melee-spell "current target", so the cast gate refused it on the enemy (134, 3,248 times on one server
in three days). The plain Battle Shout buff row stays a self-target buff."""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ACTIONS = (ROOT / "ai/playerbot/strategy/warrior/WarriorActions.h").read_text()


def class_text(name):
    m = re.search(r"class %s\b" % name, ACTIONS)
    if m:
        i = ACTIONS.index("{", m.start())
        return ACTIONS[m.start():ACTIONS.index("\n    };", i)]
    m = re.search(r"MELEE_ACTION_U\(%s,[^\n]*" % name, ACTIONS)
    return m.group(0) if m else ""


class BattleShoutTauntTargetTest(unittest.TestCase):
    def test_the_taunt_row_aims_at_the_warrior_itself(self):
        text = class_text("CastBattleShoutTauntAction")
        self.assertIn('"battle shout"', text)
        self.assertIn('GetTargetName() override { return "self target"; }', text)

    def test_the_buff_row_stays_a_self_buff(self):
        text = class_text("CastBattleShoutAction")
        self.assertIn("CastBuffSpellAction", text)
        self.assertNotIn("current target", text)


if __name__ == "__main__":
    unittest.main()
