#!/usr/bin/env python3
"""Trigger check intervals: a zero interval must neither reach rand() nor be stored as the interval.

The Trigger constructor computes rand() % checkInterval, so a trigger built with interval 0 crashed the server
when the Onyxia ground test command created it. An interval below 1 counts as 1; interval 0 and 1 both check on
every pass (needCheck returns true below 2).

Run: python3 -m unittest forever/tools/test_trigger_interval_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
TRIGGER_H = ROOT / "ai/playerbot/strategy/Trigger.h"
SOURCE_DIRS = (ROOT / "ai", ROOT / "forever/src")

TOKEN = re.compile(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"', re.S)
CALL = re.compile(r"\b([A-Za-z_]\w*)\s*\(")
CHECK_INTERVAL_PARAM = re.compile(
    r"^(?:const\s+)?(?:int|uint32|int32|uint8|size_t|unsigned)\s+checkInterval\b")


def mask(source):
    """Blank out comments and string literals, keeping line and character positions."""
    return TOKEN.sub(lambda m: re.sub(r"[^\n]", " ", m.group(0)), source)


def call_args(text, open_paren):
    depth = 0
    for i in range(open_paren, len(text)):
        if text[i] == "(":
            depth += 1
        elif text[i] == ")":
            depth -= 1
            if depth == 0:
                return text[open_paren + 1:i]
    return None


def split_args(text):
    args, depth, start = [], 0, 0
    for i, ch in enumerate(text):
        if ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth -= 1
        elif ch == "," and depth == 0:
            args.append(text[start:i])
            start = i + 1
    args.append(text[start:])
    return args


def interval_constructor_indexes():
    """Constructor name -> argument indexes where a parameter is named checkInterval."""
    indexes = {}
    for base in SOURCE_DIRS:
        for path in sorted(base.rglob("*")):
            if path.suffix not in (".h", ".hpp", ".cpp", ".cc"):
                continue
            text = mask(path.read_text(encoding="utf-8", errors="replace"))
            for match in CALL.finditer(text):
                args_text = call_args(text, match.end() - 1)
                if args_text is None:
                    continue
                for index, arg in enumerate(split_args(args_text)):
                    if CHECK_INTERVAL_PARAM.match(arg.strip()):
                        indexes.setdefault(match.group(1), set()).add(index)
    return indexes


def zero_interval_calls():
    """(relative path, line, constructor) for calls passing literal 0 as checkInterval."""
    indexes = interval_constructor_indexes()
    hits = []
    for base in SOURCE_DIRS:
        for path in sorted(base.rglob("*")):
            if path.suffix not in (".h", ".hpp", ".cpp", ".cc"):
                continue
            original = path.read_text(encoding="utf-8", errors="replace")
            text = mask(original)
            for match in CALL.finditer(text):
                name = match.group(1)
                positions = indexes.get(name)
                if not positions:
                    continue
                args_text = call_args(text, match.end() - 1)
                if args_text is None:
                    continue
                args = split_args(args_text)
                for index in positions:
                    if index < len(args) and args[index].strip() == "0":
                        line = original.count("\n", 0, match.start()) + 1
                        hits.append((str(path.relative_to(ROOT)), line, name))
    return hits


class TriggerIntervalWiring(unittest.TestCase):
    def test_no_trigger_constructor_passes_zero_interval(self):
        hits = zero_interval_calls()
        self.assertEqual(hits, [], "trigger constructors must pass an interval of 1 or more: %r" % (hits,))

    def test_constructor_clamps_intervals_below_one(self):
        text = mask(TRIGGER_H.read_text(encoding="utf-8"))
        start = text.index("Trigger(PlayerbotAI* ai")
        constructor = text[start:text.index("virtual ~Trigger()", start)]
        guard = re.search(r"if\s*\(\s*checkInterval\s*<\s*1\s*\)\s*checkInterval\s*=\s*1\s*;", constructor)
        self.assertIsNotNone(guard, "Trigger's constructor must raise an interval below 1 to 1")
        self.assertLess(guard.start(), constructor.index("this->checkInterval = checkInterval;"))
        self.assertLess(guard.start(), constructor.index("rand() % checkInterval"))
        self.assertIn("if (checkInterval < 2) return true;", text,
                      "interval 0 and 1 must both check on every pass")


if __name__ == "__main__":
    unittest.main()
