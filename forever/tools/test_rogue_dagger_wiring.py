#!/usr/bin/env python3
"""Wiring pins for the rogue dagger rules: the engine halves that need a running server.

Live 2026-12-24: `.tb gearup` read an Assassination rogue while his `.tb spec` order still waited, gave him a fist weapon, and
he stood at the boss at full energy. The pure rules are in test_gear_set_policy.cpp and test_gearup_pure.cpp; this reads that
the handlers call them.

Run: python3 -m unittest forever/tools/test_rogue_dagger_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def body(text, signature):
    start = text.index(signature)
    brace = text.index("{", start) if signature.startswith("class ") else text.index("\n{", start) + 1
    depth = 0
    for at in range(brace, len(text)):
        if text[at] == "{":
            depth += 1
        elif text[at] == "}":
            depth -= 1
            if not depth:
                return text[brace:at]
    raise AssertionError("unclosed " + signature)


class GearupReadsTheSpecBeingGiven(unittest.TestCase):
    def setUp(self):
        self.text = read("forever/src/host/TbGearup.cpp")

    def test_the_queued_spec_order_is_read_first(self):
        self.assertIn("gearup::GearupSpecTab(PendingSpecTab(target->GetGUID()), KitSpecTab(target))", self.text)
        self.assertIn("int const specTab = SpecTabFor(target);", body(self.text, "void GearUpTarget("))
        self.assertIn("SpecTabFor(target)", body(self.text, "gearup::Role RoleFor("))

    def test_a_worn_weapon_of_the_wrong_kind_gives_way(self):
        gear = body(self.text, "void GearUpTarget(")
        self.assertIn("WornBlocks(target, role, specTab, slot)", gear)
        self.assertIn("ai::WornWeaponBlocksSpec(", body(self.text, "bool WornBlocks("))
        self.assertIn("gearup::GrantableAttempts(std::move(attempts), &worn, wornBlocksSpec)", gear)

    def test_a_spec_given_after_gearup_is_judged_once(self):
        after = body(self.text, "void RejudgeWeaponsAfterSpec(")
        self.assertIn("GearedRogues().erase", after)
        self.assertIn("GearUpTarget(nullptr,", after)
        order = body(read("forever/src/host/TbOrders.cpp"), "bool ApplyRoleSpec(")
        self.assertLess(order.index("talents::RespecForSpec("), order.index("RejudgeWeaponsAfterSpec(bot)"))


class AutogearPasses(unittest.TestCase):
    def test_the_autogear_pass_and_the_regear_do_not_protect_the_wrong_kind(self):
        autogear = body(read("forever/src/host/TbAutogear.cpp"), "void RunAutogearPass(")
        self.assertIn("ai::WornWeaponBlocksSpec(", autogear)
        self.assertNotIn("ShouldEquipAutogearUpgrade(existing != nullptr", autogear)
        self.assertIn("ai::WornWeaponBlocksSpec(", body(read("forever/src/host/gear/TbGearGen.cpp"), "GearSetOutcome SetGearForTarget("))


class PlainBuilderWithoutADagger(unittest.TestCase):
    def test_both_dagger_specs_have_the_row(self):
        for name in ("Assassination", "Subtlety"):
            text = read("ai/playerbot/strategy/rogue/%sRogueStrategy.cpp" % name)
            triggers = body(text, "void %sRogueStrategy::InitCombatTriggers(" % name)
            self.assertRegex(triggers, r'"no dagger in main hand",\s*NextAction::array\(0, new NextAction\("sinister strike"')

    def test_the_trigger_is_registered_and_reads_the_main_hand(self):
        self.assertRegex(read("ai/playerbot/strategy/rogue/RogueAiObjectContext.cpp"),
                         r'creators\["no dagger in main hand"\].*NoDaggerMainHandTrigger')
        trigger = body(read("ai/playerbot/strategy/rogue/RogueTriggers.h"), "class NoDaggerMainHandTrigger")
        self.assertIn("EQUIPMENT_SLOT_MAINHAND", trigger)
        self.assertIn("ITEM_SUBCLASS_WEAPON_DAGGER", trigger)
        self.assertIn("SpellCanBeCastedTrigger::IsActive()", trigger)


if __name__ == "__main__":
    unittest.main()
