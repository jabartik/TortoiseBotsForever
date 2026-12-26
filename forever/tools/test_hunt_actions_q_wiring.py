#!/usr/bin/env python3
"""Crash-guard pins for the Q-Z strategy actions (rpg target cleanup, chat parsing).

The engine and chat side cannot run without a server, so these pin the guards in the sources:
  1 RpgUseAction::ActionName checks the live game object before reading its type
  2 RpgHelper::setFacing checks the unit before facing it
  3 RpgHelper::resetFacing checks the creature before restoring its spawn facing
  4 SetValueAction parses its numbers without throwing on a long digit run
  5 SetWaitForAttackTimeAction parses its number without throwing on a long digit run
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
ACTIONS = ROOT / "ai" / "playerbot" / "strategy" / "actions"


def read(name):
    return (ACTIONS / name).read_text(encoding="utf-8")


def method_body(text, start_marker, end_marker=None):
    start = text.index(start_marker)
    if end_marker is None:
        return text[start:text.index("\n}", start)]
    return text[start:text.index(end_marker, start)]


class RpgTargetGuards(unittest.TestCase):
    def test_rpg_use_checks_the_game_object_before_its_type(self):
        body = method_body(read("RpgSubActions.h"), "class RpgUseAction : public RpgSubAction",
                           "class RpgSpellAction")
        action_name = body[body.index("std::string ActionName()"):body.index("virtual Event ActionEvent")]
        self.assertNotIn("GetGameObject(bot->GetInstanceId())->GetGoType()", action_name)
        self.assertIn("GameObject* const go = rpg->guidP().GetGameObject(bot->GetInstanceId());", action_name)
        self.assertIn('go && go->GetGoType() == GAMEOBJECT_TYPE_CHEST ? "add all loot" : "use"', action_name)

    def test_rpg_set_facing_requires_the_unit(self):
        body = method_body(read("RpgSubActions.cpp"), "void RpgHelper::setFacing(",
                           "void RpgHelper::resetFacing(")
        self.assertIn("if (!unit || unit->isMoving())", body)

    def test_rpg_reset_facing_requires_the_creature(self):
        body = method_body(read("RpgSubActions.cpp"), "void RpgHelper::resetFacing(",
                           "void RpgHelper::setDelay(")
        self.assertIn("if (!unit || unit->isMoving())", body)


class ChatNumberParsing(unittest.TestCase):
    def test_set_value_parses_without_throwing(self):
        text = read("SetValueAction.cpp")
        self.assertNotIn("stoi(", text)
        self.assertEqual(text.count("ai::chatlink::ParseSigned(value, parsed)"), 3)

    def test_wait_for_attack_time_parses_without_throwing(self):
        body = method_body(read("ValueActions.cpp"), "bool SetWaitForAttackTimeAction::Execute(",
                           "bool SetFollowTargetAction::Execute(")
        self.assertNotIn("stoi(", body)
        self.assertIn("ai::chatlink::ParseSigned(newTimeStr, newTime)", body)


if __name__ == "__main__":
    unittest.main()
