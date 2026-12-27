#!/usr/bin/env python3
"""Wiring pins for the closed ammunition gap: every free ammunition stack the host hands out carries the run-item guard
(host/run/TbRunGiveItems.cpp) as its own new stack. The dungeon run's refill (TbRunAmmo.cpp), the item cheat, starter
rounds and maintenance (TbFreeAmmo.cpp) go through GiveRunItem; only a guard-created stack may be topped up, and a
player's own character gets nothing from the item cheat.

Run: python3 -m unittest forever/tools/test_ammo_guard_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
RUN_AMMO = ROOT / "forever" / "src" / "host" / "run" / "TbRunAmmo.cpp"
FREE_AMMO = ROOT / "forever" / "src" / "host" / "TbFreeAmmo.cpp"
FREE_AMMO_H = ROOT / "forever" / "src" / "host" / "TbFreeAmmo.h"
FIELD_KIT = ROOT / "forever" / "src" / "host" / "TbFieldKit.cpp"
GIVE_H = ROOT / "forever" / "src" / "host" / "run" / "TbRunGiveItems.h"
GIVE_CPP = ROOT / "forever" / "src" / "host" / "run" / "TbRunGiveItems.cpp"
REGISTRY = ROOT / "runtime" / "RunGivenItemRegistry.h"
AI = ROOT / "ai" / "playerbot" / "PlayerbotAI.cpp"
PET = ROOT / "forever" / "src" / "host" / "TbHostPetFactory.cpp"
UPKEEP = ROOT / "forever" / "src" / "host" / "player" / "TbUpkeep.cpp"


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
        self.assertEqual(src.count("GiveRunItem(bot, ammoId, kAmmoStackSize, 0, RunGivenItems::Kind::RunAmmo"), 1)
        self.assertIn("GiveAmmoStack(bot, bagSlot, slot, ammoId);", src)
        self.assertIn("if (!GiveAmmoStack(bot, bag, slot, ammoId))", src)

    def test_run_ammo_tops_up_only_guarded_stacks(self):
        src = code(RUN_AMMO)
        top = block(src, "void TopUpStack(Player* bot", "bool StoreFullStack(")
        self.assertIn("IsFreeAmmoStack(item)", top)
        self.assertIn("item->SetCount(want);", top)
        self.assertNotIn("ITEM_CHANGED", top)
        fill = block(src, "bool FillAmmoBag(", "void TopUpStack(")
        self.assertIn("IsFreeAmmoStack(item)", fill)
        self.assertNotIn("ITEM_CHANGED", fill)
        self.assertIn("freeammo::MayHoldGuardedAmmo(bot)", block(src, "void RefillBot(", "Item* ranged"))

    def test_free_ammo_goes_only_through_the_guard(self):
        src = code(FREE_AMMO)
        for banned in ("StoreNewItem(", "StoreNewItemInBestSlots(", "Item::CreateItem(", "GuardFreeAmmoStack("):
            self.assertNotIn(banned, src)
        self.assertIn("run::GiveRunItem(bot, itemId, count, 0, kind)", src)
        self.assertIn("RunGivenItems::Kind::CheatAmmo", src)
        self.assertIn("RunGivenItems::Kind::StarterAmmo", src)
        self.assertIn("partyammo::Serves(bot)", src)
        self.assertIn("MayHoldGuardedAmmo(bot)", src)
        self.assertIn("IsOwnCharacter(bot)", src)
        self.assertIn("AltBotService::Instance().IsAutonomous(guid)", src)
        self.assertEqual(code(GIVE_H).count("GuardFreeAmmoStack"), 0)
        self.assertEqual(code(GIVE_CPP).count("GuardFreeAmmoStack"), 0)

    def test_the_item_cheat_uses_the_guarded_host_functions(self):
        src = code(AI)
        cheat = block(src, "if (HasCheat(BotCheatMask::item)", "RefillPoolRations()")
        self.assertIn("freeammo::RefillCheatAmmo(bot)", cheat)
        self.assertIn("freeammo::EnsureCheatThrown(bot)", cheat)
        for banned in ("SetCount(", "InitAmmo()", "InitThrown()", "GuardFreeAmmoStack", "StoreNewItem"):
            self.assertNotIn(banned, cheat)

    def test_new_hunter_ammo_tries_the_matching_bag_before_the_backpack(self):
        src = code(GIVE_CPP)
        pick = block(src, "bool EmptySlotFor(", "uint64 GiveRunItem(")
        grant = block(src, "uint64 GiveRunItem(", "Item::CreateItem(")
        self.assertIn("RunGivenItems::Kind::StarterAmmo || kind == RunGivenItems::Kind::CheatAmmo", grant)
        self.assertIn("ITEM_SUBCLASS_AMMO_POUCH : ITEM_SUBCLASS_QUIVER", grant)
        self.assertIn("dest.front().count == count", pick)
        self.assertLess(pick.index("GetSubClass() == ammoBagSubclass"), pick.index("slot = INVENTORY_SLOT_ITEM_START"))

    def test_the_cheat_thrown_weapon_and_maintenance_use_the_guard(self):
        pet = code(PET)
        init_thrown = block(pet, "void PlayerbotFactory::InitThrown()", "\n}")
        self.assertIn("freeammo::EnsureCheatThrown(bot)", init_thrown)
        self.assertNotIn("StoreNewItemInBestSlots", init_thrown)
        self.assertNotIn("bot->DestroyItem", init_thrown)
        upkeep = code(UPKEEP)
        self.assertIn("freeammo::GiveMaintenanceAmmo(bot)", upkeep)
        self.assertIn("freeammo::GiveMaintenanceThrown(bot)", upkeep)
        self.assertNotIn("factory.InitAmmo()", upkeep)
        self.assertNotIn("fieldkit::StockThrown", upkeep)
        header = code(FREE_AMMO_H)
        for fn in ("RefillCheatAmmo", "EnsureCheatThrown", "GiveMaintenanceAmmo", "GiveMaintenanceThrown",
                   "IsOwnCharacter", "MayHoldGuardedAmmo", "GiveGuardedAmmo", "NoteNoAmmoRoom"):
            self.assertIn(fn, header)

    def test_the_hire_checks_bagged_thrown_before_the_item_count(self):
        grant = block(code(FIELD_KIT), "std::uint32_t Grant(", "template <typename Filter>")
        self.assertIn("freeammo::EquipHireThrown(", grant)
        self.assertLess(grant.index("freeammo::EquipHireThrown("), grant.index("bot->GetItemCount("))

    def test_the_hire_can_equip_the_guard_created_item_without_a_bag_slot(self):
        starter = block(code(FREE_AMMO), "bool GiveStarterThrown(", "bool GiveMaintenanceThrown(")
        self.assertIn("run::GiveRunItem(", starter)
        grant = block(code(GIVE_CPP), "uint64 GiveRunItem(", "#if defined(TORTOISEBOTS_SLICE1)")
        self.assertIn("!equipRanged && !EmptySlotFor(", grant)
        self.assertIn("bot->CanEquipItem(EQUIPMENT_SLOT_RANGED, equipDest, given,", grant)
        self.assertIn("bot->EquipItem(equipDest, given, true)", grant)

    def test_registry_kinds_index_and_no_overwrite(self):
        registry = code(REGISTRY)
        for kind in ("RunAmmo", "CheatAmmo", "StarterAmmo"):
            self.assertIn(kind, registry)
        add = block(registry, "inline bool Add(", "inline void Remove(")
        self.assertIn("if (!itemGuidLow || All().count(itemGuidLow))", add)
        self.assertIn("return false;", add)
        self.assertIn("ByBot()[bot].insert(itemGuidLow);", add)
        self.assertIn("GuidsOfBot(std::uint64_t bot)", registry)
        sweep = block(code(GIVE_CPP), "void SweepRunItems()", "Item* LentItemOf(")
        self.assertIn("kFreeAmmoSweepMs", sweep)
        self.assertIn("DirtyBots()", sweep)
        self.assertIn("IsFreeAmmoKind", sweep)
        self.assertIn("GuidsOfBot(botGuid)", sweep)
        take = block(registry, "inline void TakeBack(", "inline std::vector<std::uint64_t> Holders(")
        self.assertIn("DirtyBots().insert(entry.bot)", take)

    def test_party_take_back_leaves_run_and_cheat_ammo_alone(self):
        party = code(ROOT / "forever" / "src" / "host" / "TbPartyAmmo.cpp")
        self.assertIn("RunGivenItems::Kind::Ammo", party)
        self.assertNotIn("RunGivenItems::Kind::RunAmmo", party)
        self.assertNotIn("RunGivenItems::Kind::CheatAmmo", party)
        self.assertIn("RunGivenItems::GuidsOfBot", party)
        self.assertIn("bool Serves(Player* bot);", code(ROOT / "forever" / "src" / "host" / "TbPartyAmmo.h"))


if __name__ == "__main__":
    unittest.main()
