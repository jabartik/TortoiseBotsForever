#!/usr/bin/env python3
"""ForeverCore 0.1.45 keeps rogue poisons and shaman imbues in IMBUE_ENCHANTMENT_SLOT, stones, oils and lures in TEMP_ENCHANTMENT_SLOT.
A poison or imbue check on the wrong slot never sees the buff, so the bot applies it again and again."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
ACTIONS = "ai/playerbot/strategy/"


def read(path):
    return (ROOT / path).read_text(encoding="utf-8", errors="replace")


class WeaponBuffSlot(unittest.TestCase):
    def test_imbue_checks_read_the_imbue_slot(self):
        for path, count in (("rogue/RogueTriggers.cpp", 3), ("rogue/RogueTriggers.h", 1),
                            ("shaman/ShamanWeaponUpkeepAction.cpp", 2), ("values/SpellCastUsefulValue.cpp", 1)):
            text = read(ACTIONS + path)
            self.assertEqual(text.count("GetEnchantmentId(IMBUE_ENCHANTMENT_SLOT)"), count, path)
            if path.startswith("rogue/"):
                # Level 60 rogues also leave a stone alone that the player put on: it sits in the temporary slot.
                continue
            self.assertNotIn("GetEnchantmentId(TEMP_ENCHANTMENT_SLOT)", text, path)

    def test_item_and_buff_checks_ask_the_spell(self):
        for path in ("values/ItemForSpellValue.cpp", "actions/BuffAction.cpp"):
            text = read(ACTIONS + path)
            self.assertIn("GetEnchantmentId(tbhost::WeaponBuffSlot(", text, path)
            self.assertNotIn("GetEnchantmentId(TEMP_ENCHANTMENT_SLOT)", text, path)

    def test_stones_oils_and_lures_keep_the_temporary_slot(self):
        for path in (ACTIONS + "actions/ImbueAction.cpp", ACTIONS + "actions/MimicConsumableAction.cpp",
                     "forever/src/host/TbHostFishing.cpp", "forever/src/host/TbRaidConsumables.cpp"):
            text = read(path)
            self.assertIn("GetEnchantmentId(TEMP_ENCHANTMENT_SLOT)", text, path)
            self.assertNotIn("IMBUE_ENCHANTMENT_SLOT", text, path)


if __name__ == "__main__":
    unittest.main()
