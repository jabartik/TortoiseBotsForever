#!/usr/bin/env python3
"""Wiring pins for the ForeverCore 0.1.43 pin: one source tree builds against 0.1.41.2 and 0.1.43.

  1 TbHybrid's ImbueParts reads the live enchant time through the dependent pin compat helper
    (forever/src/host/TbCore0143Compat.h); the 0.1.41.2 headers have no Player::GetEnchantmentTimeLeft.
  2 TbArmory's WeaponSkill asks Unit::GetClassicWeaponSkill, present on both pins, so the v0.1.43 Feral
    Combat skill needs no second copy and no 0.1.43-only SKILL_FERAL_COMBAT_CLASSIC name here.

Run:
  python3 -m unittest forever/tools/test_core_0143_compat_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(rel):
    return (ROOT / rel).read_text()


def body(text, start, end="\n}\n"):
    begin = text.index(start)
    return text[begin:text.index(end, begin) + len(end)]


class Core0143Compat(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.hybrid = read("forever/src/host/TbHybrid.cpp")
        cls.armory = read("forever/src/host/TbArmory.cpp")
        cls.compat = read("forever/src/host/TbCore0143Compat.h")

    def test_imbue_parts_goes_through_the_pin_compat_helper(self):
        self.assertIn('#include "host/TbCore0143Compat.h"', self.hybrid)
        imbue = body(self.hybrid, "std::vector<std::string> ImbueParts(Player* bot)")
        self.assertIn("::tbhost::core0143::EnchantmentTimeLeftMs(bot, weapon, TEMP_ENCHANTMENT_SLOT);", imbue)
        self.assertNotIn("GetEnchantmentDuration", self.hybrid)
        self.assertNotIn("GetEnchantmentTimeLeft", self.hybrid)

    def test_the_guard_stays_a_dependent_template(self):
        self.assertEqual(self.compat.count("bot->GetEnchantmentTimeLeft("), 1,
                         "the live core call is made in one place only")
        self.assertIn("template <class T, class ItemT, class SlotT>", self.compat,
                      "a non-template function checks the discarded branch on the old pin")
        self.assertIn("if constexpr (detail::HasGetEnchantmentTimeLeft<T, ItemT, SlotT>::value)", self.compat)
        self.assertIn("std::void_t", self.compat)
        helper = self.compat[self.compat.index("inline std::uint32_t EnchantmentTimeLeftMs"):]
        self.assertLess(helper.index("if (!item)"), helper.index("if constexpr"),
                        "the null check runs on both pins")

    def test_both_shapes_have_a_compiled_test(self):
        text = read("tools/test_core_0143_compat.cpp")
        self.assertIn("HasGetEnchantmentTimeLeft<WithLiveEnchant, FakeItem, int>::value", text)
        self.assertIn("!tbhost::core0143::detail::HasGetEnchantmentTimeLeft<WithoutLiveEnchant, FakeItem, int>::value", text)
        self.assertIn("EnchantmentTimeLeftMs(&without, &item, 1)", text)

    def test_armory_weapon_skill_uses_the_core_rule(self):
        skill = body(self.armory, "double WeaponSkill(Player* bot, WeaponAttackType attackType)")
        self.assertIn("bot->GetClassicWeaponSkill(attackType, nullptr)", skill)
        self.assertNotIn("SKILL_FERAL_COMBAT_CLASSIC", self.armory)
        self.assertNotIn("GetSkillValue(skillId)", skill)


if __name__ == "__main__":
    unittest.main()
