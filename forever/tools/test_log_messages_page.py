#!/usr/bin/env python3
"""Keep the server log examples in sync with their C++ text."""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PAGE = ROOT / "docs/server/log-messages.md"
SOURCE_DIRS = ("forever/src", "runtime", "ai/playerbot")
PLACEHOLDER = re.compile(r"<[a-z][a-z0-9-]*>")
FORMAT_SLOT = re.compile(r"\{(?:\d+)?(?::[^{}]*)?\}|%[-+ #0]*\d*(?:\.\d+)?(?:hh|ll|[hljztL])?[diuoxXfFeEgGaAcsp]")
ADJACENT_SLOTS = re.compile(r"(?:<>)+")
QUOTED = r'"(?:\\.|[^"\\\n])*"'
CPP_TOKEN = re.compile(rf"//[^\n]*|/\*.*?\*/|'(?:\\.|[^'\\\n])'|{QUOTED}(?:\s*{QUOTED})*", re.S)
PERF = ROOT / "forever/src/host"


def strings(source):
    for match in CPP_TOKEN.finditer(source):
        token = match.group()
        if token.startswith('"'):
            yield "".join(part[1:-1] for part in re.findall(QUOTED, token)).replace(r'\"', '"')


def performance_parts(file, function):
    source = (PERF / file).read_text(encoding="utf-8")
    body = re.search(rf"\b{function}\([^;]*?\n\{{(.*?)\n\}}", source, re.S)
    return [part for part in strings(body[1]) if part.startswith("TortoiseBots: ") or part.endswith("=")]


class LogMessagesPage(unittest.TestCase):
    def test_documented_lines_match_the_sources(self):
        self.assertTrue(PAGE.is_file(), f"Missing {PAGE.relative_to(ROOT)}")
        cells = re.findall(r"^\| (?!Log line \||:--- \|)(.+?) \|", PAGE.read_text(encoding="utf-8"), re.M)
        examples = [example for cell in cells for example in cell.split("<br>")]
        self.assertGreaterEqual(len(examples), 40)
        formats = {
            ADJACENT_SLOTS.sub("<>", FORMAT_SLOT.sub("<>", literal)).replace("%%", "%")
            for directory in SOURCE_DIRS
            for file in (ROOT / directory).rglob("*")
            if file.suffix in {".cpp", ".h"}
            for literal in strings(file.read_text(encoding="utf-8"))
        }
        marks = performance_parts("TbPerfGuardPure.h", "Line")
        tags = re.findall(r'\bLine\("([A-Z]+)"', (PERF / "TbPerfGuard.cpp").read_text(encoding="utf-8"))
        assembled = {
            **{f"TortoiseBots: {tag} ms=": [marks[0] + tag + marks[1], *marks[2:]] for tag in tags},
            "TortoiseBots: BOTSLOW bot=": performance_parts("TbPerfGuardPure.h", "TeleportLine"),
            "TortoiseBots: BOTPASS ms=": performance_parts("TbPerfGuard.cpp", "PassScope::~PassScope"),
            "TortoiseBots: BOTPERF passUs=": performance_parts("TbBotPerfPure.h", "BotPerfLine"),
        }
        for cell in examples:
            with self.subTest(line=cell):
                example = re.fullmatch(r"(`+)(.+?)\1", cell)
                self.assertIsNotNone(example, "Each example must be a code span")
                fixed = PLACEHOLDER.split(example[2])
                if fixed[0] in assembled:
                    self.assertEqual(list(filter(None, fixed)), assembled[fixed[0]])
                else:
                    self.assertTrue("<>".join(fixed) in formats, "Log text or placeholders differ from the source")


if __name__ == "__main__":
    unittest.main()
