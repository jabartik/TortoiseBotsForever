#!/usr/bin/env python3
"""Checks the Dire Maul North guide keeps its proof run's step count qualified."""
import re
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import gen_docs_lists as docs_lists  # noqa: E402

GUIDE = ROOT / "docs" / "play" / "dungeons" / "dire-maul-north.md"
REFERENCE = ROOT / "docs" / "play" / "dungeon-reference.md"


def flat(text):
    return " ".join(text.split())


def proof_paragraph(body):
    for block in body.split("\n\n"):
        if "**PROOF" in block:
            return flat(block)
    return ""


class GuideProofCountsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.guide_text = GUIDE.read_text(encoding="utf-8")
        cls.reference_text = REFERENCE.read_text(encoding="utf-8")
        cls.front_matter = docs_lists.parse_frontmatter(GUIDE)
        P, T = docs_lists._tool_paths(ROOT)
        _, rows_for = docs_lists.load_plan_states(ROOT, P, T)
        cls.rows = rows_for("dire_maul_north")
        cls.steps = len(cls.rows)
        cls.pulls = sum(1 for row in cls.rows.values() if row.get("kind") == "pull")

    def assert_qualified_195(self, label, text):
        if "195" not in text:
            return
        qualified = bool(re.search(r"earlier(?:\s+195-step)?\s+route", text))
        qualified = qualified or "skipped" in text or "not counted" in text
        self.assertTrue(qualified, "%s mentions 195 without a route qualification: %s" % (label, text))

    def test_proof_paragraph_qualifies_the_195_step_run(self):
        body = self.guide_text.split("\n---", 1)[1]
        paragraph = proof_paragraph(body)
        self.assertIn("195 of 195 steps", paragraph)
        self.assert_qualified_195("proof paragraph", paragraph)
        note = flat(str(self.front_matter.get("proof_note", "")))
        self.assert_qualified_195("proof_note", note)

    def test_plan_line_and_reference_carry_the_replayed_counts(self):
        self.assertEqual(self.steps, 196)
        body = self.guide_text.split("\n---", 1)[1]
        plan_paragraph = ""
        for block in body.split("\n\n"):
            if "`dire_maul_north` plan contains" in block or "**Plan:**" in block:
                plan_paragraph = flat(block)
                break
        self.assertTrue(plan_paragraph, "guide has no plan line")
        self.assertIn("%d step rows" % self.steps, plan_paragraph)
        self.assertIn("%d pull rows" % self.pulls, plan_paragraph)

        row = ""
        for line in self.reference_text.splitlines():
            if line.startswith("| Dire Maul (North) |"):
                row = line
                break
        self.assertTrue(row, "generated reference has no Dire Maul (North) row")
        self.assertIn("`dire_maul_north`", row)
        self.assertIn("195 of 195 steps", row)
        self.assert_qualified_195("reference row", row)
        self.assertNotIn("%d of %d steps" % (self.steps, self.steps), row)


if __name__ == "__main__":
    unittest.main()
