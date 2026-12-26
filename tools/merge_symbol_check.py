#!/usr/bin/env python3
"""Find added C++ uses of names removed on the other side of a merge.

This text check reads #define names and common C++ definitions. It reads uses
in the source roots and in top-level C++ files in tools/ and forever/tools/.
It skips preprocessor uses and removals of functions that were only declared
or still have a definition. It cannot expand macros, resolve overloads or
template instantiations, or tell which scope a use refers to.
"""

import argparse
import ast
import json
import os
import re
import subprocess
import sys
import time
from collections import defaultdict
from dataclasses import dataclass
from functools import lru_cache

ROOTS = ("runtime", "ai", "forever/src")
TOOL_ROOTS = ("tools", "forever/tools")
SUFFIXES = ("h", "hh", "hpp", "hxx", "c", "cc", "cpp", "cxx", "inl", "ipp", "tpp")
VENDOR_DIRS = ("third_party", "third-party", "thirdparty", "3rd_party", "3rd-party", "3rdparty",
               "vendor", "vendors", "vendored", "external", "extern", "deps")
PATHS = [f":(glob,icase){root}/**/*.{suffix}" for root in ROOTS for suffix in SUFFIXES]
PATHS += [f":(glob,icase){root}/*.{suffix}" for root in TOOL_ROOTS for suffix in ("cpp", "h")]
PATHS += [":(exclude,glob,icase)**/*.gen.h"]
PATHS += [f":(exclude,glob,icase)**/{directory}/**" for directory in VENDOR_DIRS]

HUNK = re.compile(rb"^@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@")
NON_CODE = re.compile(
    r"""(?P<directive>^[ \t]*\#(?:\\\r?\n|[^\n])*)
      | (?P<skip>//(?:\\\r?\n|[^\n])*|/\*.*?\*/)
      | (?P<literal>(?:u8|[uUL])?R"(?P<delim>[^()\s\\]{0,16})\(.*?\)(?P=delim)"
        | (?:u8|[uUL])?"(?:\\(?:\r?\n|.)|[^"\\\n])*"
        | (?:u8|[uUL])?'(?:\\(?:\r?\n|.)|[^'\\\n])*')
      | \b\d[\w.]*'(?:\w|\.(?=\w)|'(?=\w))+""",
    re.MULTILINE | re.DOTALL | re.VERBOSE,
)
DIRECTIVE_SPACE = r"(?:[ \t]|\\\r?\n|/\*.*?\*/)"
DEFINE = re.compile(rf"[ \t]*#{DIRECTIVE_SPACE}*define{DIRECTIVE_SPACE}+([^\W\d]\w*)", re.DOTALL)
TOKEN = re.compile(r'""|(?:\d|\.\d)(?:[\w.]|\x27(?=\w)|(?<=[eEpP])[+-])*|[^\W\d]\w*|::|->|&&|\.\.\.|\S')
TYPE_WORDS = {"class", "struct", "union", "enum"}
NOT_FUNCTIONS = {"alignas", "decltype", "noexcept", "sizeof", "static_assert", "typeid", "requires"}
BLOCKS = {"if", "else", "for", "while", "switch", "do", "try", "catch"}
CLOSES = {")": "(", "]": "[", "}": "{"}
GIT_ENV = {**os.environ, "GIT_NO_LAZY_FETCH": "1", "GIT_OPTIONAL_LOCKS": "0"}


def run_git(options, args, allow_no_match=False):
    result = subprocess.run(
        ["git", "--no-pager", *options, *args], capture_output=True, env=GIT_ENV,
    )
    if result.returncode and not (allow_no_match and result.returncode == 1):
        raise ValueError(result.stderr.decode(errors="replace").strip() or f"git {args[0]} failed")
    return result.stdout


@lru_cache(maxsize=1)
def git_directory():
    return os.fsdecode(run_git((), ("rev-parse", "--absolute-git-dir")).removesuffix(b"\n"))


def git(*args, allow_no_match=False):
    return run_git(("--bare", f"--git-dir={git_directory()}"), args, allow_no_match)


def patch_path(label):
    label = label.rstrip(b"\t")
    if label == b"/dev/null":
        return None
    if label.startswith(b'"'):
        label = ast.literal_eval("b" + label.decode("ascii"))
    return os.fsdecode(label[2:])


def changed_lines(base, side):
    patch = git(
        "-c", "core.quotePath=true", "diff", "--no-color", "--no-ext-diff", "--no-textconv", "--no-relative",
        "--no-renames", "--src-prefix=a/", "--dst-prefix=b/", "--unified=0", "--inter-hunk-context=0",
        base, side, "--", *PATHS,
    )
    return {path: new for path, (_, new) in patch_spans(patch).items()}


def patch_spans(patch):
    files = {}
    in_header = False
    for line in patch.split(b"\n"):
        if line.startswith(b"diff --git "):
            in_header = True
        elif in_header and line.startswith(b"--- "):
            old = patch_path(line[4:])
        elif in_header and line.startswith(b"+++ "):
            removed, added = files.setdefault(patch_path(line[4:]) or old, ([], []))
            in_header = False
        elif match := HUNK.match(line):
            for spans, start, count in ((removed, match[1], match[2]), (added, match[3], match[4])):
                start, count = int(start), int(count or 1)
                if count:
                    spans.append((start, start + count))
    return files


@lru_cache(maxsize=3)
def blobs(revision, include_tools=False):
    files = {}
    roots = ROOTS + TOOL_ROOTS if include_tools else ROOTS
    for entry in git("ls-tree", "-rlz", revision, "--", *roots).split(b"\0"):
        if entry:
            info, path = entry.split(b"\t", 1)
            mode, _, oid, size = info.split()
            path = os.fsdecode(path)
            lowered = path.lower()
            parent, _, name = lowered.rpartition("/")
            suffix = name.rsplit(".", 1)[-1]
            in_source = lowered.startswith(tuple(root + "/" for root in ROOTS)) and suffix in SUFFIXES
            in_tools = parent in TOOL_ROOTS and suffix in ("h", "cpp")
            if (mode.startswith(b"100") and (in_source or in_tools) and not name.endswith(".gen.h")
                    and not any(folder in VENDOR_DIRS for folder in parent.split("/"))):
                files[path] = (oid.decode("ascii"), int(size))
    return files


def read_files(revision, paths, include_tools=False):
    tree = blobs(revision, include_tools)
    files = [(path, *tree[path]) for path in sorted(paths) if path in tree]
    # Git prints raw blobs in order. Their sizes let us read a batch without starting Git for each file.
    for offset in range(0, len(files), 256):
        batch = files[offset:offset + 256]
        contents = git("show", *(oid for _, oid, _ in batch))
        position = 0
        for path, _, size in batch:
            yield path, contents[position:position + size].decode("utf-8", errors="replace")
            position += size


def mask(match):
    if match.lastgroup is None:
        return match[0]
    newlines = match[0].count("\n")
    if match.lastgroup == "directive" and (define := DEFINE.match(match[0])):
        name_line = match[0].count("\n", 0, define.start(1))
        return "\n" * name_line + f"#define {define[1]}" + "\n" * (newlines - name_line)
    placeholder = ' "" ' if match.lastgroup == "literal" else " "
    return placeholder + "\n" * newlines


def tokenize(source):
    tokens = []
    lines = []
    defines = []
    for number, line in enumerate(NON_CODE.sub(mask, source).split("\n"), 1):
        if line.startswith("#define "):
            defines.append((line.split()[1], number))
            continue
        words = TOKEN.findall(line)
        tokens.extend(words)
        lines.extend([number] * len(words))
    return tokens, lines, defines


@dataclass(frozen=True)
class Symbol:
    index: int
    defined: bool = True
    parameters: tuple = ()
    span: tuple = ()


@dataclass(frozen=True)
class Site:
    path: str
    line: int
    defined: bool = True
    parameters: tuple = ()


class Declarations:
    def __init__(self, tokens):
        self.tokens = tokens
        self.groups = {}
        stack = []
        for index, token in enumerate(tokens):
            if token in ("(", "[", "{"):
                stack.append(index)
            elif token in CLOSES and stack and tokens[stack[-1]] == CLOSES[token]:
                self.groups[stack.pop()] = index

    def angle_end(self, start, end):
        depth = 1
        for index in self.top(start + 1, end):
            if self.tokens[index] == "<":
                depth += 1
            elif self.tokens[index] == ">":
                depth -= 1
                if depth == 0:
                    return index
        return start

    def top(self, start, end, angles=False):
        index = start
        while index < end:
            yield index
            close = self.groups.get(index, index)
            if angles and self.tokens[index] == "<" and index > start and self.tokens[index - 1].isidentifier():
                close = self.angle_end(index, end)
            index = close + 1

    def parts(self, start, end):
        part = []
        for index in self.top(start, end, angles=True):
            if self.tokens[index] == ",":
                yield part
                part = []
            else:
                part.append(index)
        if part:
            yield part

    def arity(self, start, end):
        if start == end or self.tokens[start:end] == ["void"]:
            return 0, 0
        params = [[self.tokens[i] for i in part] for part in self.parts(start, end)]
        required = sum("=" not in part and "..." not in part for part in params)
        return len(params), required

    def function(self, head, owner):
        tokens = self.tokens
        for index in head:
            if tokens[index] == "=":
                break
            if tokens[index] != "(" or index not in self.groups or index == head[0]:
                continue
            name = tokens[index - 1]
            if not name.isidentifier() or name in NOT_FUNCTIONS:
                continue
            prefix = tokens[head[0]:index - 1]
            constructor = name == owner or prefix[-2:] == [name, "::"]
            if prefix or constructor:
                first_arg = tokens[index + 1]
                if first_arg == '""' or first_arg[0].isdigit():
                    return None
                return index - 1, index
        return None

    def variables(self, start, end, local=False, declarators_only=False, type_start=None):
        tokens = self.tokens
        head = list(self.top(start, end, angles=True))
        words = [tokens[i] for i in head]
        if not words:
            return
        if words[0] == "using":
            if len(head) >= 3 and words[2] == "=":
                yield Symbol(head[1], span=(start, end))
            return
        if local and not {"typedef", "const", "constexpr"}.intersection(words):
            return
        if words[0] == "namespace":
            return
        if words[0] in TYPE_WORDS:
            name_pos = 2 if words[:2] in (["enum", "class"], ["enum", "struct"]) else 1
            if len(words) > name_pos and (len(words) == name_pos + 1 or words[name_pos + 1] == ":"):
                yield Symbol(head[name_pos], defined=False, span=(start, end))
                return
        defined = "extern" not in words or "=" in words or "{" in words
        is_constant_or_type = {"const", "constexpr", "typedef"}.intersection(words)
        if not defined and not is_constant_or_type:
            return
        for position, part in enumerate(self.parts(start, end)):
            names = []
            for index in part:
                if tokens[index] in ("=", "{", ":"):
                    break
                if tokens[index].isidentifier():
                    names.append(index)
            if len(names) >= (1 if position or declarators_only else 2):
                span = (start, end) if is_constant_or_type else ()
                if type_start is not None:
                    span = (type_start, end)
                yield Symbol(names[-1], defined=defined, span=span)

    def type_body(self, head, start, end):
        words = [self.tokens[i] for i in head]
        offset = int(words[:1] == ["typedef"])
        if words[:2] == ["template", "<"]:
            offset = 2
        if offset == len(words) or words[offset] not in TYPE_WORDS:
            return None
        kind = words[offset]
        name_index = offset + 1
        if kind == "enum" and words[name_index:name_index + 1] in (["class"], ["struct"]):
            name_index += 1
        if words[name_index:name_index + 1] == ["["]:
            name_index += 1
        name = None
        if name_index < len(words):
            if words[name_index].isidentifier():
                name = head[name_index]
                name_index += 1
            if name_index < len(words) and words[name_index] not in {":", "final", "<"}:
                return None
        return self.type_members(kind, name, start, end, head[0])

    def type_members(self, kind, name, start, end, declaration_start):
        if name is not None:
            yield Symbol(name, span=(declaration_start, end))
        if kind == "enum":
            for part in self.parts(start, end):
                if self.tokens[part[0]].isidentifier():
                    last = part[-1]
                    yield Symbol(part[0], span=(part[0], self.groups.get(last, last)))
        else:
            yield from self.scope(start, end, self.tokens[name] if name is not None else None, field=True)

    def scope(self, start, end, owner=None, field=False, local=False):
        tokens = self.tokens
        index = start
        while index < end:
            token = tokens[index]
            if index == start and token in ("public", "protected", "private") and tokens[index + 1:index + 2] == [":"]:
                start = index = index + 2
                continue
            if token in (";", "{"):
                head = list(self.top(start, index, angles=True))
                words = [tokens[i] for i in head]
                close = self.groups.get(index, index)
                function = None if local else self.function(head, owner)
                type_body = self.type_body(head, index + 1, close) if token == "{" else None
                if function:
                    name, paren = function
                    tail = tokens[self.groups[paren] + 1:index]
                    # A constructor can open a member initializer before it opens its body.
                    if token == "{" and tail[:1] == [":"] and (tail[-1].isidentifier() or tail[-1] == ">"):
                        index = close + 1
                        continue
                    defined = token == "{" or tail[-2:] in (["=", "0"], ["=", "default"], ["=", "delete"])
                    if tokens[name - 1] != "~":
                        yield Symbol(name, defined, self.arity(paren + 1, self.groups[paren]), (start, close))
                    if token == "{":
                        yield from self.scope(index + 1, close, local=True)
                elif token == ";":
                    yield from self.variables(start, index, local)
                elif "namespace" in words or words == ["extern", '""']:
                    yield from self.scope(index + 1, close)
                elif type_body is not None:
                    yield from type_body
                    if words[0] == "typedef" or field:
                        terminator = next((i for i in self.top(close + 1, end) if tokens[i] == ";"), close + 1)
                        type_start = start if words[0] == "typedef" else None
                        yield from self.variables(close + 1, terminator, declarators_only=True, type_start=type_start)
                        close = terminator
                elif local and (not words or words[0] in BLOCKS):
                    yield from self.scope(index + 1, close, local=True)
                else:
                    index = close + 1
                    continue
                start = index = close + 1
            else:
                index = self.groups.get(index, index) + 1


def declarations(tokens):
    return list(Declarations(tokens).scope(0, len(tokens)))


def symbols_in_files(revision, paths):
    found = defaultdict(list)
    for path, source in read_files(revision, paths):
        tokens, lines, defines = tokenize(source)
        for name, line in defines:
            if len(name) > 3:
                found[name].append(Site(path, line))
        for symbol in declarations(tokens):
            name = tokens[symbol.index]
            if len(name) > 3 and (symbol.defined or symbol.parameters):
                found[name].append(Site(path, lines[symbol.index], symbol.defined, symbol.parameters))
    return found


def side_symbols(base_files, before, revision):
    files = blobs(revision)
    changed = {path for path, blob in files.items() if base_files.get(path) != blob}
    after = symbols_in_files(revision, changed)
    unchanged = files.keys() - changed
    for name, sites in before.items():
        surviving = [site for site in sites if site.path in unchanged]
        if surviving:
            after[name].extend(surviving)
    return after


def added_uses(revision, changed, names):
    results = defaultdict(dict)
    for path, source in read_files(revision, (path for path, spans in changed.items() if spans), include_tools=True):
        starts = iter(changed[path])
        lower, upper = next(starts)
        tokens, lines, _ = tokenize(source)
        declared = {symbol.index for symbol in declarations(tokens)}
        for index, (name, line) in enumerate(zip(tokens, lines)):
            while line >= upper:
                lower, upper = next(starts, (sys.maxsize, sys.maxsize))
            if lower <= line and name in names and index not in declared:
                call = tokens[index + 1:index + 2] == ["("]
                location = (path, line)
                results[name][location] = call or results[name].get(location, False)
    return results


def required_by_total(sites):
    by_total = {}
    for site in sites:
        if site.parameters:
            total, required = site.parameters
            by_total[total] = min(by_total.get(total, required), required)
    return by_total


def first_definition(sites):
    return next((site for site in sites if site.defined), None)


def compare(before, after, side, other, other_revision, other_changed):
    if not any(other_changed.values()):
        return
    candidates = {}
    for name, old_sites in before.items():
        new_sites = after.get(name, ())
        if old_sites == new_sites:
            continue
        old_definition = first_definition(old_sites)
        if old_definition and not first_definition(new_sites):
            details = {"kind": "BROKEN"}
            site = old_definition
        else:
            old_counts = set(required_by_total(old_sites).values())
            new_counts = set(required_by_total(new_sites).values())
            if len(old_counts) != 1 or len(new_counts) != 1 or old_counts == new_counts:
                continue
            site = next(site for site in old_sites if site.parameters)
            details = {"kind": "CHANGED", "old_required": old_counts.pop(), "new_required": new_counts.pop()}
        candidates[name] = {**details, "old_file": site.path, "old_line": site.line}

    if not candidates:
        return
    for name, locations in sorted(added_uses(other_revision, other_changed, candidates).items()):
        details = candidates[name]
        for (path, line), call in sorted(locations.items()):
            if details["kind"] == "BROKEN" or call:
                yield {
                    **details, "name": name, "side": side, "other_side": other, "file": path, "line": line,
                }


def print_report(report):
    for label, counts in report["coverage"].items():
        files, names = counts["files"], counts["names"]
        print(f"{label}: {files} file{'s' if files != 1 else ''}, {names} name{'s' if names != 1 else ''}")
    if report["status"] == "OK":
        print("OK")
    for finding in report["findings"]:
        broken = finding["kind"] == "BROKEN"
        action = "removed" if broken else "changed"
        count = "" if broken else f"  required parameters {finding['old_required']} -> {finding['new_required']}"
        print(
            f"{finding['kind']} {finding['name']}  {action} by {finding['side']}"
            f" ({finding['old_file']}:{finding['old_line']})"
            f"  used by {finding['other_side']} ({finding['file']}:{finding['line']}){count}"
        )
    print(f"Time: {report['elapsed_seconds']:.3f} s")


def main():
    started = time.monotonic()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ours", metavar="OURS")
    parser.add_argument("theirs", metavar="THEIRS")
    parser.add_argument("--base", metavar="REV")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()

    try:
        revs = [args.ours, args.theirs] + ([args.base] if args.base is not None else [])
        ours, theirs, *bases = [git("rev-parse", "--verify", "--end-of-options", rev + "^{commit}").decode().strip()
                                for rev in revs]
        base = bases[0] if bases else git("merge-base", ours, theirs).decode().strip()
        if bases and any(git("merge-base", base, side, allow_no_match=True).decode().strip() != base
                         for side in (ours, theirs)):
            raise ValueError("--base must be an ancestor of both sides")
        base_files = blobs(base)
        if not base_files:
            raise ValueError("no eligible C++ files at the base")

        before = symbols_in_files(base, base_files)
        ours_symbols = side_symbols(base_files, before, ours)
        theirs_symbols = side_symbols(base_files, before, theirs)
        ours_changed = changed_lines(base, ours)
        theirs_changed = changed_lines(base, theirs)
        findings = [
            *compare(before, ours_symbols, args.ours, args.theirs, theirs, theirs_changed),
            *compare(before, theirs_symbols, args.theirs, args.ours, ours, ours_changed),
        ]
    except (OSError, ValueError) as error:
        elapsed = time.monotonic() - started
        if args.json:
            print(json.dumps({"status": "NOT CHECKED", "error": str(error), "findings": [],
                              "elapsed_seconds": round(elapsed, 3)}, indent=2))
        else:
            print(f"NOT CHECKED: {error}", file=sys.stderr)
            print(f"Time: {elapsed:.3f} s", file=sys.stderr)
        return 2

    broken = any(finding["kind"] == "BROKEN" for finding in findings)
    report = {
        "status": "BROKEN" if broken else "CHANGED" if findings else "OK",
        "coverage": {
            "base": {"files": len(base_files), "names": len(before)},
            "ours": {"files": len(blobs(ours)), "names": len(ours_symbols)},
            "theirs": {"files": len(blobs(theirs)), "names": len(theirs_symbols)},
        },
        "findings": findings,
        "elapsed_seconds": round(time.monotonic() - started, 3),
    }
    if args.json:
        print(json.dumps(report, indent=2))
    else:
        print_report(report)
    return int(broken)


if __name__ == "__main__":
    sys.exit(main())
