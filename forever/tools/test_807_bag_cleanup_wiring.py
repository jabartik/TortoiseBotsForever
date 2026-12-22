#!/usr/bin/env python3
"""Wiring pins for #807 review round 1: bag cleanup protection and between-runs vendor step."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


LOOT_ROLL = read("ai/playerbot/strategy/actions/LootRollAction.cpp")
LOOT_ROLL_POLICY = read("ai/playerbot/policy/loot/LootRollPolicy.h")
LOOT_ROLL_H = read("ai/playerbot/strategy/actions/LootRollAction.h")
SELL_CPP = read("ai/playerbot/strategy/actions/SellAction.cpp")
SELL_H = read("ai/playerbot/strategy/actions/SellAction.h")
VENDOR_POLICY = read("ai/playerbot/policy/gear/BetweenRunsVendorPolicy.h")
PLAYERBOT_CFG_H = read("ai/playerbot/PlayerbotAIConfig.h")
PLAYERBOT_CFG_CPP = read("ai/playerbot/PlayerbotAIConfig.cpp")
CONF_DIST = read("forever/conf/aiplayerbot.conf.dist")
CONFIG_KEYS_DOC = read("docs/server/config-keys.md")
TRIGGERS_H = read("ai/playerbot/strategy/triggers/GenericTriggers.h")
TRIGGERS_CPP = read("ai/playerbot/strategy/triggers/GenericTriggers.cpp")
MAINTENANCE = read("ai/playerbot/strategy/generic/MaintenanceStrategy.cpp")
TRIGGER_CTX = read("ai/playerbot/strategy/triggers/TriggerContext.h")
SLICE_CTX = read("forever/src/slice/SliceAiObjectContext.cpp")
SLICE_GEN = read("forever/tools/slice_gen_context.py")
TB_RUN = read("forever/src/host/run/TbRun.cpp")


class BagCleanupAndVendorWiring(unittest.TestCase):
    def test_loot_relief_protects_soulbound_equippable_and_used_white_items(self):
        self.assertIn("c.isSoulbound = item->IsSoulBound();", LOOT_ROLL)
        self.assertIn("c.isEquippable =", LOOT_ROLL)
        self.assertIn("ITEM_CLASS_ARMOR", LOOT_ROLL)
        self.assertIn("ITEM_CLASS_WEAPON", LOOT_ROLL)
        self.assertIn("IsUsedByBotProfessionsOrClass(ai, bot, proto)", LOOT_ROLL)
        self.assertIn("if (itemProto->GetQuality() > ITEM_QUALITY_NORMAL || item->IsSoulBound())", LOOT_ROLL)
        self.assertIn("if (c.quality > 1 || c.isSoulbound || c.isNoUserDestroy)", LOOT_ROLL_POLICY)
        self.assertIn("if (c.quality >= 1 && (c.isEquippable || c.isNonTrashWhite))", LOOT_ROLL_POLICY)

    def test_between_runs_vendor_step_reuses_sell_action_and_maintenance(self):
        self.assertIn("ShouldVendorBetweenRuns(", VENDOR_POLICY)
        self.assertIn("IsBetweenRunsVendorItem(", VENDOR_POLICY)
        self.assertIn("kBetweenRunsVendorFreeSlotsFloor = 12", VENDOR_POLICY)
        self.assertIn("BetweenRunsVendorStock(", SELL_H)
        self.assertIn("BetweenRunsVendorReady(", SELL_H)
        self.assertIn("SellBetweenRuns(", SELL_H)
        self.assertIn('if (event.getSource() == "vendor between runs")', SELL_CPP)
        self.assertIn("VendorSaleStock(ai, true)", SELL_CPP)
        self.assertIn("ai::FreePlainBagSlots(bot)", SELL_CPP)
        self.assertIn("ai::FreePlainBagSlots(bot)", TB_RUN)
        self.assertIn("kStartFreeSlots == ai::kBetweenRunsVendorFreeSlotsFloor", TB_RUN)
        self.assertIn("class VendorBetweenRunsTrigger", TRIGGERS_H)
        self.assertIn("SellAction::BetweenRunsVendorReady(ai)", TRIGGERS_CPP)
        self.assertIn('"vendor between runs"', MAINTENANCE)
        self.assertIn('new NextAction("sell"', MAINTENANCE)
        self.assertIn('creators["vendor between runs"]', TRIGGER_CTX)
        self.assertIn('creators["vendor between runs"]', SLICE_CTX)
        self.assertIn("vendor between runs", SLICE_GEN)

    def test_run_start_takes_spare_gear_only_after_the_junk(self):
        sel = LOOT_ROLL[LOOT_ROLL.index("ai::SelectRunBagRoom("):LOOT_ROLL.index("ai::DestroyRunBagPicks(")]
        self.assertLess(sel.index("SelectWonLootReliefIndex"), sel.index("SelectRunGearReliefIndex"))
        self.assertIn("if (picks.size() < slotsNeeded)", sel)
        self.assertIn("c.onTestOrPoolAccount = onTestOrPoolAccount;", LOOT_ROLL)
        # the account name is read once per run-start walk over the bags; the cleanup pass trusts the pick's answer
        # (the rest clean-up of TortoiseBots.Run.JunkAtRests reads it once per bot as well: ClearRunRestJunk)
        sel_only = LOOT_ROLL[LOOT_ROLL.index("ai::SelectRunBagRoom("):LOOT_ROLL.index("ai::DestroyRunBagPicks(")]
        self.assertEqual(sel_only.count("BotOnTestOrPoolAccount(bot)"), 1)
        self.assertEqual(LOOT_ROLL.count("BotOnTestOrPoolAccount(bot)"), 2)
        self.assertIn("pick.gearReason != 0, pick.onTestOrPoolAccount))", LOOT_ROLL)
        self.assertIn("c.requiresHigherLevel = item->GetRequiredLevel() > int32(bot->GetLevel());", LOOT_ROLL)
        self.assertIn("CreateAccountAllowed(accountName, sConfigMgr->GetStringDefault(\"TortoiseBots.Create.TestAccounts\"", LOOT_ROLL)
        self.assertIn("c.isEquipped = item->IsEquipped();", LOOT_ROLL)
        # the level is its own tier (asked without the template's level check); a refusal is for good only for a
        # class, race or faction mismatch, or a proficiency the class never learns (DB2 skill table, no row for the race/class)
        self.assertIn("InventoryResult const refusal = bot->CanUseItem(proto, true);", LOOT_ROLL)
        self.assertIn("uint32 const botSkillValue = itemSkill ? uint32(bot->GetSkillValue(itemSkill)) : 0u;", LOOT_ROLL)
        self.assertIn("sDB2Manager.GetSkillRaceClassInfo(itemSkill, bot->GetRace(), bot->GetClass())", LOOT_ROLL)
        self.assertIn("refusal == EQUIP_ERR_NONE", LOOT_ROLL)          # an already-learned recipe blocks nothing
        self.assertIn("refusal == EQUIP_ERR_CANT_EQUIP_EVER", LOOT_ROLL)
        self.assertIn("ai::EquipRefusalFacts ai::EquipRefusalOf(Player* bot, Item* item)", LOOT_ROLL)
        self.assertIn("c.cannotUse = refusal.permanent;", LOOT_ROLL)
        self.assertIn("c.recoverableBlock = refusal.recoverable;", LOOT_ROLL)
        self.assertIn("EquipRefusalFacts EquipRefusalOf(Player* bot, Item* item);", LOOT_ROLL_H)
        self.assertIn("bool LacksItemProficiency(", LOOT_ROLL_POLICY)
        self.assertIn("struct EquipRefusalFacts", LOOT_ROLL_POLICY)
        self.assertIn("facts.permanent = refusalPermanent || (lacks && skillNeverLearned);", LOOT_ROLL_POLICY)
        self.assertIn("facts.recoverable = !facts.permanent && ((!refusalOk && !refusalNone) || lacks);", LOOT_ROLL_POLICY)
        self.assertIn("bool recoverableBlock = false;", LOOT_ROLL_POLICY)
        self.assertIn("IsRunGearReliefEligible(candidate, false, protectedItems.data(), protectedItems.size())", LOOT_ROLL)
        self.assertIn("pick.gearReason != 0", LOOT_ROLL)   # a gear pick is re-checked as gear before it is destroyed
        self.assertIn("bool IsRunGearReliefEligible(", LOOT_ROLL_POLICY)

    def test_vendor_readiness_checks_the_rules_before_the_map_scan(self):
        ready = SELL_CPP[SELL_CPP.index("bool SellAction::BetweenRunsVendorReady("):SELL_CPP.index("bool SellAction::SellBetweenRuns(")]
        self.assertLess(ready.index("ShouldVendorBetweenRuns("), ready.index("FindSellVendor(bot)"))
        self.assertNotIn("FindSellVendor(bot) != nullptr", ready)

    def test_vendor_keeps_pieces_the_bot_can_still_learn_to_use(self):
        self.assertIn("ai::IsKeptForFutureUse(refusal.recoverable, refusal.permanent, isEquipGear, proto->GetQuality(), levelGated)", SELL_CPP)
        # a BOE green or blue whose only blocker is its level is kept out of the automatic vendor as well
        self.assertIn("bool IsKeptForFutureUse(", VENDOR_POLICY)
        self.assertIn("isGuildOrderProtected || isKeptForFutureUse)", VENDOR_POLICY)

    def test_automatic_sale_takes_a_fresh_usage_verdict(self):
        # a cached VENDOR or AH verdict may predate a level-up: each stack re-reads its usage right before it is sold
        fresh = SELL_CPP[SELL_CPP.index("static bool StillBetweenRunsVendorStock("):SELL_CPP.index("bool SellAction::SellBetweenRuns(")]
        self.assertIn("RESET_AI_VALUE2(ItemUsage, \"item usage\", qualifier.GetQualifier());", fresh)
        self.assertIn("ai::IsVendorUsageToSell(uint8(usage), proto->GetSellPrice())", fresh)
        self.assertIn("if (!item || !StillBetweenRunsVendorStock(ai, item))", SELL_CPP)
        self.assertNotIn("items.remove_if([&](Item* item) { return !StillBetweenRunsVendorStock(ai, item); });", SELL_CPP)
        self.assertIn("bool IsVendorUsageToSell(", VENDOR_POLICY)

    def test_between_runs_vendor_is_off_unless_the_config_key_is_set(self):
        # AiPlayerbot.DungeonRunBetweenRunsVendor defaults to 0: each entry point checks the gate before it can reach the sale
        self.assertIn("return SellAction::BetweenRunsVendorEnabled() && SellAction::BetweenRunsVendorReady(ai);", TRIGGERS_CPP)
        self.assertIn("return SellAction::BetweenRunsVendorEnabled() && SellBetweenRuns(requester);", SELL_CPP)
        self.assertEqual(SELL_CPP.count("SellBetweenRuns(requester)"), 1)
        self.assertIn("if (!BetweenRunsVendorEnabled() || !BetweenRunsVendorReady(ai))", SELL_CPP)
        self.assertIn("return ai::BetweenRunsVendorStepAllowed(sPlayerbotAIConfig.dungeonRunBetweenRunsVendor);", SELL_CPP)
        self.assertIn("static bool BetweenRunsVendorEnabled();", SELL_H)
        self.assertIn('dungeonRunBetweenRunsVendor = config.GetBoolDefault("AiPlayerbot.DungeonRunBetweenRunsVendor", false);', PLAYERBOT_CFG_CPP)
        self.assertIn("bool dungeonRunBetweenRunsVendor = false;", PLAYERBOT_CFG_H)
        self.assertRegex(CONF_DIST, r"(?m)^AiPlayerbot\.DungeonRunBetweenRunsVendor = 0$")
        self.assertIn("`AiPlayerbot.DungeonRunBetweenRunsVendor`", CONFIG_KEYS_DOC)

    def test_vendor_keep_check_reads_the_pool_effective_level(self):
        # a placeholder requirement hides the real level: the keep check reads the same effective level as the usage rule
        self.assertIn("static bool BetweenRunsLevelGated(", SELL_CPP)
        self.assertIn("TortoiseBots::PoolGearTopUpEligible(sPlayerbotAIConfig.autoEquipUpgradeRespectsRequiredLevel,", SELL_CPP)
        self.assertIn("TortoiseBots::GearEffectiveRequiredLevel(tbhost::GetItemRequiredLevel(proto), proto->GetBaseItemLevel())", SELL_CPP)
        self.assertIn("return ai::LevelGatedFor(item->GetRequiredLevel(), effective, bot->GetLevel());", SELL_CPP)
        self.assertIn("bool const levelGated = BetweenRunsLevelGated(ai, bot, item, proto);", SELL_CPP)
        self.assertIn("bool LevelGatedFor(", VENDOR_POLICY)

    def test_run_start_names_every_destroyed_item_in_the_event_ring(self):
        self.assertIn('Note(rec, nowMs, "bag-clear"', TB_RUN)
        self.assertIn("&destroyed", TB_RUN)
        self.assertIn("ClearStartBags(*rec, nowMs, bagParty", TB_RUN)
        self.assertIn("ClearStartBags(*rec, nowMs, bots", TB_RUN)


if __name__ == "__main__":
    unittest.main()
