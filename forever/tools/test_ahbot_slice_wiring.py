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

    def test_status_and_empty_share_the_seller_policy(self):
        status = function_body(self.service, "std::string Status()")
        empty = function_body(self.service, "EmptyResult Empty()")
        for caller in (status, empty):
            self.assertIn("ClassifySeller(ReadSellerFacts(state))", caller)
        self.assertIn("seller-busy=", status)

    def test_empty_reports_the_reason_only_when_writes_are_not_ready(self):
        empty = function_body(self.service, "EmptyResult Empty()")
        self.assertNotIn("sliceCommit.wait()", empty)
        self.assertRegex(empty, r"State& state = Get\(\);\s+if \(!SellerWritesReady\(")
        refusal = empty[:empty.index("BeginTransaction()")]
        self.assertIn("SellerState::Busy", refusal)
        self.assertIn("AH bot is still saving earlier listings (", refusal)
        self.assertIn("nothing was removed, try again in a minute.", refusal)
        self.assertIn("AH bot did not remove anything: ", refusal)
        self.assertRegex(empty, r"if \(removed > 0\)\s+TC_LOG_INFO\(")
        for source, signature in ((self.service, "bool HandleCommand("),
                                  ((HOST / "player/TbPlayerCmd.cpp").read_text(), "bool HandleAhBot(")):
            command = function_body(source, signature)
            self.assertLess(command.index("result.refusal"), command.index("removed "))

    def test_resumed_scan_starts_once_after_all_held_listings_are_restored(self):
        self.assertNotIn("BeginSellScan(", function_body(self.service, "void LoadSellRound("))
        settle = function_body(self.service, "bool SellerWritesReady(")
        self.assertEqual(settle.count("BeginSellScan(state)"), 1)
        self.assertLess(settle.index("state.sellerSettling = false;"), settle.index("BeginSellScan(state)"))
        self.assertIn("state.resumingSales && !state.sellScanning", settle)
        for caller in ("void Update(std::uint32_t diff)", "void ForceUpdate()"):
            self.assertEqual(function_body(self.service, caller).count("BeginSellScan(state)"), 1)

    def test_unconfirmed_write_discards_the_old_scan_range(self):
        settle = function_body(self.service, "bool SellerWritesReady(")
        stopped = settle[settle.index("if (SellerWriteNeedsRead(evidence))"):settle.index("RetrySellerRead(state")]
        self.assertIn("state.sellWalk = {};", stopped)

    def test_seller_uses_the_policy_for_refund_and_settlement(self):
        self.assertIn('#include "host/TbHostAhBotSellerPolicy.h"', self.service)
        remove = function_body(self.service, "bool RemoveSellerListing(")
        self.assertIn("PlanSellerRemoval(", remove)
        settle = function_body(self.service, "bool SellerWritesReady(")
        self.assertIn("SettleSellerListing(", settle)
        self.assertEqual(self.service.count("SendAuctionCancelledToBidder("), 1)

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

    def test_retired_listing_uses_the_account_counter_and_refunds_bids(self):
        retired = function_body(self.service, "bool IsRetiredListing(")
        self.assertIn("posting.OwnerAccount.GetCounter()", retired)
        for caller in ("bool StepExpireRemoval(", "EmptyResult Empty()"):
            self.assertIn("RemoveSellerListing(", function_body(self.service, caller))
        remove = function_body(self.service, "bool RemoveSellerListing(")
        refund = remove.index("SendAuctionCancelledToBidder(auction, trans)")
        self.assertLess(remove.index("return false;"), refund)
        self.assertLess(refund, remove.index("RemoveAuction(trans, auction)"))

    def test_unconfirmed_commit_reads_listing_presence_and_remaining_work(self):
        status = function_body(self.service, "std::string Status()")
        self.assertIn("seller-stopped=", status)
        read = function_body(self.service, "std::string SellRoundReadSql(")
        checkpoint_sql = read.split('std::string sql =\n', 1)[1].split(";", 1)[0]
        checkpoint = "".join(line.strip().strip('"') for line in checkpoint_sql.splitlines())
        listings = read.split('sql += "', 1)[1].split('"', 1)[0]
        with sqlite3.connect(":memory:") as db:
            db.execute("CREATE TABLE tortoise_bots_ahbot_sell_round (house_id int, remaining int)")
            db.execute("CREATE TABLE auctionhouse (id int PRIMARY KEY)")
            self.assertEqual(db.execute(checkpoint + listings + "7)").fetchall(), [(None, None, None)])
            db.execute("INSERT INTO tortoise_bots_ahbot_sell_round VALUES (2, 3)")
            db.execute("INSERT INTO auctionhouse VALUES (7), (8)")
            self.assertCountEqual(db.execute(checkpoint + listings + "7)").fetchall(), [(2, 3, None), (None, None, 7)])


if __name__ == "__main__":
    unittest.main()
