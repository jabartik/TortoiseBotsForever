"""Ownership checks at the ordinary party and player order entry points."""

import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
HOST = ROOT / "forever/src/host"
SOCIAL = (HOST / "TbHostSocial.cpp").read_text()
ACTIONS = (HOST / "TbAddonActions.cpp").read_text()
MANAGER = (HOST.parent / "TbBotMgr.cpp").read_text()
PARTY_AI = AI[AI.index("bool const dungeonCrew =", AI.index("void PlayerbotAI::DoNextAction(")):]
PARTY_AI = PARTY_AI.split("// fix bots in BG not having proper strategies", 1)[0]
GROUP_MASTER = AI.split("Player* PlayerbotAI::GetGroupMaster()", 1)[1].split("ai::BotPartyFacts", 1)[0]
ORDERS = ACTIONS.split("void RunActionVerb(", 1)[1].split("void HandleActionVerb(", 1)[0]


class OwnershipWiring(unittest.TestCase):
    def test_bot_leader_yields_to_the_owner_or_the_first_real_member(self):
        handoff = PARTY_AI.split("if (group->IsLeader(bot->GetGUID()) && !commanded)", 1)[1]
        handoff = handoff.split("group->ChangeLeader(realPlayerGuid);", 1)[0]
        self.assertRegex(handoff, r"IsRealPlayer\(member\) && \(!ownerBnet \|\| mayAdopt\(member\)\)\)\s+"
                                  r"\{\s+realPlayerGuid = slot.guid;\s+break;")
        self.assertRegex(handoff, r"if \(realPlayerGuid.IsEmpty\(\) && .*IsRealPlayer\(member\)\)\s+"
                                  r"realPlayerGuid = slot.guid;")

    def test_owner_can_return_to_surviving_party(self):
        self.assertRegex(SOCIAL, r"if \(ownedBot && !.*IsAutonomous\(guid\)\)\s+ForgetMasterNow\(bot, false\);")
        self.assertIn("|| !mayAdopt(newMaster)", PARTY_AI)
        self.assertLess(PARTY_AI.index("!mayAdopt(member)"), PARTY_AI.index("newMaster = member;"))
        self.assertRegex(PARTY_AI, r"if \(newMaster && mayAdopt\(newMaster\) &&")
        think = MANAGER.split("void BotMgr::Think(", 1)[1]
        self.assertRegex(think, r"bot.owned && !bot.free && !bot.brain && bot.master.IsEmpty\(\)")
        self.assertLess(think.index("social::Tick(me, bot.owned)"), think.index("Player* const master ="))
        self.assertLess(think.index("if (bot.master.IsEmpty() && !bot.entry.portal)"),
                        think.index("engine::Create(me, master, error)"))
        recovery = SOCIAL.split("ObjectGuid const master =", 1)[1].split("SeenParty& record", 1)[0]
        self.assertIn("group->GetMemberSlots()", recovery)
        self.assertRegex(recovery, r"owner->IsInWorld\(\).*HasNetworkTransportCompat\(owner->GetSession\(\)\)")
        self.assertIn("GetBattlenetAccountId() == ownerBnet", recovery)
        self.assertIn("BindBotMaster(guid, slot.guid)", recovery)

    def test_either_player_on_the_owners_account_can_adopt(self):
        self.assertIn("OwnerBnetOf(bot->GetGUID())", PARTY_AI)
        self.assertIn("ownerBnet && IsRealPlayer(member)", PARTY_AI)
        self.assertIn("member->GetSession()->GetBattlenetAccountId() == ownerBnet", PARTY_AI)

    def test_group_master_returns_only_an_eligible_owner_when_the_account_is_known(self):
        self.assertIn("PartyMasterOwnerAccount(bot, *group)", GROUP_MASTER)
        self.assertRegex(GROUP_MASTER, r"IsMember\(liveMaster->GetGUID\(\)\)\)\s+return liveMaster;")
        self.assertIn("if (!ownerBnet && leader", GROUP_MASTER)
        self.assertIn("(!ownerBnet || member->GetSession()->GetBattlenetAccountId() == ownerBnet)", GROUP_MASTER)
        self.assertRegex(GROUP_MASTER, r"if \(ownerBnet\)\s+return nullptr;[\s\S]+if \(leader\)\s+return leader;")

    def test_wait_exceptions_keep_the_existing_master_selection(self):
        rules = SOCIAL.split("uint32_t PartyMasterOwnerAccount(", 1)[-1].split("void Tick(", 1)[0]
        for exception in ("IsFreeBot(guid)", "IsLeader(guid)", "InBattleground()", "IsHired(guid)",
                          "IsInCommandedGroup(bot)", "BotLedRunLeadOfParty(bot)"):
            with self.subTest(exception=exception):
                self.assertIn(exception, rules)
        self.assertIn("bots.OwnerBnetOf(guid)", rules)

    def test_wait_stops_old_movement_and_speaks_once_before_the_engine_turn(self):
        turn = AI.split("void PlayerbotAI::DoNextAction(", 1)[1].split("// test BG master set", 1)[0]
        self.assertRegex(turn, r"PartyMasterOwnerAccount\(bot, \*party\) && !GetGroupMaster\(\)")
        wait = "if (!std::exchange(waitingForOwner_, ownerWait) && ownerWait)"
        transition = turn.split(wait, 1)[-1].split("// Sample actual separation", 1)[0]
        self.assertIn("StopMoving();", transition)
        self.assertRegex(transition, r"IsDungeon\(\) && lines\.Take\([^\n]+\)\)\s+SayToParty\(")
        self.assertLess(turn.index(wait), turn.index("currentEngine->DoNextAction("))

    def test_wait_keeps_nearby_defence_without_travel_to_the_leader(self):
        strategy = ROOT / "ai/playerbot/strategy"
        attacks = (strategy / "values/AttackersValue.cpp").read_text()
        self.assertEqual(attacks.count("bool const joinAllowed = !ai->IsWaitingForOwner()"), 2)
        self.assertIn("GroupMemberAttackersInRange", attacks)
        fellow = (strategy / "actions/FollowActions.cpp").read_text().split("ReachLeaderFightAction::FindAnchor", 1)[1]
        self.assertIn("joinAllowed = !ai->IsWaitingForOwner()", fellow.split("auto usable", 1)[0])
        movement = (strategy / "actions/MovementActions.cpp").read_text().split("MoveToLootAction::Execute", 1)[1]
        self.assertRegex(movement, r"if \(ai->IsWaitingForOwner\(\) && !orderedLoot\)\s+return false;")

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

    def test_player_sell_paths_share_the_owner_or_hirer_check(self):
        chat = (HOST / "player/TbPlayerCmd.cpp").read_text()
        ops = (HOST / "player/TbPlayerOps.cpp").read_text()
        self.assertRegex(chat, r'verb == "sell"[^\n]*\n\s*return playerops::HandleOrder')
        self.assertIn("action::RunForPlayer(player, word,", ops)
        self.assertIn("RunActionVerb(requester, args, std::string());", ACTIONS)
        self.assertIn("RunActionVerb(requester, args, botName);", ACTIONS)
        self.assertIn('intent != "sell"', ORDERS)
        self.assertIn("!player::cmdr::MayOrderSell(requester, bot)", ORDERS)
        for candidate in ("selectedBot", "bot", "candidate"):
            self.assertIn(f"orderVerdict({candidate},", ORDERS)
        self.assertIn('"Only the owner or hirer can order a bot to sell."', ACTIONS)
        host_order = (HOST / "TbOrders.cpp").read_text().split("bool HandleOrder(", 1)[1]
        self.assertRegex(host_order, r'verb == "sell" && sender && !player::cmdr::MayOrderSell\(sender, bot\)')
        strategy = ROOT / "ai/playerbot/strategy"
        shortcuts = (strategy / "generic/ChatCommandHandlerStrategy.cpp").read_text()
        self.assertRegex(shortcuts, r'"s",\s+NextAction::array\(0, new NextAction\("sell"')
        sell = (strategy / "actions/SellAction.cpp").read_text().split("bool SellAction::Execute(", 1)[1]
        self.assertRegex(sell, r'event.IsPlayerOrder\(\) && event.getSource\(\) != "tb order"')
        self.assertLess(sell.index("MayOrderSell"), sell.index("GetMaster()"))
        self.assertIn('if (event.getSource() == "vendor between runs")', sell)
        for name in ("RpgSubActions.h", "ServiceNearbyNpcAction.cpp"):
            wrapper = (strategy / "actions" / name).read_text()
            self.assertRegex(wrapper, r'Event(?: sale)?\("rpg action", "vendor", event.GetOwnerGuid\(\)\)')
        permission = (HOST / "player/TbPlayerCommander.cpp").read_text().split("bool MayOrderSell(", 1)[1]
        permission = permission.split("\n}", 1)[0]
        self.assertIn("CallerOwnsBotForChat", permission)
        self.assertIn("HiredByCaller", permission)


if __name__ == "__main__":
    unittest.main()
