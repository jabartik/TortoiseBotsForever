"""Ownership checks at the ordinary party and player order entry points."""

import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
HOST = ROOT / "forever/src/host"
SOCIAL = (HOST / "TbHostSocial.cpp").read_text()
ACTIONS = (HOST / "TbAddonActions.cpp").read_text()
PARTY_AI = AI[AI.index("bool const dungeonCrew =", AI.index("void PlayerbotAI::DoNextAction(")):]
PARTY_AI = PARTY_AI.split("// fix bots in BG not having proper strategies", 1)[0]
ORDERS = ACTIONS.split("void RunActionVerb(", 1)[1].split("void HandleActionVerb(", 1)[0]


class OwnershipWiring(unittest.TestCase):
    def test_bot_leader_yields_only_to_an_eligible_player(self):
        handoff = PARTY_AI.split("if (group->IsLeader(bot->GetGUID()) && !commanded)", 1)[1]
        handoff = handoff.split("group->ChangeLeader(realPlayerGuid);", 1)[0]
        self.assertIn("IsRealPlayer(member) && mayAdopt(member)", handoff)

    def test_owner_can_return_to_surviving_party(self):
        self.assertRegex(SOCIAL, r"if \(ownedBot && !.*IsAutonomous\(guid\)\)\s+ForgetMasterNow\(bot, false\);")
        self.assertIn("|| !mayAdopt(newMaster)", PARTY_AI)
        self.assertLess(PARTY_AI.index("!mayAdopt(member)"), PARTY_AI.index("newMaster = member;"))
        self.assertRegex(PARTY_AI, r"if \(newMaster && mayAdopt\(newMaster\) &&")

    def test_either_player_on_the_owners_account_can_adopt(self):
        self.assertIn("OwnerBnetOf(bot->GetGUID())", PARTY_AI)
        self.assertIn("ownerBnet && IsRealPlayer(member)", PARTY_AI)
        self.assertIn("member->GetSession()->GetBattlenetAccountId() == ownerBnet", PARTY_AI)

    def test_hire_cannot_take_another_master_while_hirer_is_logged_out(self):
        self.assertRegex(PARTY_AI, r"if \(hired\)\s+return .*member->GetGUID\(\) == hirerGuid;")
        self.assertIn("BoundMasterAllowsAdoption(boundMasterBetweenMaps, hired, hirerBetweenMaps,", PARTY_AI)

    def test_bound_bot_lead_keeps_its_run(self):
        self.assertIn("if (!dungeonCrew && group && !IsRealPlayer())", PARTY_AI)
        self.assertIn("if (group->IsLeader(bot->GetGUID()) && !commanded)", PARTY_AI)
        self.assertIn("&& !commanded &&", PARTY_AI)
        target = (ROOT / "ai/playerbot/strategy/values/MasterTargetValue.h").read_text()
        self.assertIn("BotCommands::BotLedRunLead(bot)", target)
        self.assertRegex(target, r"case .*::MasterTarget::RunLead:\s+(?://[^\n]*\n\s*)?return lead;")

    def test_chat_and_addon_sell_share_the_owner_or_hirer_check(self):
        chat = (HOST / "player/TbPlayerCmd.cpp").read_text()
        ops = (HOST / "player/TbPlayerOps.cpp").read_text()
        self.assertRegex(chat, r'verb == "sell"[^\n]*\n\s*return playerops::HandleOrder')
        self.assertIn("action::RunForPlayer(player, word,", ops)
        self.assertIn("RunActionVerb(requester, args, std::string());", ACTIONS)
        self.assertIn("RunActionVerb(requester, args, botName);", ACTIONS)
        self.assertIn('intent != "sell"', ORDERS)
        self.assertIn("player::OwnsBnet(caller.account, facts.account)", ORDERS)
        self.assertIn("!player::cmdr::HiredByCaller(requester, bot)", ORDERS)
        for candidate in ("selectedBot", "bot", "candidate"):
            self.assertIn(f"orderVerdict({candidate},", ORDERS)
        self.assertIn('"Only the owner or hirer can order a bot to sell."', ACTIONS)


if __name__ == "__main__":
    unittest.main()
