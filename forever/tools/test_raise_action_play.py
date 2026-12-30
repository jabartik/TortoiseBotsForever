#!/usr/bin/env python3
"""Plays the real raise action (#1319): target selection, the reach and cast actions, the walk leg, the stand search, the
blocked and unreachable notes, the party lines and the entrance wait's way read are cut out of the module sources and compiled against the
small world of raise_action_fakes/scenarios.cpp. Calls g++: run on a build machine only.

Run: python3 -m unittest forever/tools/test_raise_action_play.py
"""
import pathlib
import re
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCENARIOS = ROOT / "forever/tools/raise_action_fakes/scenarios.cpp"
ACTION_H = "ai/playerbot/strategy/actions/ReachTargetActions.h"
ACTION_CPP = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
CAST_H = "ai/playerbot/strategy/actions/GenericSpellActions.h"
CAST_CPP = "ai/playerbot/strategy/actions/GenericSpellActions.cpp"
AI_CPP = "ai/playerbot/PlayerbotAI.cpp"
VALUE_CPP = "ai/playerbot/strategy/values/PartyMemberToResurrect.cpp"
POSITION_CPP = "ai/playerbot/WorldPosition.cpp"


def text(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def definition(source, name):
    """The whole definition of the function `name` that starts at column 0, or "" when there is none."""
    match = re.search(r"^[A-Za-z_][^\n;{}()]*?[ :&*]" + re.escape(name) + r"\s*\(", source, re.M)
    while match:
        brace = source.find("{", match.end())
        semi = source.find(";", match.end())
        if brace != -1 and (semi == -1 or brace < semi):
            break
        match = re.compile(match.re.pattern, re.M).search(source, match.end())
    if not match:
        return ""
    depth = 0
    for index in range(source.index("{", match.end()), len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[match.start():index + 1] + "\n"
    raise AssertionError(f"unbalanced body of {name}")


class RaiseActionPlay(unittest.TestCase):
    def test_map_change_clears_only_the_departing_healers_claim(self):
        claim = definition(text(AI_CPP), "PartyRaiseCompanyPlayer")
        before_master = claim.split("GetLiveMaster()", 1)[0]
        self.assertIn("bot->GetMapId()", before_master)
        self.assertIn("bot->GetInstanceId()", before_master)
        for reset in ("raiseCompanyBody_ = {};", "raiseCompanyRefused_ = false;", "raiseClaimStall_.Reset();"):
            self.assertIn(reset, before_master)
        self.assertNotIn("PlayerbotAIStorage", before_master)

    def test_the_real_raise_action(self):
        header, cpp, ai = text(ACTION_H), text(ACTION_CPP), text(AI_CPP)
        leg = re.search(r"^ *struct RaiseWalkLeg\s*\{[^}]*\};$", header, re.M)
        self.assertIsNotNone(leg, "struct RaiseWalkLeg not found")
        declared = re.search(r"^ *RaiseWalkLeg RaiseWalkLegFor\([^;]*;", header, re.M)
        self.assertIsNotNone(declared, "the RaiseWalkLegFor declaration not found")
        value = definition(text(VALUE_CPP), "Calculate")
        self.assertTrue(value, "PartyMemberToResurrect::Calculate not found")
        search = definition(text(POSITION_CPP), "GetRaisePathTo")
        self.assertTrue(search, "WorldPosition::GetRaisePathTo not found")
        action = header[header.index("    class ReachPartyMemberToResurrectAction"):
                        header.index("    class ReachPartyMemberForTotemAction")]
        cast_header, cast_cpp = text(CAST_H), text(CAST_CPP)
        cast_class = cast_header[cast_header.index("class ResurrectPartyMemberAction"):
                                 cast_header.index("class CurePartyMemberAction")]
        cast = [definition(cast_cpp, f"ResurrectPartyMemberAction::{name}")
                for name in ("isUseful", "isPossible", "Execute")]
        self.assertTrue(all(cast), "a resurrection cast method was not found")
        guard = re.search(r"if \(walks && !playerOrder[^;]*return false;", header)
        self.assertIsNotNone(guard, "the automatic buff walk guard not found")
        walk_names = ("RaiseWayPoint", "RaiseWorldPath", "PartyWayPath", "HealSightWalkWakes", "TrimRaisePath",
                      "PartyWayWakes", "RaiseSees", "RaiseStand", "ContinueRaisePart", "NoteRaiseSearchPending",
                      "LogRaiseNoWay", "RaiseWalkLegFor")
        walk = [definition(cpp, name) for name in walk_names]
        for name, code in zip(walk_names, walk):
            self.assertTrue(code, f"walk function {name} not found")
        members = [definition(ai, name) for name in
                   ("PartyRaiseBody", "PartyRaiseNoteBlocked", "PartyRaiseScene",
                    "PartyRaiseBlocked", "PartyRaiseNoteUnreachable",
                    "PartyRaiseClearUnreachable", "PartyRaiseUnreachable", "PartyReturnWayWakes", "PartyRaiseUnreadMs",
                    "PartyRaiseSayManaOnce", "PartyRaiseSayEnemiesOnce", "PartyRaiseSayNoWayOnce", "PartyRaiseOwnsWalk",
                    "PartyRaiseCompanyPlayer", "PartyRaiseCompanyHealer", "UsesPartyRaiseRoute", "StartPartyRaiseCompany",
                    "PartyRaiseCompanyWait", "NotePartyRaiseCompanyOrder", "PartyRaiseYields", "PartyRaiseOtherCanGo",
                    "PartyRaiseCanCome", "SetPartyReturnWaitFor", "NotePartyReturnOrder",
                    "PartyRaiseStallCheck", "ClearPartyRaiseWalkGoal", "PartyRaiseLegDue", "RaiseRetryPoint",
                    "PartyRaiseNoteWalkRefused", "PartyRaiseWalkRetryHeld", "PartyRaiseDropMoving")]
        self.assertTrue(all(members), "a PlayerbotAI member was not found")
        orders = definition(text("forever/src/host/TbOrders.cpp"), "Run")
        release_order = re.search(r"if \(!o\.fromRun[^\n]*\)\n +ai->ClearHealerReturn\(\);", orders)
        self.assertIsNotNone(release_order, "the healer return order guard not found")
        with tempfile.TemporaryDirectory() as tmp:
            folder = pathlib.Path(tmp)
            (folder / "leg.inc").write_text(leg.group(0) + "\n")
            (folder / "declared.inc").write_text(declared.group(0) + "\n")
            (folder / "value.inc").write_text(value)
            (folder / "raise_search.inc").write_text(search)
            (folder / "walk.inc").write_text("\n".join(walk))
            (folder / "members.inc").write_text("\n".join(members))
            (folder / "healer_return_order.inc").write_text(release_order.group(0) + "\n")
            (folder / "action.inc").write_text(action)
            (folder / "cast.inc").write_text(cast_class + "\n".join(cast))
            (folder / "buff_guard.inc").write_text(guard.group(0) + "\n")
            exe = folder / "play"
            built = subprocess.run(["g++", "-std=c++17", "-O0", "-I", tmp, "-I", str(ROOT), "-I", str(ROOT / "ai"),
                                    str(SCENARIOS), "-o", str(exe)], capture_output=True, text=True, timeout=140)
            self.assertEqual(built.returncode, 0, built.stderr[-4000:])
            ran = subprocess.run([str(exe)], capture_output=True, text=True, timeout=60)
            self.assertEqual(ran.returncode, 0, ran.stdout[-3000:] + ran.stderr[-2000:])


if __name__ == "__main__":
    unittest.main()
