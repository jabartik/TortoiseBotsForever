#!/usr/bin/env python3
"""Check that the chat and player order entry points apply their permission rules."""
import unittest
from pathlib import Path

from forever.tools.test_552_chat_surface_wiring import function_body


ROOT = Path(__file__).resolve().parents[2]
HOST = ROOT / "forever/src/host"
PLAYER = HOST / "player"


class OrderPermissions(unittest.TestCase):
    def test_chat_order_text(self):
        ai = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        receive = function_body(ai, r"void PlayerbotAI::HandleCommand\(")
        drain = function_body(ai, r"void PlayerbotAI::HandleCommands\(")
        self.assertIn("ResolveChatOrder(", receive)
        self.assertLess(receive.index("ResolveChatOrder("), receive.index("CheckBotCommandAuth("))
        self.assertIn("CheckQueuedChatCommand(", drain)
        self.assertLess(drain.index("CheckQueuedChatCommand("), drain.index("ParseChatCommand("))
        recheck = function_body(ai, r"bool PlayerbotAI::CheckQueuedChatCommand\(")
        self.assertIn("CheckBotCommandAuth(", recheck)
        self.assertIn("IsAllowedCommand(", recheck)
        self.assertIn("SameSubGroup(", recheck)

    def test_command_words(self):
        ai = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        allowed = function_body(ai, r"bool PlayerbotAI::IsAllowedCommand\(")
        self.assertIn("std::isspace(", allowed)

    def test_player_order_scope(self):
        path = PLAYER / "TbTbPlayerCmd.cpp"
        scope = function_body(path.read_text(), r"bool ScopeAllows\(")
        self.assertIn("Tier::OwnedMaster", scope)
        handler = function_body((HOST / "TbOrders.cpp").read_text(), r"bool HandleOrder\(")
        self.assertIn("ResolveOrderAddress(", handler)
        self.assertIn("TbOrderTier(", handler)
        self.assertLess(handler.index('if (!IsVerb(verb))'), handler.index("Enqueue("))

    def test_party_order_keeps_allowed_targets(self):
        source = (PLAYER / "TbTbPlayerCmd.cpp").read_text()
        scope = function_body(source, r"bool ScopeOrderTargets\(")
        self.assertIn("JudgeTbBotScope(CheckOf(sender, bot, tier))", scope)
        self.assertIn("Refuse(handler, word, result)", scope)
        self.assertIn("who.bots.erase(", scope)
        self.assertIn("return !who.bots.empty()", scope)
        orders = (HOST / "TbOrders.cpp").read_text()
        for name in ("Order", "Role"):
            with self.subTest(name=name):
                handler = function_body(orders, rf"bool Handle{name}\(")
                self.assertLess(handler.index("ScopeOrderTargets("), handler.index("Enqueue("))

    def test_strategy_scope(self):
        ops = (PLAYER / "TbPlayerOps.cpp").read_text()
        strategy = function_body(ops, r"bool HandleStrategy\(")
        store = (ROOT / "forever/src/slice/SliceDbStore.cpp").read_text()
        ai = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        self.assertIn("Tier::OwnedMaster", strategy)
        self.assertIn("ChangeGroupStrategy(", strategy)
        self.assertIn("GroupStrategySnapshot(", store)
        self.assertIn("ClearGroupStrategyChanges(", function_body(ai, r"void PlayerbotAI::UpdateAI\("))

    def test_staff_permission(self):
        ai = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        for signature in ("IsBotOwnerOrGm", "CheckBotCommandAuth"):
            with self.subTest(function=signature):
                body = function_body(ai, rf"bool PlayerbotAI::{signature}\(")
                self.assertIn("CallerIsGameMaster(", body)
        summon = (HOST / "TbHostSummonFlow.cpp").read_text()
        self.assertIn("gameMaster = TortoiseBots::player::CallerIsGameMaster(player)", summon)


if __name__ == "__main__":
    unittest.main()
