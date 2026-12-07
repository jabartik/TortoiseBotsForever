#!/usr/bin/env python3
"""Wiring pins for #815: a bot that relogs between two dungeon runs rejoins its run party.

The pure rule (host/run/TbRunRelogPure.h) is checked by forever/tools/test_run_relog.cpp. These pins keep the glue in place:
  * BotMgr::OnPlayerLogout notes the leaving bot's run party before the core takes it out of the group;
  * the bot's login path (TbScripts.cpp OnLogin, bot branch) calls RestoreRelogOnLogin;
  * the restore only ever uses BotMgr::GroupWith for a bot (never a group removal or an invite of its own, never a Player* kept in the ledger);
  * the hooks are declared in TbRunHooks.h and defined in TbRun.cpp, which includes the pure header.

Run: python3 -m unittest forever/tools/test_815_relog_wiring.py
"""
import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))


def read(rel):
    with open(os.path.join(ROOT, rel), encoding="utf-8") as fh:
        return fh.read()


def body_of(text, signature):
    """The text of the function whose signature line starts with `signature` (brace-matched)."""
    start = text.find(signature)
    if start < 0:
        return ""
    brace = text.find("{", start)
    depth = 0
    for i in range(brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[brace:i + 1]
    return ""


class RelogWiring(unittest.TestCase):
    def test_logout_notes_the_run_party_before_the_core_removes_the_bot(self):
        bot_mgr = read("forever/src/TbBotMgr.cpp")
        body = body_of(bot_mgr, "void BotMgr::OnPlayerLogout(Player* player)")
        self.assertIn("run::NoteRelogLeave(player);", body)
        self.assertLess(body.index("run::NoteRelogLeave(player);"),
                        body.index("player->RemoveFromGroup(GROUP_REMOVEMETHOD_LEAVE);"),
                        "the note must run while the bot is still in its party")

    def test_bot_login_calls_the_restore(self):
        scripts = read("forever/src/TbScripts.cpp")
        login = body_of(scripts, "void OnLogin(Player* player, bool /*firstLogin*/) override")
        self.assertIn("TortoiseBots::run::RestoreRelogOnLogin(player);", login)
        bot_branch = login[:login.index("TortoiseBots::cmd::NoteLogin(player);")]
        self.assertIn("TortoiseBots::run::RestoreRelogOnLogin(player);", bot_branch,
                      "the restore belongs in the bot branch of OnLogin, not for real players")

    def test_hooks_are_declared_and_defined(self):
        hooks = read("forever/src/host/run/TbRunHooks.h")
        run_cpp = read("forever/src/host/run/TbRun.cpp")
        for name in ("NoteRelogLeave", "RestoreRelogOnLogin"):
            self.assertRegex(hooks, r"void " + name + r"\(Player\* bot\);")
            self.assertRegex(run_cpp, r"\nvoid " + name + r"\(Player\* bot\)\n\{")
        self.assertIn('#include "host/run/TbRunRelogPure.h"', run_cpp)

    def test_restore_only_uses_group_with_and_never_touches_a_player(self):
        run_cpp = read("forever/src/host/run/TbRun.cpp")
        restore = body_of(run_cpp, "void RestoreRelogOnLogin(Player* bot)")
        self.assertIn("BotMgr::Instance().GroupWith(botGuid, leaderGuid, false)", restore)
        for forbidden in ("RemoveFromGroup", "RemoveMember", "Invite", "IsBot(leaderGuid) ||"):
            self.assertNotIn(forbidden, restore)
        self.assertIn("relog::Decide(facts)", restore)
        self.assertIn("relog::KeepForStart(verdict)", restore)
        self.assertIn("relog::Ledger<ObjectGuid>", run_cpp)

    def test_logout_notes_the_group_and_the_time(self):
        run_cpp = read("forever/src/host/run/TbRun.cpp")
        note = body_of(run_cpp, "void NoteRelogLeave(Player* bot)")
        self.assertIn("group->GetGUID()", note)
        self.assertIn("GameTime::GetGameTimeMS()", note)
        self.assertIn("RelogLedger().Prune(nowMs);", note)

    def test_run_start_readds_the_kept_entries(self):
        run_cpp = read("forever/src/host/run/TbRun.cpp")
        self.assertRegex(run_cpp, r"\nvoid RejoinRelogOnStart\(Player\* leader, Group\* group, uint32 nowMs\)\n\{")
        start = body_of(run_cpp, "StartOutcome StartRun(Player* leader")
        self.assertIn("RejoinRelogOnStart(leader, group, nowMs);", start)
        self.assertLess(start.index("RejoinRelogOnStart(leader, group, nowMs);"),
                        start.index("for (Group::MemberSlot const& slot : group->GetMemberSlots())"),
                        "the re-add must run before the member checks read the party")

    def test_ledger_keeps_guids_not_pointers(self):
        pure = read("forever/src/host/run/TbRunRelogPure.h")
        self.assertIsNone(re.search(r"Player\s*\*", pure), "the ledger must not hold a Player*")
        self.assertIsNone(re.search(r"\bPlayer\b", pure), "the pure header has no game type")

    def test_non_slice_build_has_no_call_site_outside_the_slice_guard(self):
        bot_mgr = read("forever/src/TbBotMgr.cpp")
        idx = bot_mgr.index("run::NoteRelogLeave(player);")
        guard = bot_mgr.rfind("#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1", 0, idx)
        self.assertGreater(guard, 0)
        self.assertLess(bot_mgr.rfind("#endif", 0, idx), guard,
                        "the call must sit inside its own TORTOISEBOTS_SLICE1 block")


if __name__ == "__main__":
    unittest.main()
