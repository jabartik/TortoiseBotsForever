#!/usr/bin/env python3
"""A hired companion that leaves a party is dismissed and its character deleted, so nothing but a dismissal may take it
out of one (#1319). Plays the real `.bot invite` handler and BotMgr::Ungroup, cut out of the module sources, against the
fakes of hire_invite_fakes/scenarios.cpp, and pins the other removal paths. Calls g++: run on a build machine only.

Run: python3 -m unittest forever/tools/test_hire_invite_play.py
"""
import pathlib
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from test_raise_action_play import definition, text  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCENARIOS = ROOT / "forever/tools/hire_invite_fakes/scenarios.cpp"


class HireInvitePlay(unittest.TestCase):
    def test_the_real_invite_and_ungroup(self):
        invite = definition(text("forever/src/host/player/TbPlayerCmd.cpp"), "HandleInvite")
        ungroup = definition(text("forever/src/TbBotMgr.cpp"), "Ungroup")
        self.assertTrue(invite and ungroup, "HandleInvite or BotMgr::Ungroup not found")
        with tempfile.TemporaryDirectory() as tmp:
            folder = pathlib.Path(tmp)
            (folder / "invite.inc").write_text(invite)
            (folder / "ungroup.inc").write_text(ungroup)
            exe = folder / "play"
            built = subprocess.run(["g++", "-std=c++17", "-O0", "-DTORTOISEBOTS_SLICE1=1", "-I", tmp, "-I", str(ROOT / "forever/src"),
                                    str(SCENARIOS), "-o", str(exe)], capture_output=True, text=True, timeout=140)
            self.assertEqual(built.returncode, 0, built.stderr[-4000:])
            ran = subprocess.run([str(exe)], capture_output=True, text=True, timeout=60)
            self.assertEqual(ran.returncode, 0, ran.stdout[-3000:] + ran.stderr[-2000:])

    def test_only_the_hirer_sends_a_hire_away_by_word(self):
        source = text("ai/playerbot/strategy/actions/LeaveGroupAction.cpp")
        leave = source[source.index("bool LeaveGroupAction::Leave("):source.index("bool LeaveFarAwayAction::isUseful")]
        guard = leave.index("HireLifecycle::Instance().GetMaster(bot->GetGUID())")
        self.assertIn("HireLifecycle::Instance().IsHired(bot->GetGUID())", leave)
        self.assertLess(guard, leave.index("HandleLeaveGroupOpcode"))

    def test_a_hire_stays_in_its_party_when_it_releases(self):
        release = text("ai/playerbot/strategy/actions/ReleaseSpiritAction.h")
        at = release.index("ai::RepopLeavesGroup(")
        call = release[at:release.index("if (Group* group = bot->GetGroup())", at)]
        self.assertIn("HireLifecycle::Instance().IsHired(bot->GetGUID())", call)


if __name__ == "__main__":
    unittest.main()
