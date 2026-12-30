#!/usr/bin/env python3
"""List tests that name changed C++ declarations, settings or files."""

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from bisect import bisect_left
from collections import Counter, defaultdict
from pathlib import Path

from merge_symbol_check import DEFINE, NON_CODE, SUFFIXES, TOOL_ROOTS, declarations, patch_spans, run_git, tokenize

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from forever.tools import run_tools_tests


IDENTIFIER = re.compile(r"\b[^\W\d]\w*\b")
KEY_PART = r"[a-zA-Z_]\w*"
DOTTED = rf"{KEY_PART}(?:\.{KEY_PART})+"
SETTING = re.compile(rf"(?<![\w.])(?:AiPlayerbot|TortoiseBots)(?:\.{KEY_PART})+")
CONFIG_ROW = re.compile(rf"^\s*#?\s*({DOTTED})\s*=", re.MULTILINE)
CONFIG_READ = re.compile(rf'\bGet\w*Default\(\s*"({DOTTED})"')
COMMON_MATCH_LIMIT = 40
DIFF_OPTIONS = (
    "-c", "core.quotePath=true", "diff", "--no-color", "--no-ext-diff", "--no-textconv",
    "--no-relative", "--no-renames", "--src-prefix=a/", "--dst-prefix=b/", "--unified=0", "--inter-hunk-context=0",
)

# Keep the standalone commands in sync with tools/verify_all.sh.
CPP_DEFAULT = ("-Wall", "-Wextra", "-I.", "-Iforever/src")
CPP_SPECIAL = {
    "test_log_file_rotation": (("-Wall", "-Wextra", "-pedantic"), (), "scratch"),
    "test_run_trace_writer": (("-Wall", "-Wextra", "-pthread"), ("runtime/RunTraceWriter.cpp",), "scratch"),
    "test_combat_monitor_service": (
        ("-Wall", "-Wextra", "-DCOMBAT_MONITOR_TEST_CONFIG", "-I.", "-Itools/tsan_stubs"),
        ("runtime/CombatMonitorService.cpp",), "",
    ),
    "test_combat_monitor_service_race": (
        ("-O1", "-g", "-fsanitize=thread", "-DCOMBAT_MONITOR_TEST_CONFIG", "-I.", "-Itools/tsan_stubs", "-pthread"),
        ("runtime/CombatMonitorService.cpp",), "setarch",
    ),
    "test_decision_capture_codec": (("-O2", "-Wall", "-Wextra"), (), ""),
    "test_decision_capture_files": (
        ("-O2", "-Wall", "-Wextra", "-pthread"), ("runtime/RunTraceWriter.cpp", "runtime/DecisionCaptureFiles.cpp"), "",
    ),
}


def git(*args, allow_no_match=False):
    return run_git((), args, allow_no_match)


def base_revision(ref):
    branch = git("symbolic-ref", "-q", "HEAD", allow_no_match=True).decode().strip()
    tracking = git("for-each-ref", "--format=%(upstream)%09%(upstream:remoteref)", branch).decode() if branch else ""
    upstream, _, remote_branch = tracking.rstrip("\n").partition("\t")
    upstream_tip = git("rev-parse", "--verify", "-q", upstream + "^{commit}",
                       allow_no_match=True).decode().strip() if upstream else ""
    pushed_tip = upstream_tip if upstream.startswith("refs/remotes/") and remote_branch == branch else ""
    if ref is not None:
        base = git("rev-parse", "--verify", "--end-of-options", ref + "^{commit}").decode().strip()
        return base, base == pushed_tip

    head = git("rev-parse", "--verify", "HEAD").decode().strip()
    if upstream_tip and upstream_tip != head:
        base = git("merge-base", head, upstream_tip, allow_no_match=True).decode().strip()
        if base:
            return base, base == pushed_tip
    for candidate in ("refs/remotes/gitlab/dev", "refs/remotes/origin/dev"):
        revision = git("rev-parse", "--verify", "-q", candidate + "^{commit}", allow_no_match=True).decode().strip()
        if revision:
            base = git("merge-base", head, revision, allow_no_match=True).decode().strip()
            if base:
                return base, base == pushed_tip
    return head, head == pushed_tip


def git_paths(output):
    return {os.fsdecode(path) for path in output.split(b"\0") if path and not path.lower().endswith(b".gen.h")}


def changed_items(source, spans, path, names, keys):
    if not spans:
        return
    lines = source.split("\n")
    changed = {line for start, end in spans for line in range(start, end)}
    if path.lower().rsplit(".", 1)[-1] in SUFFIXES:
        offset = 0
        line = 1
        for match in NON_CODE.finditer(source):
            if match.lastgroup == "directive" and DEFINE.match(match[0]):
                line += source.count("\n", offset, match.start())
                offset = match.start()
                changed.difference_update(range(line, line + match[0].count("\n") + 1))
        if changed:
            tokens, token_lines, _ = tokenize(source)
            changed_lines = sorted(changed)
            for symbol in declarations(tokens):
                if symbol.span:
                    start, end = (token_lines[i] for i in symbol.span)
                    index = bisect_left(changed_lines, start)
                    if index < len(changed_lines) and changed_lines[index] <= end:
                        names[tokens[symbol.index]].add(path)
    text = "\n".join(lines[line - 1] for line in sorted(changed) if line <= len(lines))
    found = set(SETTING.findall(text)) | set(CONFIG_READ.findall(text))
    if path.endswith((".conf", ".conf.dist")):
        found.update(CONFIG_ROW.findall(text))
    for key in found:
        keys[key].add(path)


def worktree_file(path):
    file = Path(path)
    if file.is_file() and not file.is_symlink():
        return file.read_text(encoding="utf-8", errors="replace")
    return ""


def changes(base):
    paths = git_paths(git(*DIFF_OPTIONS, "--name-only", "-z", base, "--"))
    untracked = git_paths(git("ls-files", "--others", "--exclude-standard", "-z"))
    names, keys = defaultdict(set), defaultdict(set)
    hunks = patch_spans(git(*DIFF_OPTIONS, base, "--", ":(exclude,glob,icase)**/*.gen.h")) if paths else {}
    for path, (before, after) in hunks.items():
        if before:
            source = git("show", f"{base}:{path}").decode("utf-8", errors="replace")
            changed_items(source, before, path, names, keys)
        if after:
            changed_items(worktree_file(path), after, path, names, keys)
    for path in untracked:
        source = worktree_file(path)
        if "\0" not in source:
            changed_items(source, [(1, source.count("\n") + 2)], path, names, keys)
    return paths | untracked, names, keys


def mentions(pattern, source):
    return set(pattern.findall(source)) if pattern else set()


def words_pattern(words, boundary, prefix=""):
    if not words:
        return None
    alternatives = "|".join(map(re.escape, sorted(words)))
    return re.compile(rf"(?<!{boundary}){prefix}(?:{alternatives})(?!{boundary})")


def select_tests(paths, names, keys):
    by_filename = defaultdict(set)
    for path in paths:
        by_filename[Path(path).name].add(path)
    file_pattern = words_pattern(by_filename, r"[\w./-]", r"/?(?:[\w.-]+/)*")
    key_pattern = words_pattern(keys, r"[\w.]")
    matches = {}
    popularity = Counter()
    for directory in TOOL_ROOTS:
        for test in Path(directory).glob("test_*"):
            if test.suffix not in {".py", ".cpp"} or not test.is_file() or test.is_symlink():
                continue
            source = worktree_file(test)
            symbols = mentions(key_pattern, source)
            if names:
                symbols.update(set(IDENTIFIER.findall(source)) & names.keys())
            files = set()
            for reference in mentions(file_pattern, source):
                if reference.startswith("/"):
                    candidates = by_filename[Path(reference).name]
                    files.update(path for path in candidates if reference.endswith("/" + path))
                    continue
                while reference.startswith(("./", "../")):
                    reference = reference.split("/", 1)[1]
                files.update(path for path in by_filename[Path(reference).name]
                             if path == reference or path.endswith("/" + reference))
            matches[test.as_posix()] = symbols, files
            popularity.update(symbols)

    file_popularity = Counter(file for _, files in matches.values() for file in files)
    selected = []
    for path, (symbols, files) in matches.items():
        reasons = [(3, 0, f"reads {Path(file).name}") for file in files if file_popularity[file] <= COMMON_MATCH_LIMIT]
        for name in symbols:
            count = popularity[name]
            if count <= COMMON_MATCH_LIMIT:
                reasons.append((0 if name in keys else 1, count, f"names {name}"))
            else:
                for file in files.intersection(keys.get(name, ()) or names[name]):
                    reasons.append((2, count, f"names {name} and reads {Path(file).name}"))
        if reasons:
            selected.append((min(reasons), path))
    skipped_files = {path: count for path, count in file_popularity.items() if count > COMMON_MATCH_LIMIT}
    return [(path, reason) for (_, _, reason), path in sorted(selected)], skipped_files


def run_cpp(path, compiler, scratch):
    name = Path(path).stem
    special = CPP_SPECIAL.get(name) if path.startswith("tools/") else None
    flags, sources, mode = special or (CPP_DEFAULT, (), "")
    binary = str(Path(scratch) / name)
    build = [compiler, "-std=c++17", *flags, path, *sources, "-o", binary]
    if subprocess.run(build).returncode:
        return False
    command = [binary]
    if mode == "scratch":
        command.append(scratch)
    elif mode == "setarch":
        command = ["setarch", os.uname().machine, "-R", binary]
    elif path == "tools/test_dungeon_run_policy.cpp":
        command = [sys.executable, "tools/run_dungeon_run_policy.py", binary]
    return subprocess.run(command).returncode == 0


def run_tests(tests, scratch):
    compiler = shutil.which("g++")
    passed = failed = skipped = 0
    for path, reason in tests:
        if path.endswith(".cpp") and compiler is None:
            print(f"{path}: not run here ({reason}; g++ unavailable)")
            skipped += 1
            continue
        print(f"{path}: {reason}", flush=True)
        try:
            if path.endswith(".py"):
                result = run_tools_tests.run_one(run_tools_tests.TestFile(path))
                ok = result.ok
                if result.output:
                    print(result.output)
                if result.skip:
                    print(f"{path}: not run here ({reason}; {result.skip})")
                    skipped += 1
                    continue
            else:
                ok = run_cpp(path, compiler, scratch)
        except OSError as error:
            print(error, file=sys.stderr, flush=True)
            ok = False
        print(f"{'PASS' if ok else 'FAILED'} {path}")
        passed += ok
        failed += not ok
    return passed, failed, skipped


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base", metavar="REF", help="compare against REF instead of choosing a base automatically")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--list", action="store_true", help="list matching tests (default)")
    mode.add_argument("--run", action="store_true", help="run matching tests")
    args = parser.parse_args()

    try:
        root = os.fsdecode(git("rev-parse", "--show-toplevel").removesuffix(b"\n"))
        os.chdir(root)
        base, at_pushed_tip = base_revision(args.base)
        print(f"Base: {base}", flush=True)
        if at_pushed_tip:
            print("only unpushed commits are compared; use --base gitlab/dev for the whole branch")
        paths, names, keys = changes(base)
        if not paths:
            print(f"NOT COMPARED: no changes to compare against {base}. Use --base REF to choose a different base.")
            print("Tests not run")
            return 2
        tests, skipped_files = select_tests(paths, names, keys)
        if not tests and not skipped_files:
            print("No matching tests")
        if args.run and tests:
            run_tools_tests.ROOT = root
            with tempfile.TemporaryDirectory(prefix="tbf-tests-for-change-") as scratch:
                passed, failed, skipped = run_tests(tests, scratch)
        else:
            for path, reason in tests:
                print(f"{path}: {reason}")
            passed, failed, skipped = 0, 0, len(tests)
    except (OSError, ValueError) as error:
        print(f"NOT COMPARED: {error}", file=sys.stderr, flush=True)
        print("Tests not run")
        return 2
    print(f"{passed} passed, {failed} failed, {skipped} not run")
    for path, count in sorted(skipped_files.items()):
        print(f"Skipped file-only matches for {path} ({count} tests). Run bash tools/verify_all.sh.")
    return int(bool(failed))


if __name__ == "__main__":
    sys.exit(main())
