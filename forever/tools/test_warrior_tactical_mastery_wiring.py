"""The warrior stance rows count the rage Tactical Mastery really keeps (#210).

On Forever the core keeps the amount of the baseline aura 1310185 (trained at 14) plus the Improved Tactical Mastery talent
aura 12295. A trait talent is one spell id for every rank, so counting the rank spells 12295/12676-12679 never gives more
than 5 rage and Mocking Blow, Pummel and Intercept are never paid after a swap. A tank keeps that old count unless
AiPlayerbot.WarriorTankKeptRage is on.

Run: python3 -B forever/tools/test_warrior_tactical_mastery_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
WARRIOR = ROOT / "ai/playerbot/strategy/warrior"


def read(path):
    return (ROOT / path).read_text()


class TacticalMasteryWiringTest(unittest.TestCase):
    def test_one_helper_reads_both_auras(self):
        cpp = (WARRIOR / "WarriorGapCloser.cpp").read_text()
        start = cpp.index("unsigned ai::WarriorTacticalMasteryRank(")
        body = cpp[start:cpp.index("\n}\n", start)]
        self.assertIn("GetAuraEffect(WARRIOR_TACTICAL_MASTERY_BASELINE, EFFECT_0)", body)
        self.assertIn("GetAuraEffect(WARRIOR_TACTICAL_MASTERY_RANK_1, EFFECT_0)", body)
        self.assertIn("ai->IsTank(bot)", body)
        self.assertIn("sPlayerbotAIConfig.warriorTankKeptRage", body)

    def test_every_stance_row_asks_the_helper(self):
        # Whirlwind and Pummel prerequisites, Mocking Blow, the gap closer: no other place counts rank spells.
        for name, calls in (("WarriorActions.h", 2), ("WarriorTriggers.h", 1), ("WarriorGapCloser.cpp", 1)):
            text = (WARRIOR / name).read_text()
            self.assertEqual(text.count("= WarriorTacticalMasteryRank(ai, bot);"), calls, name)
            expected = 1 if name == "WarriorGapCloser.cpp" else 0
            self.assertEqual(text.count("bot->HasSpell(WARRIOR_TACTICAL_MASTERY_RANK_1)"), expected, name)

    def test_battle_stance_warrior_is_a_kicker_of_the_party(self):
        # The core refuses Pummel in Battle Stance for the stance alone; the party rotation must still count him, or
        # a listed cast is left alone by everybody when he is the only interrupter.
        text = read("ai/playerbot/strategy/values/InterruptTargetValue.cpp")
        start = text.index("bool PummelReadyAfterSwap(")
        probe = text[start:text.index("\n    }\n", start)]
        for part in ("InterruptRowActive(memberAi, spellName)", "SPELL_FAILED_ONLY_SHAPESHIFT",
                     'memberAi->HasSpell("berserker stance")', "memberAi->IsTank(member)",
                     "sPlayerbotAIConfig.warriorTankKeptRage", "WarriorTacticalMasteryRank(memberAi, member)"):
            self.assertIn(part, probe)
        self.assertIn("kicker.needsSwap = true;", text)
        # The stun picks still wait only for a kick that is ready now.
        self.assertIn("kicker.ready && !kicker.needsSwap && kicker.inRange", text)
        self.assertIn("ClaimKick(groupKey, targetKey, listedSpell, selfKey, nowMs, selfSwaps)", text)

    def test_tank_key_is_off_by_default(self):
        self.assertIn('warriorTankKeptRage = config.GetBoolDefault("AiPlayerbot.WarriorTankKeptRage", false);',
                      read("ai/playerbot/PlayerbotAIConfig.cpp"))
        self.assertIn("bool warriorTankKeptRage;", read("ai/playerbot/PlayerbotAIConfig.h"))


if __name__ == "__main__":
    unittest.main()
