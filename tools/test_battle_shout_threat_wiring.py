"""The Protection warrior's "battle shout taunt" row casts Battle Shout, a self buff, for threat on a pack.

Base: the action was `MELEE_ACTION_U(CastBattleShoutTauntAction, "battle shout", CastSpellAction::isUseful())`, which inherits the
melee-spell "current target" (the cast gate refused it on the enemy) and had no limit of its own. Now it targets the warrior and
is useful only as Protection, in combat, with 3+ enemies within 10 yd, 40+ rage and 10 s after its last cast
(WarriorRageGatePolicy.h), below Shield Slam, Revenge, Thunder Clap and Taunt. The plain Battle Shout buff row is unchanged."""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ACTIONS = (ROOT / "ai/playerbot/strategy/warrior/WarriorActions.h").read_text()
PROT = (ROOT / "ai/playerbot/strategy/warrior/ProtectionWarriorStrategy.cpp").read_text()
POLICY = (ROOT / "ai/playerbot/WarriorRageGatePolicy.h").read_text()


def class_text(name):
    m = re.search(r"class %s\b" % name, ACTIONS)
    i = ACTIONS.index("{", m.start())
    return ACTIONS[m.start():ACTIONS.index("\n    };", i)]


def priority(trigger, action):
    m = re.search(r'"%s",\s*NextAction::array\(0, new NextAction\("%s", ACTION_(\w+)(?: \+ ([\d.]+)f?)?\)' % (
        re.escape(trigger), re.escape(action)), PROT)
    return (m.group(1), float(m.group(2) or 0)) if m else None


class BattleShoutThreatTest(unittest.TestCase):
    def test_the_row_aims_at_the_warrior_itself(self):
        text = class_text("CastBattleShoutTauntAction")
        self.assertIn('CastMeleeSpellAction(ai, "battle shout")', text)
        self.assertIn('GetTargetName() override { return "self target"; }', text)

    def test_the_row_is_gated_by_the_threat_policy(self):
        text = class_text("CastBattleShoutTauntAction")
        self.assertIn("TALENT_SPEC_WARRIOR_PROTECTION", text)
        self.assertIn("IsInCombat()", text)
        self.assertIn('"attackers"', text)
        self.assertIn("WARRIOR_BATTLE_SHOUT_THREAT_RANGE_YD", text)
        self.assertIn("ShouldBattleShoutForThreat(", text)
        self.assertIn("BattleShoutThreatGapElapsed(lastCastMs", text)
        # the gap clock starts only on a cast that went out
        self.assertRegex(text, r"if \(cast\)\s*lastCastMs = WorldTimer::getMSTime\(\)")

    def test_the_policy_numbers(self):
        self.assertIn("WARRIOR_BATTLE_SHOUT_THREAT_ENEMIES = 3;", POLICY)
        self.assertIn("WARRIOR_BATTLE_SHOUT_THREAT_RANGE_YD = 10.0f;", POLICY)
        self.assertIn("WARRIOR_BATTLE_SHOUT_THREAT_RAGE = 40;", POLICY)
        self.assertIn("WARRIOR_BATTLE_SHOUT_THREAT_GAP_MS = 10000;", POLICY)

    def test_the_row_stays_below_the_builders_and_taunt(self):
        shout = priority("melee medium aoe", "battle shout taunt")
        self.assertEqual(shout, ("HIGH", 0))
        below = [("lose aggro", "taunt"), ("melee light aoe", "thunder clap"), ("revenge", "revenge"),
                 ("light rage available", "shield slam")]
        for trigger, action in below:
            other = priority(trigger, action)
            self.assertIsNotNone(other, (trigger, action))
            self.assertGreater(other, shout, (trigger, action))

    def test_the_row_is_nobodys_alternative(self):
        # As Taunt's alternative it would be queued at Taunt's place, above Mocking Blow and Shield Bash.
        for path in sorted((ROOT / "ai/playerbot/strategy/warrior").glob("*.cpp")):
            for line in path.read_text().splitlines():
                if "ACTION_NODE" in line:
                    self.assertNotIn('"battle shout taunt"', line, path.name)

    def test_the_buff_row_stays_a_self_buff(self):
        text = class_text("CastBattleShoutAction")
        self.assertIn("CastBuffSpellAction", text)
        self.assertNotIn("current target", text)


if __name__ == "__main__":
    unittest.main()
