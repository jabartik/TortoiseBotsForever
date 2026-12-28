#!/usr/bin/env python3
"""Wiring pins for the position name character rule.

What it proves:
  * PositionAction.cpp refuses the same four characters its answer names;
  * the check runs before posMap[name] is stored;
  * docs/play/commands/README.md line 36 names all four refusals.

Run:  python3 -I forever/tools/test_position_name_chars_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
ACTION = ROOT / "ai/playerbot/strategy/actions/PositionAction.cpp"
README = ROOT / "docs/play/commands/README.md"


def code_only(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


class PositionNameChars(unittest.TestCase):
    def test_forbidden_characters_match_the_refusal(self):
        action = code_only(ACTION.read_text())
        m = re.search(r'find_first_of\("([^"]*)"\)', action)
        self.assertIsNotNone(m, "no find_first_of(\"...\") check")
        chars = m.group(1)
        self.assertEqual(set(chars), set("=^,>"))
        self.assertIn(">", chars)
        for ch in "=^,":
            self.assertIn(ch, chars)

    def test_docs_line_36_names_all_four(self):
        line = README.read_text().splitlines()[35].lower()
        for phrase in ("equals sign", "caret", "comma", "greater-than sign"):
            self.assertIn(phrase, line)

    def test_check_runs_before_the_store(self):
        action = code_only(ACTION.read_text())
        self.assertLess(action.index('find_first_of("=^,>")'), action.index("posMap[name]"))


if __name__ == "__main__":
    unittest.main()
