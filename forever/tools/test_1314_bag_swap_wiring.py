#!/usr/bin/env python3
"""Wiring pins for #1314: replacing an equipped bag never destroys an item.

Proven by reading the source (the equip itself needs the core):
(1) EquipAction::EquipItem asks the room rule (ai/playerbot/policy/gear/BagSwapRoomPolicy.h) BEFORE it takes the
    first item out of the old bag, so a swap that cannot fit starts nothing;
(2) the only things the swap ever destroys are module-free stacks, dropped and made again afterwards: a free ration
    (RunGivenItems::IsRation) and guarded ammunition (RunGivenItems::IsFreeAmmo). No item of the player or of the
    bot's own is destroyed. The same holds for the pool's bag upkeep, EvacuateBag in forever/src/host/TbPoolBags.cpp;
(3) the refused swap tells the requester once, in words ('no room for what is in my <bag>').

Run: python3 -m unittest forever/tools/test_1314_bag_swap_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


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


EQUIP = (ROOT / "ai/playerbot/strategy/actions/EquipAction.cpp").read_text(encoding="utf-8")
EQUIP_ITEM = body(EQUIP, "void EquipAction::EquipItem(PlayerbotAI* ai, Player* requester, Item* item, bool silent)")
POOL = (ROOT / "forever/src/host/TbPoolBags.cpp").read_text(encoding="utf-8")
EVACUATE = body(POOL, "bool EvacuateBag(Player* bot, std::uint8_t slot, std::set<std::uint8_t> const& excluded)")


class BagSwapNeverDestroys(unittest.TestCase):
    def test_no_item_is_destroyed_for_a_swap(self):
        code = re.sub(r"//[^\n]*|/\*.*?\*/", "", EQUIP_ITEM, flags=re.S)
        self.assertEqual(re.findall(r"\b\w*Destroy\w*\s*\(", code), ["DestroyItem(", "DestroyItem("])
        self.assertNotIn("MoveItemFromInventory", code)
        self.assertIsNone(re.search(r"\bdelete\b", code))
        guid = r"content->GetGUID\(\)\.GetCounter\(\)"
        ration = re.search(r"if \((?:TortoiseBots::)?RunGivenItems::IsRation\(" + guid + r"\)\)\s*\{", code)
        self.assertIsNotNone(ration)
        block = body(code[code.index(ration.group(0)):], ration.group(0))
        erased = re.search(r"RunGivenItems::Remove\(" + guid + r"\);", block)
        self.assertIsNotNone(erased)
        self.assertIn("DestroyItem(", block[erased.end():])
        guarded = re.search(r"if \((?:TortoiseBots::)?RunGivenItems::IsFreeAmmo\(contentGuid\)\)\s*\{", code)
        self.assertIsNotNone(guarded)
        gblock = body(code[code.index(guarded.group(0)):], guarded.group(0))
        gere = re.search(r"RunGivenItems::Remove\(contentGuid\);", gblock)
        self.assertIsNotNone(gere)
        self.assertIn("DestroyItem(", gblock[gere.end():])
        removals = list(re.finditer(r"->RemoveItem\(", code))
        self.assertTrue(removals)
        for removal in removals:
            stored = code.find("->StoreItem(", removal.end())
            self.assertNotEqual(stored, -1)
            self.assertIsNone(re.search(r"\b(return|break|continue)\b", code[removal.end():stored]))

    def test_the_pool_upkeep_destroys_only_free_items_too(self):
        code = re.sub(r"//[^\n]*|/\*.*?\*/", "", EVACUATE, flags=re.S)
        self.assertEqual(re.findall(r"\b\w*Destroy\w*\s*\(", code), ["DestroyItem("])
        self.assertNotIn("MoveItemFromInventory", code)
        self.assertIsNone(re.search(r"\bdelete\b", code))
        condition = re.search(r"if \((?:TortoiseBots::)?RunGivenItems::Has\(guid\) && \((?:TortoiseBots::)?RunGivenItems::IsRation\(guid\) \|\| "
                             r"(?:TortoiseBots::)?RunGivenItems::IsFreeAmmo\(guid\)\)\)\s*\{", code)
        self.assertIsNotNone(condition)
        block = body(code[code.index(condition.group(0)):], condition.group(0))
        erased = re.search(r"RunGivenItems::Remove\(guid\);", block)
        self.assertIsNotNone(erased)
        self.assertIn("DestroyItem(", block[erased.end():])
        removals = list(re.finditer(r"->RemoveItem\(", code))
        self.assertTrue(removals)
        for removal in removals:
            stored = code.find("->StoreItem(", removal.end())
            self.assertNotEqual(stored, -1)
            self.assertIsNone(re.search(r"\b(return|break|continue)\b", code[removal.end():stored]))

    def test_room_is_checked_before_the_first_item_moves(self):
        self.assertIn("PlanBagSwap(", EQUIP_ITEM)
        gate = EQUIP_ITEM.index("PlanBagSwap(")
        first_move = EQUIP_ITEM.index("bot->RemoveItem(")
        self.assertLess(gate, first_move)

    def test_a_refused_swap_returns_before_any_move_and_says_so_once(self):
        self.assertIn("PlanBagSwap(", EQUIP_ITEM)
        gate = EQUIP_ITEM.index("PlanBagSwap(")
        first_move = EQUIP_ITEM.index("bot->RemoveItem(")
        refusal = EQUIP_ITEM[gate:first_move]
        self.assertIn("no room for what is in my ", refusal)
        self.assertIn("return;", refusal)
        self.assertIn("NoRoomAlreadyTold(", refusal)

    def test_the_new_bag_counts_as_room_and_the_swap_carries_the_rest(self):
        self.assertIn("ItemCanGoIntoBag(content->GetTemplate(), newProto)", EQUIP_ITEM)
        self.assertIn("n < plan.moveOut.size()", EQUIP_ITEM)
        self.assertNotIn("if (!contentsMoved || !oldBagBag->IsEmpty())", EQUIP_ITEM)
        self.assertIn("!oldBagBag->IsEmpty() && !carriedBySwap", EQUIP_ITEM)

    def test_no_swap_while_a_loot_window_is_open(self):
        # An open container in the old bag: the core refuses to store it anywhere, also back.
        self.assertIn("!bot->GetLootGUID().IsEmpty()", EQUIP_ITEM)
        guard = EQUIP_ITEM.index("!bot->GetLootGUID().IsEmpty()")
        self.assertLess(guard, EQUIP_ITEM.index("bot->RemoveItem("))
        self.assertIn("return;", EQUIP_ITEM[guard:EQUIP_ITEM.index("GetSmallestBagSlot(")])

    def test_every_stack_has_its_own_slot_before_the_first_one_moves(self):
        # Two stacks and one free slot: CanStoreItem says yes to each, so the slots are promised one by one first.
        self.assertIn("ReserveBagSwapSlots(", EQUIP_ITEM)
        self.assertLess(EQUIP_ITEM.index("ReserveBagSwapSlots("), EQUIP_ITEM.index("bot->RemoveItem("))

    def test_only_the_counted_slots_are_tried(self):
        # The new bag lying in the old one: a search without a named slot may answer a slot of the replaced bag.
        self.assertNotIn("CanStoreItem(INVENTORY_SLOT_BAG_0, NULL_SLOT", EQUIP_ITEM)
        self.assertNotIn("CanStoreItem(otherBag, NULL_SLOT", EQUIP_ITEM)

    def test_a_late_refusal_puts_the_item_back_where_it_was(self):
        self.assertIn("ItemPosCount(uint16((oldBagBag->GetSlot() << 8) | i)", EQUIP_ITEM)

    def test_all_refusals_run_before_the_guarded_stacks_are_dropped(self):
        last_refusal = max(EQUIP_ITEM.index("CanUnequipItem("), EQUIP_ITEM.index("ReserveBagSwapSlots("))
        self.assertLess(last_refusal, EQUIP_ITEM.index("DestroyItem("))


if __name__ == "__main__":
    unittest.main()
