#!/usr/bin/env python3
"""Build the standalone dungeon policy test, splitting its C++ source on larger machines."""

import argparse
import fcntl
import json
import os
import re
import subprocess
import sys
import time
from bisect import bisect_right
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path
from tempfile import TemporaryDirectory


SOURCE = Path("tools/test_dungeon_run_policy.cpp")
FLAGS = ["-std=c++17", "-Wall", "-Wextra", "-I.", "-Iforever/src"]
GIB = 1024 ** 3
DEFAULT_COMPILE_JOBS = 2
MAX_COMPILE_JOBS = 8
COMPILE_JOBS_ENV = "TB_DUNGEON_RUN_MAX_COMPILE_JOBS"
DEFAULT_LOCK_WAIT_SECONDS = 45 * 60
LOCK_WAIT_ENV = "TB_DUNGEON_RUN_LOCK_WAIT_SECONDS"
IDENTIFIER = re.compile(r"[A-Za-z_]\w*")
LEXICAL = re.compile(
    r'(?P<raw>\b(?:u8|u|U|L)?R"(?P<delimiter>[^\s()\\"]{0,16})\((?s:.*?)\)(?P=delimiter)")'
    r'|(?P<comment>//(?:\\\n|[^\n])*|/\*(?s:.*?)\*/)'
    r"""|(?P<literal>"(?:\\[\s\S]|[^"\\\n])*"|'(?:\\[\s\S]|[^'\\\n])*')"""
    r"|(?P<number>\b[0-9][\w.]*(?:'[\w.]+)*)"
    r"""|(?P<bad>/\*|\b(?:u8|u|U|L)?R"|["'])"""
)
DIRECTIVE = re.compile(r"^[ \t]*#[ \t]*(\w+)(?:[^\n]*\\\n)*[^\n]*(?:\n|$)", re.MULTILINE)
BRACKET = re.compile(r"[(){}\[\]]")
PAREN = re.compile(r"[()]")
NONSPACE = re.compile(r"\S")
CLOSE_TO_OPEN = {")": "(", "}": "{", "]": "["}
IF = ("if", "ifdef", "ifndef")
TABLE = re.compile(r"\b(kCases|tbDungeonLocalCases)\s*\[\s*\]\s*=\s*\{")
ROW = re.compile(r"\s*(RUN_CASE|RUN_CALL|RUN_REPEAT)\s*\(")
FUNCTION = re.compile(r"\bvoid\s+([A-Za-z_]\w*)\s*(?=\()")
FUNCTION_END = re.compile(r"\s*(?:noexcept\s*)?([;{])")
MAIN = re.compile(r"(?m)^int\s+main\s*\([^)]*\)\s*\{")
RUN_LOOP = re.compile(r"\bfor\s*\(\s*auto const& test\s*:\s*kCases\s*\)\s*\{")
LIST_BLOCK = re.compile(r"\bif\s*\(\s*list\s*\)\s*\{")
TIMING = re.compile(r"(?m)^[ \t]*auto const start\s*=\s*times\b")


class SplitError(RuntimeError):
    pass


@dataclass(frozen=True)
class Case:
    name: str
    function: str
    start: int
    end: int


def blank(text):
    return re.sub(r"[^\n]", " ", text)


def stringify(text):
    # Preprocessor stringification folds whitespace between tokens but preserves it inside literals.
    segments = []
    end = 0
    for token in LEXICAL.finditer(text):
        segments.append((" ".join(text[end:token.start()].split()), text[end:token.start()]))
        original = token.group()
        segments.append(("", " ") if token.lastgroup == "comment" else (original, original))
        end = token.end()
    segments.append((" ".join(text[end:].split()), text[end:]))
    result = ""
    pending_space = False
    for spelling, original in segments:
        if spelling:
            if result and (pending_space or original[0].isspace()):
                result += " "
            result += spelling
        if original:
            pending_space = original[-1].isspace()
    return result


class SplitSource:
    def __init__(self, path, source):
        self.path = path
        self.source = source
        self.line_starts = [0, *(match.end() for match in re.finditer("\n", source))]
        self.code, self.directives = self.mask(source)
        self.pairs = self.match_brackets()
        self.table = self.find_table(self.code, "kCases")
        self.cases = self.read_cases(source, self.code, self.table)
        self.names = [case.name for case in self.cases]
        self.includes_end = self.find_includes()
        self.bodies, self.dependencies = self.find_tests()
        self.main, self.prepare, self.timing = self.find_main()

    def line(self, offset):
        return bisect_right(self.line_starts, offset)

    def location(self, offset):
        return f"#line {self.line(offset)} {json.dumps(str(self.path), ensure_ascii=False)}\n"

    def fail(self, offset, reason):
        raise SplitError(f"{self.path}:{self.line(offset)}: {reason}")

    def mask(self, source):
        def replace(match):
            if match.lastgroup == "bad":
                self.fail(match.start(), "unterminated or unsupported C++ literal or comment")
            return match.group() if match.lastgroup == "number" else blank(match.group())

        code = LEXICAL.sub(replace, source)
        directives = list(DIRECTIVE.finditer(code))
        return DIRECTIVE.sub(lambda match: blank(match.group()), code), directives

    def find_includes(self):
        end = pos = depth = 0
        for directive in self.directives:
            kind = directive[1]
            if self.code[pos:directive.start()].strip():
                break
            if kind in IF:
                depth += 1
            elif kind == "endif":
                depth -= 1
            elif kind not in ("include", "elif", "else"):
                break
            pos = directive.end()
            if not depth:
                end = pos
        for directive in self.directives:
            if directive[1] == "include" and directive.start() >= end:
                self.fail(directive.start(), "expected all includes in the opening include block")
        return end

    def match_brackets(self):
        stack = []
        branches = []
        pairs = {}

        def scan(start, end):
            for bracket in BRACKET.finditer(self.code, start, end):
                char = bracket[0]
                if char not in CLOSE_TO_OPEN:
                    stack.append((char, bracket.start()))
                else:
                    if not stack or stack[-1][0] != CLOSE_TO_OPEN[char]:
                        self.fail(bracket.start(), f"unmatched {char}")
                    _, opening = stack.pop()
                    pairs[opening] = bracket.start()

        end = 0
        for directive in self.directives:
            scan(end, directive.start())
            kind = directive[1]
            if kind in IF:
                branches.append((stack.copy(), directive.start()))
            elif kind in ("elif", "else", "endif"):
                if not branches or stack != branches[-1][0]:
                    self.fail(directive.start(), f"unbalanced brackets at #{kind}")
                if kind == "endif":
                    branches.pop()
            end = directive.end()
        scan(end, len(self.code))
        if branches:
            self.fail(branches[-1][1], "unterminated #if block")
        if stack:
            self.fail(stack[-1][1], f"unmatched {stack[-1][0]}")
        return pairs

    def find_table(self, code, name):
        matches = [match for match in TABLE.finditer(code) if match[1] == name]
        if len(matches) != 1:
            self.fail(matches[-1].start() if matches else 0, f"expected one {name} table")
        return matches[0]

    def read_cases(self, source, code, table):
        cases = []
        seen = set()
        pos = table.end()
        while (token := NONSPACE.search(code, pos)) and token[0] != "}":
            row = ROW.match(code, token.start())
            if not row:
                self.fail(token.start(), "unsupported row in kCases")
            arg = row.end()
            depth = 1
            for paren in PAREN.finditer(code, arg):
                depth += 1 if paren[0] == "(" else -1
                if depth == 0:
                    close = paren.start()
                    break
            else:
                self.fail(row.start(1), "unclosed row in kCases")
            spelling = code[arg:close].strip()
            target = IDENTIFIER.match(spelling)
            rest = spelling[target.end():].strip() if target else ""
            call = row[1] == "RUN_CALL"
            if not target or (call and not (rest.startswith("(") and rest.endswith(")"))) or (not call and rest):
                self.fail(row.start(1), "expected a named test in kCases")
            name = stringify(source[arg:close]) + (" (repeat)" if row[1] == "RUN_REPEAT" else "")
            if "\n" in name or name in seen:
                self.fail(row.start(1), f"multiline or duplicate case name {name!r}")
            seen.add(name)
            cases.append(Case(name, target[0], row.start(1), close + 1))
            pos = close + 1
        if token is None:
            self.fail(table.start(), "cannot find the end of kCases")
        return cases

    def find_tests(self):
        end = self.table.start()
        targets = {case.function for case in self.cases}
        if not targets:
            self.fail(end, "kCases is empty")
        for directive in self.directives:
            if end <= directive.start() <= self.pairs[self.table.end() - 1]:
                self.fail(directive.start(), "preprocessor directive inside kCases")
        bodies = defaultdict(list)
        signatures = set()
        for match in FUNCTION.finditer(self.code, 0, end):
            name = match[1]
            if name not in targets:
                continue
            signatures.add(match.start(1))
            terminator = FUNCTION_END.match(self.code, self.pairs[match.end()] + 1)
            if not terminator:
                self.fail(match.start(), f"unsupported signature for {name}")
            if terminator[1] == "{":
                opening = terminator.start(1)
                bodies[name].append((opening, self.pairs[opening] + 1))
        for case in self.cases:
            if case.function not in bodies:
                self.fail(case.start, f"no definition found for {case.function}")

        spans = sorted((start, stop, name) for name, ranges in bodies.items() for start, stop in ranges)
        dependencies = defaultdict(set)
        current = 0
        for token in IDENTIFIER.finditer(self.code, 0, end):
            if token[0] not in targets or token.start() in signatures:
                continue
            while current < len(spans) and token.start() >= spans[current][1]:
                current += 1
            if current == len(spans) or token.start() < spans[current][0]:
                self.fail(token.start(), f"reference to {token[0]} outside a registered test")
            dependencies[spans[current][2]].add(token[0])
        return bodies, dependencies

    def find_main(self):
        main = MAIN.search(self.code, self.table.end())
        if not main:
            self.fail(self.table.start(), "cannot find the test main")
        end = self.pairs[main.end() - 1] + 1
        loop = RUN_LOOP.search(self.code, main.end(), end)
        loop_end = self.pairs[loop.end() - 1] if loop else end
        listing = LIST_BLOCK.search(self.code, loop.end(), loop_end) if loop else None
        prepare = self.pairs[listing.end() - 1] + 1 if listing else end
        timing = TIMING.search(self.code, prepare, loop_end)
        if not timing:
            self.fail(main.start(), "cannot find the case setup and timing in main")
        return (main.start(), end), prepare, timing.start()

    def assign_parts(self, count):
        parents = {name: name for name in self.bodies}

        def root(name):
            while parents[name] != name:
                name = parents[name]
            return name

        for name, references in self.dependencies.items():
            for other in references:
                parents[root(other)] = root(name)
        groups = defaultdict(list)
        for name in parents:
            groups[root(name)].append(name)
        weights = {name: sum(end - start for start, end in ranges) for name, ranges in self.bodies.items()}
        ordered = sorted(groups.values(), key=lambda group: -sum(weights[name] for name in group))
        loads = [0] * min(count, len(ordered))
        owners = {}
        for group in ordered:
            part = loads.index(min(loads))
            for name in group:
                owners[name] = part
                loads[part] += weights[name]
        return owners, len(loads)

    def generate(self, count):
        owners, count = self.assign_parts(count)
        case_groups = [[] for _ in range(count)]
        for case in self.cases:
            case_groups[owners[case.function]].append(case)
        indices = {case.name: (part, index) for part, cases in enumerate(case_groups) for index, case in enumerate(cases)}

        parts = []
        for part, cases in enumerate(case_groups):
            edits = [(self.table.start(1), self.table.end(1), "tbDungeonLocalCases")]
            for name, ranges in self.bodies.items():
                if owners[name] != part:
                    edits.extend((start, end, ";") for start, end in ranges)
            edits.extend((case.start, case.end, "") for case in self.cases if owners[case.function] != part)
            binding = self.bind_cases(part, len(cases))
            if part == 0:
                binding += self.driver(count, indices)
            edits.append((*self.main, "\n}\n" + binding + "\nnamespace {\n"))

            # Shared helper definitions need internal linkage when they are compiled in each part.
            output = ['#include "includes.h"\n', '#pragma GCC diagnostic ignored "-Wunused-function"\n', "namespace {\n"]
            output.append(self.location(self.includes_end))
            pos = self.includes_end
            for start, end, replacement in sorted(edits):
                if start < pos:
                    self.fail(start, "overlapping source edits")
                output.extend((self.source[pos:start], replacement))
                if start == self.main[0]:
                    output.extend(("\n", self.location(end)))
                else:
                    output.append("\n" * (self.line(end) - self.line(start)))
                pos = end
            output.extend((self.source[pos:], "\n}\n"))
            parts.append("".join(output))
        self.verify_parts(parts)
        return parts

    def bind_cases(self, part, count):
        return (
            '\n#line 1 "generated dungeon policy bindings"\n'
            "struct TbDungeonBuildCase { const char* name; void (*run)(); void (*prepare)(); };\n"
            f"static_assert(sizeof(tbDungeonLocalCases) / sizeof(*tbDungeonLocalCases) == {count});\n"
            "static void TbDungeonPrepare() {\n"
            + self.location(self.prepare) + self.source[self.prepare:self.timing]
            + '\n#line 1 "generated dungeon policy bindings"\n'
            "}\n"
            f"TbDungeonBuildCase TbDungeonPart{part}(std::size_t index) {{\n"
            "    auto const& test = tbDungeonLocalCases[index];\n"
            "    return {test.name, test.run, TbDungeonPrepare};\n"
            "}\n"
        )

    def driver(self, count, indices):
        declarations = "".join(f"TbDungeonBuildCase TbDungeonPart{part}(std::size_t);\n" for part in range(1, count))
        cases = "".join(f"    TbDungeonPart{part}({index}),\n" for part, index in (indices[name] for name in self.names))
        start, end = self.main
        return (
            declarations + "static const TbDungeonBuildCase kCases[] = {\n" + cases + "};\n"
            + self.location(start) + self.source[start:self.prepare]
            + "\n        test.prepare();\n" + self.location(self.timing) + self.source[self.timing:end]
        )

    def verify_parts(self, parts):
        actual = Counter()
        for part in parts:
            code, _ = self.mask(part)
            table = self.find_table(code, "tbDungeonLocalCases")
            actual.update(case.name for case in self.read_cases(part, code, table))
        for case in self.cases:
            if actual.pop(case.name, 0) != 1:
                self.fail(case.start, f"expected {case.name!r} exactly once across generated parts")
        if actual:
            self.fail(self.table.start(), f"unexpected generated cases: {', '.join(actual)}")

    def build(self, binary, count):
        parts = self.generate(count)
        print(f"Building dungeon policy test in {len(parts)} parts.", flush=True)
        flags = [*FLAGS, "-iquote", str(self.path.resolve().parent)]
        with TemporaryDirectory(prefix="dungeon-policy-", dir=binary.parent) as directory:
            scratch = Path(directory)
            header = scratch / "includes.h"
            header.write_text(self.location(0) + self.source[:self.includes_end])
            compile_cpp([*flags, "-x", "c++-header", header, "-o", header.with_suffix(".h.gch")])
            objects = []
            commands = []
            for index, part in enumerate(parts):
                source = scratch / f"part-{index + 1}.cpp"
                source.write_text(part)
                obj = source.with_suffix(".o")
                objects.append(obj)
                commands.append([*flags, "-Werror=invalid-pch", "-c", source, "-o", obj])
            with ThreadPoolExecutor(max_workers=len(parts)) as executor:
                list(executor.map(compile_cpp, commands))
            compile_cpp([*objects, "-o", binary])
        write_manifest(binary, self.names)


def write_manifest(binary, names):
    binary.with_suffix(".cases.json").write_text(json.dumps(names) + "\n")


def compile_cpp(arguments):
    command = ["g++", *arguments]
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode:
        status = result.returncode if result.returncode > 0 else 128 - result.returncode
        raise SplitError(f"g++ failed for {arguments[-1]} (exit {status})\n{result.stderr}{result.stdout}")
    if result.stderr:
        print(result.stderr, end="", file=sys.stderr)


def available_memory():
    try:
        meminfo = Path("/proc/meminfo").read_text()
        available = int(re.search(r"^MemAvailable:\s+(\d+)", meminfo, re.MULTILINE)[1]) * 1024
    except (OSError, TypeError):
        return 0
    try:
        membership = Path("/proc/self/cgroup").read_text()
        group = re.search(r"^0::/(.*)$", membership, re.MULTILINE)
    except OSError:
        return available
    if group:
        root = Path("/sys/fs/cgroup")
        leaf = (root / group[1]).resolve()
        if not leaf.is_relative_to(root):
            leaf = root
        for path in (leaf, *leaf.parents):
            if not path.is_relative_to(root):
                break
            try:
                limit = (path / "memory.max").read_text().strip()
                if limit != "max":
                    available = min(available, int(limit) - int((path / "memory.current").read_text()))
            except FileNotFoundError:
                continue
    return available


def choose_parts(cores, available, max_jobs=DEFAULT_COMPILE_JOBS):
    return max(1, min(max_jobs, cores, available // (3 * GIB)))


def acquire_build_lock(lock, wait_seconds):
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        return
    except BlockingIOError:
        started = time.monotonic()
        print("Another build holds the dungeon policy build lock. Waiting for it to finish.", file=sys.stderr, flush=True)

    next_report = 60
    elapsed = time.monotonic() - started
    while elapsed < wait_seconds:
        if elapsed >= next_report:
            print(f"Waited {int(elapsed)} seconds for the dungeon policy build lock.", file=sys.stderr, flush=True)
            next_report = (int(elapsed) // 60 + 1) * 60
        time.sleep(1 if elapsed + 1 < wait_seconds else wait_seconds - elapsed)
        elapsed = time.monotonic() - started
        if elapsed >= wait_seconds:
            break
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            return
        except BlockingIOError:
            pass
        elapsed = time.monotonic() - started
    print(f"Timed out after {wait_seconds} seconds waiting for the dungeon policy build lock.", file=sys.stderr, flush=True)
    raise SystemExit(1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--jobs", type=int, help="maximum number of compile jobs")
    args = parser.parse_args()
    if args.jobs is not None and args.jobs < 1:
        parser.error("--jobs must be positive")
    try:
        max_jobs = int(os.environ.get(COMPILE_JOBS_ENV, DEFAULT_COMPILE_JOBS))
    except ValueError:
        max_jobs = 0
    if not 1 <= max_jobs <= MAX_COMPILE_JOBS:
        parser.error(f"{COMPILE_JOBS_ENV} must be an integer from 1 to {MAX_COMPILE_JOBS}")
    try:
        wait_seconds = int(os.environ.get(LOCK_WAIT_ENV, DEFAULT_LOCK_WAIT_SECONDS))
    except ValueError:
        wait_seconds = 0
    if wait_seconds < 1:
        parser.error(f"{LOCK_WAIT_ENV} must be a positive integer")
    cores = len(os.sched_getaffinity(0)) if hasattr(os, "sched_getaffinity") else (os.cpu_count() or 1)
    lock_path = Path(f"/tmp/tortoisebots-dungeon-policy-{os.getuid()}.lock")
    try:
        # Gates under the same user share the memory budget even across worktrees.
        with open(lock_path, "a", opener=lambda path, flags: os.open(path, flags | os.O_NOFOLLOW, 0o600)) as lock:
            acquire_build_lock(lock, wait_seconds)
            parts = 1 if os.environ.get("TB_DUNGEON_RUN_ONE_PIECE") == "1" else choose_parts(
                min(cores, args.jobs or cores), available_memory(), max_jobs
            )
            if parts == 1:
                print("Building dungeon policy test in one piece.", flush=True)
                compile_cpp([*FLAGS, SOURCE, "-o", args.binary])
                write_manifest(args.binary, None)
            else:
                SplitSource(SOURCE, SOURCE.read_text()).build(args.binary, parts)
    except (OSError, SplitError) as error:
        raise SystemExit(str(error)) from None


if __name__ == "__main__":
    main()
