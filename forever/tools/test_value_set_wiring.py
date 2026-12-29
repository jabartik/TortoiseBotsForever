"""The value set macros check the looked-up value before writing, and the debug uint32 setter refuses bad input.

Run:
  python3 -m unittest forever/tools/test_value_set_wiring.py
"""
import pathlib
import re
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
MACROS = ROOT / "ai/playerbot/strategy/ValueMacros.h"
DEBUG = ROOT / "ai/playerbot/strategy/actions/DebugEngineCommands.cpp"

HARNESS = r"""
#include <cstdio>

static int failures = 0;
#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); \
        ++failures; \
    } \
} while (0)

struct Value
{
    int sets = 0;
    int last = -1;
    void Set(int const& v) { ++sets; last = v; }
};

struct AiObjectContext
{
    Value value;
    bool hasValue = true;
    bool hasParam = true;
    template <class T> Value* GetValue(char const*) { return hasValue ? &value : nullptr; }
    template <class T> Value* GetValue(char const*, char const*) { return hasParam ? &value : nullptr; }
};

@MACROS@

static void IfElse(AiObjectContext* context, bool branch)
{
    if (branch)
        SET_AI_VALUE(int, "present", 11);
    else
        context->value.Set(12);
}

int main()
{
    AiObjectContext storage;
    AiObjectContext* context = &storage;
    int evaluations = 0;
    auto value = [&evaluations]() { ++evaluations; return 7; };

    // Missing value: no Set call and no null dereference.
    context->hasValue = false;
    SET_AI_VALUE(int, "missing", value());
    CHECK(context->value.sets == 0);

    // Missing parameter: no Set call for the two-part form either.
    context->hasParam = false;
    SET_AI_VALUE2(int, "present", "missing", value());
    CHECK(context->value.sets == 0);

    // Present value: one Set and the value expression evaluated once.
    context->hasValue = true;
    context->hasParam = true;
    evaluations = 0;
    SET_AI_VALUE(int, "present", value());
    CHECK(context->value.sets == 1);
    CHECK(context->value.last == 7);
    CHECK(evaluations == 1);

    context->value.sets = 0;
    context->value.last = -1;
    evaluations = 0;
    SET_AI_VALUE2(int, "present", "param", value());
    CHECK(context->value.sets == 1);
    CHECK(context->value.last == 7);
    CHECK(evaluations == 1);

    // One statement in an if without braces before an else.
    context->hasValue = true;
    context->value.sets = 0;
    context->value.last = -1;
    IfElse(context, true);
    CHECK(context->value.sets == 1);
    CHECK(context->value.last == 11);
    context->value.sets = 0;
    context->value.last = -1;
    IfElse(context, false);
    CHECK(context->value.sets == 1);
    CHECK(context->value.last == 12);

    if (failures)
        return 1;
    std::printf("value set macros: OK\n");
    return 0;
}
"""


def read(path):
    return path.read_text(encoding="utf-8").replace("\r\n", "\n")


def logical_lines(text):
    result = []
    current = ""
    for line in text.split("\n"):
        current = line if not current else current + "\n" + line
        if not line.rstrip().endswith("\\"):
            result.append(current)
            current = ""
    if current:
        result.append(current)
    return result


def macro(text, name):
    for block in logical_lines(text):
        if block.startswith("#define " + name + "("):
            return block
    raise AssertionError(f"#define {name} not found")


def function_body(text, signature):
    start = text.index(signature)
    brace = text.index("{", start)
    depth = 0
    for pos in range(brace, len(text)):
        if text[pos] == "{":
            depth += 1
        elif text[pos] == "}":
            depth -= 1
            if depth == 0:
                return text[start:pos + 1]
    raise AssertionError(signature)


class ValueSetWiring(unittest.TestCase):
    def test_set_macros_check_the_value_before_set(self):
        text = read(MACROS)
        for name in ("SET_AI_VALUE", "SET_AI_VALUE2"):
            block = macro(text, name)
            set_at = block.find("->Set(")
            self.assertGreaterEqual(set_at, 0, name)
            self.assertEqual(block.count("->Set("), 1, name)
            check_at = block.find("if (")
            self.assertGreaterEqual(check_at, 0, name)
            self.assertLess(check_at, set_at, name)
            self.assertIn("GetValue<type>", block[:set_at], name)
            self.assertIsNone(re.search(r"GetValue<[^>]+>\([^)]*\)\s*->\s*Set", block), name)

    def test_handle_set_value_uint32_parses_without_stoi(self):
        source = read(DEBUG)
        self.assertIn('#include "playerbot/ChatLinkScan.h"', source)
        body = function_body(source, "bool DebugAction::HandleSetValueUInt32(")
        self.assertNotIn("stoi(", body)
        self.assertIn("ai::chatlink::ParseUnsigned(", body)
        self.assertIn("That value cannot be set.", body)
        before = body[:body.index("text.substr(14)")]
        self.assertRegex(before, r"text\.(?:size|length)\(\)\s*(?:<=|<)\s*14|14\s*(?:>=|>)\s*text\.(?:size|length)\(\)")

    def test_set_macros_behave_with_a_fake_context(self):
        macros = "\n".join(macro(read(MACROS), name) for name in ("SET_AI_VALUE", "SET_AI_VALUE2"))
        code = HARNESS.replace("@MACROS@", macros)
        with tempfile.TemporaryDirectory() as tmp:
            exe = str(pathlib.Path(tmp) / "value_set")
            built = subprocess.run(
                ["g++", "-std=c++17", "-Wall", "-Wextra", "-x", "c++", "-", "-o", exe],
                input=code, text=True, capture_output=True)
            self.assertEqual(0, built.returncode, built.stdout + built.stderr)
            ran = subprocess.run([exe], capture_output=True, text=True)
            self.assertEqual(0, ran.returncode, ran.stdout + ran.stderr)


if __name__ == "__main__":
    unittest.main()
