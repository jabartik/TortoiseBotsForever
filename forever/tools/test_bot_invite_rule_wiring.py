"""Wiring checks: who may take a bot into his party, and who speaks for it, follow one rule (TbPlayerAuthPure.h)."""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def body(text, head):
    start = text.index(head)
    return text[start:text.index("\n}\n", start)]


class BotInviteRule(unittest.TestCase):
    def test_a_party_invite_asks_the_owner_rule_before_the_engine(self):
        take = body(read("forever/src/host/TbHostSummonFlow.cpp"), "void TakeInvite(Player* bot)")
        gate = take.index("if (!TortoiseBots::player::InviteAllowed(inviter, bot))")
        self.assertLess(gate, take.index("PLAYERBOT_SECURITY_INVITE"))
        self.assertLess(gate, take.index("AnswerInvite(bot, true, invite)"))
        self.assertLess(gate, take.index("SetMaster(bot->GetGUID(), inviter->GetGUID())"))
        self.assertIn("AnswerInvite(bot, false, invite);", take[gate:take.index("PLAYERBOT_SECURITY_INVITE")])

    def test_a_client_invite_refusal_explains_why_once(self):
        flow = read("forever/src/host/TbHostSummonFlow.cpp")
        take = body(flow, "void TakeInvite(Player* bot)")
        ownership = take.split("if (!TortoiseBots::player::InviteAllowed", 1)[1].split("return;", 1)[0]
        self.assertIn('TellInviteRefusal(inviter, bot, "you do not control this bot");', ownership)
        eligibility = take[take.index("DenyReason reason"):take.index("randomBotGroupNearby")]
        self.assertIn("LevelFor(inviter, &reason)", eligibility)
        self.assertEqual(eligibility.count("TellInviteRefusal("), 1)
        self.assertIn("TellInviteRefusal(inviter, bot, InviteSecurityReason(reason));", eligibility)
        after_accept = take.split("AnswerInvite(bot, true, invite);", 1)[1].split("SetMaster(", 1)[0]
        self.assertEqual(after_accept.count("TellInviteRefusal("), 1)
        tell = body(flow, "void TellInviteRefusal(")
        self.assertIn("session && !session->IsBot()", tell)
        self.assertEqual(tell.count("SendSysMessage("), 1)

    def test_the_master_binding_alone_is_no_ownership(self):
        mail = body(read("forever/src/host/TbHostMail.cpp"), "bool ChatOwnerOrGm(Player* bot, Player* sender)")
        self.assertIn("player::MasterOwnsBotForChat(*sender, *bot))", mail)
        engine = body(read("ai/playerbot/PlayerbotAI.cpp"), "bool PlayerbotAI::IsBotOwnerOrGm(Player& fromPlayer) const")
        self.assertRegex(engine, re.compile(r"record->masterGuid == fromPlayer\.GetGUID\(\) &&.*?MasterOwnsBotForChat\(fromPlayer, \*bot\)\)", re.S))
        guild = read("forever/src/host/TbHostGuildJoin.cpp")
        self.assertIn("master == sender->GetGUID() && SpeaksForBot(sender, bot);", body(guild, "bool HandleWhisper("))
        self.assertIn("ClaimLifecycle::Instance().MayControl(", body(guild, "bool SpeaksForBot("))  # a claimed guild bot's controller
        self.assertRegex(guild, r"inviterIsMaster = [^;]*SpeaksForBot\(inviter, bot\);")

    def test_somebodys_bot_is_read_from_every_record(self):
        cmd = read("forever/src/host/player/TbPlayerCmd.cpp")
        owned = body(cmd, "bool BotOwned(ObjectGuid guid)")
        for needle in ("IsOwnedBot(guid)", "IsHired(guid)", "IsClaimed(", "!BotMgr::Instance().IsPoolBot(guid)", "OwnerBnetOf(guid) != 0"):
            self.assertIn(needle, owned)
        self.assertIn("facts.owned = BotOwned(guid);", body(cmd, "BotFacts FactsOf(Player* requester, Player* bot, OwnerScope const& scope)\n{"))
        invite = body(cmd, "bool InviteAllowed(Player* inviter, Player* bot)")
        self.assertIn("ScopeOf(inviter, false)", invite)  # no login database query on the world thread
        self.assertIn("MayTakeInvite(caller, FactsOf(inviter, bot, scope), tbhost::altbots::IsAutonomous(bot->GetGUID()))", invite)


if __name__ == "__main__":
    unittest.main()
