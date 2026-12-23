#!/usr/bin/env python3
"""Wiring pins for TortoiseBots.Player.ReturnBotsMinutes: a player who lost his connection gets his own bots added again.

The rules are tested in forever/tools/test_owned_return.cpp.

Run: python3 -m unittest forever/tools/test_owned_return_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


def text(rel):
    return (ROOT / rel).read_text()


class OwnedReturn(unittest.TestCase):
    def test_remembered_before_the_bots_leave_and_nothing_else_changes(self):
        scripts = text("forever/src/TbScripts.cpp")
        logout = scripts[scripts.index("void OnLogout(Player* player) override"):]
        self.assertLess(logout.index("TortoiseBots::ownedreturn::NoteLogout(player);"),
                        logout.index("BotMgr::Instance().OnPlayerLogout(player);"))
        self.assertIn("TortoiseBots::ownedreturn::NoteLogin(player);", scripts)
        self.assertIn("TortoiseBots::ownedreturn::Update(diff);", scripts)
        src = text("forever/src/host/TbOwnedReturn.cpp")
        for never in ("StopLeaderOfflineTimer", "BindMaster", "DetachFromMaster", "SetMaster", "StartRun", "ChangeLeader"):
            self.assertNotIn(never, src)

    def test_only_his_own_bots_of_the_party_by_the_add_command_itself(self):
        src = text("forever/src/host/TbOwnedReturn.cpp")
        self.assertIn('"TortoiseBots.Player.ReturnBotsMinutes", 0)', src)
        self.assertIn("mgr.IsOwnedBot(slot.guid) && mgr.AddingOwnerBnetOf(slot.guid) == session->GetBattlenetAccountId()", src)
        self.assertIn('TortoiseBots::player::Dispatch(player, "add " + name);', src)
        self.assertIn("session->PlayerDisconnected()", src)
        self.assertIn("TortoiseBots.Player.ReturnBotsMinutes = 0", text("forever/conf/tortoisebots.conf.dist"))

    def test_nothing_about_a_run_and_a_bot_that_cannot_be_added_is_said_and_dropped(self):
        src = text("forever/src/host/TbOwnedReturn.cpp")
        for never in ("run::", "TbRun.h", "MidBindResume", "GetInstanceId"):
            self.assertNotIn(never, src)
        self.assertNotIn("OwnRunOf", text("forever/src/host/run/TbRun.cpp"))
        login = src[src.index("void NoteLogin(Player* player)"):src.index("void Update(std::uint32_t diffMs)")]
        self.assertIn('reply.find(": refused ")', login)
        self.assertIn("itr->second.bots = asked;", login)


if __name__ == "__main__":
    unittest.main()
