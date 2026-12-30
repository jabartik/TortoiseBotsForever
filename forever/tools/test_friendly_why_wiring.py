"""Wiring pin for why a living spawn reads friendly (PackSpawnFact::friendlyWhy).

ReadSpawnFact fills the text only for a living creature of an exact spawn that reads friendly to the lead bot, so nothing is
read or built for any other; the policy only shows it in the row's notes (tools/test_dungeon_run_policy.cpp).

Run: python3 -m unittest forever/tools/test_friendly_why_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
FACTS = (ROOT / "forever" / "src" / "host" / "run" / "TbRunFacts.cpp").read_text()


class OnlyAFriendlyReadGetsText(unittest.TestCase):
    def test_read_spawn_fact_fills_it_in_the_friendly_case_only(self):
        at = FACTS.index("bool ReadSpawnFact(")
        body = FACTS[at:FACTS.index("bool PackSpawns(", at)]
        self.assertRegex(body, r"if \(fact\.alive && !fact\.hostile && !row\.role\.empty\(\)\)\s+"
                               r"fact\.friendlyWhy = FriendlyWhy\(creature, _c\.lead\);")
        self.assertEqual(FACTS.count("fact.friendlyWhy ="), 1)
        self.assertEqual(len(re.findall(r"\bFriendlyWhy\(", FACTS)), 2)  # the definition and that one call

    def test_the_text_says_what_the_reaction_reads_in_order_and_no_name(self):
        at = FACTS.index("std::string FriendlyWhy(")
        body = FACTS[at:FACTS.index("\n}\n", at)]
        parts = ['"faction "', '" template "', '", lead faction "', '", forced "', '", owner "', '", evading "',
                 '", reaction "', '", flags "', '", faction aura"', '", lead gm "']
        places = [body.index(part) for part in parts]
        self.assertEqual(places, sorted(places))
        self.assertIn("SPELL_AURA_MOD_FACTION", body)
        self.assertNotIn("GetName", body)


if __name__ == "__main__":
    unittest.main()
