#!/usr/bin/env python3
"""Wiring pins for the run's potions (TortoiseBots.Run.StockPotions).

The rules themselves are tools/test_run_potions.cpp (runtime/RunPotionPolicy.h). This pins the world glue around them:
where a run hands the stacks out and takes them back, how a stack goes into the give ledger, the tank's drink trigger,
and the key.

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
        release = function_body(self.run, r"uint32 ReleaseParty\(RunRec& rec, uint32 nowMs, bool skipStay\)\s*\{")
        self.assertIn("TakeRunPotions(rec);", release)
        remove = function_body(self.run, r"bool Remove\(ObjectGuid leader\)\s*\{")
        self.assertIn("TakeRunPotions(*it->second);", remove)

    def test_the_glue_tells_the_policy_who_is_who(self):
        glue = (RUN / "TbRunPotions.cpp").read_text()
        stock = function_body(glue, r"void StockRunPotions\(RunRec& rec, bool atStart\)\s*\{")
        for line in ("DungeonRun::Tuning().stockPotions", "BotMgr::Instance().IsBot(slot.guid)",
                     "HireLifecycle::Instance().IsHired(slot.guid)", "BotMgr::Instance().IsOwnedBot(slot.guid)",
                     "OnRunRoster(rec, slot.guid)", "RunPotions::PlanStock(true, RealPlayerIn(group), atStart, party)"):
            self.assertIn(line, stock)
        tick = function_body(glue, r"void TickRunPotions\(RunRec& rec\)\s*\{")
        self.assertIn("RunPotions::TakesBack(realPlayer, inRunParty)", tick)
        self.assertIn("ForgetRunStack(stack.itemGuid);", tick)

    def test_a_stack_gets_its_own_slot_and_its_ledger_row_first(self):
        give = (RUN / "TbRunGiveItems.cpp").read_text()
        body = function_body(give, r"uint32 GiveRunStack\(Player\* bot, uint32 item, uint32 count\)\s*\{")
        self.assertIn("EmptySlotFor(bot, item, count, dest)", body)
        self.assertLess(body.index("RunGivenRowInsert("), body.index("bot->StoreItem(dest, given, true)"))
        self.assertIn("given->SetBinding(true);", body)
        self.assertIn("RunGivenItems::Add(itemGuidLow);", body)
        cleanup = function_body(give, r"void CleanupGivenOnLogin\(Player\* player\)\s*\{")
        self.assertIn("rec->potions.count(guid)", cleanup)


class DrinkAndKey(unittest.TestCase):
    def test_the_run_tank_trigger_is_registered_and_drinks_a_healing_potion(self):
        strategy = read("ai/playerbot/strategy/generic/UsePotionsStrategy.cpp")
        self.assertRegex(strategy, r'"run tank potion",\s*NextAction::array\(0, new NextAction\("healing potion"')
        for context in ("ai/playerbot/strategy/triggers/TriggerContext.h", "forever/src/slice/SliceAiObjectContext.cpp"):
            self.assertIn('creators["run tank potion"]', read(context))

    def test_the_key_ships_on_and_is_documented(self):
        self.assertIn(f'GetBoolDefault("{KEY}", defaults.stockPotions)', (RUN / "TbRunTuning.cpp").read_text())
        self.assertRegex(read("runtime/DungeonRunTuning.h"), r"bool stockPotions = true;")
        self.assertRegex(read("forever/conf/tortoisebots.conf.dist"), rf"(?m)^{re.escape(KEY)} = 1$")
        for doc in ("docs/server/configuration.md", "docs/play/dungeon-run-leader.md"):
            self.assertIn(KEY, read(doc))


if __name__ == "__main__":
    unittest.main()
