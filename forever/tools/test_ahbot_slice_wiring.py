#!/usr/bin/env python3
"""Check that the auction-house pass sends timed work through its slice."""
import sqlite3
import unittest
from pathlib import Path

if __package__:
    from .test_ahbot_buyer_wiring import function_body
else:
    from test_ahbot_buyer_wiring import function_body

ROOT = Path(__file__).resolve().parents[2]
HOST = ROOT / "forever/src/host"


class AhBotSliceWiring(unittest.TestCase):
    def setUp(self):
        self.service = (HOST / "TbHostAhBot.cpp").read_text()

    def test_world_pass_uses_the_existing_budget_for_seller_and_maintenance(self):
        scripts = (ROOT / "forever/src/TbScripts.cpp").read_text()
        self.assertIn('perfguard::Work("pass", "ahbot", "");', scripts)
        self.assertIn("tbhost::ahbot::Update(diff);", scripts)
        update = function_body(self.service, "void Update(std::uint32_t diff)")
        self.assertIn("RunBudgetedSlice(state", update)
        for inline_work in ("PurgeMail(", "ItemPool::Instance().Load(", "GetAuctionsBegin("):
            self.assertNotIn(inline_work, update)
        step = function_body(self.service, "void RunBudgetedSlice(")
        budget = step.index("SliceSpent(started, budgetUs)")
        self.assertIn("sPlayerbotAIConfig.ahBotTickBudgetUs", step)
        for action in ("StepSellScan(", "StepMaintenanceScan(", "StepSellOne("):
            self.assertIn(action, step)
            self.assertLess(budget, step.index(action))

    def test_due_round_waits_for_the_running_round_and_its_commit(self):
        update = function_body(self.service, "void Update(std::uint32_t diff)")
        sell = update[update.index("if (state.sellElapsedMs >= state.sellIntervalMs)"):]
        sell = sell[:sell.index("state.buyElapsedMs += diff;")]
        self.assertIn("!state.sellScanning", sell)
        self.assertIn("state.pendingSell.empty() && !state.sellWritePending", sell)
        self.assertIn("!state.purchase.InFlight()", update)

    def test_checkpoint_is_written_with_the_auction_changes(self):
        step = function_body(self.service, "void RunBudgetedSlice(")
        self.assertIn("SaveSellRound(state, trans)", step)
        self.assertLess(step.index("SaveSellRound(state, trans)"), step.index("state.core.Commit(trans)"))
        startup = function_body(self.service, "void LoadAtStartup()")
        self.assertIn("LoadSellRound(state)", startup)

    def test_stopped_slice_recovers_only_committed_progress(self):
        migration = ROOT / "forever/sql/characters/2026_12_26_00_tb_ahbot_sell_round.sql"
        create = migration.read_text().split(" ENGINE=", 1)[0]
        write = function_body(self.service, "void SaveSellRound(")
        delete = write.split('trans->Append("', 1)[1].split('"', 1)[0]
        insert = write.split('std::string sql = "', 1)[1].split('"', 1)[0]
        for committed, expected_ids, expected_work in ((False, [1], [(2, 2)]), (True, [1, 2], [(2, 1)])):
            with self.subTest(committed=committed), sqlite3.connect(":memory:") as db:
                db.execute(create)
                db.execute("CREATE TABLE auctionhouse (id int PRIMARY KEY)")
                with db:
                    db.execute("INSERT INTO auctionhouse VALUES (1)")
                    db.execute(insert + "(2, 2)")
                db.execute("INSERT INTO auctionhouse VALUES (2)")
                db.execute(delete)
                db.execute(insert + "(2, 1)")
                (db.commit if committed else db.rollback)()
                self.assertEqual([row[0] for row in db.execute("SELECT id FROM auctionhouse ORDER BY id")], expected_ids)
                self.assertEqual(list(db.execute("SELECT * FROM tortoise_bots_ahbot_sell_round")), expected_work)

    def test_pool_loads_before_the_first_world_tick(self):
        startup = function_body(self.service, "void LoadAtStartup()")
        self.assertIn("ItemPool::Instance().Load();", startup)
        buy = function_body(self.service, "void EnqueueBuyCycle(")
        self.assertNotIn("ItemPool::Instance().Load(", buy)


if __name__ == "__main__":
    unittest.main()
