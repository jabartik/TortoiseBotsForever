"""The build without the engine (TORTOISEBOTS_SLICE1 off) and the build with it: faults a reader finds only by eye.

No compiler. CMakeLists.txt says which forever/src files are compiled in BOTH builds (every .cpp that no
'list(FILTER PRIVATE_SOURCES EXCLUDE REGEX ...)' removes) and which include folders each build has. Every file is read
twice, once per build, with the other build's '#if' regions blanked. Four faults:

  1. a module header reached in one build only, while a name it declares is used in code of the other build;
  2. a function declared in a header for both builds, defined in one of the two only and called in the other;
  3. a quoted include, in code of the build without the engine, that its include folders do not resolve;
  4. a name only the body of runtime/DungeonRunPolicy.h declares, used by a module file: the split build
     (TB_RUN_POLICY_SPLIT) shows every file but host/run/TbRunPolicyBody.cpp the types, runtime/DungeonRunApi.h and
     the generated declarations, not the body. tools/gen_run_policy_api.py --check does not see such a use.

What it cannot see: anything about types, arguments or overloads (a signature that differs between the halves); a
class's members and methods declared inside it; a name that some other reached header also declares; a name used only
after '.' or '->'; names from the core's own headers; a missing core include; macros other than TORTOISEBOTS_SLICE1
(an '#if' on an unknown one counts as taken both ways); files compiled in one build only, except as includes and
definitions; templates and macros that build names; include order.

A false alarm goes into ALLOWED with its reason.
"""

import functools
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SWITCH = "TORTOISEBOTS_SLICE1"
OFF, ON = False, True
BUILD = {OFF: "without the engine", ON: "with the engine"}
# What CMakeLists.txt defines: per build. Anything else is unknown.
DEFINED = {
    OFF: {SWITCH: 0, "MANGOSBOT_ZERO": 0, "CMANGOS": 0, "TB_RUN_POLICY_SPLIT": 1},
    ON: {SWITCH: 1, "MANGOSBOT_ZERO": 1, "CMANGOS": 1, "TB_RUN_POLICY_SPLIT": 1},
}

# The split build's two ways to read a file: as every module file sees the run leader, and as its one body file does.
SPLIT, BODY = "split", "body"
DEFINED[SPLIT] = dict(DEFINED[ON], TB_RUN_POLICY_BODY_TU=0)
DEFINED[BODY] = dict(DEFINED[ON], TB_RUN_POLICY_BODY_TU=1)
POLICY = "runtime/DungeonRunPolicy.h"
BODY_FILE = "forever/src/host/run/TbRunPolicyBody.cpp"

# (fault as printed): reason
ALLOWED = {
}


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8", errors="replace") as source:
        return source.read()


@functools.lru_cache(None)
def cmake():
    """(.cpp in both builds, .cpp of one build {build: [...]}, include folders {build: [...]})."""
    text = re.sub(r"(?m)^\s*#.*$|\s#[^\"\n]*$", "", read("CMakeLists.txt"))
    blocks, excluded = [], {OFF: [], ON: []}
    for m in re.finditer(r"(?m)^\s*(if|else|endif)\s*\(([^\n]*)\)|EXCLUDE\s+REGEX\s+\"((?:\\.|[^\"\\])*)\"", text):
        word, condition, regex = m.groups()
        if word == "if":
            blocks.append({SWITCH: ON, "NOT " + SWITCH: OFF}.get(condition.strip(), condition.strip()))
        elif word == "else":
            blocks[-1] = not blocks[-1] if isinstance(blocks[-1], bool) else "else"
        elif word == "endif":
            blocks.pop()
        else:
            builds = [b for b in (OFF, ON) if (not b) not in [x for x in blocks if isinstance(x, bool)]]
            # An exclusion under a condition of its own (BUILD_FOREVER_LUA) keeps the file out of "both" all the same.
            for build in builds:
                excluded[build].append(re.compile(regex.replace("\\\\", "\\")))
    every = sorted(os.path.relpath(os.path.join(d, f), ROOT)
                   for d, _, files in os.walk(os.path.join(ROOT, "forever/src")) for f in files if f.endswith(".cpp"))
    # The first, unconditional exclusion is undone for the engine build by the file(GLOB TB_SLICE_NEW ...) line.
    added = re.search(r"file\(GLOB TB_SLICE_NEW[^)]*\)", text)
    added = [re.compile("/" + re.escape(g).replace(r"\*", "[^/]*") + "$")
             for g in re.findall(r"\}/(\S+\.cpp)", added.group(0))] if added else []
    built = {build: [f for f in every if not any(r.search("/" + f) for r in excluded[build])
                     or (build == ON and any(r.search("/" + f) for r in added))] for build in (OFF, ON)}
    both = [f for f in built[OFF] if f in built[ON]]
    assert both and len(built[ON]) > len(both), "CMakeLists.txt no longer reads as two builds: update cmake()"
    old = re.search(r"set\(TB_SLICE_OLD_DIRS([^)]*)\)", text)
    assert old, "CMakeLists.txt: TB_SLICE_OLD_DIRS is gone: update cmake()"
    dirs = {OFF: ["forever/src", ""], ON: ["forever/src", ""] + old.group(1).split()}
    return both, {b: [f for f in built[b] if f not in both] for b in (OFF, ON)}, dirs


def value(condition, build):
    """True, False, or None when it rests on an unknown macro."""
    tokens = re.findall(r"defined\s*\(\s*\w+\s*\)|defined\s+\w+|&&|\|\||!=|==|<=|>=|\w+\s*\([^()]*\)|\w+|\S", condition)
    out = []
    for t in tokens:
        d = re.match(r"defined\W+(\w+)", t)
        if d:
            name = d.group(1)
            out.append(str(bool(DEFINED[build][name])) if name in DEFINED[build] else "None")
        elif t in ("&&", "||", "!", "(", ")"):
            out.append({"&&": "&", "||": "|", "!": "~"}.get(t, t))
        elif re.fullmatch(r"\d+[uUlL]*", t):
            out.append(str(bool(int(t.rstrip("uUlL")))))
        elif t in DEFINED[build]:
            out.append(str(bool(DEFINED[build][t])))
        else:
            out.append("None")

    class T:  # three-valued logic
        def __init__(self, v): self.v = v
        def __invert__(self): return T(None if self.v is None else not self.v)
        def __and__(self, o): return T(False if False in (self.v, o.v) else None if None in (self.v, o.v) else True)
        def __or__(self, o): return T(True if True in (self.v, o.v) else None if None in (self.v, o.v) else False)
    expr = re.sub(r"True|False|None", lambda m: "T(%s)" % m.group(0), " ".join(out))
    try:
        return eval(expr, {"T": T, "__builtins__": {}}).v
    except Exception:  # a comparison or arithmetic: unknown
        return None


@functools.lru_cache(None)
def preprocess(path, build):
    """(code of that build with comments, literals, directives and inactive lines blanked, quoted includes, macros)."""
    text = re.sub(r"//[^\n]*|/\*.*?\*/|\"(?:\\.|[^\"\\\n])*\"|(?<!\w)'(?:\\.|[^'\\\n])+'",
                  lambda m: m.group(0) if m.group(0)[0] in "\"'" else "\n" * m.group(0).count("\n") or " ",
                  read(path), flags=re.S)
    lines, out, includes, macros = text.split("\n"), [], [], []
    stack, i = [], 0  # stack of [this branch live, an earlier branch surely taken, parent live]
    while i < len(lines):
        line, used = lines[i], 1
        directive = re.match(r"\s*#\s*(\w+)\s*(.*)", line)
        if directive:
            while line.endswith("\\") and i + used < len(lines):
                line = line[:-1] + " " + lines[i + used]
                used += 1
            word, rest = re.match(r"\s*#\s*(\w+)\s*(.*)", line).groups()
            live = not stack or stack[-1][0]
            if word in ("if", "ifdef", "ifndef"):
                if word == "if":
                    v = value(rest, build)
                else:
                    v = value("defined(%s)" % rest.split()[0], build)
                    v = v if word == "ifdef" or v is None else not v
                stack.append([live and v is not False, v is True, live])
            elif word in ("elif", "else") and stack:
                v = True if word == "else" else value(rest, build)
                stack[-1][0] = stack[-1][2] and not stack[-1][1] and v is not False
                stack[-1][1] = stack[-1][1] or v is True
            elif word == "endif" and stack:
                stack.pop()
            elif live and word == "include" and rest.startswith('"'):
                includes.append(rest[1:rest.index('"', 1)])
            elif live and word == "define":
                macros.append(re.match(r"\w*", rest).group(0))
            out += [""] * used
        else:
            live = not stack or stack[-1][0]
            out.append(re.sub(r"\"(?:\\.|[^\"\\\n])*\"|'(?:\\.|[^'\\\n])*'", '""', line) if live else "")
        i += used
    return "\n".join(out), includes, macros


def resolve(includer, name, build):
    for folder in [os.path.dirname(includer)] + cmake()[2][ON if build in (SPLIT, BODY) else build]:
        path = os.path.normpath(os.path.join(folder, name))
        if os.path.isfile(os.path.join(ROOT, path)):
            return path
    return None


@functools.lru_cache(None)
def reached(path, build):
    """The module's own files a file includes in that build, itself too."""
    seen, todo = {path}, [path]
    while todo:
        current = todo.pop()
        for name in preprocess(current, build)[1]:
            found = resolve(current, name, build)
            if found and found not in seen:
                seen.add(found)
                todo.append(found)
    return frozenset(seen)


def arguments(code, opening):
    """(how many may be left out: min, max) of the parenthesised list that starts at 'opening'."""
    depth, angle, parts, current = 0, 0, [], ""
    for c in code[opening:]:
        depth += c in "([{"
        depth -= c in ")]}"
        angle = max(0, angle + (c == "<") - (c == ">")) if depth == 1 else angle
        if not depth:
            break
        if c == "," and depth == 1 and not angle:
            parts.append(current)
            current = ""
        elif not (depth == 1 and c == "(" and not current and not parts):
            current += c
    parts.append(current)
    if len(parts) == 1 and parts[0].strip() in ("", "void"):
        return 0, 0
    return next((i for i, part in enumerate(parts) if "=" in part), len(parts)), len(parts)


@functools.lru_cache(None)
def symbols(path, build):
    """(provided {name: namespace}, forward-declared names, prototypes and definitions {(qualified, min, max)})."""
    code, _, macros = preprocess(path, build)
    provided, forward, prototypes, definitions = {m: "" for m in macros}, set(), set(), set()
    stack, last = [], 0  # (kind, name)
    for m in re.finditer(r"[{};]", code):
        c, header = m.group(0), code[last:m.start()]
        last = m.end()
        header = re.sub(r"\b(?:public|private|protected)\s*:(?!:)|\[\[[^\]]*\]\]", " ", header)
        header = re.sub(r"^\s*template\s*<(?:[^<>]|<(?:[^<>]|<[^<>]*>)*>)*>", " ", header).strip()
        scope = all(kind in ("ns", "class") for kind, _ in stack)
        space = "::".join(n for kind, n in stack if n and kind in ("ns", "class"))
        at_namespace = all(kind == "ns" for kind, _ in stack)
        hidden = any(kind == "ns" and n is None for kind, n in stack)
        function = re.match(r"[^=(]*?(?<![\w:~])((?:[A-Za-z_]\w*::)*~?[A-Za-z_]\w*)\s*\(", header) if scope else None
        if function and (function.group(1) in ("if", "for", "while", "switch", "return", "static_assert", "decltype")
                         or re.match(r"(?:using|typedef|return)\b", header)):
            function = None

        def qualified(name):
            return "::".join(x for x in (space, name) if x)

        if c == "{":
            namespace = re.match(r"(?:inline\s+)?namespace\b\s*([\w:]*)$", header)
            kind = re.match(r"(?:typedef\s+)?(class|struct|union|enum(?:\s+class|\s+struct)?)\b\s*(\w*)[^()=]*$", header)
            if namespace and scope:
                stack.append(("ns", namespace.group(1) or None))
            elif header == 'extern ""':
                stack.append(("ns", ""))
            elif kind and scope:
                if at_namespace and kind.group(2):
                    provided[kind.group(2)] = space
                if kind.group(1) == "enum" and at_namespace:  # unscoped: its values are names of the namespace
                    body = code[m.end():code.find("}", m.end())]
                    for value_name in re.findall(r"(?:^|,)\s*([A-Za-z_]\w*)", body):
                        provided[value_name] = space
                stack.append(("class", kind.group(2)))
            elif function:
                name = function.group(1)
                if not hidden and not (at_namespace and re.search(r"\bstatic\b", header[:function.start(1)])):
                    definitions.add((qualified(name),) + arguments(header, function.end() - 1))
                if at_namespace and "::" not in name:
                    provided[name] = space
                stack.append(("fn", name))
            else:
                variable = re.search(r"\b([A-Za-z_]\w*)\s*(?:\[[^\]]*\]\s*)*=?$", header) if at_namespace else None
                if variable:
                    provided[variable.group(1)] = space
                stack.append(("other", ""))
        elif c == "}":
            if stack:
                stack.pop()
        elif scope and header:
            declared = re.match(r"(?:class|struct|union|enum(?:\s+class)?)\s+(\w+)\s*(?::[^=]*)?$", header)
            alias = re.match(r"using\s+(\w+)\s*=", header)
            if declared:
                forward.add(declared.group(1))
            elif alias:
                if at_namespace:
                    provided[alias.group(1)] = space
            elif function:
                if not re.search(r"=\s*(?:0|default|delete)$|\bfriend\b", header):
                    prototypes.add((qualified(function.group(1)),) + arguments(header, function.end() - 1))
                    if at_namespace:
                        provided[function.group(1)] = space
            elif at_namespace and re.match(r"(?:inline\s+|static\s+)*(?:constexpr|const|extern|inline)\b", header):
                variable = re.search(r"\b([A-Za-z_]\w*)\s*(?:\[[^\]]*\]\s*)*(?:=.*)?$", header, re.S)
                if variable:
                    provided[variable.group(1)] = space
    return provided, forward, prototypes, definitions


@functools.lru_cache(None)
def uses(path, build):
    """{name: [qualifying namespace or ""]} for every identifier of the code that is not behind '.' or '->'."""
    found = {}
    for m in re.finditer(r"(?<![\w.:])(?<!->)(?:::\s*)?((?:\w+\s*::\s*)*)([A-Za-z_]\w*)", preprocess(path, build)[0]):
        spaces = re.findall(r"\w+", m.group(1))
        found.setdefault(m.group(2), set()).add(spaces[-1] if spaces else "")
    return found


def namespaces(path, build):
    """Every namespace component the file opens or names in a 'using namespace'."""
    code = preprocess(path, build)[0]
    return {part for m in re.finditer(r"\bnamespace\s+([\w:]+)", code) for part in re.findall(r"\w+", m.group(1))}


def missing_names():
    for path in cmake()[0]:
        for build in (OFF, ON):
            known, elsewhere = set(), {}
            for own in reached(path, build):
                provided, forward, _, _ = symbols(own, build)
                known.update(provided, forward)
            for header in sorted(reached(path, not build) - reached(path, build)):
                for name, space in symbols(header, not build)[0].items():
                    elsewhere.setdefault(name, (header, space))
            used, opened = uses(path, build), namespaces(path, build)
            # A name the core gives under its own header ('ObjectGuid.h') is not the module's to include.
            known.update(os.path.basename(i)[:-2] for own in reached(path, build)
                         for i in preprocess(own, build)[1] if not resolve(own, i, build))
            for name in sorted((set(elsewhere) & set(used)) - known - opened):
                header, space = elsewhere[name]
                unqualified = "" in used[name] and set(re.findall(r"\w+", space)) <= opened
                if unqualified or (space and space.split("::")[-1] in used[name]):
                    yield "%s: '%s' is used %s, but %s is included only %s" % (
                        path, name, BUILD[build], header, BUILD[not build])


def same(a, b):
    return a == b or a.endswith("::" + b) or b.endswith("::" + a)


def calls(path, build, name, least, most):
    """Whether that build of the file calls the function: by its namespace and with a fitting number of arguments."""
    parts, code = name.split("::"), preprocess(path, build)[0]
    for m in re.finditer(r"(?<![\w.:])(?<!->)((?:\w+\s*::\s*)*)%s\s*\(" % re.escape(parts[-1]), code):
        qualifier = re.findall(r"\w+", m.group(1))
        fits = qualifier[-1:] == parts[-2:-1] if qualifier else set(parts[:-1]) <= namespaces(path, build)
        # A line that declares or defines it ('void Name(') is no call: a type stands before the name.
        before = code[:m.start()].rstrip()
        declares = re.search(r"(?:[\w>&*])$", before) and not re.search(r"\b(?:return|else|co_return)$|->$|&&$", before)
        if fits and not declares and least <= arguments(code, m.end() - 1)[1] <= most:
            return True
    return False


def half_defined():
    both, one, _ = cmake()
    declared, defined, halves = {}, {}, {}
    for build in (OFF, ON):
        files = set()
        for path in both + one[build]:
            files |= reached(path, build)
        declared[build], defined[build] = {}, set()
        for path in sorted(files):
            _, _, prototypes, definitions = symbols(path, build)
            defined[build] |= definitions
            for name, least, most in prototypes:
                declared[build].setdefault((name, most), (least, path))
        for path in both:
            for name, _, most in symbols(path, build)[3]:
                halves.setdefault((build, name, most), path)
    for (build, name, most), path in sorted(halves.items()):
        other = not build
        if (name, most) not in declared[build] or (name, most) not in declared[other]:
            continue
        if any(same(name, d) and n == most for d, _, n in defined[other]):
            continue
        least, header = declared[build][name, most]
        # A half that nothing of the other build calls links all the same.
        caller = next((f for f in both + one[other] if calls(f, other, name, least, most)), None)
        if caller:
            yield "%s: '%s' (declared in %s) is defined %s only, and %s calls it %s" % (
                path, name, header, BUILD[build], caller, BUILD[other])


def unresolved_includes():
    both, one, dirs = cmake()
    files = set()
    for path in both + one[OFF]:
        files |= reached(path, OFF)
    own = tuple(sorted({d.split("/")[-1] + "/" for d in dirs[ON] if d} | {"host/", "playerbot/", "forever/"}))
    for path in sorted(files):
        for name in preprocess(path, OFF)[1]:
            if not resolve(path, name, OFF) and (resolve(path, name, ON) or name.startswith(own)):
                yield "%s: \"%s\" does not resolve %s" % (path, name, BUILD[OFF])


def body_only_names():
    """Module files that use a name the split build does not show them."""
    visible = set()
    for header in reached(POLICY, SPLIT):
        provided, forward, _, _ = symbols(header, SPLIT)
        visible.update(provided, forward)
    hidden = {name: space for name, space in symbols(POLICY, BODY)[0].items() if name not in visible}
    assert hidden, POLICY + " shows its whole body to every file: update body_only_names()"
    both, one, _ = cmake()
    files = set()
    for path in both + one[OFF] + one[ON]:
        if path != BODY_FILE:
            files |= reached(path, SPLIT)
    for path in sorted(f for f in files if f.startswith("forever/") and POLICY in reached(f, SPLIT)):
        known = set()
        for own in reached(path, SPLIT):
            if own != POLICY:
                provided, forward, _, _ = symbols(own, SPLIT)
                known.update(provided, forward)
        used, opened = uses(path, SPLIT), namespaces(path, SPLIT)
        for name in sorted((set(hidden) & set(used)) - known):
            space = hidden[name]
            unqualified = "" in used[name] and set(re.findall(r"\w+", space)) <= opened
            if unqualified or (space and space.split("::")[-1] in used[name]):
                yield "%s: '%s' is used, but only the body of %s declares it (split build)" % (path, name, POLICY)


@functools.lru_cache(None)
def faults(kind):
    return tuple(kind())


class SliceOff(unittest.TestCase):
    def check(self, found_faults):
        found = [f for f in found_faults if f not in ALLOWED]
        self.assertFalse(found, "\n" + "\n".join(found) + "\nBoth builds must compile and link: move the include or the "
                         "definition out of the #if, or put the use inside it. A name of the run leader's body moves to "
                         "runtime/DungeonRunApi.h (a function: TB_RUN_FN, then tools/gen_run_policy_api.py). A false alarm "
                         "goes into ALLOWED.")

    def test_no_header_of_one_build_only_is_used_by_the_other(self):
        self.check(faults(missing_names))

    def test_no_function_is_defined_in_one_half_only(self):
        self.check(faults(half_defined))

    def test_every_include_resolves_without_the_engine(self):
        self.check(faults(unresolved_includes))

    def test_no_module_file_uses_what_only_the_run_leaders_body_declares(self):
        self.check(faults(body_only_names))

    def test_the_conditions(self):
        both_forms = "defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1"
        self.assertEqual((False, True), (value(both_forms, OFF), value(both_forms, ON)))
        self.assertEqual((True, False), tuple(value("!defined(TORTOISEBOTS_SLICE1)", b) for b in (OFF, ON)))
        self.assertIsNone(value("defined(SOMETHING_ELSE)", OFF))
        self.assertIs(False, value(both_forms + " && defined(SOMETHING_ELSE)", OFF))
        hidden = "defined(TB_RUN_POLICY_SPLIT) && !defined(TB_RUN_POLICY_BODY_TU)"
        self.assertEqual((True, False), (value(hidden, SPLIT), value(hidden, BODY)))

    def test_no_stale_allowance(self):
        found = set(faults(missing_names) + faults(half_defined) + faults(unresolved_includes) + faults(body_only_names))
        self.assertEqual([], sorted(set(ALLOWED) - found))


if __name__ == "__main__":
    unittest.main()
