"""A player without a running bot AI (a headless commander, a bot with its engine off, a real player) has no values to
read: PAI_VALUE on it dereferences null. And a poll outside the map update reads a cast's target by guid."""
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
ATTACKERS = ROOT / "ai/playerbot/strategy/values/AttackersValue.cpp"
MACROS = ROOT / "ai/playerbot/strategy/ValueMacros.h"
COMBAT_CMD = ROOT / "forever/src/host/cmd/TbCmdCombat.cpp"
GET_AI = "PlayerbotAIStorage::Instance().GetAI(player)"

# The shipped block of IgnoreTarget and the shipped macros, over stand-ins that hold what the block reads.
HARNESS = r"""
#include <cassert>
#include <string>
struct Player {};
template <class T> struct Value { T value; T Get() { return value; } };
struct AiObjectContext
{
    Value<bool> traveling{false};
    Value<float> distance{0.0f};
    template <class T> Value<bool>* GetValue(char const*) { return &traveling; }
    template <class T> Value<float>* GetValue(char const*, char const*) { return &distance; }
};
struct PlayerbotAI
{
    AiObjectContext* context = nullptr;
    Player* master = nullptr;
    bool activePlayerMaster = false;
    AiObjectContext* GetAiObjectContext() { return context; }
    Player* GetMaster() { return master; }
    bool HasActivePlayerMaster() { return activePlayerMaster; }
};
struct PlayerbotAIStorage
{
    Player* bot = nullptr;
    PlayerbotAI* ai = nullptr;
    static PlayerbotAIStorage& Instance() { static PlayerbotAIStorage storage; return storage; }
    PlayerbotAI* GetAI(Player* player) { return player && player == bot ? ai : nullptr; }
};
struct { float reactDistance = 150.0f; } sPlayerbotAIConfig;
@MACROS@
bool Ignored(PlayerbotAI* ai)
{
@BLOCK@
    return false;
}
int main()
{
    Player master;
    PlayerbotAI bot;
    assert(!Ignored(&bot));
    bot.master = &master;
    // A real player as master: the block is not entered.
    bot.activePlayerMaster = true;
    assert(!Ignored(&bot));
    // A master without a bot AI: nothing is read and nothing is ignored.
    bot.activePlayerMaster = false;
    assert(!Ignored(&bot));
    // A master with a bot AI: as before.
    AiObjectContext context;
    PlayerbotAI masterAi;
    masterAi.context = &context;
    PlayerbotAIStorage::Instance().bot = &master;
    PlayerbotAIStorage::Instance().ai = &masterAi;
    assert(!Ignored(&bot));
    context.distance.value = 200.0f;
    assert(!Ignored(&bot));
    context.traveling.value = true;
    assert(Ignored(&bot));
    context.distance.value = 100.0f;
    assert(!Ignored(&bot));
    return 0;
}
"""


def read(path):
    return path.read_text().replace("\r\n", "\n")


def unguarded(source):
    """The PAI_VALUE statements on `player` that no condition around them, and no early exit before them, has
    checked for a bot AI."""
    code = re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"',
                  lambda m: '""' if m.group(0).startswith('"') else "\n" * m.group(0).count("\n"), source, flags=re.S)
    code = re.sub(r"(?m)^[ \t]*#.*$", "", code)
    bad, chunk, parens, line = [], "", 0, 1
    scopes = [{"header": "", "aliases": set(), "checked": False}]
    for ch in code:
        line += ch == "\n"
        parens += (ch in "([") - (ch in ")]")
        if parens or ch not in "{};":
            chunk += ch
            continue
        text = " ".join(chunk.split())
        chunk = ""
        aliases = set().union(*(s["aliases"] for s in scopes))
        around = [s["header"] for s in scopes] + [text]
        checked = (any(s["checked"] for s in scopes)
                   or any(re.search(r"(?<![!\w])" + re.escape(GET_AI) + r"(?!->)", t) for t in around)
                   or any(re.match(r"(else )?if \(" + a + r"\b", t) for t in around for a in aliases))
        if re.search(r"\bP(AI|HAS_AI)_VALUE2?\(", text) and not checked:
            bad.append((line, text))
        alias = re.search(r"(\w+) = " + re.escape(GET_AI) + "$", text)
        if alias:
            scopes[-1]["aliases"].add(alias.group(1))
        if any(re.match(r"if \(!" + a + r"\) (continue|return\b)", text) for a in aliases):
            scopes[-1]["checked"] = True
        if ch == "{":
            scopes.append({"header": text, "aliases": set(), "checked": False})
        elif ch == "}" and len(scopes) > 1:
            scopes.pop()
    return bad


class MasterWithoutBotAi(unittest.TestCase):
    def test_a_master_without_a_bot_ai_is_not_read(self):
        source = read(ATTACKERS)
        body = source.split("bool AttackersValue::IgnoreTarget(", 1)[1]
        start = body.index("        if (ai->GetMaster() && !ai->HasActivePlayerMaster())")
        block = body[start:body.index("\n        }\n", start) + len("\n        }\n")]
        macros = "\n".join(line for line in read(MACROS).split("\n") if re.match(r"#define PAI_VALUE2?\(", line))
        with tempfile.TemporaryDirectory() as tmp:
            exe = str(Path(tmp) / "rule")
            subprocess.run(["g++", "-std=c++17", "-x", "c++", "-", "-o", exe], text=True, check=True,
                           input=HARNESS.replace("@MACROS@", macros).replace("@BLOCK@", block))
            subprocess.run([exe], check=True)

    def test_every_value_read_of_another_player_is_checked(self):
        self.assertEqual(unguarded(read(ATTACKERS)), [])

    def test_the_scan_sees_an_unchecked_read(self):
        unchecked = """
void F()
{
    if (ai->GetMaster())
    {
        Player* player = ai->GetMaster();
        if (PAI_VALUE(bool, "x"))
            return;
    }
    PlayerbotAI* other = PlayerbotAIStorage::Instance().GetAI(player);
    if (other) { Note(); }
    Read(PAI_VALUE(bool, "y"));
}
"""
        self.assertEqual(len(unguarded(unchecked)), 2)

    def test_the_cast_poll_looks_the_target_up_by_guid(self):
        poll = read(COMBAT_CMD).split("service.NoteEnemyCast(", 1)[0]
        self.assertIn("ObjectAccessor::GetUnit(*unit, spell->m_targets.GetUnitTargetGUID())", poll[-600:])
        self.assertNotIn("m_targets.GetUnitTarget()", poll)


if __name__ == "__main__":
    unittest.main()
