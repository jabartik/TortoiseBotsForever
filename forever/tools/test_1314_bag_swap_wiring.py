#!/usr/bin/env python3
"""Wiring pins for #1314: replacing an equipped bag never destroys an item.

Proven by reading the source (the equip itself needs the core):
(1) EquipAction::EquipItem asks the room rule (ai/playerbot/policy/gear/BagSwapRoomPolicy.h) BEFORE it takes the
    first item out of the old bag, so a swap that cannot fit starts nothing;
(2) no DestroyItem call remains in the function: an ammunition stack with no room stays where it was;
(3) the refused swap tells the requester once, in words ('no room for what is in my <bag>').

Run: python3 -m unittest forever/tools/test_1314_bag_swap_wiring.py
"""
import pathlib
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


class BagSwapNeverDestroys(unittest.TestCase):
    def test_no_item_is_destroyed_for_a_swap(self):
        self.assertNotIn("DestroyItem(", EQUIP_ITEM)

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
        self.assertIn("for (std::size_t const index : plan.moveOut)", EQUIP_ITEM)
        self.assertNotIn("if (!contentsMoved || !oldBagBag->IsEmpty())", EQUIP_ITEM)
        self.assertIn("!oldBagBag->IsEmpty() && !carriedBySwap", EQUIP_ITEM)


if __name__ == "__main__":
    unittest.main()
