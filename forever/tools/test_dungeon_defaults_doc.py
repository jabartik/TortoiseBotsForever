#!/usr/bin/env python3
"""The install page quotes the startup dungeon-defaults log line exactly.

Run: python3 -m unittest forever.tools.test_dungeon_defaults_doc
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
HEADER = ROOT / "forever/src/host/TbDungeonDefaults.h"
INSTALL = ROOT / "docs/server/install.md"
OLD_WORDING = "key, your value, tested value"


def function_body(text, signature):
    """From the definition line holding `signature` to its closing brace."""
    start = text.index(signature)
    depth = 0
    for k in range(text.index("{", start), len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[start:k + 1]
    raise AssertionError(signature)


def literal(body, pattern):
    match = re.search(pattern, body)
    if not match:
        raise AssertionError("DiffLogLine no longer matches %r" % pattern)
    return match.group(1)


class InstallLogTemplate(unittest.TestCase):
    def setUp(self):
        page = INSTALL.read_text(encoding="utf-8")
        review = page.split("**Review your settings.**", 1)[1].split("### Defaults that changed", 1)[0]
        example = re.search(r"`(TortoiseBots: N [^`]+)`,\s+with `([^`]+)` between settings", review)
        self.assertIsNotNone(example, "the settings review must quote the startup message and its separator")
        self.example, self.separator = example.groups()

    def test_install_page_matches_difflogline_literals_in_order(self):
        body = function_body(HEADER.read_text(encoding="utf-8"), "inline std::string DiffLogLine(")
        lead = literal(body, r'std::string line = "([^"]+)"\s*\+ std::to_string\(diffs.size\(\)\)')
        prefix = literal(body, r'"([^"]*dungeon settings in your file differ from the tested defaults: [^"]*)"')
        your = literal(body, r'diffs\[i\]\.key\s*\+\s*"([^"]*)"')
        tested = literal(body, r'diffs\[i\]\.yours\s*\+\s*"([^"]*)"')
        join = literal(body, r'if\s*\(\s*i\s*\)\s*line\s*\+=\s*"([^"]*)"')
        self.assertEqual(self.example, f"{lead}N{prefix}<key>{your}<value>{tested}<tested value>")
        self.assertEqual(self.separator, join)

    def test_install_page_drops_the_old_placeholder_wording(self):
        self.assertNotIn(OLD_WORDING, self.example)


if __name__ == "__main__":
    unittest.main()
