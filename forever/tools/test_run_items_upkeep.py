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
AUTOFOOD = HOST / "TbAutoFood.cpp"
ACTIONS = ROOT / "ai" / "playerbot" / "strategy" / "actions"


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start) + 3]


class UpkeepLeavesLentItems(unittest.TestCase):
    def test_scenarios(self):
        chooser = body(UPKEEP.read_text(), "Item* FindDisenchantItem(Player* bot")
        defines = ("HAS_RUN_LENT",) if (HOST / "TbRunLent.h").exists() else ()
        code, output = run_give_world.run_scenarios("upkeep_scenarios.cpp", ["TbRunGiveItems.cpp"], defines,
                                                    generated={"find_disenchant.inc": chooser,
                                                               "stock_item.inc": body(AUTOFOOD.read_text(), "std::uint32_t GiveRation(Player* bot")
                                                               + body(AUTOFOOD.read_text(), "uint32_t StockItem(Player* bot")})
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


class NothingTakesALentStackByEntry(unittest.TestCase):
    """Player::DestroyItemCount by entry takes the stacks in slot order, so the module never calls it itself: it destroys
    a bot's own stacks (TbRunLent.h DestroyOwnItems). The one other caller is the GM's test command, which names stacks."""

    def test_no_caller_takes_by_entry(self):
        found = {}
        for top in ("ai", "runtime", "forever/src"):
            for path in (ROOT / top).rglob("*"):
                if path.suffix in (".cpp", ".h") and "compat" not in path.parts:
                    text = "\n".join(line.split("//")[0] for line in path.read_text(errors="replace").split("\n"))
                    count = text.count("DestroyItemCount(")
                    if count:
                        found[path.name] = count
        # TbRunLent.h: the helper's two calls. TbTestKit.cpp: `.tb removeitem` on the stacks it picked (Item*).
        self.assertEqual(found, {"TbRunLent.h": 2, "TbTestKit.cpp": 1})

    def test_the_stacks_a_cleanup_picks_skip_lent_ones(self):
        for path, pick in ((ACTIONS / "DestroyItemAction.cpp", "bot->DestroyItem("),
                           (ROOT / "ai" / "playerbot" / "PlayerbotAI.cpp", "bot->DestroyItem(foodItem"),
                           (HOST / "TbHostPetFactory.cpp", "bot->DestroyItem(spare"),
                           (HOST / "TbPoolBags.cpp", "bot->DestroyItem(slot, std::uint8_t(k)")):
            text = path.read_text()
            since = 0
            at = text.find(pick)
            self.assertGreater(at, 0, path.name)
            while at >= 0:
                self.assertIn("RunGivenItems::Has(", text[max(since, at - 900):at], f"{path.name}: {pick}")
                since = at + 1
                at = text.find(pick, since)

    def test_the_bots_own_questing_keeps_a_lent_item(self):
        turn_in = body((ACTIONS / "TalkToQuestGiverAction.cpp").read_text(), "bool TalkToQuestGiverAction::TurnInQuest(")
        self.assertLess(turn_in.index("HandsInLent(bot, quest)"), turn_in.index("RewardNoItem("))
        drop = body((ROOT / "ai" / "playerbot" / "PlayerbotAIQuests.cpp").read_text(), "bool PlayerbotAI::DropQuest(")
        self.assertLess(drop.index("HandsInLent(bot, "), drop.index("RemoveQuestFromLogCompat("))

    def test_a_plan_quest_step_keeps_a_lent_item(self):
        act = body((HOST / "run" / "TbRunTasks.cpp").read_text(), "ActResult BeginQuestAct(")
        self.assertLess(act.index("HandsInLent(bot, quest)"), act.index("AcceptDirect("))

    def test_a_kept_quest_is_not_reported_removed(self):
        drop = body((ROOT / "ai" / "playerbot" / "PlayerbotAIQuests.cpp").read_text(), "bool PlayerbotAI::DropQuest(")
        self.assertIn("return false;", drop[drop.index("HandsInLent(bot, "):drop.index("RemoveQuestFromLogCompat(")])
        after = drop[drop.index("RemoveQuestFromLogCompat("):]
        self.assertLess(after.index("FindQuestSlot(questId) < MAX_QUEST_LOG_SIZE"), after.index("return true;"))
        orders = (ACTIONS / "DropQuestAction.cpp").read_text()
        self.assertEqual(orders.count("DropQuest(questId)") + orders.count("DropQuest(candidate.second)"),
                         orders.count("if (ai->DropQuest(questId))") + orders.count("if (!ai->DropQuest("))


if __name__ == "__main__":
    unittest.main()
