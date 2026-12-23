#!/usr/bin/env python3
"""Every automatic path that changes a bot's ranged weapon asks the one judgement (ai/playerbot/RangedUpgradePolicy.h),
a player's own equip order does not, and the run puts a shootable weapon back before a stand pull.

Run: python3 -m unittest forever/tools/test_ranged_upgrade_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
ASK = "ShootsAfterRangedSwap("


def read(path):
    return (ROOT / path).read_text()


def body(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}", start) + 2]


class RangedUpgradeWiring(unittest.TestCase):
    def test_item_usage_judges_every_bag_weapon(self):
        usage = read("ai/playerbot/strategy/values/ItemUsageValue.cpp")
        query = body(usage, "ItemUsage ItemUsageValue::QueryItemUsageForEquip(")
        self.assertIn("!ShootsAfterRangedSwap(bot, ai, itemProto, bot->HasItemCount(", query)
        self.assertLess(query.index(ASK), query.index("GetPreferredEquipSlot("))
        # What a player traded or mailed to the bot stays the player's order.
        self.assertIn("PlayerGivenItems::Has(", query)

    def test_refilled_ammunition_is_the_item_cheat_outside_a_run(self):
        usage = read("ai/playerbot/strategy/values/ItemUsageValue.cpp")
        facts = body(usage, "RangedFacts ReadRangedFacts(")
        supplied = facts[facts.index("facts.ammoSupplied ="):]
        supplied = supplied[:supplied.index(";")]
        for condition in ("HasCheat(BotCheatMask::item)", "CLASS_HUNTER", "CLASS_WARRIOR", "CLASS_ROGUE",
                          "!TortoiseBots::run::BotInLiveRun(bot)"):
            self.assertIn(condition, supplied)
        # A paused run is still a run: the hook does not ask for the running state.
        hook = body(read("forever/src/host/run/TbRun.cpp"), "bool BotInLiveRun(Player* bot)")
        self.assertIn("RunOfBot(bot)", hook)
        self.assertNotIn("State::", hook)

    def test_the_restore_keeps_a_players_pins(self):
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        restore = body(facts, "void RestoreRangedOpener(Player* lead, PlayerbotAI* ai)")
        pinned = restore.index("FORCE_USAGE_EQUIP")
        self.assertLess(pinned, restore.index("SwapItem("))
        self.assertIn("return;", restore[pinned:restore.index("Item* best")])
        self.assertIn("FORCE_USAGE_BAG", restore[restore.index("auto consider"):restore.index("best = item;")])

    def test_equip_upgrades_reads_the_usage(self):
        equip = read("ai/playerbot/strategy/actions/EquipAction.cpp")
        upgrades = body(equip, "bool EquipUpgradesAction::Execute(")
        self.assertIn('AI_VALUE2(ItemUsage, "item usage"', upgrades)
        # The run's own mark (never a player's): skipped only while the bot cannot shoot it.
        mark = upgrades.index("tbhost::hostmoved::IsRunTaken(")
        self.assertIn("!ItemUsageValue::RangedShootsNow(", upgrades[mark:upgrades.index("continue;", mark)])
        restore = body(read("forever/src/host/run/TbRunFacts.cpp"), "void RestoreRangedOpener(Player* lead, PlayerbotAI* ai)")
        self.assertNotIn("hostmoved::Note(", restore)

    def test_gear_passes_ask_it(self):
        self.assertIn("ai::ItemUsageValue::" + ASK, read("forever/src/host/TbAutogear.cpp"))
        topup = body(read("forever/src/host/gear/TbGearGen.cpp"), "GearSetOutcome TopUpGearForTarget(")
        self.assertIn(ASK, topup)
        milestone = body(read("ai/playerbot/strategy/actions/UpdateGearAction.cpp"), "bool UpdateGearAction::Execute(")
        self.assertLess(milestone.index(ASK), milestone.index("EquipGearItemForSlot("))

    def test_a_direct_order_does_not_ask(self):
        equip = read("ai/playerbot/strategy/actions/EquipAction.cpp")
        self.assertNotIn(ASK, equip)
        self.assertNotIn(ASK, read("forever/src/host/TbTestKit.cpp"))

    def test_the_run_puts_the_weapon_back_before_the_stand_pull(self):
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        restore = body(facts, "void RestoreRangedOpener(Player* lead, PlayerbotAI* ai)")
        self.assertLess(restore.index("if (lead->IsInCombat())"), restore.index("SwapItem("))
        self.assertIn("RangedShootsNow(lead, ai, worn->GetTemplate())", restore)
        self.assertIn("!tbhost::hostmoved::Is(", restore)
        call = facts.index("RestoreRangedOpener(c.lead, leadAi);")
        self.assertLess(call, facts.index("f.leadShotYd = fx::LeadShotYd("))


if __name__ == "__main__":
    unittest.main()
