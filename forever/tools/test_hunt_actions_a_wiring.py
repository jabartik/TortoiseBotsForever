#!/usr/bin/env python3
"""Wiring checks for the A-F action crash-hunt repairs."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
ACTIONS = ROOT / "ai" / "playerbot" / "strategy" / "actions"


def function(text, signature):
    """The text of the function whose definition line contains `signature`."""
    start = text.index(signature)
    brace = text.index("{", start)
    depth = 0
    for i in range(brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[start:i + 1]
    raise AssertionError(signature)


class HuntActionsAWiring(unittest.TestCase):
    def test_report_travel_target_initializes_its_optional_old_destination(self):
        body = function((ACTIONS / "ChooseTravelTargetAction.cpp").read_text(),
                        "void ChooseTravelTargetAction::ReportTravelTarget")
        self.assertIn("TravelDestination* oldDestination = nullptr;", body)
        self.assertIn("if (!oldDestination ||", body)

    def test_debug_area_checks_the_missing_area_before_reading_it(self):
        body = function((ACTIONS / "DebugMiscCommands.cpp").read_text(),
                        "bool DebugAction::HandleArea")
        self.assertIn("AreaTableEntry const* area = point.GetArea();", body)
        self.assertIn("if (!area)\n        return false;", body)
        self.assertLess(body.index("if (!area)"), body.index("area->FactionGroupMask"))

    def test_debug_npc_checks_the_missing_area_before_reading_it(self):
        body = function((ACTIONS / "DebugMiscCommands.cpp").read_text(),
                        "bool DebugAction::HandleNPC")
        self.assertIn("AreaTableEntry const* area = guidP.GetArea();", body)
        self.assertIn("if (!area)\n        return false;", body)
        self.assertLess(body.index("if (!area)"), body.index("area->AreaName"))
        self.assertNotIn("guidP.GetArea()->", body)

    def test_debug_go_checks_the_missing_gameobject_template(self):
        body = function((ACTIONS / "DebugMiscCommands.cpp").read_text(),
                        "bool DebugAction::HandleGO")
        self.assertIn("GameObjectTemplate const* goTemplate = guidP.GetGameObjectTemplate();", body)
        self.assertIn("if (!goTemplate)\n        return false;", body)
        self.assertLess(body.index("if (!goTemplate)"), body.index("goTemplate->entry"))
        self.assertNotIn("guidP.GetGameObjectTemplate()->", body)

    def test_focus_travel_target_parses_each_qualifier_without_throwing(self):
        source = (ACTIONS / "ChooseTravelTargetAction.cpp").read_text()
        body = function(source, "bool FocusTravelTargetAction::Execute")
        self.assertNotIn("stoi(text)", body)
        self.assertIn("ParseSigned(text, questId)", body)
        self.assertIn("ParseSigned(qualifier, questId)", body)
        self.assertIn('#include "playerbot/ChatLinkScan.h"', source)

    def test_focus_travel_target_keeps_choice_for_an_unusable_number(self):
        source = (ACTIONS / "ChooseTravelTargetAction.cpp").read_text()
        body = function(source, "bool FocusTravelTargetAction::Execute")
        self.assertIn("ParseSigned(text, questId) && questId > 0", body)
        self.assertIn("ParseSigned(qualifier, questId) && questId > 0", body)
        guard = body.index("if (questIds.empty() && unusable)")
        stored = body.index('SET_AI_VALUE(focusQuestTravelList, "focus travel target", questIds)')
        self.assertLess(guard, stored)
        blocked = body[guard:stored]
        self.assertIn("I cannot read that quest number; my choice stays as it is.", blocked)
        self.assertIn("return false;", blocked)
        self.assertIn('out << "I will now do all quests.";', body[stored:])


if __name__ == "__main__":
    unittest.main()
