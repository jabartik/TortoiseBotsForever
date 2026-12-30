#!/usr/bin/env python3
"""Wiring pin for the breath watchdog's proof row.

A live run showed three bots dead of the environment near Blackfathom Deeps' first pool and no BreathWatchDue row in
bot_events.csv, so the open question was whether the watchdog is evaluated for a run member at all or whether the bots
simply had air. The trigger now writes BreathWatchSeen once per bot per 30 s whenever it reaches a bot under water,
whatever its breath and whether the water is deep enough for the surfacing rule. These checks pin that the row sits
before every early return that could hide a bot, that the throttle is the pure rule, and that the clock survives the
value's copy and clear.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SLICE = ROOT / "forever" / "src" / "slice" / "SliceBossTactics.cpp"
AI = ROOT / "ai/playerbot/PlayerbotAI.cpp"
MOVES = ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp"
POLICY = ROOT / "ai" / "playerbot" / "policy" / "move" / "BotSwimPolicy.h"
LAST_MOVE = ROOT / "ai" / "playerbot" / "strategy" / "values" / "LastMovementValue.h"


def function_body(source, signature_regex):
    m = re.search(signature_regex, source)
    assert m, f"function not found: {signature_regex}"
    start = source.index("{", m.end() - 1 if source[m.end() - 1] == "{" else m.end())
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class BreathWatchWiring(unittest.TestCase):
    def setUp(self):
        self.slice = SLICE.read_text()
        self.body = function_body(self.slice, r"bool BreathWatchTrigger::IsActive\(\)")

    def test_the_trigger_is_in_both_engines(self):
        dungeon = function_body(self.slice, r"void DungeonStrategy::InitCombatTriggers\(std::list<TriggerNode\*>& triggers\)")
        self.assertIn('"breath low"', dungeon)
        self.assertIn('"surface for breath"', dungeon)
        non_combat = function_body(self.slice, r"void DungeonStrategy::InitNonCombatTriggers\(std::list<TriggerNode\*>& triggers\)")
        self.assertIn("InitCombatTriggers(triggers)", non_combat)

    def test_the_action_trigger_and_shore_share_the_breath_watch_gate(self):
        surface = function_body(MOVES.read_text(), r"bool ai::SurfaceForBreath\(")
        shore = function_body(AI.read_text(), r"bool PlayerbotAI::KeepTrackedShore\(\)")
        for name, caller, gate in (
            ("action", surface, "!reclaim && !BreathWatchEnabled(bot, surfaceSinceMs != 0)"),
            ("trigger", self.body, "!ai::BreathWatchEnabled(bot, false)"),
            ("shore", shore, "ai::BreathWatchEnabled(bot, movement.breathSurfaceSinceMs != 0)"),
        ):
            with self.subTest(name=name):
                self.assertIn(gate, caller)
                self.assertNotIn("DungeonRunSwimOn", caller)

    def test_the_seen_row_sits_before_every_return_that_could_hide_a_bot(self):
        seen = self.body.index('"BreathWatchSeen"')
        self.assertLess(self.body.index("if (!bot->IsUnderWater())"), seen)      # a bot under water is the trigger's subject
        self.assertNotIn("if (!deep)", self.body)                                 # the depth probe gates nothing (see below)
        self.assertLess(seen, self.body.index("SPELL_AURA_WATER_BREATHING"))     # whatever its breath (water breathing included)
        self.assertLess(seen, self.body.index("if (due)"))
        self.assertLess(seen, self.body.index("BreathWatchDue("))

    def test_the_row_is_the_pure_rule_and_carries_the_read_breath(self):
        self.assertIn("ai::BotSwimPolicy::BreathSeenDue(true, nowMs, lastMove.breathSeenLogMs)", self.body)
        self.assertIn('"breath=" + std::to_string(bot->GetMirrorTimerLeft(BREATH_TIMER)) + "ms"', self.body)
        self.assertIn('deep ? "deep=1" : "deep=0"', self.body)
        self.assertIn("lastMove.breathSeenLogMs = nowMs ? nowMs : 1", self.body)

    def test_the_decision_does_not_hang_on_the_depth_probe(self):
        # Live: the probe read "not deep" for every bot of a model-only dungeon (no map grid), while the same bots stood under water at
        # 0 ms of breath: 38 rows, deep=0, no Due row, nine environment deaths. The bot's under-water state (checked first) is what
        # runs the breath timer; the probe may not veto the rule.
        self.assertIn("if (!bot->IsUnderWater())", self.body)
        self.assertNotRegex(self.body, r"if \([^)]*\bdeep\b")
        # The row carries what the next run needs to tell a wrong read from a dark-water fatigue death.
        for field in ("read=%d", "level=%.1f", "floor=%.1f", "hazard=%d", "fatigue=%dms"):
            self.assertIn(field, self.body)
        self.assertIn("bot->GetMirrorTimerLeft(FATIGUE_TIMER)", self.body)

    def test_the_throttle_is_a_pure_window(self):
        policy = POLICY.read_text()
        self.assertIn("inline bool BreathSeenDue(bool underWater, std::uint32_t nowMs, std::uint32_t lastSeenMs)", policy)
        self.assertIn("nowMs - lastSeenMs >= kBreathSeenMs", policy)
        self.assertIn("constexpr std::uint32_t kBreathSeenMs = 30000;", policy)

    def test_the_clock_survives_copy_and_clear(self):
        source = LAST_MOVE.read_text()
        self.assertIn("uint32 breathSeenLogMs = 0;", source)
        self.assertIn("breathSeenLogMs = other.breathSeenLogMs;", source)
        clear = function_body(source, r"void clear\(\)")
        self.assertNotIn("breathSeenLogMs", clear)   # a move's clear must not restart the row's window


if __name__ == "__main__":
    unittest.main()
