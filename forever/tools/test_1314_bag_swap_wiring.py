#!/usr/bin/env python3
"""Wiring pins for #1314: replacing an equipped bag never destroys an item.

Proven by reading the source (the equip itself needs the core):
(1) EquipAction::EquipItem asks the room rule (ai/playerbot/policy/gear/BagSwapRoomPolicy.h) BEFORE it takes the
    first item out of the old bag, so a swap that cannot fit starts nothing;
(2) the only thing the swap ever destroys is a free ration of the module (RunGivenItems::IsRation): module-owned food
    and water that is bound to the bot, is never moved between bags and is stocked again later. No item of the player
    or of the bot's own is destroyed: an ammunition stack with no room stays where it was. The same holds for the
    pool's bag upkeep, EvacuateBag in forever/src/host/TbPoolBags.cpp;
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
    def assert_only_a_ration_is_destroyed(self, function, stack):
        code = re.sub(r"//[^\n]*|/\*.*?\*/", "", function, flags=re.S)
        # one destroying call in the whole function, whatever its name, and no other way to make an item vanish
        self.assertEqual(re.findall(r"\b\w*Destroy\w*\s*\(", code), ["DestroyItem("])
        self.assertNotIn("MoveItemFromInventory", code)
        self.assertIsNone(re.search(r"\bdelete\b", code))
        # it stands in the block of the ration condition, after the mark of that same stack is erased
        guid = stack + r"->GetGUID\(\)\.GetCounter\(\)"
        condition = re.findall(r"if \((?:TortoiseBots::)?RunGivenItems::IsRation\(" + guid + r"\)\)\s*\{", code)
        self.assertEqual(len(condition), 1)
        block = body(code[code.index(condition[0]):], condition[0])
        erased = re.search(r"RunGivenItems::All\(\)\.erase\(" + guid + r"\);", block)
        self.assertIsNotNone(erased)
        self.assertIn("DestroyItem(", block[erased.end():])
        # an item taken out of its slot is stored again: nothing leaves the path between the two
        removals = list(re.finditer(r"->RemoveItem\(", code))
        self.assertTrue(removals)
        for removal in removals:
            stored = code.find("->StoreItem(", removal.end())
            self.assertNotEqual(stored, -1)
            self.assertIsNone(re.search(r"\b(return|break|continue)\b", code[removal.end():stored]))

    def test_no_item_is_destroyed_for_a_swap(self):
        self.assert_only_a_ration_is_destroyed(EQUIP_ITEM, "content")

    def test_the_pool_upkeep_destroys_only_a_ration_too(self):
        self.assert_only_a_ration_is_destroyed(EVACUATE, "item")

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


if __name__ == "__main__":
    unittest.main()
