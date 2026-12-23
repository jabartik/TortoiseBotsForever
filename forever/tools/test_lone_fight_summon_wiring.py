#!/usr/bin/env python3
"""`.bot summon` and a bot that fights alone far from its owner: the rule is host/player/TbPlayerAuthPure.h
(DecideLoneFight, forever/tools/test_summon_authority.cpp), the command feeds it the live facts. Source pins only.
Run: python3 -m unittest forever/tools/test_lone_fight_summon_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
CMD = (ROOT / "forever/src/host/player/TbPlayerCmd.cpp").read_text()


class LoneFightSummonWiringTest(unittest.TestCase):
    def test_the_command_asks_the_rule_with_the_callers_own_rights(self):
        self.assertIn("DecideLoneFight(LoneFightOf(player, bot, right.ownRights), nowMs,", CMD)
        self.assertIn("conditions.allowInCombat = lone == LoneFightVerdict::Come;", CMD)
        self.assertLess(CMD.index("SummonDialsFor(dials, right.ownRights)"), CMD.index("DecideLoneFight(LoneFightOf("))
        self.assertLess(CMD.index("DecideLoneFight(LoneFightOf("), CMD.index("RequestGroupSummon(player, bot, conditions"))

    def test_the_facts_cover_every_group_member_bosses_and_players(self):
        facts = CMD[CMD.index("LoneFight LoneFightOf("):CMD.index("void TeleportRefusal(")]
        for needle in ("{ player->GetGroup(), bot->GetGroup() }", "member != bot && member->IsInCombat()",
                       "HasPvPCombat()", "script && script->IsEncounterInProgress()", "IsDungeonBoss()", "isWorldBoss()", "kLoneFightFarYd"):
            self.assertIn(needle, facts)

    def test_the_wait_starts_over_when_none_of_the_last_asks_foes_is_left(self):
        reset = CMD.index("asked[key] = 0;")
        self.assertIn("return refs.count(foe) != 0;", CMD[:reset])
        self.assertLess(reset, CMD.index("DecideLoneFight(LoneFightOf("))

    def test_a_summon_that_comes_uses_the_ask_up(self):
        pure = (ROOT / "forever/src/host/player/TbPlayerAuthPure.h").read_text()
        self.assertIn("sinceMs = 0;   // used up: the next lone fight waits its own minute", pure)


if __name__ == "__main__":
    unittest.main()
