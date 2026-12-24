#!/usr/bin/env python3
"""Wiring of the travel request gate: a request row does not read its need while a trip runs, unless it can replace the
trip or its question keeps something warm (ai/playerbot/policy/travel/TravelRequestGatePolicy.h).

  * both row loops of TravelStrategy build their trigger through TravelRowTrigger;
  * the `travel request` trigger reads "travel target active" before the need, and both contexts register it;
  * the policy test lists exactly the request rows of the strategy;
  * the refusal the gate relies on stands: a running trip refuses a request in isUseful, except an order's own leg and the
    parked vendor errand.

Run: python3 -m unittest forever/tools/test_travel_request_gate_wiring.py
"""
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as handle:
        return handle.read()


def without_comments(text):
    return re.sub(r"//[^\n]*", "", text)


PURPOSE = {"Grind": 1 << 12, "AH": 1 << 10, "Vendor": 1 << 9, "Repair": 1 << 8, "Mail": 1 << 11,
           "GatherMining": 1 << 15, "GatherHerbalism": 1 << 16, "GatherFishing": 1 << 17, "Boss": 1 << 13,
           "Explore": 1 << 18, "GenericRpg": 1 << 6}


class TravelRequestGateWiring(unittest.TestCase):
    def strategy_rows(self):
        text = without_comments(read("ai/playerbot/strategy/generic/TravelStrategy.cpp"))
        purposes = text[text.index("PurposeActions ="):text.index("for (auto& [condition, purpose, relevance]")]
        strings = text[text.index("StringActions ="):text.index("for (auto& [trigger, action, relevance]")]
        rows = ["request travel target::%d" % PURPOSE[name]
                for name in re.findall(r"TravelDestinationPurpose::(\w+),", purposes)]
        rows += [action for action in re.findall(r'",\s*"((?:request|refresh|choose)[^"]*)"', strings)
                 if action.startswith("request ")]
        return rows

    def test_rows_build_their_trigger_through_the_gate(self):
        text = without_comments(read("ai/playerbot/strategy/generic/TravelStrategy.cpp"))
        self.assertEqual(2, len(re.findall(r"ai::TravelRowTrigger\(", text)),
                         "the request rows still read their needs while a trip runs: a row loop does not build its "
                         "trigger through TravelRowTrigger")

    def test_trigger_reads_the_trip_first_and_is_registered(self):
        triggers = without_comments(read("ai/playerbot/strategy/triggers/GenericTriggers.h"))
        value = triggers[triggers.index("class ValueTrigger"):]
        value = value[:value.index("};")]
        self.assertIn("name = this->qualifier;", value, "the event must carry the value's name, as `val` does")
        self.assertIn("AI_VALUE(bool, qualifier)", value, "a check must read the stored qualifier without a copy")
        self.assertNotIn("getQualifier()", value)
        body = triggers[triggers.index("class TravelRequestTrigger"):]
        body = body[:body.index("};")]
        self.assertIn("TravelRequestWanted(", body)
        self.assertIn("AI_VALUE(bool, qualifier)", body)
        self.assertNotIn("getQualifier()", body)
        self.assertLess(body.index('"travel target active"'), body.index("AI_VALUE(bool, qualifier"))
        for path in ("ai/playerbot/strategy/triggers/TriggerContext.h", "forever/src/slice/SliceAiObjectContext.cpp"):
            self.assertRegex(read(path), r'creators\["travel request"\] = .*new TravelRequestTrigger\(ai\)', path)

    def test_policy_test_lists_the_rows_of_the_strategy(self):
        source = read("tools/test_travel_request_gate_policy.cpp")
        listed = source[source.index("// ROWS BEGIN"):source.index("// ROWS END")]
        self.assertEqual(sorted(self.strategy_rows()), sorted(re.findall(r'"(request [^"]+)"', listed)))

    def test_a_running_trip_still_refuses_in_the_action(self):
        text = without_comments(read("ai/playerbot/strategy/actions/ChooseTravelTargetAction.cpp"))
        useful = text[text.index("bool RequestTravelTargetAction::isUseful()"):]
        block = useful[useful.index('AI_VALUE(bool, "travel target active") && !VendorErrandWhileParked'):]
        block = block[:block.index("One vendor journey") if "One vendor journey" in block else block.index("VENDOR")
                      if "VENDOR" in block else block.index("VendorTripSuppressedByRecentTrip")]
        self.assertEqual(1, len(re.findall(r"return true;", block)), "only an order's leg may replace a running trip")
        self.assertIn("IsGuildOrderTravelName(getQualifier())", block)


if __name__ == "__main__":
    unittest.main()
