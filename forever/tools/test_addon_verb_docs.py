#!/usr/bin/env python3
"""The addon verb table documents every verb the host registers.

docs/play/commands/addon.md is the manual's list of words the server answers over the addon channel. A registered
verb missing from that table leaves a reader unable to find what the addon's button sends.
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
HOST = ROOT / "forever/src/host"
DOC = ROOT / "docs/play/commands/addon.md"

REGISTER_VERB = re.compile(r'RegisterVerb\("([^"]+)"\s*,')
INLINE_CODE = re.compile(r"`([^`]+)`")


def registered_verbs(host_dir=HOST):
    names = []
    for path in sorted(host_dir.glob("*.cpp")):
        for name in REGISTER_VERB.findall(path.read_text(encoding="utf-8")):
            names.append(name)
    return names


def verb_table_cells(doc_text):
    start = doc_text.index("The Forever server registers these verbs:")
    lines = doc_text[start:].splitlines()
    header = next(i for i, line in enumerate(lines) if line.startswith("| Verb |"))
    cells = []
    for line in lines[header + 2:]:
        if not line.startswith("|"):
            break
        cells.append(re.split(r"(?<!\\)\|", line)[1])
    return cells


def row_verbs(cell):
    names = []
    for span in INLINE_CODE.findall(cell):
        word = span.split()[0]
        if word not in names:
            names.append(word)
    return names


def documented_verbs(doc_text):
    return [word for cell in verb_table_cells(doc_text) for word in row_verbs(cell)]


class AddonVerbDocs(unittest.TestCase):
    def test_every_registered_verb_is_in_the_verb_table(self):
        registered = registered_verbs()
        self.assertTrue(registered, "no RegisterVerb calls found under forever/src/host")
        missing = sorted(set(registered) - set(documented_verbs(DOC.read_text(encoding="utf-8"))))
        self.assertEqual(missing, [], f"registered addon verbs missing from {DOC.name}: {missing}")

    def test_uninvite_is_registered_and_listed_beside_invite(self):
        self.assertIn("uninvite", registered_verbs())
        rows = [row_verbs(cell) for cell in verb_table_cells(DOC.read_text(encoding="utf-8"))]
        invite_row = next((row for row in rows if "invite" in row), None)
        self.assertIsNotNone(invite_row, "the addon verb table has no row with invite")
        index = invite_row.index("invite")
        self.assertLess(index + 1, len(invite_row), "invite is the last verb in its row; uninvite is missing")
        self.assertEqual(invite_row[index + 1], "uninvite")


if __name__ == "__main__":
    unittest.main()
