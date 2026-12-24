#!/usr/bin/env python3
"""The meal rules are wired: "food" holds no water, a bagged meal takes both
halves, and a bot below CriticalHealth still has a food trigger."""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8").replace("\r\n", "\n")


def main():
    failures = []

    items = read("ai/playerbot/PlayerbotAIItems.cpp")
    body = items[items.index("::InventoryParseItems("):items.index("PlayerbotAI::InventoryGetItemCount(")]
    filtered = body.find('if (text == "food" || text == "drink")')
    tail = body[filtered:]
    if filtered < body.find("FindItemsByClassVisitor") or "ai::CountsAsFood(" not in tail:
        failures.append('the "food" list is not stripped after the item class match')
    if "!facts(item).usable" not in tail or "CanUseItem(tpl)" not in items:
        failures.append('the "food" / "drink" lists hold items the bot cannot use')
    if "ai::EatsFirst(" not in tail or "stable_partition" not in tail:
        failures.append("food does not go before the other consumables")

    actions = read("ai/playerbot/strategy/actions/UseItemAction.h")
    drink = actions[actions.index("class DrinkAction"):actions.index("class EatAction")]
    eat = actions[actions.index("class EatAction"):]
    eat = eat[:eat.index("bool isUseful()")]
    if 'UseSecondMeal(event, "should eat", "food")' not in drink:
        failures.append("a bagged drink does not start the food with it")
    if 'UseSecondMeal(event, "should drink", "drink")' not in eat:
        failures.append("a bagged food does not start the drink with it")

    strategy = read("ai/playerbot/strategy/generic/UseFoodStrategy.cpp")
    normal = strategy[strategy.index("    else\n"):]
    if not re.search(r'"critical health",\s*NextAction::array\(0, new NextAction\("food"', normal):
        failures.append("no food trigger below CriticalHealth without free rations")

    for failure in failures:
        print("FAIL: " + failure)
    if not failures:
        print("PASS: meal item wiring")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
