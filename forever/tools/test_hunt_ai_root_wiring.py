#!/usr/bin/env python3
"""Wiring pins for the ai/playerbot root crash hunt.

Run:
  python3 -m unittest forever/tools/test_hunt_ai_root_wiring.py
"""
import os
import re
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))


def read(rel):
    with open(os.path.join(ROOT, rel), "r", encoding="utf-8") as f:
        return f.read()


def body(text, signature):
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


class TestHuntAiRootWiring(unittest.TestCase):
    def test_cast_spell_overloads_skip_a_missing_spell_info(self):
        spells = read("ai/playerbot/PlayerbotAISpells.cpp")
        for signature in (
            "bool PlayerbotAI::CastSpell(uint32 spellId, Unit* target, Item* itemTarget",
            "bool PlayerbotAI::CastSpell(uint32 spellId, GameObject* goTarget, Item* itemTarget",
            "bool PlayerbotAI::CastSpell(uint32 spellId, float x, float y, float z, Item* itemTarget",
        ):
            fn = body(spells, signature)
            guard = re.search(
                r"SpellInfo const\* pSpellInfo = sSpellMgr->GetSpellInfo\(spellId, DIFFICULTY_NONE\);\s*\n"
                r"\s*if \(!pSpellInfo\)\s*\n\s*return false;",
                fn,
            )
            self.assertIsNotNone(guard, signature)
            self.assertLess(guard.start(), fn.index("new Spell(bot, pSpellInfo"))
            self.assertLess(guard.end(), fn.index("pSpellInfo->"))

    def test_aura_list_skips_an_aura_without_spell_info(self):
        spells = read("ai/playerbot/PlayerbotAISpells.cpp")
        fn = body(spells, "std::vector<Aura*> PlayerbotAI::GetAuras(Unit* unit, bool allAuras, bool positive)")
        guard = re.search(
            r"SpellInfo const\* auraInfo = aura->GetSpellInfo\(\);\s*\n\s*if \(!auraInfo\)\s*\n\s*continue;",
            fn,
        )
        self.assertIsNotNone(guard)
        self.assertLess(guard.start(), fn.index("IsPositive()"))
        self.assertNotIn("aura->GetSpellInfo()->", fn)

    def test_inventory_usage_text_is_parsed_without_throwing(self):
        items = read("ai/playerbot/PlayerbotAIItems.cpp")
        fn = body(items, "std::list<Item*> PlayerbotAI::InventoryParseItems(std::string text, IterateItemsMask mask)")
        self.assertNotIn("stoi(", fn)
        guard = re.search(
            r"if \(!ai::chatlink::ParseSigned\(text\.substr\(6\), usage\)\)\s*\n\s*return \{\};",
            fn,
        )
        self.assertIsNotNone(guard)
        self.assertLess(guard.start(), fn.index("FindItemUsageVisitor visitor(bot, ItemUsage(usage))"))

    def test_travel_cost_skips_creature_without_faction_row(self):
        travel = read("ai/playerbot/TravelNode.cpp")
        fn = body(travel, "void TravelNodePath::calculateCost(bool distanceOnly)")
        guard = re.search(
            r"FactionTemplateEntry const\* factionEntry = sFactionTemplateStore\.LookupEntry\(cInfo->faction\);\s*\n"
            r"\s*if \(!factionEntry\)\s*\n\s*continue;",
            fn,
        )
        self.assertIsNotNone(guard)
        self.assertLess(guard.end(), fn.index("friendToAlliance(factionEntry)"))

    def test_world_object_format_accepts_missing_object_or_template(self):
        chat = read("ai/playerbot/ChatHelper.cpp")
        fn = body(chat, "std::string ChatHelper::formatWorldobject(const WorldObject* wo)")
        guard = re.search(r'if \(!wo\)\s*\n\s*return "";', fn)
        self.assertIsNotNone(guard)
        self.assertLess(guard.end(), fn.index("IsGameObject()"))
        self.assertNotIn("GetGOInfo()->name", fn)
        info = re.search(r"if \(info\)\s*\n\s*name = info->name;", fn)
        self.assertIsNotNone(info)
        self.assertGreater(info.start(), fn.index("GetGOInfo()"))


if __name__ == "__main__":
    unittest.main()
