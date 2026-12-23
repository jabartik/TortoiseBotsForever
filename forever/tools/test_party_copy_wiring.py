#!/usr/bin/env python3
"""Wiring pins: a party that formed inside a dungeon gets its copy recorded, so a member who walks out comes back into it.

The rule is tested in forever/tools/test_engine_map.cpp, the words in forever/tools/test_run_party_players.cpp.

Run: python3 -m unittest forever/tools/test_party_copy_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


def text(rel):
    return (ROOT / rel).read_text()


class PartyCopy(unittest.TestCase):
    def test_the_record_is_the_cores_own_call_on_the_partys_own_copy(self):
        src = text("forever/src/host/TbPartyCopy.h")
        self.assertIn("map->GetOwningGroup() == group", src)
        self.assertIn("RemembersCopy(", src)
        self.assertIn("group->SetRecentInstance(map->GetId(), group->GetRecentInstanceOwner(map->GetId()), map->GetInstanceId());", src)
        self.assertIn("!member->GetSession()->IsBot()", src)
        self.assertIn("inside->GetGroup() != group", src)

    def test_a_member_joining_and_every_run_tick_record_it(self):
        scripts = text("forever/src/TbScripts.cpp")
        add = scripts[scripts.index("void OnAddMember(Group* group, ObjectGuid guid) override"):]
        add = add[:add.index("\n    }\n")]
        self.assertIn("RememberPartyCopy(group, ObjectAccessor::FindPlayer(group->GetLeaderGUID()))", add)
        run = text("forever/src/host/run/TbRun.cpp")
        tick = run[run.index("void TickRun(RunRec& rec, uint32 nowMs)"):]
        call = tick.index("RememberPartyCopy(group, lead)")
        self.assertLess(call, tick.index("// ---- paused: only the pauses that end by themselves are watched ----"))

    def test_the_hook_builds_without_the_engine_too(self):
        # OnAddMember is compiled with TORTOISEBOTS_SLICE1 off as well: its include must not stand in the slice-only block.
        scripts = text("forever/src/TbScripts.cpp")
        depth = 0
        for line in scripts.splitlines():
            if line.startswith("#if"):
                depth += 1
            elif line.startswith("#endif"):
                depth -= 1
            elif line == '#include "host/TbPartyCopy.h"':
                self.assertEqual(depth, 0)
                return
        self.fail("TbPartyCopy.h is not included")

    def test_the_facts_say_another_copy(self):
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("p.otherCopy = p.onMap && bot->GetMap() != lead->GetMap();", facts)


if __name__ == "__main__":
    unittest.main()
