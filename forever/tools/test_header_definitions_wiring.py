#!/usr/bin/env python3
"""A function a run header declares must be defined in the same namespace, not inside an unnamed one: the compile of each file
passes then, and only the server's link fails (12-24: the four guide reads of TbRunPlan.h stood inside TbRun.cpp's unnamed
namespace). Read from the sources as the build with the engine on sees them (the first branch of every #if).

Run: python3 -m unittest forever/tools/test_header_definitions_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
RUN = ROOT / "forever/src/host/run"
# header -> the names checked (None: every function it declares)
HEADERS = {
    RUN / "TbRunPlan.h": None,
    RUN / "TbRun.h": None,
    RUN / "TbRunFacts.h": None,
    RUN / "TbRunHurtLog.h": None,
    ROOT / "ai/playerbot/strategy/actions/BossTacticsActions.h": ("GuideHoldsTarget", "GuideStopHeld", "GuidePick"),
}
NOISE = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', re.S)


def engine_on(text):
    """Comments, literals, preprocessor lines and every #else branch removed."""
    text = NOISE.sub(lambda m: '""' if m.group()[0] in "\"'" else " ", text)
    out, live, continued = [], [], False
    for line in text.split("\n"):
        word = line.lstrip()
        if continued or word.startswith("#"):
            continued = line.rstrip().endswith("\\")
            if re.match(r"#\s*if", word):
                live.append(True)
            elif re.match(r"#\s*el", word) and live:
                live[-1] = False
            elif re.match(r"#\s*endif", word) and live:
                live.pop()
            continue
        if all(live):
            out.append(line)
    return "\n".join(out)


def functions(text):
    """(kind, name, namespace) of every function declared or defined at namespace level; '' is an unnamed namespace."""
    stack, buffer, found = [], "", []
    for part in re.split(r"([{};])", engine_on(text)):
        at_namespace = all(entry is not None for entry in stack)
        if part not in ("{", "}", ";"):
            buffer = part
            continue
        name = re.search(r"\b([A-Za-z_]\w*)\s*\(", buffer)
        if part == "{":
            space = re.match(r"\s*(?:inline\s+)?namespace\b\s*([\w:]*)\s*$", buffer)
            if space and at_namespace:
                stack.append(space.group(1))
            else:
                if at_namespace and name and "=" not in buffer[:name.start()]:
                    found.append(("def", name.group(1), tuple(stack)))
                stack.append(None)
        elif part == "}":
            stack.pop()
        elif at_namespace and name and "=" not in buffer[:name.start()] and not re.match(r"\s*(using|typedef|extern)\b", buffer):
            found.append(("decl", name.group(1), tuple(stack)))
        buffer = ""
    return found


class HeaderDefinitions(unittest.TestCase):
    def test_every_declared_function_is_defined_where_it_is_declared(self):
        sources = {path: path.read_text(errors="replace")
                   for folder in ("forever/src", "ai") for path in sorted((ROOT / folder).rglob("*.cpp"))}
        parsed = {}
        missing = []
        for header, wanted in HEADERS.items():
            seen = functions(header.read_text())
            inline = {(name, space) for kind, name, space in seen if kind == "def"}
            declared = {(name, space) for kind, name, space in seen
                        if kind == "decl" and (wanted is None or name in wanted)} - inline
            self.assertTrue(declared, f"nothing read from {header.name}")
            if wanted:
                self.assertEqual({name for name, _ in declared}, set(wanted))
            for name, space in sorted(declared):
                call = re.compile(r"\b%s\s*\(" % name)
                for path, text in sources.items():
                    if call.search(text):
                        if path not in parsed:
                            parsed[path] = functions(text)
                        if ("def", name, space) in parsed[path]:
                            break
                else:
                    missing.append(f"{header.name}: {'::'.join(space)}::{name}")
        self.assertEqual(missing, [], "declared but not defined in that namespace: the server's link fails")

    def test_it_catches_an_unnamed_namespace(self):
        text = "namespace a\n{\nnamespace\n{\nint F(int x)\n{\n    return x;\n}\n}\nint G() { return F(1); }\n}\n"
        self.assertIn(("def", "F", ("a", "")), functions(text))
        self.assertNotIn(("def", "F", ("a",)), functions(text))
        self.assertIn(("def", "G", ("a",)), functions(text))


if __name__ == "__main__":
    unittest.main()
