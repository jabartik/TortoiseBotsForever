#!/usr/bin/env python3
"""Wiring pins for the bot panel's bag and upgrade status (TBF #62).

The rule lives in `forever/src/host/TbBotGiftPure.h` (checked by `forever/tools/test_bot_gift_pure.cpp`); these pins
prove the live half uses it:
  * the BOTSTATE fields carry a live free slot count and the last explicit gift read, ahead of `specs=`;
  * only a tradeable piece the master can use is offered (`CanBeTraded`, `IsBindedNotWith`, `CanUseItem`);
  * a masterless bot or a bot with a bot master gets no offer.

Run:
  python3 -m unittest forever/tools/test_bot_gift_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SRC = (ROOT / "forever/src/host/TbAddonBehaviorService.cpp").read_text()


class BotGiftWiring(unittest.TestCase):
    def test_fields_in_state_line_before_specs(self):
        call = "TortoiseBots::gift::FormatFields(bot->GetFreeInventorySlotCount(), offer)"
        self.assertIn(call, SRC)
        self.assertLess(SRC.index(call), SRC.index('",specs="'))
        self.assertIn("bags.checked = true", SRC)
        self.assertLess(SRC.index("if (bags.checked)"), SRC.index(call))
        self.assertIn("bags.offer = BestGiftFor(bot, master, bags.item)", SRC)
        self.assertIn("bags.recipient == requester->GetGUID()", SRC)
        self.assertIn("item->GetGUID() == bags.item", SRC)

    def test_only_tradeable_usable_pieces(self):
        for pin in ("item->CanBeTraded(false, true)", "item->IsBindedNotWith(master)",
                    "master->CanUseItem(tpl) != EQUIP_ERR_OK", "master->FindEquipSlot(item, NULL_SLOT, true)",
                    "TortoiseBots::gift::Consider("):
            self.assertIn(pin, SRC)

    def test_no_offer_without_real_master(self):
        self.assertIn("BotMgr::Instance().IsBot(master->GetGUID())", SRC)


if __name__ == "__main__":
    unittest.main()
