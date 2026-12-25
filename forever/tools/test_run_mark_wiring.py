#!/usr/bin/env python3
"""The run's own raid icons: the store (test_run_mark.cpp) is the one the host keeps, and a player's own icon reaches it.

Run: python3 -m unittest forever/tools/test_run_mark_wiring.py
"""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


def text(rel):
    return (ROOT / rel).read_text()


class RunMark(unittest.TestCase):
    def test_the_store_check_passes(self):
        gxx = shutil.which("g++")
        if not gxx:
            self.skipTest("no g++")
        with tempfile.TemporaryDirectory(prefix="run-mark-") as tmp:
            exe = Path(tmp) / "check"
            build = subprocess.run([gxx, "-std=c++17", "-O1", "-Wall", "-Wextra", "-I", str(ROOT / "forever/src"),
                                    str(ROOT / "forever/tools/test_run_mark.cpp"), "-o", str(exe)], capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr[-4000:])
            out = subprocess.run([str(exe)], capture_output=True, text=True)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)

    def test_the_host_keeps_that_store_and_hears_the_players_icon(self):
        fight = text("forever/src/host/TbHostBossPlanFight.cpp")
        self.assertIn("NoteRunMark(marks.units, unit, byRun,", fight)
        self.assertIn("return IsRunMarked(marks->second.units, unit,", fight)
        packet = fight[fight.index("void OnRaidTargetPacket("):fight.index("void BeforeTick(")]
        for needle in ("session->IsBot()", "CMSG_UPDATE_RAID_TARGET", "update.Read();",
                       "ForgetMarksSetByPlayer(marks->second.units, update.Target, group->GetTargetIcon("):
            self.assertIn(needle, packet)
        hook = text("forever/src/TbScripts.cpp")
        hook = hook[hook.index("void OnPacketReceive("):]
        self.assertIn("TortoiseBots::bossplan::OnRaidTargetPacket(session, packet);", hook[:hook.index("\n    }\n")])

    def test_the_run_neither_moves_nor_takes_off_a_players_skull(self):
        fight = text("forever/src/host/TbHostBossPlanFight.cpp")
        packet = fight[fight.index("void OnRaidTargetPacket("):fight.index("void BeforeTick(")]
        self.assertIn("NotePlayerSkull(g_playerSkulls[", packet)
        orders = text("forever/src/host/TbOrders.cpp")
        focus = orders[orders.index('if (o.verb == "focus")'):]
        self.assertLess(focus.index("o.fromRun ? bossplan::PlayerSkull(group)"), focus.index("SetTargetIcon("))
        run = text("forever/src/host/run/TbRun.cpp")
        drop = run[run.index("void DropFocusMark("):]
        self.assertIn("bossplan::PlayerSkull(group) != unit", drop[:drop.index("\n}\n")])
        # The player's skull stays, and the attack still goes out by guid for the run's unit.
        branch = focus[:focus.index("TortoiseBots::i13::NoteExplicitTarget(bot, o.unit);\n        bossplan::NoteMark")]
        self.assertIn('Event("tb run order", o.unit, owner)', branch)
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("lo.playerSkull = his.IsEmpty() ? 0 : c.H(his);", facts)

    def test_the_players_skull_is_pruned_when_gone(self):
        fight = text("forever/src/host/TbHostBossPlanFight.cpp")
        tick = fight[fight.index("void BeforeTick("):]
        head = tick[:tick.index("static std::unordered_map")]
        self.assertIn("PlayerSkullGone(", head)
        self.assertIn("g_playerSkulls.erase(his)", head)
        pure = text("forever/src/host/TbRunMarkPure.h")
        self.assertIn("bool PlayerSkullGone(", pure)


if __name__ == "__main__":
    unittest.main()
