#!/usr/bin/env python3
"""Checks the replan section of the dungeon run leader page against the run code."""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PAGE = (ROOT / "docs/play/dungeon-run-leader.md").read_text(encoding="utf-8")
COMMANDS = (ROOT / "forever/src/host/run/TbRunCommands.cpp").read_text(encoding="utf-8")


def bullet(page, prefix):
    lines = page.splitlines()
    for i, line in enumerate(lines):
        if line.startswith(prefix):
            end = i + 1
            while end < len(lines) and lines[end].strip() and not lines[end].startswith(("- ", "#", "|")):
                end += 1
            return " ".join(lines[i:end])
    return ""


def replan_path():
    start = COMMANDS.index("// ---- replan: stop, swap the plan rows")
    return COMMANDS[start:COMMANDS.index('if (verb == "skip")', start)]


class RunReplanDoc(unittest.TestCase):
    def test_the_two_paragraphs_agree_the_old_until_stays(self):
        for prefix in ("- `from step <N>`", "- `.tb run replan"):
            with self.subTest(prefix=prefix):
                section = bullet(PAGE, prefix).lower()
                self.assertIn("replan finds the saved stop row by leg and sequence in the new plan.", section)
                self.assertRegex(section, r"a new `until \.\.\.` replaces (that stop|it)\.")

    def test_the_wrong_sentence_is_gone(self):
        self.assertNotIn("is not carried over", PAGE)

    def test_the_replan_bullet_names_both_refusal_codes(self):
        replan = bullet(PAGE, "- `.tb run replan")
        self.assertIn("`until-row-gone`", replan)
        self.assertIn("`until-at-start`", replan)

    def test_the_code_keeps_the_until_before_the_stop(self):
        body = replan_path()
        self.assertIn("KeptUntilClause(untilArgs.given, rec->run.untilStep, rec->run.untilText)", body)
        self.assertIn("StopRun(*rec, nowMs, \"replan\")", body)
        self.assertLess(body.index("KeptUntilClause("), body.index("StopRun("))
        self.assertLess(body.index("until-row-gone"), body.index("StopRun("))


if __name__ == "__main__":
    unittest.main()
