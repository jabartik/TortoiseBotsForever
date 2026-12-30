#!/usr/bin/env python3
"""What the memory-only run items (forever/src/host/run/TbRunGiveItems.cpp) lean on in the core, read at
forever/PINNED_CORE: a core update that changes one of these can let a given item reach the database. Skipped where no
core checkout holding the pin is readable (FOREVER_CORE, ~/ForeverCore).

Run: python3 -m unittest forever/tools/test_run_memory_items_core.py
"""
import os
import re
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
PIN = (ROOT / "forever" / "PINNED_CORE").read_text().strip()


def checkout():
    for core in (os.environ.get("FOREVER_CORE"), Path.home() / "ForeverCore", Path.home() / f"ForeverCore-{PIN[:9]}"):
        if core and subprocess.run(["git", "-C", str(core), "cat-file", "-e", f"{PIN}^{{commit}}"],
                                   capture_output=True).returncode == 0:
            return str(core)
    return None


CORE = checkout()


def source(path):
    return subprocess.run(["git", "-C", CORE, "show", f"{PIN}:src/server/{path}"], capture_output=True, text=True,
                          check=True).stdout


def function(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}\n", start)]


@unittest.skipUnless(CORE, "no core checkout holding forever/PINNED_CORE")
class TheCoreStillKeepsAGivenItemInMemory(unittest.TestCase):
    def test_only_a_new_item_inserts_its_row(self):
        item = source("game/Entities/Item/Item.cpp")
        self.assertEqual(item.count("CHAR_REP_ITEM_INSTANCE"), 1)
        self.assertIn("uState == ITEM_NEW ? CHAR_REP_ITEM_INSTANCE : CHAR_UPD_ITEM_INSTANCE", item)
        sql = source("database/Database/Implementation/CharacterDatabase.cpp")
        self.assertRegex(sql, r'CHAR_UPD_ITEM_INSTANCE, "UPDATE item_instance SET [^"]* WHERE guid = \?"')

    def test_a_stored_item_can_be_taken_out_of_the_save_queue(self):
        body = function(source("game/Entities/Item/Item.cpp"), "void Item::SetState(ItemUpdateState state, Player* forplayer)")
        self.assertIn("DetachFromUpdateQueue();\n        uState = ITEM_UNCHANGED;", body)
        self.assertIn("if (uState != ITEM_NEW)\n            uState = state;", body)
        self.assertIn("bool m_lootGenerated;", source("game/Entities/Item/Item.h"))

    def test_the_loot_mark_refuses_merge_split_move_and_trade(self):
        item = source("game/Entities/Item/Item.cpp")
        for signature in ("bool Item::CanBeTraded(bool mail, bool trade) const",
                          "InventoryResult Item::CanBeMergedPartlyWith(ItemTemplate const* proto) const"):
            self.assertIn("if (m_lootGenerated)", function(item, signature))
        player = source("game/Entities/Player/Player.cpp")
        self.assertIn("m_lootGenerated", function(player, "InventoryResult Player::CanTakeMoreSimilarItems(uint32 entry, uint32 count, Item* pItem"))
        self.assertIn("if (pSrcItem->m_lootGenerated)", function(player, "void Player::SplitItem(uint16 src, uint16 dst, uint32 count)"))

    def test_the_move_check_does_not_refuse_it_but_bank_and_equip_do(self):
        player = source("game/Entities/Player/Player.cpp")
        counted = function(player, "InventoryResult Player::CanTakeMoreSimilarItems(uint32 entry, uint32 count, Item* pItem")
        refusal = counted[counted.index("if (pItem && pItem->m_lootGenerated)"):]
        # no rejected count is set, so CanStoreItem goes on: the module's own moves must ask the registry
        self.assertTrue(refusal.startswith("if (pItem && pItem->m_lootGenerated)\n        return EQUIP_ERR_LOOT_GONE;"))
        store = function(player, "InventoryResult Player::CanStoreItem(uint8 bag, uint8 slot, ItemPosCountVec &dest, uint32 entry")
        self.assertIn("if (count == no_similar_count)", store)
        for signature in ("InventoryResult Player::CanBankItem(", "InventoryResult Player::CanEquipItem("):
            self.assertRegex(function(player, signature),
                             r"InventoryResult res = CanTakeMoreSimilarItems\(pItem\);\s*if \(res != EQUIP_ERR_OK\)\s*return res;")

    def test_trade_mail_auction_and_guild_bank_ask_the_item(self):
        for path in ("game/Handlers/TradeHandler.cpp", "game/Handlers/MailHandler.cpp",
                     "game/Handlers/AuctionHouseHandler.cpp", "game/Guilds/Guild.cpp"):
            self.assertIn("CanBeTraded(", source(path), path)

    def test_a_position_row_without_an_item_row_is_dropped(self):
        sql = source("database/Database/Implementation/CharacterDatabase.cpp")
        self.assertRegex(sql, r'CHAR_SEL_CHARACTER_INVENTORY, "SELECT [^;]*?FROM character_inventory ci JOIN item_instance ii ON ci\.item = ii\.guid')
        start = function(source("game/Globals/ObjectMgr.cpp"), "void ObjectMgr::SetHighestGuids()")
        self.assertIn("SELECT MAX(guid) FROM item_instance", start)
        self.assertRegex(start, re.escape('DELETE FROM character_inventory WHERE item >= '))


if __name__ == "__main__":
    unittest.main()
