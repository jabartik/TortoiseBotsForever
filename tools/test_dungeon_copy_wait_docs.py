#!/usr/bin/env python3
"""Checks that the dungeon release-wait docs match the host wait constant."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
POLICY = ROOT / "forever/src/host/TbDungeonReleaseWaitPolicy.h"
DOCS = ROOT / "docs"
KNOWN = DOCS / "play/known-limitations.md"
GUIDES = (
    DOCS / "play/dungeons/blackfathom-deeps.md",
    DOCS / "play/dungeons/razorfen-downs.md",
    DOCS / "play/dungeons/zulfarrak.md",
)
EXPECTED = "ten minutes after you revive outside"
STALE = "60 seconds after you revive outside"
CONSTANT = re.compile(r"kAliveGraceMs\s*=\s*([0-9]+(?:\s*\*\s*[0-9]+)*)\s*;")


def plain(path):
    return " ".join(path.read_text(encoding="utf-8").split())


def alive_grace_minutes():
    match = CONSTANT.search((POLICY).read_text(encoding="utf-8"))
    if not match:
        raise AssertionError("kAliveGraceMs not found in the policy header")
    ms = 1
    for factor in match.group(1).split("*"):
        ms *= int(factor.strip())
    return ms // 60_000


class DungeonCopyWaitDocs(unittest.TestCase):
    def test_constant_is_ten_minutes(self):
        self.assertEqual(10, alive_grace_minutes())

    def test_known_limitations_row(self):
        rows = [line for line in KNOWN.read_text(encoding="utf-8").splitlines()
                if line.startswith("| You release after dying")]
        self.assertEqual(1, len(rows))
        self.assertIn(EXPECTED, " ".join(rows[0].split()))

    def test_dungeon_guides(self):
        for guide in GUIDES:
            self.assertIn(EXPECTED, plain(guide), guide.name)

    def test_no_docs_page_makes_the_stale_claim(self):
        for page in sorted(DOCS.rglob("*.md")):
            self.assertNotIn(STALE, plain(page), str(page.relative_to(ROOT)))

    def test_other_pages_name_ten_minutes(self):
        notes = plain(DOCS / "server/release-notes-1.0.md")
        raids = plain(DOCS / "play/dungeons-and-raids.md")
        self.assertIn("ten minutes after you revive outside", notes)
        self.assertIn("ten minutes alive outside", raids)


if __name__ == "__main__":
    unittest.main()
