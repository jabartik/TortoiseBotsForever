#!/usr/bin/env python3
"""Wiring pins for `.bot commander bind party` and a bot-led run its player keeps leading.

The bind's lead pick and leader rule run in forever/tools/test_player_commander.cpp; these tests pin where the host reads the party
for the pick, and that every bot-led run check of the party's leader asks the one rule (LeadsRunParty), so a player who binds his own
party never has to hand the lead to the tank.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
COMMANDER = ROOT / "forever" / "src" / "host" / "player" / "TbPlayerCommander.cpp"
RUN = ROOT / "forever" / "src" / "host" / "run" / "TbRun.cpp"
RUN_ORDERS = ROOT / "forever" / "src" / "host" / "run" / "TbRunOrders.cpp"
RUN_CMD = ROOT / "forever" / "src" / "host" / "player" / "TbPlayerCmdRun.cpp"


def code(path):
    source = Path(path).read_text()
    source = re.sub(r"/\*.*?\*/", "", source, flags=re.S)
    return re.sub(r"//[^\n]*", "", source)


def body(source, signature):
    match = re.search(signature, source)
    if not match:
        raise AssertionError("not found: " + signature)
    start = source.index("{", match.end() - 1)
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced: " + signature)


class PartyBind(unittest.TestCase):
    def setUp(self):
        self.src = code(COMMANDER)

    def test_candidates_are_the_callers_own_party_bots(self):
        names = body(self.src, r"bool PartyBindNames\(")
        self.assertIn("player->GetGroup()", names)
        self.assertIn("BotMgr::Instance().IsBot(slot.guid)", names)
        self.assertIn("slot.guid == player->GetGUID()", names)
        # The run start's own tank read, so the bind's lead is the bot the run will give the tank role.
        self.assertIn("slice::hybrid::CanLeadRun(unsigned(bot->GetClass())) && run::IsTankMember(bot)", names)
        self.assertIn("PickPartyLead(bots, named)", names)

    def test_party_word_feeds_the_inparty_judge(self):
        bind = body(self.src, r"Outcome Bind\(Player\* player, Caller const& caller")
        self.assertRegex(bind, r'LowerWord\(words\.front\(\)\) == "party"')
        self.assertRegex(bind, r"words = std::move\(names\);\s*inPartyWord = true;")
        self.assertIn("ReadBindAttempt(player, caller, scope, words, inPartyWord, raidWord, partyWord)", bind)
        self.assertLess(bind.index("PartyBindNames("), bind.index("JudgeBind("))


class StartBindsTheParty(unittest.TestCase):
    def setUp(self):
        self.src = code(RUN_CMD)
        self.handler = body(self.src, r"bool HandleRunCommand\(Player\* player, std::string_view tail\)")

    def test_only_an_unbound_start_in_a_party_binds(self):
        self.assertRegex(self.handler, r'verb == "start" && !facts\.bound && player->GetGroup\(\)')
        self.assertIn("BindOwnParty(player, tankName)", self.handler)
        self.assertLess(self.handler.index("BindOwnParty("), self.handler.index("JudgeRun(facts)"))

    def test_a_refused_start_releases_the_binding_it_made(self):
        self.assertRegex(self.handler, r"if \(!StartRun\(player, lead, args\.w, autoBound\) && autoBound\)\s*for .*UnbindAfterRefusal\(player\)")
        judged = self.handler[self.handler.index("JudgeRun(facts)"):]
        self.assertLess(judged.index("UnbindAfterRefusal(player)"), judged.index("StartRun("))

    def test_tank_names_the_lead_only_on_a_start_that_bound(self):
        words = body(self.src, r"StartWords ReadStartWords\(std::vector<std::string> const& words, bool autoBound = false\)")
        self.assertIn("!out.playerLed && !out.tankName.empty() && !autoBound", words)


class RunLeaderRule(unittest.TestCase):
    def test_rule_takes_the_lead_bot_or_its_binding_player(self):
        orders = code(RUN_ORDERS)
        rule = body(orders, r"bool LeadsRunParty\(Group\* group, ObjectGuid leader\)")
        self.assertIn("group->IsLeader(leader)", rule)
        self.assertIn("RunPartyPlayerLeader(leader)", rule)
        player = body(orders, r"ObjectGuid RunPartyPlayerLeader\(ObjectGuid leader\)")
        self.assertIn("RealPlayersMayJoin(leader) ? h3::CommanderGuid(leader)", player)
        self.assertIn("!LeadsRunParty(group, lead->GetGUID())", body(orders, r"bool StartCheck\(ObjectGuid leader"))

    def test_every_bot_led_leader_check_asks_the_rule(self):
        run = code(RUN)
        start = body(run, r"StartOutcome StartRun\(Player\* leader, ai::DungeonPlan const\* plan")
        self.assertIn("!LeadsRunParty(group, leader->GetGUID())", start)
        self.assertNotIn("GetLeaderGUID() != leader->GetGUID()", start)
        tick = body(run, r"void TickRun\(RunRec& rec, uint32 nowMs\)")
        self.assertIn("!LeadsRunParty(group, rec.leader)", tick)
        self.assertNotIn("(playerLed ? rec.commander : rec.leader)", tick)
        find = body(run, r"RunRec\* RunOfGroupLeader\(ObjectGuid groupLeader\)")
        self.assertRegex(find, r"!IsPlayerLed\(\*rec\) && !Ended\(\*rec\) && RunPartyPlayerLeader\(rec->leader\) == groupLeader")


if __name__ == "__main__":
    unittest.main()
