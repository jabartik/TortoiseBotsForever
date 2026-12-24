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
                       "HasPvPCombat()", "script && script->IsEncounterInProgress()", "IsDungeonBoss()", "isWorldBoss()",
                       "kLoneFightFarYd", "f.inInstance =", "Instanceable()"):
            self.assertIn(needle, facts)

    def test_the_wait_does_not_stop_over_for_changed_foes(self):
        # The minute counts from the first ask of this player for this bot in this fight, whatever its foes do.
        summon = CMD[CMD.index("bool HandleSummon("):CMD.index("// The live facts of one raise")]
        self.assertNotIn("foes[key]", summon)
        self.assertNotIn("refs.count(foe)", summon)
        self.assertNotIn("asked[key] = 0;", summon)
        self.assertIn("LoneAsk& ask = LoneAsks()[key];", summon)
        self.assertIn("ask.botGuid = bot->GetGUID();", summon)
        self.assertIn("DecideLoneFight(LoneFightOf(player, bot, right.ownRights), nowMs, CurrentFightId(bot),", summon)
        self.assertIn("ask.minute, wait)", summon)

    def test_leaving_combat_ends_the_minute_between_asks(self):
        body = CMD[CMD.index("void UpdateSummonAsks()"):]
        body = body[:body.index("\n}\n")]
        for needle in ("LoneAsks()", "ObjectAccessor::FindPlayer(", "bot->IsInCombat()", "asks.erase", "kLoneFightForgetMs", "lastAskMs"):
            self.assertIn(needle, body)
        scripts = (ROOT / "forever/src/TbScripts.cpp").read_text()
        self.assertIn("TortoiseBots::player::UpdateSummonAsks();", scripts)

    def test_summoning_out_of_the_lone_fight_drops_combat(self):
        summon = CMD[CMD.index("bool HandleSummon("):CMD.index("// The live facts of one raise")]
        self.assertIn("CombatStopWithPets(true)", summon)
        self.assertLess(summon.index("RequestGroupSummon(player, bot, conditions"), summon.index("CombatStopWithPets(true)"))

    def test_a_summon_that_comes_uses_the_ask_up(self):
        summon = CMD[CMD.index("bool HandleSummon("):CMD.index("// The live facts of one raise")]
        self.assertIn("LoneAsks().erase({ SummonStampCaller(caller), bot->GetGUID().GetCounter() })", summon)

    def test_a_new_fight_starts_a_new_minute_at_the_combat_end_hook(self):
        self.assertIn("void OnEnterCombat(Player* player, Unit*", CMD)
        self.assertIn("void OnLeaveCombat(Player* player) override", CMD)
        self.assertIn("ForgetLoneFightOf(player->GetGUID())", CMD)
        self.assertIn("BotFightIds().erase(player->GetGUID().GetCounter())", CMD)
        body = CMD[CMD.index("void ForgetLoneFightOf(ObjectGuid botGuid)"):]
        body = body[:body.index("\n}\n")]
        self.assertIn("it->second.botGuid == botGuid", body)
        self.assertIn("asks.erase", body)
        self.assertIn("CurrentFightId", CMD)
        pure = (ROOT / "forever/src/host/player/TbPlayerAuthPure.h").read_text()
        self.assertIn("fightId", pure)

    def test_a_duel_is_asked_of_the_duel_itself(self):
        facts = CMD[CMD.index("LoneFight LoneFightOf("):CMD.index("void TeleportRefusal(")]
        self.assertIn("player->duel", facts)
        self.assertIn("bot->duel", facts)
        pure = (ROOT / "forever/src/host/player/TbPlayerAuthPure.h").read_text()
        self.assertIn("bool inDuel = false;", pure)
        self.assertIn("f.inDuel", pure)

    def test_a_come_minute_is_used_up_only_when_the_summon_started(self):
        pure = (ROOT / "forever/src/host/player/TbPlayerAuthPure.h").read_text()
        self.assertNotIn("sinceMs = 0;   // used up", pure)
        summon = CMD[CMD.index("bool HandleSummon("):CMD.index("// The live facts of one raise")]
        started = summon.index("StampSummon(caller, ")
        consumed = summon[summon.index("if (cameFromFight)"):started]
        self.assertIn("LoneAsks().erase(", consumed)


if __name__ == "__main__":
    unittest.main()
