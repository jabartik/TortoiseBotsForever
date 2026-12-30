#!/usr/bin/env python3
"""Wiring pins for the `say it` chat command: a party-chat or whispered `say it` makes each bot that hears it say the
old TortoiseBots line "wth this is bs" in /say.

The engine cannot run without a server, so these pin the chain in the source:

  1 ChatTriggerContext maps the word `say it` to a ChatCommandTrigger, and the chat handler strategy passes it through
    (ChatCommandHandlerStrategy `supported`), so the whole line wins over a shorter `say` prefix
  2 ChatActionContext creates SayItAction, which says through PlayerbotAI::Say with the host line only
  3 the action and the host line both refuse while TortoiseBots.Chat.Say is 0, the existing default
  4 the command skips the say rows' 30 s window and never touches `last said`, but has its own 10 s floor per bot and a
    dead bot stays silent (review of 9922cba08)
  5 the catalog carries tb_say_it as enUS text with the other locale cells empty
  6 the slice generator joins SAYIT_KEYS once and the generated context registers the action and the trigger
  7 `say` is in no permission list, so the word fails closed to Owner or GM (only your own bots obey it)
  8 the player docs name the word, its tier and the switch

    python3 forever/tools/test_say_it_wiring.py
"""
import pathlib
import re
import subprocess
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
read = lambda rel: (ROOT / rel).read_text(encoding="utf-8")

TRIGGERS = read("ai/playerbot/strategy/triggers/ChatTriggerContext.h")
ACTIONS = read("ai/playerbot/strategy/actions/ChatActionContext.h")
STRATEGY = read("ai/playerbot/strategy/generic/ChatCommandHandlerStrategy.cpp")
SAY_H = read("ai/playerbot/strategy/actions/SayAction.h")
SAY_CPP = read("ai/playerbot/strategy/actions/SayAction.cpp")
HOST_H = read("forever/src/host/TbBotSay.h")
HOST_CPP = read("forever/src/host/TbBotSay.cpp")
PURE = read("forever/src/host/TbBotSayPure.h")
CATALOG = read("forever/src/host/TbTextCatalog.h")
GEN = read("forever/tools/slice_gen_context.py")
CONTEXT = read("forever/src/slice/SliceAiObjectContext.cpp")
AUTH = read("ai/playerbot/PlayerbotAI.cpp")
WHISPERS = read("docs/play/commands/whispers.md")


def function(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}\n", start)]


class SayItWiring(unittest.TestCase):
    def test_word_reaches_the_trigger(self):
        self.assertIn('creators["say it"] = [](PlayerbotAI* ai) { return new ChatCommandTrigger(ai, "say it"); };', TRIGGERS)
        self.assertIn('supported.push_back("say it");', STRATEGY)

    def test_action_says_the_host_line(self):
        self.assertIn('creators["say it"] = [](PlayerbotAI* ai) { return new SayItAction(ai); };', ACTIONS)
        self.assertIn('SayItAction(PlayerbotAI* ai) : Action(ai, "say it") {}', SAY_H)
        execute = function(SAY_CPP, "bool SayItAction::Execute(")
        self.assertIn("tbhost::botsay::SayItLine()", execute)
        self.assertIn("ai->Say(text)", execute)
        self.assertNotIn("SayToParty", execute)

    def test_switch_gates_action_and_line(self):
        self.assertIn("if (!tbhost::botsay::Enabled() || !bot->IsAlive())\n        return false;", function(SAY_CPP, "bool SayItAction::Execute("))
        self.assertIn("if (!tbhost::botsay::Enabled() || !bot->IsAlive())\n        return false;", function(SAY_CPP, "bool SayItAction::isUseful("))
        self.assertIn("std::string SayItLine();", HOST_H)
        line = function(HOST_CPP, "std::string SayItLine()")
        self.assertIn("if (!Enabled())\n        return std::string();", line)
        self.assertIn("pure::kSayItLine", line)
        self.assertIn('GetBoolDefault("TortoiseBots.Chat.Say", false, true)', HOST_CPP)  # default off

    def test_command_has_its_own_floor_not_the_say_window(self):
        # Review of 9922cba08: Say skips the core's flood checks and `do say it` can be chained, so the command keeps its
        # own per-bot floor, on its own stamp; the say rows' "last said" is never read or written.
        execute = function(SAY_CPP, "bool SayItAction::Execute(")
        self.assertIn('char const* const kSayItStamp = "say it said";', SAY_CPP)
        self.assertIn('GetValue<time_t>("manual time", kSayItStamp)', execute)
        self.assertIn("pure::kSayItCooldownSeconds", execute)
        self.assertLess(execute.index("MaySay("), execute.index("ai->Say(text)"))
        self.assertLess(execute.index("ai->Say(text)"), execute.index("stamp->Set(now);"))
        self.assertIn("inline constexpr std::int64_t kSayItCooldownSeconds = 10;", PURE)
        for name in ("bool SayItAction::Execute(", "bool SayItAction::isUseful("):
            self.assertNotIn("last said", function(SAY_CPP, name))

    def test_cooldown_refused_before_reaction_selection(self):
        useful = function(SAY_CPP, "bool SayItAction::isUseful(")
        self.assertIn('GetValue<time_t>("manual time", kSayItStamp)->Get()', useful)
        self.assertRegex(useful, r"return\s+TortoiseBots::botsay::pure::MaySay\(lastSaid \? lastSaid : -1, time\(nullptr\),\s*TortoiseBots::botsay::pure::kSayItCooldownSeconds\);")
        self.assertNotIn("->Set(", useful)
        self.assertNotIn("ai->Say(", useful)
        execute = function(SAY_CPP, "bool SayItAction::Execute(")
        self.assertIn("pure::MaySay(", execute)
        self.assertIn("pure::kSayItCooldownSeconds", execute)

    def test_a_dead_bot_stays_silent(self):
        # Review of 9922cba08: the core's own /say refuses a dead sender; Player::Say does not.
        self.assertIn("!bot->IsAlive()", function(SAY_CPP, "bool SayItAction::Execute("))
        self.assertIn("bot->IsAlive()", function(SAY_CPP, "bool SayItAction::isUseful("))

    def test_catalog_line(self):
        self.assertIn('inline constexpr char const* kSayItLine = "tb_say_it";', PURE)
        row = re.search(r'\{ "tb_say_it", \{ (.*?) \} \},', CATALOG)
        self.assertIsNotNone(row)
        cells = re.findall(r'"((?:[^"\\]|\\.)*)"', row.group(1))
        self.assertEqual(len(cells), 12)
        self.assertEqual(cells[0], "wth this is bs")
        self.assertEqual(cells[1:], [""] * 11)

    def test_slice_registers_it(self):
        self.assertIn('SAYIT_KEYS = {\n    "strategy": "",\n    "action": "say it",\n    "trigger": "say it",', GEN)
        join = GEN[GEN.index("KEYS = _join("):]
        join = join[:join.index("\n")]
        self.assertEqual(join.count("SAYIT_KEYS"), 1)
        self.assertIn('creators["say it"] = [](PlayerbotAI* ai) { return new SayItAction(ai); };', CONTEXT)
        self.assertIn('creators["say it"] = [](PlayerbotAI* ai) { return new ChatCommandTrigger(ai, "say it"); };', CONTEXT)
        check = subprocess.run([sys.executable, "forever/tools/slice_gen_context.py", "--check"], cwd=ROOT,
                               capture_output=True, text=True)
        self.assertEqual(check.returncode, 0, check.stdout + check.stderr)

    def test_word_fails_closed_to_owner(self):
        self.assertNotRegex(AUTH, r'word == "say"')
        self.assertIn("falls through to OwnerOrGm (fail closed)", AUTH)

    def test_player_docs(self):
        row = next(line for line in WHISPERS.splitlines() if line.startswith("| `say it` |"))
        self.assertIn("Owner or GM", row)
        self.assertIn("TortoiseBots.Chat.Say = 1", row)
        self.assertIn("wth this is bs", row)


if __name__ == "__main__":
    unittest.main()
