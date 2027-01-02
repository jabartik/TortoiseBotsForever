"""Check the level-60 rogue rows against the shared poison and spell actions."""

import re
import unittest

from forever.tools.test_rogue_dagger_wiring import body
from tools.test_rogue_shank_wiring import ROOT, ROGUE, method_body, read, rows, value

HOST = ROOT / "forever/src/host/TbHostRoguePoison.cpp"


class Level60Rogue(unittest.TestCase):
    def test_poison_hand_priority_and_fallback(self):
        strategy = ROGUE / "RogueStrategy.cpp"
        source = method_body(strategy, "RogueStrategy", "InitNonCombatTriggers")
        actions = re.findall(r'NextAction\("(apply [^"]+)", ([\d.]+)f\)', source)
        priority = {action: float(score) for action, score in actions}
        self.assertIn("apply deadly poison main hand", priority)
        self.assertGreater(priority["apply instant poison main hand"], priority["apply deadly poison main hand"])
        self.assertGreater(priority["apply deadly poison off hand"], priority["apply instant poison off hand"])
        fallback = body(read(ROGUE / "RogueTriggers.cpp"), "bool MainHandWeaponNoEnchantTrigger::IsActive()")
        self.assertIn("deadlyFallback && !RogueLevel60Pve(ai)", fallback)
        self.assertIn("OrderedPoisonWord(ai, true)", fallback)
        actions = read(ROGUE / "RogueActions.h")
        self.assertIn('ChoicePoisonItemIds("deadly")', body(actions, "class ApplyDeadlyPoisonAction"))
        for check in ("poisonLevel < requiredLevel", "EQUIPMENT_SLOT_MAINHAND : EQUIPMENT_SLOT_OFFHAND"):
            self.assertIn(check, body(actions, "class ApplyPoisonAction"))

    def test_non_pool_poison_protects_both_slots_and_uses_bag_stock(self):
        triggers = read(ROGUE / "RogueTriggers.cpp")
        header = read(ROGUE / "RogueTriggers.h")
        actions = read(ROGUE / "RogueActions.h")
        self.assertIn("return ai->GetBot()->GetLevel() >= 60 && !ai->IsInPvp();", header)
        for function in ("MainHandWeaponNoEnchantTrigger", "OffHandWeaponNoEnchantTrigger", "ChoicePoisonTrigger"):
            path = body(triggers, f"bool {function}::IsActive()")
            for check in ("IMBUE_ENCHANTMENT_SLOT", "TEMP_ENCHANTMENT_SLOT", "RogueLevel60Pve(ai)"):
                self.assertIn(check, path)
        spec = body(header, "class ApplyPoisonTrigger")
        self.assertIn("TEMP_ENCHANTMENT_SLOT", spec)
        self.assertIn("currentEnchantId", spec)
        self.assertIn("&& !RogueLevel60Pve(ai)", header)
        self.assertIn("&& !RogueLevel60Pve(ai)", actions)

    def test_pool_poison_can_select_a_rank_without_bag_stock(self):
        header = read(ROGUE / "RogueTriggers.h")
        self.assertIn("const bool cheat = ai->PoolPoisonSupplies()", header)
        actions = read(ROGUE / "RogueActions.h")
        execute = body(actions, "class ApplyPoisonAction").split("bool isPossible() override")[0]
        self.assertIn("ai->PoolPoisonSupplies()", execute)
        self.assertIn("poisonLevel < requiredLevel", execute)
        self.assertLess(execute.index("StockPoolPoison("), execute.index("ai->ImbueItem("))

    def test_pool_poison_uses_a_single_guarded_item_with_a_retry_delay(self):
        actions = read(ROGUE / "RogueActions.h")
        self.assertIn("StockPoolPoison(", body(actions, "class ApplyPoisonAction"))
        host = read(HOST)
        scope = body(host, "bool PlayerbotAI::PoolPoisonSupplies")
        self.assertIn("IsRandomBot", scope)
        self.assertIn("HasCheat(BotCheatMask::item)", scope)
        stock = body(host, "Item* PlayerbotAI::StockPoolPoison")
        self.assertIn("GiveRunItem(bot, itemId, 1, 0, RunGivenItems::Kind::CheatPoison)", stock)
        self.assertIn("GetItemByGuid", stock)
        self.assertIn("RunGivenItems::Remove(guid)", stock)
        self.assertIn("WorldTimer::getMSTime() - poolPoisonFailedAt >= 60000", host)

    def test_pool_poison_renewal_is_shared_by_all_entry_points(self):
        triggers = read(ROGUE / "RogueTriggers.cpp")
        header = read(ROGUE / "RogueTriggers.h")
        for function in ("MainHandWeaponNoEnchantTrigger", "OffHandWeaponNoEnchantTrigger", "ChoicePoisonTrigger"):
            self.assertIn("PoolPoisonDue(", body(triggers, f"bool {function}::IsActive()"))
        self.assertIn("PoolPoisonDue(", body(header, "class ApplyPoisonTrigger"))
        host = read(HOST)
        self.assertIn("PoolPoisonDue(", body(host, "Item* PlayerbotAI::StockPoolPoison"))
        due = body(host, "bool PlayerbotAI::PoolPoisonDue")
        for check in ("!bot->IsInCombat()", "!weapon->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT)",
                      "!weapon->GetEnchantmentId(IMBUE_ENCHANTMENT_SLOT)"):
            self.assertIn(check, due)

    def test_subtlety_garrote_respects_position_and_existing_bleed(self):
        strategy = ROGUE / "SubtletyRogueStrategy.cpp"
        ranked = rows(strategy, "SubtletyRogueStrategy", "InitCombatTriggers")
        priority = {action: value(score) for _, action, score in ranked}
        self.assertIn("garrote", priority)
        self.assertGreater(priority["garrote"], priority["hemorrhage"])
        trigger = body(read(ROGUE / "RogueTriggers.cpp"), "bool SubtletyGarroteTrigger::IsActive()")
        for check in ("RogueLevel60Pve(ai)", '!target->HasInArc(M_PI_F, bot)', '!ai->GetAura("garrote", target, true)',
                      "SpellCanBeCastedTrigger::IsActive()"):
            self.assertIn(check, trigger)

    def test_premeditation_targets_self_in_stealth(self):
        actions = read(ROGUE / "RogueActions.h")
        self.assertIn("class CastPremeditationAction", actions)
        action = body(actions, "class CastPremeditationAction")
        for check in ('"self target"', "RogueLevel60Pve(ai)"):
            self.assertIn(check, action)
        strategy = read(ROGUE / "SubtletyRogueStrategy.cpp")
        self.assertIn('!ai->IsInPvp() ? "in stealth" : "very often"', strategy)
        context = read(ROGUE / "RogueAiObjectContext.cpp")
        self.assertIn('creators["in stealth"] = [](PlayerbotAI* ai) { return new InStealthTrigger(ai); };', context)

    def test_slice_and_dice_checks_remaining_and_full_durations(self):
        trigger = body(read(ROGUE / "RogueTriggers.cpp"), "bool SubtletySliceAndDiceTrigger::IsActive()")
        for check in ("RogueLevel60Pve(ai)", "GetDuration() < 2000", "GetMaxDuration() + 3000",
                      "combo > 3", 'CanCastSpell("slice and dice"'):
            self.assertIn(check, trigger)


if __name__ == "__main__":
    unittest.main()
