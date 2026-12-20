#!/usr/bin/env python3
"""Wiring pins for the bot panel's bag and upgrade status (TBF #62).

The rule lives in `forever/src/host/TbBotGiftPure.h` (checked by `forever/tools/test_bot_gift_pure.cpp`); these pins
prove the live half uses it:
  * the BOTSTATE fields carry `TortoiseBots::gift::FormatFields` with the bot's free slots and `BestGiftFor`, ahead of
    the trimmable `specs=` / `focus=` tail;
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
        call = "TortoiseBots::gift::FormatFields(bot->GetFreeInventorySlotCount(), BestGiftFor(bot, ai->GetMaster()))"
        self.assertIn(call, SRC)
        self.assertLess(SRC.index(call), SRC.index('",specs="'))

    def test_only_tradeable_usable_pieces(self):
        for pin in ("item->CanBeTraded(false, true)", "item->IsBindedNotWith(master)",
                    "master->CanUseItem(tpl) != EQUIP_ERR_OK", "master->FindEquipSlot(item, NULL_SLOT, true)",
                    "TortoiseBots::gift::Consider("):
            self.assertIn(pin, SRC)

    def test_no_offer_without_real_master(self):
        self.assertIn("BotMgr::Instance().IsBot(master->GetGUID())", SRC)


if __name__ == "__main__":
    unittest.main()
