#!/usr/bin/env python3
"""`.bot summon` and a bot that fights alone far from its owner: the rule is host/player/TbPlayerAuthPure.h
(DecideLoneFight, forever/tools/test_summon_authority.cpp), the command feeds it the live facts. Source pins only.
Run: python3 -m unittest forever/tools/test_lone_fight_summon_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
CMD = (ROOT / "forever/src/host/player/TbPlayerCmd.cpp").read_text()
PURE = (ROOT / "forever/src/host/player/TbPlayerAuthPure.h").read_text()
HOST_SUMMON = (ROOT / "forever/src/host/TbHostSummon.cpp").read_text()
CONVENIENCE = (ROOT / "behavior/PlayerConvenience.h").read_text()


def strip_comments(source):
    source = re.sub(r"/\*.*?\*/", "", source, flags=re.S)
    return re.sub(r"//[^\n]*", "", source)


def function_body(source, signature_regex):
    m = re.search(signature_regex, source)
    if not m:
        raise AssertionError(f"signature not found: {signature_regex}")
    depth, i = 1, m.end()
    while depth:
        c = source[i]
        depth += c == "{"
        depth -= c == "}"
        i += 1
    return source[m.end():i - 1]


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
        self.assertNotIn("CurrentFightId", summon)
        self.assertIn("LoneAsk ask = LoneAsks().Get(key);", summon)
        self.assertIn("ask.botGuid = bot->GetGUID().GetCounter();", summon)
        self.assertIn("DecideLoneFight(LoneFightOf(player, bot, right.ownRights), nowMs, ask.minute, wait);", summon)
        self.assertIn("LoneAsks().Put(key, ask);", summon)

    def test_leaving_combat_ends_the_minute_between_asks(self):
        body = function_body(CMD, r"void UpdateSummonAsks\(\)\s*\{")
        for needle in ("LoneAsks().Empty()", "LoneAsks().Snapshot()", "ObjectGuid::Create<HighGuid::Player>(",
                       "bot->IsInCombat()", "LoneAsks().EraseIf(key, ask.minute)", "kLoneFightForgetMs", "lastAskMs"):
            self.assertIn(needle, body)
        self.assertNotIn("lock_guard", body)
        scripts = (ROOT / "forever/src/TbScripts.cpp").read_text()
        self.assertIn("TortoiseBots::player::UpdateSummonAsks();", scripts)

    def test_summoning_out_of_the_lone_fight_drops_combat(self):
        summon = CMD[CMD.index("bool HandleSummon("):CMD.index("// The live facts of one raise")]
        self.assertIn("CombatStopWithPets(true)", summon)
        self.assertLess(summon.index("RequestGroupSummon(player, bot, conditions"), summon.index("CombatStopWithPets(true)"))

    def test_a_summon_that_comes_uses_the_ask_up(self):
        summon = CMD[CMD.index("bool HandleSummon("):CMD.index("// The live facts of one raise")]
        self.assertIn("LoneAsks().Erase({ SummonStampCaller(caller), bot->GetGUID().GetCounter() })", summon)

    def test_a_new_fight_starts_a_new_minute_at_the_combat_end_hook(self):
        self.assertIn("void OnLeaveCombat(Player* player) override", CMD)
        for gone in ("OnEnterCombat", "BotFightIds", "g_nextFightId", "CurrentFightId", "ForgetLoneFightOf"):
            self.assertNotIn(gone, CMD)
            self.assertNotIn(gone, PURE)
        hook = function_body(CMD, r"void OnLeaveCombat\(Player\* player\) override\s*\{")
        self.assertIn("!player || !player->GetSession() || !player->GetSession()->IsBot()", hook)
        self.assertIn("LoneAsks().Empty()", hook)
        self.assertIn("LoneAsks().EraseBot(player->GetGUID().GetCounter())", hook)
        non_bot = hook.index("!player->GetSession()->IsBot()")
        empty = hook.index("LoneAsks().Empty()")
        erase = hook.index("LoneAsks().EraseBot(")
        self.assertLess(non_bot, empty)
        self.assertLess(empty, erase)
        self.assertNotIn("lock_guard", hook)
        self.assertNotIn("fightId", PURE)
        self.assertIn("class LoneAskTable", PURE)
        self.assertIn("EraseBot", PURE)
        self.assertIn("EraseIf", PURE)

    def test_a_duel_is_asked_of_the_duel_itself(self):
        facts = CMD[CMD.index("LoneFight LoneFightOf("):CMD.index("void TeleportRefusal(")]
        self.assertIn("player->duel", facts)
        self.assertIn("bot->duel", facts)
        pure = (ROOT / "forever/src/host/player/TbPlayerAuthPure.h").read_text()
        self.assertIn("bool inDuel = false;", pure)
        self.assertIn("f.inDuel", pure)

    def test_a_come_minute_is_used_up_only_when_the_summon_started(self):
        self.assertNotIn("sinceMs = 0;   // used up", PURE)
        summon = CMD[CMD.index("bool HandleSummon("):CMD.index("// The live facts of one raise")]
        started = summon.index("StampSummon(caller, ")
        consumed = summon[summon.index("if (cameFromFight)"):started]
        self.assertIn("LoneAsks().Erase(", consumed)

    def test_the_one_ask_table_is_only_touched_through_its_class(self):
        # One table of asks, one mutex inside the class: the host never names the map, the mutex or a lock guard.
        source = strip_comments(CMD)
        self.assertNotIn("std::map<std::pair<std::uint64_t, std::uint64_t>, LoneAsk>", source)
        calls = re.findall(r"LoneAsks\(\)\.(\w+)\(", source)
        self.assertTrue(calls)
        self.assertEqual(set(calls) - {"Get", "Put", "Erase", "EraseBot", "EraseIf", "Snapshot", "Empty"}, set())
        self.assertIn("LoneAskTable& LoneAsks()", source)
        table_class = PURE[PURE.index("class LoneAskTable"):]
        table_class = table_class[:table_class.index("\n};")]
        self.assertIn("std::mutex _lock;", table_class)
        self.assertIn("std::atomic<std::size_t> _size{0};", table_class)
        self.assertEqual(table_class.count("std::lock_guard<std::mutex> lock(_lock);"), 6)
        self.assertIn("_size.load", table_class)
        empty = table_class[table_class.index("bool Empty()"):]
        empty = empty[:empty.index("}")]
        self.assertNotIn("lock_guard", empty)
        # No core call under the lock: the pure table knows no Player, guid or service, and the host takes no lock.
        for core in ("ObjectAccessor", "ObjectGuid", "Player*", "RequestGroupSummon", "CombatStopWithPets"):
            self.assertNotIn(core, table_class)
        for sig in (r"bool HandleSummon\(Player\* player, Caller const& caller, OwnerScope const& scope, std::string_view tail\)\s*\{",
                    r"void UpdateSummonAsks\(\)\s*\{",
                    r"void OnLeaveCombat\(Player\* player\) override\s*\{"):
            body = function_body(CMD, sig)
            self.assertNotIn("lock_guard", body)
            self.assertNotIn("std::mutex", body)

    def test_the_same_landing_point_is_used_after_the_raise(self):
        # The refusal check probes once and hands that landing point to the summon, so a raised ghost is not probed
        # twice with two random angles (it would land apart from where the check looked).
        summon = function_body(CMD, r"bool HandleSummon\(Player\* player, Caller const& caller, OwnerScope const& scope, std::string_view tail\)\s*\{")
        self.assertIn("TortoiseBots::PlayerConvenience::PreparedSpot spot;", summon)
        refused = summon.index("RequestRefused(")
        raised = summon.index("ResurrectPlayer(1.0f, false)")
        started = summon.index("RequestGroupSummon(player, bot, conditions")
        self.assertLess(refused, raised)
        self.assertLess(raised, started)
        self.assertIn("spot", summon[refused:raised])
        self.assertIn("bringDead ? &spot : nullptr", summon[started:started + 200])
        self.assertIn("struct PreparedSpot", CONVENIENCE)
        refused_body = function_body(HOST_SUMMON, r"bool PlayerConvenience::RequestRefused\(Player\* requester, Player\* bot, Player\* anchor, bool requireMaster,\s*bool allowDeadDestination, bool botWillBeRaised, PreparedSpot& spot,\s*std::string& code, std::string& text\) const\s*\{")
        self.assertIn("PrepareResult const prepared = PrepareRequest(requester, bot, anchor, requireMaster, allowDeadDestination, botWillBeRaised);",
                      refused_body)
        self.assertIn("if (prepared.Ready())", refused_body)
        self.assertIn("spot = prepared.spot;", refused_body)
        self.assertIn("return true;", refused_body)
        self.assertIn("struct PrepareResult", CONVENIENCE)
        group = function_body(HOST_SUMMON, r"PlayerConvenience::SummonOutcome PlayerConvenience::RequestGroupSummon\(Player\* requester, Player\* bot,\s*SummonConditions const& conditions, bool requireMaster, bool joinDestParty, PreparedSpot const\* spot\)\s*\{")
        branch = group[group.index("spot && spot->origin"):]
        self.assertIn("StartPreparedRequest(requester, bot, requireMaster, spot->origin, spot->x, spot->y, spot->z,", branch)
        self.assertEqual(HOST_SUMMON.count("SummonSpotBeside("), 1)
        self.assertEqual(HOST_SUMMON.count("SummonAngle(origin)"), 1)


if __name__ == "__main__":
    unittest.main()
