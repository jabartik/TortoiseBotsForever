#!/usr/bin/env python3
"""An item a dungeon run creates for a member has one way into its bags: GiveRunItem (memory only, never saved). The only
other creation in the run's code is the hunter's quiver or pouch supply, which is not lent and is pinned here by number.

Run: python3 -m unittest forever/tools/test_run_item_creation_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
HOST = ROOT / "forever" / "src" / "host"
CREATES = re.compile(r"\b(CreateItem|StoreNewItem|EquipNewItem|StoreNewItemInBestSlots|StoreItem|EquipItem|AddItem|BankItem|"
                     r"MoveItemToInventory)\(")
# Calls into the module's stockers that create items (food, water, reagents, tools, test and gear kits).
STOCKERS = re.compile(r"\b(?:autofood|autotools|autohunterpet|testkit|fieldkit|poolbags)::(Stock\w*|Sync|Grant\w*|Give\w*|Fill\w*)\(")


def run_sources():
    return sorted((HOST / "run").glob("*.cpp")) + [HOST / "TbOrders.cpp"]


def code(path):
    """The file without // comments."""
    return re.sub(r"//[^\n]*", "", path.read_text(errors="replace"))


class OnlyOneWayIntoTheBags(unittest.TestCase):
    def test_every_creation_and_store_in_the_run_code_is_known(self):
        found = {}
        for path in run_sources():
            for name in CREATES.findall(code(path)):
                key = (path.name, name)
                found[key] = found.get(key, 0) + 1
        self.assertEqual(found, {
            ("TbRunGiveItems.cpp", "CreateItem"): 1,    # GiveRunItem
            ("TbRunGiveItems.cpp", "StoreItem"): 1,     # GiveRunItem
            ("TbRunGiveItems.cpp", "EquipItem"): 1,     # GiveRunItem, to an empty ranged slot
            ("TbRunAmmo.cpp", "EquipNewItem"): 1,       # supplies: the quiver or pouch
            ("TbRunAmmo.cpp", "StoreItem"): 1,          # a move of the bot's own stack
        })

    def test_the_only_stocker_is_the_rest_ration(self):
        found = [(path.name, name) for path in run_sources() for name in STOCKERS.findall(code(path))]
        # autohunterpet::Sync (the sneak row's release) gives a hunter his starter pet back and its spells, no bag item.
        self.assertEqual(found, [("TbRunSneak.cpp", "Sync"), ("TbOrders.cpp", "StockRations")])

    def test_both_creations_of_the_give_are_in_the_one_give(self):
        give = code(HOST / "run" / "TbRunGiveItems.cpp")
        start = give.index("uint64 GiveRunItem(Player* bot")
        body = give[start:give.index("\n}\n", start)]
        for needed in ("Item::CreateItem(", "bot->StoreItem(dest, given, true)", "given->m_lootGenerated = true;",
                       "stored->SetState(ITEM_UNCHANGED, bot);", "RunGivenItems::Add("):
            self.assertIn(needed, body)

    def test_the_three_users_go_through_it(self):
        give = code(HOST / "run" / "TbRunGiveItems.cpp")
        needed = give[give.index("void GiveNeeded(RunRec& rec"):]
        self.assertIn("GiveRunItem(bot, order.item, 1, rec.runId, RunGivenItems::Kind::Needed)", needed)
        # The sneak row's potion is one of the needed items.
        self.assertIn("GiveNeeded(rec, lead, RunItemNeed::SneakGiveOrders(", give)
        potions = code(HOST / "run" / "TbRunPotions.cpp")
        self.assertIn("GiveRunItem(bot, order.item, count, rec.runId, RunGivenItems::Kind::Potion)", potions)
        ammo = code(HOST / "run" / "TbRunAmmo.cpp")
        self.assertEqual(ammo.count("GiveRunItem(bot, ammoId, kAmmoStackSize, 0, RunGivenItems::Kind::RunAmmo"), 1)
        self.assertIn("GiveAmmoStack(bot, bagSlot, slot, ammoId);", ammo)
        self.assertIn("if (!GiveAmmoStack(bot, bag, slot, ammoId))", ammo)
        self.assertNotIn("StoreNewItem(", ammo)

    def test_the_run_keeps_no_item_table(self):
        for path in run_sources():
            self.assertNotIn("ai_run_given_item", code(path), path.name)


if __name__ == "__main__":
    unittest.main()
