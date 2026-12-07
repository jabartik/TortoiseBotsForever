"""Wiring pins for the between-runs vendor quest-log guard (issue #843).

The rule is pure (ai/playerbot/policy/loot/QuestLogKeepPolicy.h) and
tools/test_quest_log_keep_policy.cpp exercises it standalone. These pins prove the
decision is reached from the live code: every waiting quest's ReqItemId and
ReqSourceId count keeps its copies, the stock list drops a fully protected stack,
and the sale takes only a stack's surplus instead of the whole stack. They also pin
the one stock pass per sale (quest needs and bag totals read once per item) and the
sale's gold-cheat balance restore, whose 64-bit round trip
forever/tools/test_sale_money.cpp exercises against a fake Player.

Run: python3 -m unittest forever/tools/test_843_between_runs_vendor_quest_wiring.py
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SELL = (ROOT / "ai/playerbot/strategy/actions/SellAction.cpp").read_text()
USAGE = (ROOT / "ai/playerbot/strategy/values/ItemUsageValue.cpp").read_text()
TEST_CPP = ROOT / "tools/test_quest_log_keep_policy.cpp"
PASS_CPP = ROOT / "tools/test_quest_stock_pass.cpp"
MONEY_CPP = ROOT / "forever/tools/test_sale_money.cpp"
MONEY_FAKES = ROOT / "forever/tools/sale_money_fakes"


def block(text, start_marker, end_marker):
    start = text.index(start_marker)
    end = text.index(end_marker, start)
    return text[start:end]


def compile_and_run(source, binary, includes=()):
    if shutil.which("g++") is None:
        raise unittest.SkipTest("no g++")
    cmd = ["g++", "-std=c++17", "-O1", "-Wall", "-Wextra"]
    for include in (ROOT, *includes):
        cmd += ["-I", str(include)]
    cmd += [str(source), "-o", str(binary)]
    built = subprocess.run(cmd, capture_output=True, text=True, timeout=120)
    if built.returncode != 0:
        raise AssertionError("compile failed:\n" + built.stdout + built.stderr)
    return subprocess.run([str(binary)], capture_output=True, text=True, timeout=120)


def run_cpp(source, name, includes=()):
    build = pathlib.Path(tempfile.mkdtemp(prefix="tbf843-"))
    try:
        return compile_and_run(source, build / name, includes)
    finally:
        shutil.rmtree(build, ignore_errors=True)


class BetweenRunsVendorQuestGuard(unittest.TestCase):
    def test_pure_rule_runs(self):
        ran = run_cpp(TEST_CPP, "test_quest_log_keep_policy")
        self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
        self.assertIn("All quest-log keep policy tests passed.", ran.stdout)

    def test_stock_pass_runs(self):
        ran = run_cpp(PASS_CPP, "test_quest_stock_pass")
        self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
        self.assertIn("All quest stock pass tests passed.", ran.stdout)

    def test_sale_money_keeps_balance_above_uint32_max(self):
        ran = run_cpp(MONEY_CPP, "test_sale_money", includes=(MONEY_FAKES, ROOT / "forever/src"))
        self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
        self.assertIn("All sale money tests passed.", ran.stdout)
        # the sale path itself must route the cheat restore through the 64-bit helper,
        # not snapshot the balance in a narrow local
        sale = SELL[SELL.index("bool SellAction::Sell(Player* requester, Item* item, Creature* vendor, uint32 maxCount)"):]
        self.assertIn("tbhost::town::SellKeepingBalance(bot, ai->HasCheat(BotCheatMask::gold)", sale)
        self.assertNotIn("uint32 botMoney", sale)
        self.assertNotIn("bot->SetMoney(", sale)

    def test_every_turn_in_quest_is_counted_incomplete_or_complete(self):
        body = block(USAGE, "uint32 ItemUsageValue::QuestLogKeepCount(", "bool ItemUsageValue::IsItemNeededForSkill(")
        # a rewarded quest asks for nothing; both waiting states keep stock
        self.assertIn("player->GetQuestRewardStatus(questId)", body)
        self.assertIn("status == QUEST_STATUS_INCOMPLETE", body)
        self.assertIn("status == QUEST_STATUS_COMPLETE", body)
        # both the turn-in items and the source items count, per the quest log's own counts
        self.assertIn("for (QuestObjective const& objective : quest->GetObjectives())", body)
        self.assertIn("ai::QuestItemObjectiveKeep(", body)
        self.assertIn("ai::QuestKeepAsk(", body)
        self.assertIn("QuestSourceItem(quest, sourceId, sourceCount)", body)
        self.assertIn("ai::QuestSourceItemKeepCount(", body)
        self.assertIn("ai::QuestLogKeepSum(", body)

    def test_no_fixed_objective_count(self):
        # a quest's item objectives are an open list in the core: a 5th or 6th item must be kept too
        for body in (block(USAGE, "bool ItemUsageValue::IsNeededForQuest(", "uint32 ItemUsageValue::QuestLogKeepCount("),
                     block(USAGE, "uint32 ItemUsageValue::QuestLogKeepCount(", "bool ItemUsageValue::IsItemNeededForSkill(")):
            self.assertIn("for (QuestObjective const& objective : quest->GetObjectives())", body)
            self.assertNotIn("i < 4", body)
            self.assertNotIn("j < 4", body)

    def test_stock_list_drops_a_fully_protected_stack(self):
        check = block(SELL, "static bool BetweenRunsSellableStock(",
                      "std::list<Item*> SellAction::BetweenRunsVendorStock(")
        # the existing keep rules decide first; the quest guard only takes more away
        self.assertLess(check.index("IsBetweenRunsVendorItem("), check.index("BetweenRunsQuestSellCount("))
        self.assertIn("return BetweenRunsQuestSellCount(pass, item) > 0;", check)
        stock = block(SELL, "std::list<Item*> SellAction::BetweenRunsVendorStock(",
                      "bool SellAction::BetweenRunsVendorReady(")
        self.assertIn("return !BetweenRunsSellableStock(ai, item, pass, trade, guildId);", stock)

    def test_one_stock_pass_per_stock_list(self):
        readiness = block(SELL, "bool SellAction::BetweenRunsVendorReady(", "// A cached usage verdict")
        self.assertIn("ai::QuestStockPass pass = MakeQuestStockPass(ai);", readiness)
        # readiness stops at the first sellable stack instead of filtering the whole list
        self.assertIn("for (Item* item : VendorSaleStock(ai, true))", readiness)
        self.assertIn("BetweenRunsSellableStock(ai, item, pass, trade, guildId)", readiness)
        self.assertNotIn("BetweenRunsVendorStock(ai)", readiness)
        sale = block(SELL, "bool SellAction::SellBetweenRuns(", "bool SellAction::Sell(Player* requester, Item* item)")
        # one pass serves the stock list and the sales; a confirmed sale updates its held total
        self.assertEqual(sale.count("MakeQuestStockPass(ai)"), 1)
        self.assertIn("BetweenRunsVendorStock(ai, pass)", sale)
        self.assertIn("pass.RecordSale(itemId, count);", sale)

    def test_sale_takes_only_the_stack_surplus(self):
        sale = block(SELL, "bool SellAction::SellBetweenRuns(", "bool SellAction::Sell(Player* requester, Item* item)")
        self.assertIn("uint32 const count = BetweenRunsQuestSellCount(pass, item);", sale)
        self.assertIn("Sell(requester, item, vendor, count)", sale)
        self.assertIn("maxCount && maxCount < item->GetCount() ? maxCount : item->GetCount()", SELL)
        # the general sale and errand paths still pass no count, so they keep selling whole stacks
        self.assertIn("Sell(requester, *i, vendor)", SELL)
        self.assertIn("Sell(nullptr, item);", SELL)

    def test_quest_starter_is_never_stock(self):
        guard = block(SELL, "static uint32 BetweenRunsQuestSellCount(", "static bool BetweenRunsSellableStock(")
        self.assertIn("proto->GetStartQuest() != 0", guard)
        self.assertIn("pass.SellCount(", guard)


if __name__ == "__main__":
    unittest.main()
