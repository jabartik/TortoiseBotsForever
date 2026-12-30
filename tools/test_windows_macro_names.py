#!/usr/bin/env python3
"""No new C++ variable, parameter or function named like a macro of the Windows headers (near, far, min, max, small,
interface, IN, OUT, ERROR, DELETE): windows.h replaces the name and the Windows build of the module breaks.

Text only, no compiler. Run: python3 tools/test_windows_macro_names.py
"""
import collections
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
FOLDERS = ("ai", "runtime", "forever/src")
NAMES = "near|far|min|max|small|interface|IN|OUT|ERROR|DELETE"
NOT_A_TYPE = {"return", "else", "case", "goto", "throw", "delete", "new", "co_return", "co_yield", "and", "or", "not",
              "sizeof", "do", "typedef", "defined"}
STRIP = re.compile(r"""//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'""", re.S)
# A type (with template arguments), then the name, then what may follow a declared name.
DECL = re.compile(r"(?<![\w.:])([A-Za-z_]\w*(?:::\w+)*(?:<[^;(){}<>]*(?:<[^;(){}<>]*>)?[^;(){}<>]*>)?)"
                  r"(?:[ \t]*[*&]+[ \t]*|[ \t]+)(" + NAMES + r")\b[ \t]*(?=[=;,)({\[]|:(?!:))")
BINDING = re.compile(r"\bauto\b[^;=\[\n]*\[([^\]\n]*)\]")

# The uses dev already has. Do not add to this list: rename the new one. (A renamed old one may leave it.)
PINNED = {
    ("ai/playerbot/PlayerbotAI.cpp", "min"): 2,
    ("ai/playerbot/TravelNode.cpp", "min"): 1,
    ("ai/playerbot/WorldSquare.h", "min"): 1,
    ("ai/playerbot/policy/bg/BgQueuePolicy.h", "max"): 1,
    ("ai/playerbot/policy/bg/BgQueuePolicy.h", "min"): 1,
    ("ai/playerbot/policy/combat/AreaSpellSafetyPolicy.h", "max"): 2,
    ("ai/playerbot/strategy/Queue.cpp", "max"): 2,
    ("ai/playerbot/strategy/actions/ChooseRpgTargetAction.cpp", "max"): 1,
    ("ai/playerbot/strategy/actions/ChooseRpgTargetAction.h", "max"): 1,
    ("ai/playerbot/strategy/actions/DebugMiscCommands.cpp", "min"): 1,
    ("ai/playerbot/strategy/actions/LootAction.cpp", "max"): 1,
    ("forever/src/TbBotMgr.cpp", "far"): 1,
    ("forever/src/TbDashboard.cpp", "max"): 1,
    ("forever/src/TbScripts.cpp", "max"): 1,
    ("forever/src/host/TbAddonInfo.cpp", "near"): 1,
    ("forever/src/host/TbAltLevelZonePure.h", "near"): 1,
    ("forever/src/host/TbHostAltLevelZone.cpp", "near"): 2,
    ("forever/src/host/TbHostQuestOffer.cpp", "far"): 1,
    ("forever/src/host/TbOrders.cpp", "near"): 1,
    ("forever/src/host/TbPartyState.cpp", "max"): 1,
    ("forever/src/host/TbPet.cpp", "max"): 1,
    ("forever/src/host/TbSnapshotPure.h", "max"): 1,
    ("forever/src/host/TbSnapshotPure.h", "min"): 1,
    ("forever/src/host/cmd/TbCmdFeeds.cpp", "near"): 2,
    ("forever/src/host/cmd/TbCmdFeedsPure.h", "near"): 1,
    ("forever/src/host/run/TbRun.cpp", "far"): 1,
    ("forever/src/host/run/TbRunFacts.cpp", "near"): 3,
    ("forever/src/host/run/TbRunFactsPure.h", "near"): 1,
    ("forever/src/host/run/TbRunSneak.cpp", "near"): 2,
    ("runtime/CommanderTelemetry.h", "max"): 3,
    ("runtime/DungeonMobTelemetry.h", "max"): 2,
    ("runtime/MemberParticipationPolicy.h", "max"): 1,
    ("runtime/RaidTelemetry.h", "max"): 1,
    ("runtime/WhyTracePolicy.h", "max"): 2,
    ("runtime/policy/ah/AhBotServicePolicy.h", "max"): 1,
    ("runtime/policy/ah/AhBotServicePolicy.h", "min"): 1,
    ("runtime/policy/provision/ProfessionSnapshotPolicy.h", "max"): 1,
}


def declared(source):
    """(line number, name) of every declaration of one of the names."""
    text = STRIP.sub(lambda m: "\n" * m.group(0).count("\n") or " ", source)
    found = []
    for number, line in enumerate(text.split("\n"), 1):
        found += [(number, m.group(2)) for m in DECL.finditer(line) if m.group(1) not in NOT_A_TYPE]
        for m in BINDING.finditer(line):
            found += [(number, name) for name in re.findall(r"\b(?:" + NAMES + r")\b", m.group(1))]
    return found


class WindowsMacroNames(unittest.TestCase):
    def test_the_detector_finds_declarations_and_nothing_else(self):
        for code in ("bool const near = x;", "void f(int small);", "int max(int a, int b);", "std::vector<int> far;",
                     "Unit* IN = nullptr;", "for (auto const& interface : list)", "auto const [near, rest] = two();",
                     "uint32 ERROR{0};", "float DELETE[3];", "void g(Out& OUT)"):
            self.assertTrue(declared(code), code)
        for code in ("return near;", "x = std::max(a, b);", "y = box.min(a);", "// bool near = x;",
                     "log(\"the far side\");", "case ERROR:", "v = Kind::ERROR;", "bool nearby = x;", "a = b ? IN : OUT;"):
            self.assertEqual(declared(code), [], code)

    def test_no_new_declaration_takes_a_windows_macro_name(self):
        seen = collections.defaultdict(list)
        for folder in FOLDERS:
            for path in sorted((ROOT / folder).rglob("*")):
                if path.suffix in (".cpp", ".h"):
                    name_of = path.relative_to(ROOT).as_posix()
                    for number, name in declared(path.read_text(encoding="utf-8", errors="replace")):
                        seen[(name_of, name)].append(number)
        new = ["%s: `%s` (lines %s)" % (path, name, ", ".join(map(str, lines)))
               for (path, name), lines in sorted(seen.items()) if len(lines) > PINNED.get((path, name), 0)]
        self.assertEqual(new, [], "a Windows header macro as an identifier: rename it")


if __name__ == "__main__":
    unittest.main()
