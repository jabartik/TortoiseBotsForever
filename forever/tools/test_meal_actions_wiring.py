#!/usr/bin/env python3
"""Wiring pins for DrinkAction/EatAction ration checks.

A bot with no usable drink/food in its bags and no item cheat must not queue
the meal action: Execute returns false before casting, and the engine does not
retry a real-player-master bot's failure, so the old behaviour looped a failing
action every tick. isUseful now refuses the action when the inventory item
list (the same filtered bag lookup Execute uses) is empty unless the item
cheat supplies the aura.

Run:
  python3 forever/tools/test_meal_actions_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = ROOT / "ai/playerbot/strategy/actions/UseItemAction.h"
MAGE_TRIGGERS = ROOT / "ai/playerbot/strategy/mage/MageTriggers.h"
GENERIC_TRIGGERS = ROOT / "ai/playerbot/strategy/triggers/GenericTriggers.h"
CONF = ROOT / "forever/conf/tortoisebots.conf.dist"


def function_body(text, marker):
    start = text.index(marker)
    brace = text.index("{", start)
    depth = 0
    for pos in range(brace, len(text)):
        if text[pos] == "{":
            depth += 1
        elif text[pos] == "}":
            depth -= 1
            if depth == 0:
                return text[brace:pos + 1]
    raise AssertionError("unbalanced braces for " + marker)


class MealActionWiring(unittest.TestCase):
    def test_drink_and_eat_useful_require_bag_item_or_cheat(self):
        text = SOURCE.read_text(encoding="utf-8")
        for cls, next_cls in (("class DrinkAction", "class EatAction"),
                              ("class EatAction", None)):
            block = text[text.index(cls):]
            if next_cls:
                block = block[:block.index(next_cls)]
            body = function_body(block, "bool isUseful() override")
            self.assertIn("!ai->HasCheat(BotCheatMask::item)", body, cls)
            self.assertIn('AI_VALUE2(std::list<Item*>, "inventory items", name).empty()', body, cls)
            seated = ("HasSeatedMeal(true)" if cls == "class DrinkAction" else "HasSeatedMeal(false)")
            self.assertIn("bot->IsSitState() && ai->" + seated, body, cls)
            self.assertLess(body.index(seated), body.index("inventory items"), cls)

    def test_eat_cc_mark_veto_precedes_seated_continuation(self):
        text = SOURCE.read_text(encoding="utf-8")
        eat = text[text.index("class EatAction"):]
        eat_body = function_body(eat, "bool isUseful() override")
        self.assertIn('AI_VALUE(Unit*, "rti cc target")', eat_body)
        self.assertLess(eat_body.index("rti cc target"), eat_body.index("HasSeatedMeal(false)"))

        drink = text[text.index("class DrinkAction"):text.index("class EatAction")]
        drink_body = function_body(drink, "bool isUseful() override")
        self.assertNotIn("rti cc target", drink_body)

    def test_execute_still_checks_the_same_inventory_list(self):
        text = SOURCE.read_text(encoding="utf-8")
        for cls, next_cls in (("class DrinkAction", "class EatAction"),
                              ("class EatAction", None)):
            block = text[text.index(cls):]
            if next_cls:
                block = block[:block.index(next_cls)]
            body = function_body(block, "bool Execute(Event& event) override")
            seated = ("HasSeatedMeal(true)" if cls == "class DrinkAction" else "HasSeatedMeal(false)")
            self.assertIn("bot->IsSitState() && ai->" + seated, body, cls)
            self.assertIn('AI_VALUE2(std::list<Item*>, "inventory items", name).empty()', body, cls)

    def test_conjure_and_give_triggers_wait_for_the_drink_on_rest(self):
        cases = (
            (MAGE_TRIGGERS, "class NoFoodTrigger"),
            (MAGE_TRIGGERS, "class NoDrinkTrigger"),
            (GENERIC_TRIGGERS, "class GiveFoodTrigger"),
            (GENERIC_TRIGGERS, "class GiveWaterTrigger"),
        )
        for path, cls in cases:
            text = path.read_text(encoding="utf-8")
            start = text.index(cls)
            block = text[start:]
            next_cls = block.find("\n    class ", 1)
            if next_cls != -1:
                block = block[:next_cls]
            body = function_body(block, "bool IsActive() override")
            self.assertIn("UpkeepWaitsForDrink(", body, cls)
            # The key is asked before any inventory lookup: with it off, a trigger check reads no inventory.
            self.assertIn("drinkFirst && UpkeepWaitsForDrink(", body, cls)
            self.assertLess(body.index("bool const drinkFirst = "), body.index("AI_VALUE"), cls)
            self.assertRegex(body, r'GetBoolDefault\("TortoiseBots\.Run\.RestDrinkFirst"\s*,\s*false',
                             cls)
        conf = CONF.read_text(encoding="utf-8")
        self.assertRegex(conf, r"(?m)^TortoiseBots\.Run\.RestDrinkFirst\s*=\s*0\s*$")


if __name__ == "__main__":
    unittest.main()
