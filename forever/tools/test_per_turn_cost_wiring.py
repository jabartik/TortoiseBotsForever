#!/usr/bin/env python3
"""The per-turn savings stay in place: the racial rows of the bot's race only, the bag set only when the bags changed,
the action text only for a reader, no failure key while nothing failed, and the repair cost's refresh interval set.

Run: python3 forever/tools/test_per_turn_cost_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text(encoding="utf-8", errors="replace")


def body(source, signature):
    start = source.index(signature)
    brace = source.index("{", start)
    depth = 0
    for i in range(brace, len(source)):
        depth += {"{": 1, "}": -1}.get(source[i], 0)
        if depth == 0:
            return source[brace:i + 1]
    raise AssertionError(signature)


class PerTurnCost(unittest.TestCase):
    def test_every_racial_row_is_gated_on_the_race(self):
        rows = body(text("ai/playerbot/strategy/generic/RacialsStrategy.cpp"), "void RacialsStrategy::InitNonCombatTriggers(")
        rows = re.sub(r"/\*.*?\*/", "", rows, flags=re.S)
        pushed = re.findall(r'if \(own\("([^"]+)"\)\)\s*triggers\.push_back\(new TriggerNode\(\s*"([^"]+)"', rows)
        self.assertEqual(rows.count("triggers.push_back("), len(pushed))
        self.assertEqual([], [p for p in pushed if p[0] != p[1]])
        self.assertIn("RacialRowApplies(race, row)", rows)

    def test_unchanged_bags_build_no_set(self):
        poll = body(text("forever/src/host/TbLootHelpers.h"), "inline void PollItemPush(")
        self.assertLess(poll.index("if (!BagPollNeeded("), poll.index("std::set<ObjectGuid> live;"))
        self.assertIn("memo.bagSettled = item == added.back();", poll)

    def test_the_action_text_is_formatted_for_a_reader_only(self):
        log = body(text("ai/playerbot/strategy/Engine.cpp"), "void Engine::LogAction(")
        self.assertLess(log.index("if (!logged && !ai->ActionTextAsked())"), log.index("vsnprintf("))
        remote = body(text("ai/playerbot/PlayerbotAI.cpp"), "std::string PlayerbotAI::HandleRemoteCommand(")
        self.assertLess(remote.index("NoteActionTextAsked();"), remote.index("return currentEngine->GetLastAction();"))
        trace = text("runtime/RunTrace.cpp")
        self.assertLess(trace.index("ai->NoteActionTextAsked();"), trace.index("engine->GetLastAction()"))

    def test_no_failure_key_while_nothing_failed(self):
        check = body(text("ai/playerbot/strategy/Engine.cpp"), "bool Engine::IsFailureBackedOff(")
        self.assertLess(check.index("!actionFailures.Size()"), check.index("FailureKey("))


    def test_a_direct_trigger_check_keeps_its_name_for_the_watchdog(self):
        value = body(text("ai/playerbot/strategy/values/EngineValues.cpp"), "bool TriggerActiveValue::Calculate()")
        self.assertLess(value.index('perfguard::ScopedWork perfWork("engine", "triggers.isactive", name.c_str());'),
                        value.index("trigger->Check()"))

    def test_the_repair_costs_have_an_interval(self):
        values = text("ai/playerbot/strategy/values/BudgetValues.h")
        self.assertIn('MaxGearRepairCostValue(PlayerbotAI* ai) : RepairCostValue(ai, "max repair cost", 60)', values)
        self.assertIn('MinRepairCostValue(PlayerbotAI* ai) : RepairCostValue(ai, "min repair cost", 60)', values)


if __name__ == "__main__":
    unittest.main()
