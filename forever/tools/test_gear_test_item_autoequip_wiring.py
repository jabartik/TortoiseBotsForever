#!/usr/bin/env python3
"""Wiring pins for automatic equips and retired/test gear (order 4444).

An automatic equip asks the retired/test rule (GearItemIsRetired or GearNameLooksRetired): the
equipment audit before wearing a bag item and the `.tb additem` grant before an empty slot takes
it. A clear player order ("equip <item>", `.tb equip`) still wears the item. Real names with
"test" inside a word (Testament, 13315) stay wearable.

Run: python3 -m unittest forever/tools/test_gear_test_item_autoequip_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
ACTION = (ROOT / "ai/playerbot/strategy/actions/EquipAction.cpp").read_text(encoding="utf-8")
SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text(encoding="utf-8")
POLICY = (ROOT / "runtime/policy/provision/GearBlacklistPolicy.h").read_text(encoding="utf-8")
POLICY_TEST = (ROOT / "tools/test_gear_blacklist_policy.cpp").read_text(encoding="utf-8")


def function(text, signature):
    i = text.index(signature)
    depth = 0
    for k in range(text.index("{", i), len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[i:k + 1]
    raise AssertionError(signature)


def quoted(text):
    return re.findall(r'"([^"]*)"', text)


def check(action=ACTION, scripts=SCRIPTS, policy_test=POLICY_TEST):
    auto = action[action.index("bool EquipUpgradesAction::Execute"):]
    loop = auto[auto.index("for (auto& item : items)"):]
    gate = loop.find("GearItemIsRetired(")
    first_equip = loop.find("EquipItem(ai, GetMaster(), item)")
    if gate < 0 or first_equip < 0 or gate > first_equip:
        raise AssertionError("EquipUpgradesAction must ask GearItemIsRetired before an automatic equip")
    explicit = action[:action.index("bool EquipUpgradesAction::Execute")]
    if "GearItemIsRetired" in explicit or "GearNameLooksRetired" in explicit:
        raise AssertionError("explicit EquipAction orders must still wear the item")

    add = function(scripts, "static bool HandleAddItem(")
    if "GearNameLooksRetired(" not in add:
        raise AssertionError("additem must ask the retired/test name rule before it equips into an empty slot")
    if "CanStoreNewItem(" not in add or "StoreNewItem(" not in add:
        raise AssertionError("additem must leave a retired/test piece in the bags")
    if "StoreNewItemInBestSlots(" in add:
        raise AssertionError("additem must not hand a retired/test piece to StoreNewItemInBestSlots")

    for needle in ('CHECK(GearNameLooksRetired("TWAIN TEST ITEM VISUAL SWORD"))',
                   'CHECK(!GearNameLooksRetired("Testament"))'):
        if needle not in policy_test:
            raise AssertionError("test_gear_blacklist_policy.cpp missing: %s" % needle)


def name_lists(policy=POLICY):
    body = function(policy, "inline bool GearNameLooksRetired(")
    marker = re.search(r"for \(char const\* marker : \{([^}]*)\}\)", body)
    word = re.search(r"for \(char const\* word : \{([^}]*)\}\)", body)
    colour = re.search(r"for \(char const\* colour : \{([^}]*)\}\)", body)
    if not (marker and word and colour) or "containsWord" not in body:
        raise AssertionError("GearNameLooksRetired lost its marker, whole-word or colour lists")
    return quoted(marker.group(1)), quoted(word.group(1)), quoted(colour.group(1))


def looks_retired(name, markers, words, colours):
    lower = name.lower()
    if any(m in lower for m in markers):
        return True
    for w in words:
        for m in re.finditer(re.escape(w), lower):
            before = lower[m.start() - 1] if m.start() else ""
            after = lower[m.end()] if m.end() < len(lower) else ""
            if not before.isalpha() and not after.isalpha():
                return True
    digits = len(lower) - len(lower.lstrip("0123456789"))
    at = digits
    while at < len(lower) and lower[at].isspace():
        at += 1
    if digits and at > digits:
        for c in colours:
            if lower.startswith(c, at) and (at + len(c) >= len(lower) or not lower[at + len(c)].isalpha()):
                return True
    return False


class GearTestItemAutoEquip(unittest.TestCase):
    def test_automatic_equips_ask_the_rule_and_orders_still_work(self):
        check()

    def test_testament_and_words_containing_test_stay_wearable(self):
        markers, words, colours = name_lists()
        self.assertTrue(looks_retired("TWAIN TEST ITEM VISUAL SWORD", markers, words, colours))
        self.assertTrue(looks_retired("Tim's Test Ranged Weapon", markers, words, colours))
        self.assertTrue(looks_retired("90 Green Rogue Dagger", markers, words, colours))
        for name in ("Testament", "Testament of Hope", "The Greatest Wizzard Hat", "Dntar's Blade"):
            self.assertFalse(looks_retired(name, markers, words, colours), name)
        gear = (ROOT / "forever/data/aotc/gear-60.csv").read_text(encoding="utf-8")
        self.assertIn("Testament of Hope,item=13315", gear)

    def test_mutations_fail(self):
        with self.assertRaises(AssertionError):
            check(action=ACTION.replace("GearItemIsRetired(", "NeverRetired(", 1))
        with self.assertRaises(AssertionError):
            check(scripts=SCRIPTS.replace("GearNameLooksRetired(", "NeverRetired(", 1))
        with self.assertRaises(AssertionError):
            name_lists(POLICY.replace("containsWord", "containsRaw"))


if __name__ == "__main__":
    unittest.main()
