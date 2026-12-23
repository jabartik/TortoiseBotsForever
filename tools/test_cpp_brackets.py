#!/usr/bin/env python3
"""Every C++ file closes what it opens: (), {} and [] balance in both builds, so a missing or extra brace is found
before a compiler is free to say it.

Comments, string, character and raw string literals and preprocessor lines (macro bodies) are not counted. #if blocks
are resolved for TORTOISEBOTS_SLICE1 on and off; a condition this cannot know is taken once by its first branch and
once by its next one. Text only, no compiler. Run: python3 tools/test_cpp_brackets.py [root]
"""
import itertools
import pathlib
import re
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
FOLDERS = ("ai", "runtime", "forever/src", "tools", "forever/tools")
SUFFIXES = (".h", ".cpp")
SWITCH = "TORTOISEBOTS_SLICE1"
PAIRS = {")": "(", "}": "{", "]": "["}

# Files that do not balance on purpose: path -> why.
PINNED = {}

# Everything whose brackets do not count. A number is matched so that a digit separator (100'000) opens no character.
NOT_CODE = re.compile(r"""
      //(?:\\\r?\n|[^\n])*
    | /\*.*?\*/
    | (?<!\w)(?:u8|[uUL])?R"(?P<delim>[^ ()\\\t\r\n]{0,16})\(.*?\)(?P=delim)"
    | "(?:\\.|[^"\\\n])*"
    | (?P<number>(?<!\w)\d(?:'(?=\w)|[\w.])*)
    | '(?:\\.|[^'\\\n])*'
""", re.S | re.X)
TOKEN = re.compile(r"defined|[A-Za-z_]\w*|\d\w*|&&|\|\||==|!=|<=|>=|<<|>>|\S")


def strip(source):
    """The source without comments and literals, line numbers kept."""
    return NOT_CODE.sub(lambda m: m.group("number") or "\n" * m.group(0).count("\n") or " ", source)


def condition(text, slice_on):
    """True, False, or None when the text alone does not say."""
    tokens = TOKEN.findall(text)
    position = 0

    def peek():
        return tokens[position] if position < len(tokens) else None

    def take():
        nonlocal position
        position += 1
        return tokens[position - 1] if position <= len(tokens) else None

    def either():
        value = both()
        while peek() == "||":
            take()
            other = both()
            value = True if True in (value, other) else (None if None in (value, other) else False)
        return value

    def both():
        value = compared()
        while peek() == "&&":
            take()
            other = compared()
            value = False if False in (value, other) else (None if None in (value, other) else True)
        return value

    def compared():
        value = single()
        while peek() not in (None, "&&", "||", ")"):
            take()
            single()
            value = None
        return value

    def single():
        token = take()
        if token == "!":
            value = single()
            return None if value is None else not value
        if token == "(":
            value = either()
            take()
            return value
        if token == "defined":
            bracket = peek() == "("
            if bracket:
                take()
            name = take()
            if bracket:
                take()
            return slice_on if name == SWITCH else None
        if token == SWITCH:
            return slice_on
        if token is not None and token[0].isdigit():
            digits = token.rstrip("uUlL")
            return int(digits, 0) != 0 if re.fullmatch(r"0[xX][0-9a-fA-F]+|[1-9]\d*|0", digits) else None
        if peek() == "(":       # a function-like macro
            depth = 0
            while peek() is not None:
                token = take()
                depth += {"(": 1, ")": -1}.get(token, 0)
                if depth == 0:
                    break
        return None

    return either()


def lines_of(stripped):
    """(line number, directive or None, text): a directive is joined with its continuation lines."""
    found = []
    lines = stripped.split("\n")
    index = 0
    while index < len(lines):
        number, line = index + 1, lines[index].strip()
        index += 1
        if line.startswith("#"):
            while line.endswith("\\") and index < len(lines):
                line = line[:-1] + " " + lines[index].strip()
                index += 1
            word = re.match(r"#\s*(\w*)\s*(.*)", line)
            found.append((number, word.group(1), word.group(2)))
        elif any(c in line for c in "(){}[]"):
            found.append((number, None, line))
    return found


def balance(lines, slice_on, unknown):
    """(line, message) of the first fault in one build, or None. `unknown`: which open branch of an unknown #if."""
    open_at = {"(": [], "{": [], "[": []}
    frames = []                 # [parent active, a branch was taken, open branches seen, this branch active]

    def enter(frame, value):
        active = False
        if not frame[1] and value is not False:
            active = value is True or frame[2] == unknown
            frame[2] += 1
        frame[1] = frame[1] or active or value is True
        frame[3] = frame[0] and active

    for number, directive, text in lines:
        active = frames[-1][3] if frames else True
        if directive is None:
            if not active:
                continue
            for char in text:
                if char in open_at:
                    open_at[char].append(number)
                elif char in PAIRS:
                    if not open_at[PAIRS[char]]:
                        return number, "'%s' closes nothing" % char
                    open_at[PAIRS[char]].pop()
        elif directive in ("if", "ifdef", "ifndef"):
            if directive == "if":
                value = condition(text, slice_on)
            else:
                value = slice_on if text.split()[:1] == [SWITCH] else None
                if directive == "ifndef" and value is not None:
                    value = not value
            frames.append([active, False, 0, False])
            enter(frames[-1], value)
        elif directive in ("elif", "else", "endif"):
            if not frames:
                return number, "#%s without #if" % directive
            if directive == "endif":
                frames.pop()
            else:
                enter(frames[-1], True if directive == "else" else condition(text, slice_on))
    if frames:
        return lines[-1][0], "#if not closed"
    left = [(stack[0], "'%s' opened here is not closed (%d open at the end)" % (char, len(stack)))
            for char, stack in open_at.items() if stack]
    return min(left) if left else None


def fault(source):
    """(line, message, builds) of the first fault of a file, or None."""
    lines = lines_of(strip(source))
    found = {}
    for slice_on, unknown in itertools.product((True, False), (0, 1)):
        result = balance(lines, slice_on, unknown)
        if result:
            found.setdefault(result, []).append("slice %s%s" % ("on" if slice_on else "off",
                                                                 ", other branch" if unknown else ""))
    if not found:
        return None
    (line, message), builds = min(found.items())
    return line, message, "; ".join(builds)


def faults(root):
    """path -> fault for every C++ file under the folders."""
    found = {}
    for folder in FOLDERS:
        for path in sorted((root / folder).rglob("*")):
            if path.suffix in SUFFIXES and path.is_file():
                result = fault(path.read_text(encoding="utf-8", errors="replace"))
                if result:
                    found[path.relative_to(root).as_posix()] = result
    return found


class CppBrackets(unittest.TestCase):
    def test_the_counter_finds_a_fault(self):
        for code in ("namespace a { namespace b { } } }", "void f() {", "int a[2;", "f((x);\n",
                     "#if TORTOISEBOTS_SLICE1\n}\n#endif\n", "#ifndef TORTOISEBOTS_SLICE1\n{\n#endif\n",
                     "#ifdef _WIN32\n{\n#endif\n", "#ifdef _WIN32\n{\n#else\n{\n{\n#endif\n}\n",
                     "#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1\n{\n#else\n#endif\n}\n"):
            self.assertIsNotNone(fault(code), code)

    def test_the_counter_leaves_good_code_alone(self):
        for code in ("// }\n/* ) */\n{ s = \"}\\\"{\"; c = '{'; d = '\\''; }", "x = 1'000'000; y = 0xFF'FF; f(u8'(');",
                     "auto s = R\"x(}\n)\" {)x\";\n{}", "#define OPEN {\n#define M(x) \\\n  }\n",
                     "#ifdef _WIN32\nvoid f() {\n#else\nvoid g() {\n#endif\n}\n",
                     "#if TORTOISEBOTS_SLICE1\n{\n#else\n{\n#endif\n}\n", "#if 0\n}\n#endif\n",
                     "#ifndef GUARD_H\n#define GUARD_H\nstruct S {};\n#endif\n",
                     "#if defined(A)\n{\n#elif defined(B)\n{\n#else\n{\n#endif\n}\n", "// a \\\n }\n"):
            self.assertIsNone(fault(code), code)

    def test_every_file_balances(self):
        found = faults(ROOT)
        new = ["%s:%d: %s [%s]" % (path, line, message, builds)
               for path, (line, message, builds) in sorted(found.items()) if path not in PINNED]
        self.assertEqual(new, [], "brackets do not balance:\n" + "\n".join(new))
        self.assertEqual(sorted(set(PINNED) - set(found)), [], "these balance now: take them out of PINNED")


if __name__ == "__main__":
    if len(sys.argv) > 1:       # another tree, e.g. a `git archive` of a commit
        ROOT = pathlib.Path(sys.argv.pop(1)).resolve()
    unittest.main()
