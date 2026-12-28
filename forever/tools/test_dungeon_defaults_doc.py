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
NOTE_LINE = 391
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
    def test_install_page_matches_difflogline_literals_in_order(self):
        body = function_body(HEADER.read_text(encoding="utf-8"), "inline std::string DiffLogLine(")
        prefix = literal(body, r'"([^"]*dungeon settings in your file differ from the tested defaults: [^"]*)"')
        your = literal(body, r'diffs\[i\]\.key\s*\+\s*"([^"]*)"')
        tested = literal(body, r'diffs\[i\]\.yours\s*\+\s*"([^"]*)"')
        join = literal(body, r'if\s*\(\s*i\s*\)\s*line\s*\+=\s*"([^"]*)"')
        line = INSTALL.read_text(encoding="utf-8").splitlines()[NOTE_LINE - 1]
        parts = [prefix, your, tested, join]
        positions = [line.find(part) for part in parts]
        self.assertNotIn(-1, positions, msg="install.md:%d lacks a DiffLogLine literal in %r: %r" % (NOTE_LINE, line, parts))
        self.assertEqual(positions, sorted(positions), msg="install.md:%d orders DiffLogLine literals wrongly" % NOTE_LINE)

    def test_install_page_drops_the_old_placeholder_wording(self):
        line = INSTALL.read_text(encoding="utf-8").splitlines()[NOTE_LINE - 1]
        self.assertNotIn(OLD_WORDING, line)


if __name__ == "__main__":
    unittest.main()
