#!/usr/bin/env python3
"""Wiring pins for the run's potions (TortoiseBots.Run.StockPotions).

The rules are tools/test_run_potions.cpp (runtime/RunPotionPolicy.h) and the behaviour of the host files
forever/tools/test_run_potions_world.py. This pins where the run host calls them, the tank's drink trigger, and the key.

Run: python3 -m unittest forever/tools/test_run_potions_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
RUN = ROOT / "forever" / "src" / "host" / "run"
KEY = "TortoiseBots.Run.StockPotions"


def read(path):
    return (ROOT / path).read_text(encoding="utf-8", errors="replace")


def function_body(source, signature_regex):
    m = re.search(signature_regex, source)
    assert m, f"function not found: {signature_regex}"
    start = source.index("{", m.end() - 1)
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class GiveAndTakeBack(unittest.TestCase):
    def setUp(self):
        self.run = (RUN / "TbRun.cpp").read_text()

    def test_a_run_start_hands_out_potions_after_the_bag_sweep(self):
        for name in (r"StartOutcome StartRun\(Player\* leader, ai::DungeonPlan const\* plan,[^)]*\)\s*\{", r"StartOutcome StartPlayerLedRun\([^)]*\)\s*\{"):
            body = function_body(self.run, name)
            self.assertIn("StockRunPotions(*rec, true);", body)
            self.assertLess(body.index("ClearStartBags("), body.index("StockRunPotions(*rec, true);"))

    def test_a_rest_tops_up_out_of_combat_only(self):
        tick = function_body(self.run, r"void TickRun\(RunRec& rec, uint32 nowMs\)\s*\{")
        self.assertRegex(tick, r"if \(!facts\.anyInCombat\)\s*StockRunPotions\(rec, false\);")
        self.assertIn("TickRunPotions(rec);", tick)

    def test_the_run_end_takes_them_back(self):
        # Potions go back the needed items' one way: TakeGiven asks back every kind of the run.
        release = function_body(self.run, r"uint32 ReleaseParty\(RunRec& rec, uint32 nowMs, bool skipStay\)\s*\{")
        self.assertIn("TakeGiven(rec);", release)
        remove = function_body(self.run, r"bool Remove\(ObjectGuid leader\)\s*\{")
        self.assertIn("TakeGiven(*it->second);", remove)
        take = function_body((RUN / "TbRunGiveItems.cpp").read_text(), r"void TakeGiven\(RunRec& rec, ObjectGuid bot\)\s*\{")
        self.assertIn("RunGivenItems::TakeBack(rec.runId, bot.GetCounter());", take)

    def test_the_sweep_is_driven_without_a_run(self):
        update = function_body(self.run, r"void Update\(uint32 diffMs\)\s*\{")
        self.assertLess(update.index("SweepRunItems();"), update.index("if (Table().empty())"))


class DrinkAndKey(unittest.TestCase):
    def test_a_given_stack_is_drunk_before_the_bots_own(self):
        picker = read("ai/playerbot/strategy/actions/UseItemAction.h")
        self.assertIn("return BestOffCooldownItemId(given.empty() ? items : given);", picker)
        use = read("ai/playerbot/strategy/actions/UseItemAction.cpp")
        body = use[use.index("bool UseAction::UseItemInternal("):]
        self.assertRegex(body, r"itemUsed = items\.front\(\);[^}]*?RunGivenItems::Has\(stack->GetGUID\(\)\.GetCounter\(\)\)")

    def test_the_run_tank_trigger_is_registered_and_drinks_a_healing_potion(self):
        strategy = read("ai/playerbot/strategy/generic/UsePotionsStrategy.cpp")
        self.assertRegex(strategy, r'"run tank potion",\s*NextAction::array\(0, new NextAction\("healing potion"')
        for context in ("ai/playerbot/strategy/triggers/TriggerContext.h", "forever/src/slice/SliceAiObjectContext.cpp"):
            self.assertIn('creators["run tank potion"]', read(context))

    def test_the_line_is_for_server_led_runs_only(self):
        trigger = function_body(read("ai/playerbot/strategy/triggers/HealthTriggers.cpp"), r"bool RunTankPotionTrigger::IsActive\(\)\s*\{")
        self.assertIn("IsInServerLedDungeonRun(bot)", trigger)
        query = function_body(read("forever/src/host/TbHostOwnership.cpp"), r"bool IsInServerLedDungeonRun\(Player\* bot\)\s*\{")
        self.assertIn("run::BotInRunningRun(bot) && run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed", query)

    def test_the_key_ships_on_and_is_documented(self):
        self.assertIn(f'GetBoolDefault("{KEY}", defaults.stockPotions, true)', (RUN / "TbRunTuning.cpp").read_text())
        self.assertRegex(read("runtime/DungeonRunTuning.h"), r"bool stockPotions = true; ")
        self.assertRegex(read("forever/conf/tortoisebots.conf.dist"), rf"(?m)^{re.escape(KEY)} = 1$")
        for doc in ("docs/server/configuration.md", "docs/play/dungeon-run-leader.md"):
            self.assertIn(KEY, read(doc))


class LoansEndWithTheRunsHoldOnTheBot(unittest.TestCase):
    def setUp(self):
        self.run = (RUN / "TbRun.cpp").read_text()

    def test_every_way_out_takes_every_loan(self):
        for name in (r"void ReleaseMember\(RunRec& rec, ObjectGuid guid\)\s*\{",
                     r"void SyncPlayerLedRoster\(RunRec& rec, Group\* group, uint32 nowMs\)\s*\{"):
            self.assertIn("TakeLoans(rec, guid);", function_body(self.run, name))
        sync = function_body(self.run, r"void SyncBinding\(RunRec& rec, Group\* group, Player\* lead\)\s*\{")
        self.assertIn("TakeLoans(rec, slot.guid);", sync)

    def test_every_update_looks_for_a_lost_loan_in_any_state_of_the_run(self):
        update = function_body(self.run, r"void Update\(uint32 diffMs\)\s*\{")
        self.assertRegex(update, r"for \(RunRec\* rec : All\(\)\)\s*TakeLostLoans\(\*rec\);")

    def test_the_bot_drinks_and_uses_only_a_loan_it_may(self):
        header = read("ai/playerbot/strategy/actions/UseItemAction.h")
        picker = header[header.index("virtual uint32 GetItemId() override\n        {\n            std::list<Item*> items"):]
        self.assertLess(picker.index("RunGivenItems::Barred("), picker.index("if (items.empty())"))
        use = read("ai/playerbot/strategy/actions/UseItemAction.cpp")
        self.assertRegex(use, r'items\.remove_if\([^;]*RunGivenItems::Barred\([^;]*;\s*\}\);\s*if \(!items\.empty\(\)\)')


if __name__ == "__main__":
    unittest.main()
