#!/usr/bin/env python3
"""Wiring pins for item suffix (bonus list) stats in the gear score.

A random suffix lives on the item instance, not the template: ItemStatWeight
must score the instance's own stat list (GetItemStatType/GetItemStatValue)
when it is given an Item, and the equip comparison must pass the bag and worn
item instances into it.

Run:
  python3 -m unittest forever/tools/test_item_suffix_weight_wiring.py
  python3 forever/tools/test_item_suffix_weight_wiring.py --mutate
"""
import pathlib
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
WEIGHTS = (ROOT / "ai/playerbot/RandomItemWeights.cpp").read_text()
MGR_H = (ROOT / "ai/playerbot/RandomItemMgr.h").read_text()
USAGE = (ROOT / "ai/playerbot/strategy/values/ItemUsageValue.cpp").read_text()
USAGE_H = (ROOT / "ai/playerbot/strategy/values/ItemUsageValue.h").read_text()
PIN_STORE = (ROOT / "ai/playerbot/strategy/actions/ForceItemUsageStore.h").read_text()
EQUIP_LOOKUP = USAGE.split("// Pick the slot to compare against.", 1)[1].split("// Quiver/pouch", 1)[0]


def check_item_stats_read(weights_src):
    fn_start = weights_src.index("uint32 RandomItemMgr::CalculateStatWeight(")
    fn_end = weights_src.index("uint32 RandomItemMgr::CalculateRandomEnchantId(", fn_start)
    fn = weights_src[fn_start:fn_end]
    if "item->GetItemStatType(" not in fn or "item->GetItemStatValue(" not in fn:
        raise AssertionError("CalculateStatWeight must read the item instance's own stats")
    signature = ("uint32 RandomItemMgr::CalculateStatWeight(uint8 playerclass, uint8 spec, "
                 "ItemTemplate const* tpl, ItemSpecType& itSpec,")
    if signature not in weights_src:
        raise AssertionError("CalculateStatWeight needs the item instance parameters")


def check_usage_passes_items(usage_src):
    if "ItemStatWeight(bot, baseQualifier, ai, bagItem)" not in usage_src:
        raise AssertionError("the candidate's bag item must feed its own suffix stats")
    if "ItemStatWeight(bot, oldBaseQualifier, ai, oldItem)" not in usage_src:
        raise AssertionError("the worn item must feed its own suffix stats")


class ItemSuffixWeightWiring(unittest.TestCase):
    def test_calculate_stat_weight_reads_item_instance_stats(self):
        check_item_stats_read(WEIGHTS)

    def test_item_stat_weight_passes_the_item(self):
        self.assertIn("ItemStatWeight(player, itemQualifier, facade, item)", WEIGHTS)

    def test_equip_comparison_passes_both_items(self):
        check_usage_passes_items(USAGE)

    def test_owned_copies_have_distinct_usage_keys(self):
        self.assertIn("itemGuidCounter(item->GetGUID().GetCounter())", USAGE_H)
        key = USAGE_H.split("std::string GetQualifier()", 1)[1].split("GetTemplate()", 1)[0]
        self.assertIn('\":g\" + std::to_string(itemGuidCounter)', key)
        parser = USAGE.split("ItemQualifier::ItemQualifier(std::string", 1)[1].split("bool ItemUsageValue", 1)[0]
        self.assertIn('numbers.size() == 4 && numbers[3].compare(0, 1, "g") == 0', parser)
        self.assertRegex(parser, r"std::from_chars\([^;]+, itemGuidCounter\)")
        link = USAGE_H.split("std::string GetLinkQualifier()", 1)[1].split("std::string GetQualifier()", 1)[0]
        self.assertNotIn("itemGuidCounter", link)

    def test_equip_lookup_uses_the_requested_copy(self):
        self.assertRegex(EQUIP_LOOKUP, r"if \(uint64 const itemGuidCounter = itemQualifier.GetItemGuidCounter\(\)\)\s*\{\s*"
                                      r"bagItem = bot->GetItemByGuid\("
                                      r"ObjectGuid::Create<HighGuid::Item>\(itemGuidCounter\)\);")
        self.assertRegex(EQUIP_LOOKUP, r"if \(!bagItem \|\| bagItem->GetEntry\(\) != itemQualifier.GetId\(\)\)\s*"
                                      r"return ItemUsage::ITEM_USAGE_NONE;")

    def test_template_only_query_keeps_the_existing_lookup(self):
        self.assertRegex(EQUIP_LOOKUP, r'else\s*\{\s*std::list<Item\*> items = .*"inventory items", '
                                      r'chat->formatItem\(itemQualifier\)\);\s*'
                                      r'bagItem = items.empty\(\) \? nullptr : items.front\(\);')

    def test_same_entry_upgrade_requires_an_exact_copy_with_a_higher_score(self):
        self.assertIn('bool const sameEntry = itemProto->GetId() == oldItemProto->GetId();', USAGE)
        self.assertIn('bool const hasCandidateGuid = itemQualifier.GetItemGuidCounter() != 0;', USAGE)
        self.assertIn('(!sameEntry || (hasCandidateGuid && statWeight > oldStatWeight))', USAGE)

    def test_owned_copy_uses_its_own_durability(self):
        self.assertIn('hasCandidateGuid ? bagItem : CurrentItem(itemProto, bot)', USAGE)

    def test_item_pin_invalidates_cache_for_all_copies_of_its_template(self):
        self.assertIn('context->ClearValues("item usage::" + std::to_string(itemId) + ":");', PIN_STORE)


if __name__ == "__main__":
    if "--mutate" in sys.argv:
        try:
            check_item_stats_read(WEIGHTS.replace("item->GetItemStatValue(j, player)", "tbhost::GetBaseStatValue(tpl, j)"))
        except AssertionError:
            print("MUTATION CAUGHT: instance stats")
        else:
            print("ERROR: instance-stat mutation survived", file=sys.stderr)
            sys.exit(1)
        try:
            check_usage_passes_items(USAGE.replace(
                "ItemStatWeight(bot, oldBaseQualifier, ai, oldItem)", "ItemStatWeight(bot, oldBaseQualifier, ai)"))
        except AssertionError:
            print("MUTATION CAUGHT: worn item")
        else:
            print("ERROR: worn-item mutation survived", file=sys.stderr)
            sys.exit(1)
        sys.exit(0)
    unittest.main()
