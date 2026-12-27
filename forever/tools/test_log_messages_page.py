#!/usr/bin/env python3
"""Keep the server log examples and levels in sync with their C++ sources."""
from collections import defaultdict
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
CPP_STRING = rf"{QUOTED}(?:\s*{QUOTED})*"
LEVELS = {"TC_LOG_INFO": "info", "TC_LOG_WARN": "warning", "TC_LOG_ERROR": "error",
          "outString": "info", "outError": "error", "outErrorDb": "error"}
LOG_CALL = (rf"\b(?:(?P<macro>TC_LOG_INFO|TC_LOG_WARN|TC_LOG_ERROR)\s*\(\s*{CPP_STRING}\s*,"
            rf"|sLog\.(?P<method>outString|outError(?:Db)?)\s*\()\s*(?P<format>{CPP_STRING})")
CPP_TOKEN = re.compile(rf"//[^\n]*|/\*.*?\*/|'(?:\\.|[^'\\\n])'|{LOG_CALL}|{CPP_STRING}", re.S)
FORWARDED_STRING = re.compile(rf"\s*,\s*({CPP_STRING})\s*\)")
PERF = ROOT / "forever/src/host"


def string_text(token):
    return "".join(part[1:-1] for part in re.findall(QUOTED, token)).replace(r'\"', '"')


def strings(source):
    for match in CPP_TOKEN.finditer(source):
        token = match.group()
        if token.startswith('"'):
            yield string_text(token)


def log_calls(source):
    for match in CPP_TOKEN.finditer(source):
        writer = match["macro"] or match["method"]
        if writer:
            fmt = string_text(match["format"])
            if fmt == "%s" and (forwarded := FORWARDED_STRING.match(source, match.end())):
                fmt = string_text(forwarded[1])
            yield LEVELS[writer], fmt, match.end()


def forwarding_levels(source, argument):
    forwarded = re.compile(rf"\s*,\s*{argument}")
    return {level for level, fmt, end in log_calls(source) if fmt == "{}" and forwarded.match(source, end)}


def performance_source(file, function):
    source = (PERF / file).read_text(encoding="utf-8")
    return re.search(rf"\b{function}\([^;]*?\n\{{(.*?)\n\}}", source, re.S)[1]


def performance_parts(file, function):
    return [part for part in strings(performance_source(file, function))
            if part.startswith("TortoiseBots: ") or part.endswith("=")]


class LogMessagesPage(unittest.TestCase):
    def test_documented_lines_match_the_sources(self):
        self.assertTrue(PAGE.is_file(), f"Missing {PAGE.relative_to(ROOT)}")
        page = PAGE.read_text(encoding="utf-8")
        self.assertIn("did not rejoin its run party at login (<reason>): the entry is dropped`", page)
        self.assertEqual(set(re.findall(r"^\| Log line .*", page, re.M)),
                         {"| Log line | Level | What it means | What to do |"})
        cells = re.findall(r"^\| (?!Log line \||:--- \|)(.+?) \| (.*?) \|", page, re.M)
        examples = [(example, level) for cell, level in cells for example in cell.split("<br>")]
        self.assertGreaterEqual(len(examples), 40)
        formats = defaultdict(set)
        for directory in SOURCE_DIRS:
            for file in (ROOT / directory).rglob("*"):
                if file.suffix in {".cpp", ".h"}:
                    for level, literal, _ in log_calls(file.read_text(encoding="utf-8")):
                        fmt = ADJACENT_SLOTS.sub("<>", FORMAT_SLOT.sub("<>", literal)).replace("%%", "%")
                        formats[fmt].add(level)
        marks = performance_parts("TbPerfGuardPure.h", "Line")
        guard = (PERF / "TbPerfGuard.cpp").read_text(encoding="utf-8")
        scripts = (ROOT / "forever/src/TbScripts.cpp").read_text(encoding="utf-8")
        tags = re.findall(r'\bLine\("([A-Z]+)"', guard)
        assembled = {
            **{f"TortoiseBots: {tag} ms=": ([marks[0] + tag + marks[1], *marks[2:]],
                                           forwarding_levels(guard, rf'Line\("{tag}"')) for tag in tags},
            "TortoiseBots: BOTSLOW bot=": (performance_parts("TbPerfGuardPure.h", "TeleportLine"),
                                          forwarding_levels(guard, r"TeleportLine\(")),
            "TortoiseBots: BOTPASS ms=": (performance_parts("TbPerfGuard.cpp", "PassScope::~PassScope"),
                                         forwarding_levels(performance_source("TbPerfGuard.cpp", "PassScope::~PassScope"),
                                                           r"line\b")),
            "TortoiseBots: BOTPERF passUs=": (performance_parts("TbBotPerfPure.h", "BotPerfLine"),
                                            forwarding_levels(scripts, r"TortoiseBots::perf::BotPerfLine\(")),
        }
        for cell, level in examples:
            with self.subTest(line=cell):
                example = re.fullmatch(r"(`+)(.+?)\1", cell)
                self.assertIsNotNone(example, "Each example must be a code span")
                fixed = PLACEHOLDER.split(example[2])
                if fixed[0] in assembled:
                    parts, source_levels = assembled[fixed[0]]
                    self.assertEqual(list(filter(None, fixed)), parts)
                else:
                    fmt = "<>".join(fixed)
                    self.assertIn(fmt, formats, "Log text or placeholders differ from the source")
                    source_levels = formats[fmt]
                self.assertIn(level, source_levels, "Log level differs from the source")


if __name__ == "__main__":
    unittest.main()
