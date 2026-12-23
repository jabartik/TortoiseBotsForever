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
        self.assertIn("run::OwnRunOf(guid,", src)
        self.assertIn("TortoiseBots.Player.ReturnBotsMinutes = 0", text("forever/conf/tortoisebots.conf.dist"))

    def test_only_his_own_run_is_remembered(self):
        run = text("forever/src/host/run/TbRun.cpp")
        body = run[run.index("bool OwnRunOf(ObjectGuid player,"):]
        body = body[:body.index("\n}\n")]
        self.assertIn("rec->commander != player && rec->bindingPlayer != player", body)
        self.assertIn("Ended(*rec)", body)


if __name__ == "__main__":
    unittest.main()
