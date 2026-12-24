#!/usr/bin/env python3
"""Wiring pins for the closed ammunition gap: every free ammunition stack the host hands out carries the run-item guard
(host/run/TbRunGiveItems.cpp): the dungeon run's refill (TbRunAmmo.cpp) goes through GiveRunItem and tops up only guarded
stacks, and the item cheat (PlayerbotAI.cpp) guards the stack it tops up or creates.

Run: python3 -m unittest forever/tools/test_ammo_guard_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
RUN_AMMO = ROOT / "forever" / "src" / "host" / "run" / "TbRunAmmo.cpp"
GIVE_H = ROOT / "forever" / "src" / "host" / "run" / "TbRunGiveItems.h"
GIVE_CPP = ROOT / "forever" / "src" / "host" / "run" / "TbRunGiveItems.cpp"
REGISTRY = ROOT / "runtime" / "RunGivenItemRegistry.h"
AI = ROOT / "ai" / "playerbot" / "PlayerbotAI.cpp"


def code(path):
    return re.sub(r"//[^\n]*", "", path.read_text())


def block(source, start_marker, end_marker):
    start = source.index(start_marker)
    end = source.index(end_marker, start)
    return source[start:end]


class AmmoGuardWiring(unittest.TestCase):
    def test_run_ammo_creates_only_through_the_guard(self):
        src = code(RUN_AMMO)
        self.assertNotIn("StoreNewItem(", src)
        self.assertNotIn("StoreNewItemInBestSlots(", src)
        self.assertNotIn("CreateItem(", src)
        self.assertIn("GiveRunItem(bot, ammoId, kAmmoStackSize, 0, RunGivenItems::Kind::RunAmmo", src)
        self.assertEqual(src.count("GiveRunItem(bot, ammoId, kAmmoStackSize, 0, RunGivenItems::Kind::RunAmmo"), 2)

    def test_run_ammo_tops_up_only_guarded_stacks(self):
        src = code(RUN_AMMO)
        top = block(src, "void TopUpStack(Player* bot", "bool StoreFullStack(")
        self.assertIn("IsFreeAmmoStack(item)", top)
        fill = block(src, "void FillAmmoBag(", "void TopUpStack(")
        self.assertIn("IsFreeAmmoStack(item)", fill)
        self.assertEqual(fill.count("IsFreeAmmoStack(item)"), 1, "the quiver top-up must check the guard")

    def test_the_item_cheat_guards_its_ammo_stack(self):
        src = code(AI)
        cheat = block(src, "HasCheat(BotCheatMask::item)", "InitThrown()")
        self.assertIn("#include \"host/run/TbRunGiveItems.h\"", code(AI))
        self.assertIn("GuardFreeAmmoStack(bot, item, TortoiseBots::RunGivenItems::Kind::CheatAmmo)", cheat)
        self.assertIn("item->SetCount(tbhost::GetItemStackable(itemTpl));", cheat)
        self.assertIn("break;", cheat[cheat.index("GuardFreeAmmoStack("):])
        self.assertIn("InitAmmo();", cheat)

    def test_the_guard_helper_marks_and_records_the_stack(self):
        give = code(GIVE_H)
        self.assertIn("Item* GuardFreeAmmoStack(Player* bot, Item* item, RunGivenItems::Kind kind);", give)
        impl = block(code(GIVE_CPP), "Item* GuardFreeAmmoStack(", "namespace")
        for needed in ("item->SetBinding(true);", "item->m_lootGenerated = true;", "RunGivenItems::Add(",
                       "ITEM_UNCHANGED", "ITEM_CHANGED"):
            self.assertIn(needed, impl)

    def test_registry_kinds_and_use_exemption(self):
        registry = code(REGISTRY)
        self.assertIn("RunAmmo", registry)
        self.assertIn("CheatAmmo", registry)
        barred = block(registry, "inline bool Barred(", "inline void ForgetBot(")
        self.assertIn("Kind::RunAmmo", barred)
        self.assertIn("Kind::CheatAmmo", barred)
        sweep = block(code(GIVE_CPP), "void SweepRunItems()", "Item* LentItemOf(")
        self.assertIn("Kind::RunAmmo", sweep)
        self.assertIn("Kind::CheatAmmo", sweep)

    def test_party_take_back_leaves_run_and_cheat_ammo_alone(self):
        party = code(ROOT / "forever" / "src" / "host" / "TbPartyAmmo.cpp")
        self.assertNotIn("Kind::RunAmmo", party)
        self.assertNotIn("Kind::CheatAmmo", party)


if __name__ == "__main__":
    unittest.main()
