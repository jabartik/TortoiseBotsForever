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
        self.assertIn("tbhost::livekeys::Get().returnBotsMinutes", src)
        self.assertIn(
            'number("TortoiseBots.Player.ReturnBotsMinutes", 0), 0, 1440)', text("forever/src/host/TbLiveKeys.cpp"))
        self.assertIn("if (StillHis(mgr, slot.guid, guid, session->GetBattlenetAccountId()) &&", src)
        self.assertIn("ObjectGuid const master = mgr.MasterOf(bot);", src)
        self.assertIn("mgr.IsOwnedBot(bot) && !mgr.LogoutRequested(bot) && mgr.AddingOwnerBnetOf(bot) == bnet &&", src)
        self.assertIn('TortoiseBots::player::Dispatch(player, "add " + name);', src)
        self.assertIn("session->PlayerDisconnected()", src)
        self.assertIn("TortoiseBots.Player.ReturnBotsMinutes = 0", text("forever/conf/tortoisebots.conf.dist"))

    def test_a_second_lost_connection_takes_the_newest_word_not_the_older_records(self):
        src = text("forever/src/host/TbOwnedReturn.cpp")
        logout = src[src.index("void NoteLogout(Player* player)"):src.index("void NoteLogin(Player* player)")]
        self.assertNotIn("memory = old->second", logout)
        older = logout[logout.index("old->second.added"):logout.index("g_memories.erase(guid);")]
        self.assertIn("if (StillHis(mgr, bot, guid, session->GetBattlenetAccountId()))", older)
        self.assertIn("memory.moves[bot] = mgr.MovementOrderOf(bot);", older)

    def test_nothing_about_a_run_and_a_bot_that_cannot_be_added_is_said_and_dropped(self):
        src = text("forever/src/host/TbOwnedReturn.cpp")
        for never in ("run::", "TbRun.h", "MidBindResume", "GetInstanceId"):
            self.assertNotIn(never, src)
        self.assertNotIn("OwnRunOf", text("forever/src/host/run/TbRun.cpp"))
        login = src[src.index("void NoteLogin(Player* player)"):src.index("void Update(std::uint32_t diffMs)")]
        self.assertIn('reply.find(": refused ")', login)
        self.assertIn("itr->second.bots = asked;", login)


class BuildAndBots(unittest.TestCase):
    def test_a_bot_that_logs_in_brings_nobody(self):
        # OnLogin fires for bots: a main added as a bot (`.bot add` from an alt) must not add the others in its own name.
        src = text("forever/src/host/TbOwnedReturn.cpp")
        login = src[src.index("void NoteLogin(Player* player)"):]
        self.assertLess(login.index("BotMgr::Instance().IsBot(player->GetGUID())"), login.index("g_memories.find("))

    def test_the_hooks_build_without_the_engine_too(self):
        depth = 0
        for line in text("forever/src/TbScripts.cpp").splitlines():
            if line.startswith("#if"):
                depth += 1
            elif line.startswith("#endif"):
                depth -= 1
            elif line == '#include "host/TbOwnedReturn.h"':
                self.assertEqual(depth, 0)
                return
        self.fail("TbOwnedReturn.h is not included")

    def test_only_bots_mastered_by_him_or_by_his_bots_are_remembered(self):
        src = text("forever/src/host/TbOwnedReturn.cpp")
        self.assertIn("(master == player || mgr.MasterOf(master) == player)", src)

    def test_a_bot_he_logs_out_or_dismisses_is_forgotten_at_once(self):
        cmd = text("forever/src/host/player/TbPlayerCmd.cpp")
        logout = cmd[cmd.index("bool HandleLogout("):cmd.index("bool HandleOrderVerb(")]
        forget = logout.index("TortoiseBots::ownedreturn::Forget(bot->GetGUID());")
        self.assertLess(logout.index("verdict != Verdict::Allowed"), forget)
        self.assertLess(forget, logout.index("DismissNow("))
        self.assertLess(forget, logout.index('"logged out by its owner"'))
        scripts = text("forever/src/TbScripts.cpp")
        self.assertIn('TortoiseBots::ownedreturn::Forget(guid);', scripts)


if __name__ == "__main__":
    unittest.main()
