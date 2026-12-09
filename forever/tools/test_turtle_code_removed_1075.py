#!/usr/bin/env python3
"""Wiring pin: Turtle-only code that cannot run on Forever is gone (TBF #1075).

Scans the built source trees (ai/, forever/src/, runtime/) for the names and
literals of code removed in this change: the custom raid strategies and their
triggers/actions, the Solnius hook, the Turtle mount grant and key, the Goblin
and Night Elf epic mount rows, the Goblin and High Elf bot races and their name
pools, and the three hardcoded isolated start zones.

Comments are not exempt: a comment that still names the removed content reads
as documentation for code that is gone.

Allow-list (each line carries its reason):
  * ai/playerbot/UnportedFeatures.h - the refusal text that explains why the
    boss-tactics feature answers "no rule applies" still names Solnius.
  * runtime/HireUnlockPolicy.h - the Turtle hire-unlock maps and bosses are the
    follow-up group of the same issue (it waits for the quest-ban move in
    #1071), so this change does not touch it.

Run:
    python3 -m unittest forever/tools/test_turtle_code_removed_1075.py
    python3 forever/tools/test_turtle_code_removed_1075.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]

TREES = ("ai", "forever/src", "runtime")
SUFFIXES = {".h", ".hpp", ".cpp", ".cc", ".c", ".inl"}

ALLOWED = {
    # The boss-tactics refusal text explains a refusal; it is not raid code.
    "ai/playerbot/UnportedFeatures.h",
    # Group 4 of the issue (Turtle hire unlock tables) waits for #1071.
    "runtime/HireUnlockPolicy.h",
}

# (needle, regex). Words are matched case-insensitively; the two code literals
# keep their exact spelling and the id uses a word boundary so 180446 cannot
# satisfy 80446.
NEEDLES = [
    ("emerald sanctum", re.compile(r"emerald\s+sanctum", re.IGNORECASE)),
    ("lower karazhan", re.compile(r"lower\s+karazhan", re.IGNORECASE)),
    ("karazhan crypt", re.compile(r"karazhan\s+crypt", re.IGNORECASE)),
    ("Solnius", re.compile(r"solnius", re.IGNORECASE)),
    ("InitTurtleMount", re.compile(r"InitTurtleMount")),
    ("TurtleMountAtLevel", re.compile(r"TurtleMountAtLevel")),
    ("kGoblinNormalMounts", re.compile(r"kGoblinNormalMounts")),
    ("80446", re.compile(r"\b80446\b")),
    ('RACE_GOBLIN] = "Goblin"', re.compile(r'RACE_GOBLIN\]\s*=\s*"Goblin"')),
    ('"High Elf"', re.compile(r'"High Elf"')),
    ("rp:goblin", re.compile(r"rp:goblin\b")),
    ("rp:highelf", re.compile(r"rp:highelf\b")),
    ("5536 ||", re.compile(r"5536\s*\|\|")),
]


def source_files():
    for tree in TREES:
        base = ROOT / tree
        if not base.is_dir():
            continue
        for path in sorted(base.rglob("*")):
            if path.suffix in SUFFIXES and path.is_file():
                yield path


def scan():
    hits = []
    for path in source_files():
        rel = path.relative_to(ROOT).as_posix()
        if rel in ALLOWED:
            continue
        try:
            text = path.read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        for lineno, line in enumerate(text.splitlines(), 1):
            for name, pattern in NEEDLES:
                if pattern.search(line):
                    hits.append((rel, lineno, name, line.strip()))
    return hits


class TurtleCodeRemoved(unittest.TestCase):
    def test_no_removed_turtle_names_remain(self):
        hits = scan()
        self.assertFalse(hits, "\n".join(
            f"{rel}:{lineno}: {name}: {line}" for rel, lineno, name, line in hits))


if __name__ == "__main__":
    unittest.main(verbosity=2)
