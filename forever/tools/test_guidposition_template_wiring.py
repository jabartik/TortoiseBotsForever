#!/usr/bin/env python3
"""Wiring test: ai/playerbot/GuidPosition.h reads no creature or game object template that may be missing without
asking first (the lookups answer null for an entry whose data is not there).

Run: python3 -m unittest forever/tools/test_guidposition_template_wiring.py
"""
import pathlib
import re
import unittest

HEADER = pathlib.Path(__file__).resolve().parents[2] / "ai" / "playerbot" / "GuidPosition.h"


class GuidPositionTemplates(unittest.TestCase):
    def test_no_lookup_is_read_unguarded(self):
        code = "\n".join(line.split("//")[0] for line in HEADER.read_text(encoding="utf-8").splitlines())
        self.assertEqual(re.findall(r"\w+(?:Template|Data)\(\)\s*->\s*\w+", code), [],
                         "a lookup's answer is read before it is checked")
        for name in re.findall(r"\w+(?:Template|Data) const\* (\w+) = Get\w+\(\)", code):
            line = next(l for l in code.splitlines() if re.search(rf"const\* {name} = Get", l))
            self.assertIn(f"return {name} && ", line, f"{name} is used without a null check")

    def test_the_two_flag_questions_ask_the_guarded_way(self):
        code = HEADER.read_text(encoding="utf-8")
        for helper in ("bool HasNpcFlag(", "bool isGoType("):
            line = next(l for l in code.splitlines() if helper in l)
            self.assertIn("return info && ", line, helper)


if __name__ == "__main__":
    unittest.main()
