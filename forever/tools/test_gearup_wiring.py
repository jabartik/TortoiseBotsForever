#!/usr/bin/env python3
"""Wiring pins for `.tb gearup` (#778): the command row, the test-kit permission gate, the equip path and the option-OFF stub.

The core calls cannot run without a server, so this reads the handler's own line: it must resolve its target through the test-kit rule
(`ResolveAddress`, which refuses another real player's character), grant through the additem path (`items::Grant`), and move the instance
with the core's own equip calls (`CanEquipItem`, `SwapItem`). It also pins the docs and changelog entry a user can see.

Run: python3 -m unittest forever/tools/test_gearup_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPTS = ROOT / "forever/src/TbScripts.cpp"
HANDLER = ROOT / "forever/src/host/TbGearup.cpp"
PURE = ROOT / "forever/src/host/cmd/TbGearupPure.h"
STUB = ROOT / "forever/src/host/TbH3Off.cpp"
DOC = ROOT / "docs/server/admin-commands.md"
COMMANDS = ROOT / "docs/play/commands/README.md"


def read(path):
    return path.read_text(encoding="utf-8")


class CommandRow(unittest.TestCase):
    def test_registered_under_the_tb_table_with_the_gm_permission(self):
        text = read(SCRIPTS)
        row = re.search(r'\{\s*"gearup"\s*,\s*TortoiseBots::h3::HandleGearup\s*,\s*rbac::RBAC_PERM_COMMAND_GM\s*,\s*Console::Yes\s*\}', text)
        self.assertIsNotNone(row, "`.tb gearup` is not registered with the GM permission")

    def test_option_off_build_answers_with_the_engine_refusal(self):
        text = read(STUB)
        row = re.search(r'bool HandleGearup\(ChatHandler\* handler, Trinity::ChatCommands::Tail args\)\s*\{\s*return NotBuilt\(handler, args, "gearup"\);',
                        text)
        self.assertIsNotNone(row, "the option-OFF stub must answer engine-not-built")


class PermissionGate(unittest.TestCase):
    def setUp(self):
        self.text = read(HANDLER)

    def test_engine_and_test_target_gate(self):
        self.assertIn('RequireBuilt(handler, args, "gearup")', self.text)
        self.assertIn("ResolveAddress(args, pos, SenderPlayer(handler), false, true)", self.text)
        # The target rule is the test kit's: a host bot or the sender's own character, never another real player.
        self.assertNotIn("ObjectAccessor::FindPlayer", self.text)
        self.assertNotIn("sWorld", self.text)

    def test_no_database_write_from_the_world_thread(self):
        for word in ("DirectExecute", "DirectCommitTransaction", "CharacterDatabase", "LoginDatabase", "WorldDatabase"):
            self.assertNotIn(word, self.text)

    def test_owned_bot_can_receive_the_admin_gear_order(self):
        command = self.text.partition("bool HandleGearup(")[2]
        gear = self.text.partition("void GearUpTarget(")[2].partition("} // namespace")[0]
        self.assertNotIn('"owned-bot"', command)
        self.assertNotIn("IsOwnedBot(", command)
        self.assertNotIn("IsOwnedBot(", gear)
        self.assertIn("GearUpTarget(&reply, target, role", command)


class EquipPath(unittest.TestCase):
    def setUp(self):
        self.text = read(HANDLER)

    def test_choice_comes_from_the_pure_rule_and_the_gear_index(self):
        # The command's attempt order is the pure rule's (#1070): OrderCandidates is the base order Preferred, with the
        # class's armour type as a tie-break inside a five percent band.
        self.assertIn("gearup::OrderCandidates(part)", self.text)
        order = read(PURE)
        order = order[order.index("inline void OrderCandidates("):]
        self.assertIn("std::sort(candidates.begin(), candidates.end(), Preferred);", order)
        self.assertIn("gearup::Eligible(", self.text)
        self.assertIn("gear::SlotCandidates(slot)", self.text)
        self.assertIn("ai::GearSetSlotOrder()", self.text)

    def test_grant_and_swaps_like_additem_and_equip(self):
        self.assertIn("items::Grant(", self.text)
        # The intended slot is passed on, so a paired slot cannot undo one this command keeps.
        self.assertIn("target->CanEquipItem(wantedSlot, dest, fresh, true)", self.text)
        self.assertIn("target->SwapItem(fresh->GetPos(), dest)", self.text)
        # A candidate the live character cannot use is skipped and the next piece is tried (weapon skill, unique, two-hand state, a
        # full backpack): one refused pick must not leave the slot empty.
        self.assertIn("EquipGranted(target, itemId, slot, answer)", self.text)
        self.assertIn("kMaxAttempts", self.text)
        # The core's own probe drops a piece the character can never wear (a missing weapon skill) before the slot spends one of its
        # four attempts on it, so four untrained skills cannot hide a usable fifth piece.
        self.assertIn("target->CanEquipNewItem(slot, probe, candidate.itemId, true)", self.text)
        self.assertLess(self.text.index("target->CanEquipNewItem(slot, probe, candidate.itemId, true)"),
                        self.text.index("kMaxAttempts"))
        # A grant that auto-equipped a sibling slot is moved to the slot the command chose.
        self.assertIn("target->SwapItem(fresh->GetPos(), wantedPos)", self.text)
        # A refused slot must not leave the granted instance in the bags, and no off hand is destroyed or mailed.
        self.assertIn("DestroyGranted(target, guid)", self.text)
        self.assertNotIn("ReleaseReplacedItem", self.text)

    def test_blue_before_green_and_lower_id_break_the_tie(self):
        text = read(PURE)
        self.assertIn("candidate.quality > other.quality", text)
        self.assertIn("candidate.itemId < other.itemId", text)

    def test_bag_room_counts_the_offhand_a_two_hander_moves(self):
        # A two-hander onto the main hand moves the worn off hand into the bags too; with no room the core mails it, so the handler
        # probes both pieces before the swap.
        self.assertIn("gearup::OffhandMovesForSwap(", self.text)
        self.assertIn("target->CanStoreItem(NULL_BAG, NULL_SLOT, offhandRoom", self.text)

    def test_every_slot_reserves_its_final_piece(self):
        # A kept slot reserves its piece for the paired slot too, so a rerun cannot grant a second copy of a non-unique ring or trinket.
        self.assertIn("gearup::ReserveSlot(current->GetEntry(), picked)", self.text)
        self.assertEqual(self.text.count("gearup::ReserveSlot("), 3)

    def test_paired_slots_do_not_duplicate_a_worn_piece(self):
        # The piece worn in the other finger or trinket slot is not a candidate for its pair.
        self.assertIn("gearup::DuplicatesPairedSlot(", self.text)

    def test_scoring_reads_the_core_caster_power(self):
        # A flagged caster weapon's implicit spell power or healing is part of its tooltip value, so the score reads it.
        self.assertIn("sRandomItemMgr.CalculateStatWeight(", self.text)
        scorer = (ROOT / "ai/playerbot/RandomItemWeights.cpp").read_text()
        self.assertIn("GetClassicCasterPower(", scorer.split("uint32 RandomItemMgr::CalculateRandomEnchantId")[0])

    def test_a_grant_on_the_wrong_body_slot_is_rolled_back(self):
        # A dual wielder's free off hand can take a one-hander the command picked for the main hand. The handler first stages it in the
        # bags so the checked swap can place it, and only undoes the grant when that is impossible too.
        self.assertIn("target->CanStoreItem(NULL_BAG, NULL_SLOT, storeRoom, fresh, false)", self.text)
        self.assertIn('answer.why = "wrong-slot"', self.text)
        self.assertIn("target->DestroyItem(fresh->GetBagSlot(), fresh->GetSlot(), true)", self.text)

    def test_a_worn_slot_ranks_improvements_first(self):
        # A worn piece restricts the attempts in both modes, so a weaker piece can never hide or displace a better one; with
        # `replace` the whole pool is ranked, so the filter is what keeps a worse fallback off the body.
        self.assertIn("gearup::GrantableAttempts(", self.text)
        self.assertIn('say("kept", wornEntry', self.text)

    def test_a_dead_character_is_refused_before_any_change(self):
        # A dead target cannot be equipped at all: the core's SwapItem refuses it. Say so once instead of answering `none` per slot.
        self.assertIn('return Fail(handler, args, "gearup", "dead"', self.text)

    def test_a_lower_armour_type_fills_a_slot_the_spec_type_has_not(self):
        # Every class keeps its lower armour types: the fallback keeps a level band from losing a slot to an empty top type.
        self.assertIn("ClassCanWearAnyArmorSubClass(", read(PURE))

    def test_a_two_hander_must_beat_the_worn_pair(self):
        self.assertIn("gearup::TwoHandBeatsPair(", self.text)

    def test_fury_main_hand_uses_the_live_weapon_delay(self):
        self.assertIn("gearup::PrefersSlowMainHand(context)", self.text)
        self.assertIn("entry.mainHandDelay = proto->GetDelay()", self.text)
        self.assertIn("worn.mainHandDelay = currentProto->GetDelay()", self.text)

    def test_fury_speed_order_is_limited_by_the_score_band(self):
        pure = read(PURE)
        preferred = pure.partition("inline bool Preferred(")[2].partition("\n}")[0]
        order = pure.partition("inline void OrderCandidates(")[2].partition("\n}")[0]
        self.assertNotIn("mainHandDelay", preferred)
        self.assertIn("WithinScoreBand(", order)

    def test_fury_worn_weapon_uses_the_same_score_band(self):
        pure = read(PURE)
        replaces = pure.partition("inline bool Replaces(")[2].partition("\n}")[0]
        self.assertIn("WithinScoreBand(", replaces)
        self.assertLess(replaces.index("WithinScoreBand("), replaces.index("return candidate.mainHandDelay > worn.mainHandDelay"))

    def test_fury_worn_weapon_uses_score_across_qualities(self):
        pure = read(PURE)
        replaces = pure.partition("inline bool Replaces(")[2].partition("\n}")[0]
        self.assertIn("candidate.quality == worn.quality && candidate.mainHandDelay != worn.mainHandDelay", replaces)
        self.assertNotIn("return candidate.quality", replaces)

    def test_fury_worn_two_hander_gives_way_after_dual_wield_is_learned(self):
        worn = self.text.partition("bool WornBlocks(")[2].partition("int32 ScoreItem(")[0]
        self.assertIn("ai::WornWeaponBlocksSpec(", worn)
        self.assertIn("target->CanDualWield()", worn)

    def test_loot_upgrades_respect_the_warrior_weapon_setup(self):
        usage = read(ROOT / "ai/playerbot/strategy/values/ItemUsageValue.cpp")
        slots = usage.partition("uint8 ItemUsageValue::GetPreferredEquipSlot(")[2]
        gate = "!ai::WarriorHandUpgradeFits("
        self.assertIn(gate, slots)
        self.assertLess(slots.index(gate), slots.index("if (!equipped)"))
        self.assertIn("!TortoiseBots::BotMgr::Instance().IsOwnedBot(bot->GetGUID())", slots[:slots.index(gate)])


class BagsAndRetiredItems(unittest.TestCase):
    def setUp(self):
        self.text = read(HANDLER)

    def test_empty_bag_slots_are_filled_before_the_gear_goes_on(self):
        # The replaced pieces go into the bags, so the bags come first. Never for the sender's own character.
        command = self.text.partition("bool HandleGearup(")[2]
        self.assertIn("if (target != sender && IsHostBot(target))\n            tally.bags = poolbags::FillEmptySlots(target);",
                      command)
        self.assertLess(command.index("poolbags::FillEmptySlots(target)"), command.index("GearUpTarget(&reply, target, role"))
        self.assertIn("total.bags += tally.bags;", command)
        self.assertIn('if (total.bags)\n        end.N("bags", total.bags);', command)

    def test_a_retired_item_is_no_candidate(self):
        gear = self.text.partition("void GearUpTarget(")[2].partition("} // namespace")[0]
        loop = gear.partition("gear::SlotCandidates(slot)")[2].partition("pool.push_back(entry);")[0]
        self.assertIn("if (gear::GearItemIsRetired(candidate.itemId))\n                continue;", loop)
        # The same question the source gate asks; its holiday rule is separate and not part of gearup.
        source = read(ROOT / "forever/src/host/gear/TbGearSourceTier.cpp")
        self.assertIn("record.retired = GearItemIsRetired(itemId) || holiday;", source)
        question = source.partition("bool GearItemIsRetired(uint32 itemId)")[2].partition("\n}")[0]
        self.assertIn("ITEM_FLAG_DEPRECATED", question)
        self.assertIn("GearNameLooksRetired(name)", question)
        self.assertNotIn("Holiday", question)
        self.assertNotIn("SourceGateAllows", gear)


class ReplacedPiece(unittest.TestCase):
    """`replace` destroys the one piece the swap displaced, on a test or run bot only (#827)."""

    def setUp(self):
        self.text = read(HANDLER)

    def test_the_destroy_decision_is_the_pure_rule(self):
        self.assertIn("gearup::DestroysReplacedPiece(", self.text)

    def test_the_account_is_a_pool_or_test_account(self):
        # `.tb login` takes a character from any account, so the destroy reads the account and applies the `.tb create` rule itself.
        self.assertIn("AccountMgr::GetName(", self.text)
        self.assertIn("TortoiseBots::world::CreateAccountAllowed(", self.text)
        self.assertIn("livekeys::Get().testAccounts", self.text)
        self.assertIn('"account-not-allowed"', self.text)

    def test_real_players_bots_and_the_sender_keep_their_gear(self):
        # An owner's alt, a hired companion and a claimed bot are a real player's bots; the sender's own character is a real player.
        self.assertIn("BotMgr::Instance().IsOwnedBot(", self.text)
        self.assertIn("HireLifecycle::Instance().IsHired(", self.text)
        self.assertIn("ClaimLifecycle::Instance().MayBeClaimed(", self.text)
        self.assertIn("sender == target", self.text)

    def test_quest_items_and_pieces_in_a_trade_are_kept(self):
        self.assertIn("replace::IsQuestItem(", self.text)
        self.assertIn("piece->IsInTrade()", self.text)
        self.assertIn("ITEM_FLAG_NO_USER_DESTROY", self.text)

    def test_only_the_displaced_piece_is_destroyed_after_the_swap(self):
        # The destroy re-resolves the displaced GUID after the swap (a merged stack is gone), checks it is a single bag item, and
        # destroys that one instance; the off hand a two-hander moves is never passed in.
        self.assertIn("answer.displaced", self.text)
        self.assertIn("piece->GetCount() != 1", self.text)
        self.assertIn("target->DestroyItem(piece->GetBagSlot(), piece->GetSlot(), true)", self.text)

    def test_each_destroy_is_logged_and_reported(self):
        self.assertIn('TC_LOG_INFO("tortoisebots", "TestKit: .tb gearup destroyed', self.text)
        self.assertIn('.N("destroyed", total.destroyed)', self.text)

    def test_the_plain_upgrade_keeps_its_piece(self):
        # `replace` is the only switch: DestroyReplaced is called with the command's own flag.
        self.assertIn("DestroyReplaced(target, answer.displaced, replace, sender, keptWhy)", self.text)


class Docs(unittest.TestCase):
    def test_admin_commands_lists_the_command(self):
        self.assertIn(".tb gearup", read(DOC))

    def test_command_index_lists_the_command(self):
        self.assertIn(".tb gearup", read(COMMANDS))


if __name__ == "__main__":
    unittest.main()
