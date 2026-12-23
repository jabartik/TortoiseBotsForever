#!/usr/bin/env python3
"""A bot's upkeep and crafting leave a lent item alone (upkeep_scenarios.cpp), and every place of the module that spends
or converts a bag item asks first. The scenarios call g++: build machines only.

Run: python3 -m unittest forever/tools/test_run_items_upkeep.py
"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_give_world  # noqa: E402

ROOT = run_give_world.ROOT
HOST = ROOT / "forever" / "src" / "host"
UPKEEP = HOST / "TbHostProfessionUpkeep.cpp"


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start) + 3]


class UpkeepLeavesLentItems(unittest.TestCase):
    def test_scenarios(self):
        chooser = body(UPKEEP.read_text(), "Item* FindDisenchantItem(Player* bot")
        defines = ("HAS_RUN_LENT",) if (HOST / "TbRunLent.h").exists() else ()
        code, output = run_give_world.run_scenarios("upkeep_scenarios.cpp", ["TbRunGiveItems.cpp"], defines,
                                                    generated={"find_disenchant.inc": chooser})
        self.assertEqual(code, 0, output)

    def test_every_cast_the_module_sends_asks_first(self):
        senders = (
            ("TbHostProfessionUpkeep.cpp", "bool StartCast(Player* bot", "HandleCastSpellOpcode("),
            ("TbHostProfession.cpp", "void CastCraftSpell(Player* bot", "HandleCastSpellOpcode("),
            ("TbHostCraftWhisper.cpp", "void CastCraft(Player* bot", "HandleCastSpellOpcode("),
            ("TbHostGuildOrderDisenchant.cpp", "bool StartCast(Player* bot", "HandleCastSpellOpcode("),
        )
        for name, signature, send in senders:
            text = body((HOST / name).read_text(), signature)
            self.assertIn("SpendsLentItem(bot, ", text, name)
            self.assertLess(text.index("SpendsLentItem(bot, "), text.index(send), name)

    def test_the_engine_casts_ask_first(self):
        spells = (ROOT / "ai" / "playerbot" / "PlayerbotAISpells.cpp").read_text()
        for signature in ("bool PlayerbotAI::CheckCanCastSpell(uint32 spellid, Unit* target",
                          "bool PlayerbotAI::CastSpell(uint32 spellId, Unit* target",
                          "bool PlayerbotAI::CastSpell(uint32 spellId, GameObject* goTarget",
                          "bool PlayerbotAI::CastSpell(uint32 spellId, float x, float y, float z"):
            self.assertIn("SpendsLentItem(bot, ", body(spells, signature), signature)

    def test_the_item_chosen_for_a_spell_is_never_a_lent_one(self):
        value = (ROOT / "ai" / "playerbot" / "strategy" / "values" / "ItemForSpellValue.cpp").read_text()
        loop = value[value.index("for(auto& item: items)"):]
        self.assertLess(loop.index("RunGivenItems::Has("), loop.index("return item;"))

    def test_the_enchant_choice_asks_first(self):
        choice = body(UPKEEP.read_text(), "EnchantChoice FindEnchant(Player* bot")
        self.assertIn("SpendsLentItem(bot, entry.spellId, nullptr)", choice)


if __name__ == "__main__":
    unittest.main()
