#!/usr/bin/env python3
"""Wiring pins for the hunter ammo refill fix round.

The refill host (forever/src/host/run/TbRunAmmo.cpp) must not destroy items, must keep its cooldown
table out of RunRec and out of a function-local static map, the two new keys ship at 0 and are read with
the reserve clamp, and the docs name both keys.

Run: python3 -m unittest forever/tools/test_run_ammo_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
CONF = ROOT / "forever" / "conf" / "tortoisebots.conf.dist"
LOADER = ROOT / "forever" / "src" / "host" / "run" / "TbRunTuning.cpp"
TUNING = ROOT / "runtime" / "DungeonRunTuning.h"
AMMO_CPP = ROOT / "forever" / "src" / "host" / "run" / "TbRunAmmo.cpp"
RUN_H = ROOT / "forever" / "src" / "host" / "run" / "TbRun.h"
CONFIG_DOC = ROOT / "docs" / "server" / "configuration.md"
LEADER_DOC = ROOT / "docs" / "play" / "dungeon-run-leader.md"

KEYS = ("AmmoForeverCrafted", "AmmoFreeSlotReserve")


def function_body(source, signature_regex):
    m = re.search(signature_regex, source)
    assert m, f"function not found: {signature_regex}"
    start = source.index("{", m.end())
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class RunAmmoWiring(unittest.TestCase):
    def setUp(self):
        self.conf = CONF.read_text()
        self.loader = LOADER.read_text()
        self.tuning = TUNING.read_text()
        self.cpp = AMMO_CPP.read_text()

    def test_template_ships_both_keys_at_zero(self):
        for key in KEYS:
            m = re.search(rf"^TortoiseBots\.Run\.{key}\s*=\s*(\S+)\s*$", self.conf, re.M)
            self.assertIsNotNone(m, f"TortoiseBots.Run.{key} is not set in tortoisebots.conf.dist")
            self.assertEqual(m.group(1), "0", f"TortoiseBots.Run.{key} does not ship 0")

    def test_tuning_has_both_fields(self):
        self.assertRegex(self.tuning, r"\bammoForeverCrafted\b")
        self.assertRegex(self.tuning, r"\bammoFreeSlotReserve\b")

    def test_loader_reads_both_keys_and_clamps_reserve(self):
        self.assertRegex(self.loader,
                         r'GetBoolDefault\(\s*"TortoiseBots\.Run\.AmmoForeverCrafted"')
        self.assertRegex(self.loader,
                         r'(?s)"TortoiseBots\.Run\.AmmoFreeSlotReserve".*?\b0,\s*16\b')

    def test_no_destroy_item_call_remains(self):
        self.assertIsNone(re.search(r"\bDestroyItem\s*\(", self.cpp),
                          "TbRunAmmo.cpp must not destroy items")

    def test_cooldown_is_not_in_runrec(self):
        self.assertNotIn("ammoRefillMs", RUN_H.read_text())

    def test_cooldown_store_is_heap_map_not_function_static(self):
        self.assertNotIn("static std::map", self.cpp)
        self.assertRegex(self.cpp, r"new std::map<ObjectGuid,\s*std::uint32_t>")

    def test_fallback_topups_run_before_reserve_limit(self):
        body = function_body(self.cpp, r"bool FillBags\(Player\* bot, std::uint32_t ammoId\)")
        first_topup = body.find("TopUpStack(")
        reserve_use = body.find("NewStacksAllowed(")
        self.assertGreaterEqual(first_topup, 0, "FillBags must top up existing stacks")
        self.assertGreaterEqual(reserve_use, 0, "FillBags must apply the free-slot reserve")
        self.assertLess(first_topup, reserve_use, "top-ups must not wait on the reserve rule")

    def test_no_room_requires_a_blocked_refill(self):
        refill = function_body(self.cpp, r"void RefillBot\(")
        self.assertRegex(refill, r'else if \(noRoomForNewStack\)\s*freeammo::NoteNoAmmoRoom\(bot, "run refill"\);')
        self.assertIn("noRoomForNewStack = FillAmmoBag(", refill)
        self.assertIn("noRoomForNewStack = FillBags(", refill)

        # Full stacks of the selected ammo in a quiver leave nothing to refill.
        quiver = function_body(self.cpp, r"bool FillAmmoBag\(")
        self.assertRegex(quiver, r"if \(!item\)\s*\{\s*hasEmptySlot = true;")
        self.assertIn("hasOtherItem = hasOtherItem || slots[i].entry != ammoId;", quiver)
        self.assertIn("return !hasEmptySlot && hasOtherItem;", quiver)

        plain = function_body(self.cpp, r"bool FillBags\(")
        self.assertRegex(plain, r"if \(wantStacks == 0\)\s*return false;")
        self.assertRegex(plain, r"if \(freeSlots == 0 \|\| allowedStacks == 0\)\s*return true;")

    def test_empty_slot_refusal_logs_the_core_inventory_error(self):
        give = (AMMO_CPP.parent / "TbRunGiveItems.cpp").read_text()
        slot = function_body(give, r"bool EmptySlotFor\(")
        self.assertRegex(slot, r"result = bot->CanStoreNewItem\([^;]+;\s*if \(storeResult\)\s*\*storeResult = result;")
        self.assertIn("EmptySlotFor(bot, item, count, dest, wantedPos, ammoBagSubclass, storeResult)", give)
        stack = function_body(self.cpp, r"bool GiveAmmoStack\(")
        self.assertIn("wantedPos, true, &result", stack)
        self.assertRegex(stack, r'if \(!given && result != EQUIP_ERR_OK\)\s*sLog\.outString')
        self.assertIn("inventory error %u", stack)
        self.assertIn("static_cast<unsigned>(result)", stack)

    def test_docs_name_both_keys(self):
        config_doc = CONFIG_DOC.read_text()
        leader_doc = LEADER_DOC.read_text()
        for key in KEYS:
            name = f"TortoiseBots.Run.{key}"
            self.assertIn(name, config_doc)
            self.assertIn(name, leader_doc)

    def test_bag_pinned_items_are_skipped_in_ammo_and_bag_selection(self):
        pinned = function_body(self.cpp, r"bool BagPinned\(Player\* bot, std::uint32_t itemId\)")
        self.assertIn("FORCE_USAGE_BAG", pinned)
        refill = function_body(self.cpp, r"void RefillBot\(Player\* bot, std::uint32_t nowMs\)")
        select_ammo_pos = refill.find("SelectAmmo(")
        select_bag_pos = refill.find("SelectBag(")
        self.assertGreaterEqual(select_ammo_pos, 0, "RefillBot must select ammo via SelectAmmo")
        self.assertGreaterEqual(select_bag_pos, 0, "RefillBot must select bags via SelectBag")
        ammo_block = refill[select_ammo_pos:select_bag_pos]
        bag_block = refill[select_bag_pos:]
        self.assertIn("BagPinned(", ammo_block)
        self.assertIn("BagPinned(", bag_block)

    def test_ordinary_containers_exclude_profession_bags_and_reuse_plain_slots(self):
        ordinary = function_body(self.cpp, r"bool IsOrdinaryContainer\(Item\* item\)")
        self.assertIn("ITEM_CLASS_CONTAINER", ordinary)
        self.assertIn("ITEM_SUBCLASS_CONTAINER", ordinary)
        fill_bags = function_body(self.cpp, r"bool FillBags\(Player\* bot, std::uint32_t ammoId\)")
        self.assertIn("freeSlots = ai::FreePlainBagSlots(bot)", fill_bags)
        self.assertIn("NewStacksAllowed(freeSlots,", fill_bags)
        self.assertNotIn("FreeOrdinarySlots(", self.cpp)
        self.assertGreaterEqual(fill_bags.count("IsOrdinaryContainer("), 2)

    def test_party_in_combat_includes_commander_and_group_players_without_refilling_them(self):
        combat = function_body(self.cpp, r"bool PartyInCombat\(RunRec const& rec\)")
        self.assertIn("rec.leader", combat)
        self.assertIn("rec.commander", combat)
        self.assertIn("rec.bindingPlayer", combat)
        self.assertRegex(combat, r"if\s*\(\s*rec\.bindingPlayerInParty\s*&&[^;{]*rec\.bindingPlayer")
        self.assertIn("rec.bound", combat)
        self.assertIn("GetMemberSlots()", combat)
        entry = function_body(self.cpp, r"void RefillRunAmmo\(RunRec& rec, std::uint32_t nowMs\)")
        self.assertIn("PartyInCombat(rec)", entry)
        self.assertNotIn("rec.commander", entry)
        self.assertNotIn("rec.bindingPlayer", entry)
        self.assertNotIn("GetMemberSlots", entry)


if __name__ == "__main__":
    unittest.main()
