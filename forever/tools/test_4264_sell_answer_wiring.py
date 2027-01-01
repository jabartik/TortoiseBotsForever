#!/usr/bin/env python3
"""Wiring pins for #4264: a refused whisper or party-chat sell order gets an answer.

`.bot sell` and the addon sell intent answer "Only the owner or hirer can order
a bot to sell."; the whisper and party-chat forms reach the sell action, which
dropped a non-owner order without a word. The action must whisper the orderer
that same sentence, at most once in 10 seconds per bot.

Run: python3 -m unittest forever/tools/test_4264_sell_answer_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SELL_CPP = (ROOT / "ai/playerbot/strategy/actions/SellAction.cpp").read_text(encoding="utf-8")
ADDON_ACTIONS = (ROOT / "forever/src/host/TbAddonActions.cpp").read_text(encoding="utf-8")
SENTENCE = "Only the owner or hirer can order a bot to sell."


def body(text, signature):
    start = text.index(signature)
    depth = 0
    for k in range(text.index("{", start), len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[start:k + 1]
    raise AssertionError(signature)


class RefusedChatSellAnswers(unittest.TestCase):
    def setUp(self):
        execute = body(SELL_CPP, "bool SellAction::Execute(Event& event)")
        start = execute.index("if (event.IsPlayerOrder()")
        self.block = execute[start:execute.index("return false;", start) + len("return false;")]

    def test_the_orderer_hears_the_same_sentence_as_bot_sell(self):
        self.assertIn(f'"{SENTENCE}"', ADDON_ACTIONS)
        self.assertIn(f'TellPlayer(owner, "{SENTENCE}")', self.block)
        self.assertLess(self.block.index("MayOrderSell("), self.block.index("TellPlayer("))

    def test_the_sentence_goes_to_the_player_who_ordered(self):
        self.assertIn("Player* const owner = event.GetOwner();", self.block)
        self.assertNotIn("GetMaster()", self.block)

    def test_the_answer_runs_at_most_once_in_ten_seconds_per_bot(self):
        check = re.search(r'AI_VALUE2\(time_t, "manual time", "([^"]+)"\)\s*<=\s*time\(0\)', self.block)
        self.assertIsNotNone(check, "the refusal needs a manual-time check before answering")
        key = check.group(1)
        set_line = f'SET_AI_VALUE2(time_t, "manual time", "{key}", time(0) + 10);'
        self.assertIn(set_line, self.block)
        self.assertLess(self.block.index(check.group(0)), self.block.index(set_line))
        self.assertLess(self.block.index(check.group(0)), self.block.index("TellPlayer("))
        self.assertLess(self.block.index(set_line), self.block.index("return false;"))


if __name__ == "__main__":
    unittest.main()
