#!/usr/bin/env python3
"""Wiring test for the guild gold refund queue (TBF #155): a bot holding
unspent guild gold repays it at a guild banker through the deposit-only money
seam (items never leave the bank).

Run:
  python3 forever/tools/test_guild_order_queues_wiring.py
  python3 forever/tools/test_guild_order_queues_wiring.py --mutate   # must FAIL

Pinned here: the banker pass is ticked beside the order tick, it pays only
through the deposit-only money seam and only when the row still holds gold,
and a finished or cancelled row holding gold parks instead of disappearing.
"""
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
MUTATE = False
SERVICE = "forever/src/host/TbHostGuildOrderQueues.cpp"
HEADER = "forever/src/host/TbHostGuildOrderQueues.h"


def read(rel):
    with open(os.path.join(ROOT, rel), "r", encoding="utf-8") as f:
        return f.read()


def service_text():
    text = read(SERVICE)
    if MUTATE:
        # The failing case first: a pass that skips the refund policy would
        # deposit an amount the row does not owe.
        text = text.replace("GuildGoldRefundAmount", "BypassRefund")
    return text


class TestGuildOrderRefundWiring(unittest.TestCase):
    def test_startup_tick_and_logout_hooks(self):
        self.assertIn("TickGuildOrderQueues(me)", read("forever/src/TbBotMgr.cpp"))
        self.assertIn("ForgetGuildOrderQueueSession(botGuidLow)",
                      read("forever/src/host/TbHostGuildOrders.cpp"))

    def test_banker_pass_pays_through_the_deposit_only_seam(self):
        header = read(HEADER)
        for symbol in ("TickGuildOrderQueues", "ForgetGuildOrderQueueSession"):
            self.assertIn(symbol, header, f"missing {symbol} in {HEADER}")
        service = service_text()
        for symbol in ("GuildGoldRefundAmount", "GuildGoldRefundRemaining",
                       "tbhost::guild::DepositMoney", "GAMEOBJECT_TYPE_GUILD_BANK"):
            self.assertIn(symbol, service, f"missing {symbol} in {SERVICE}")
        self.assertNotIn("WithdrawMoney", service)
        self.assertNotIn("WithdrawItem", service)
        guild = read("forever/src/host/TbHostGuild.h")
        # Gold moves both ways; the refund pass itself never withdraws items
        # (checked on the service above).
        self.assertIn("WithdrawMoney", guild)

    def test_only_a_row_that_still_holds_gold_is_paid(self):
        service = read(SERVICE)
        self.assertIn("order->guildGoldHeld == 0", service)
        self.assertIn("order->guildId != bot->GetGuildId()", service)
        self.assertIn("bot->isDead() || bot->IsInCombat()", service)
        self.assertIn("GetGameObjectIfCanInteractWith", service)

    def test_finished_row_holding_gold_parks(self):
        orders = read("forever/src/host/TbHostGuildOrders.cpp")
        # A terminal row parks as a refund stub; a stocked keep row is not
        # over and keeps watching the bank, so it stays a live row.
        self.assertIn("IsTerminal(record.state) && record.guildGoldHeld > 0", orders)
        self.assertIn("record.cancelled = true;", orders)
        # Cancelling a row that still holds gold parks the debt as a stub; the
        # branch-cancel helper decides that per row.
        self.assertIn("if (row.guildGoldHeld > 0)", orders)
        self.assertIn("bool CancelBranchRow(", orders)
        self.assertIn("refund stub the refund pass pays", orders)
        reassign = read("forever/src/host/TbHostGuildOrderReassign.cpp")
        self.assertIn("stub.cancelled = true;", reassign)

    def test_repeat_cancel_keeps_unpaid_guild_gold(self):
        orders = read("forever/src/host/TbHostGuildOrders.cpp")
        cancel = orders.split("bool CancelBranchRow(", 1)[1].split("if (CancelledChildDeposits(", 1)[0]
        remove = cancel.index("return DeleteOrderRow(row.botGuidLow);")
        self.assertRegex(cancel[:remove],
                         r'if \(row\.guildGoldHeld > 0\)\s*\{\s*outAction = "refund-stub";\s*return true;')

    def test_paid_guild_gold_is_recorded_before_cancel(self):
        refund = service_text().split("void ApplyHeldGoldRefund(", 1)[1].split("RefundRun PayHeldGold(", 1)[0]
        self.assertRegex(refund, r"if \(!GiveOrder\(\*row\)\)\s*return;")
        self.assertLess(refund.index("GiveOrder(*row)"), refund.index("CancelOrder(botGuidLow)"))

    def test_compiled_refund_queue_behaviour(self):
        gxx = shutil.which("g++")
        if not gxx:
            self.skipTest("no g++")
        with tempfile.TemporaryDirectory(prefix="guild-order-queues-") as tmp:
            exe = os.path.join(tmp, "test_guild_order_queues")
            cmd = [
                gxx, "-std=c++17", "-O1", "-Wall", "-Wextra",
                "-I", os.path.join(ROOT, "forever", "tools", "guild_order_queues_fakes"),
                "-I", os.path.join(ROOT, "forever", "src"),
                "-I", ROOT,
                os.path.join(ROOT, "forever", "tools", "test_guild_order_queues.cpp"),
                os.path.join(ROOT, "forever", "src", "host", "TbHostGuildOrderQueues.cpp"),
                "-o", exe,
            ]
            built = subprocess.run(cmd, capture_output=True, text=True, timeout=120)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([exe], capture_output=True, text=True, timeout=60)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)

    def test_replacing_order_preserves_unspent_guild_gold_or_rejects(self):
        orders = read("forever/src/host/TbHostGuildOrders.cpp")
        m = re.search(r"bool GiveOrderImpl\(OrderRecord record\)\s*\{(.*?)\n\}", orders, re.S)
        self.assertIsNotNone(m, "GiveOrderImpl body not found")
        give_body = m.group(1)
        # Replacing an active order or cancelled refund stub holding guild gold
        # must either preserve the debt in the separate refund ledger or reject.
        self.assertIn("IsOrderReplacement", give_body)
        self.assertIn("existing.guildGoldHeld > 0", give_body)
        self.assertRegex(give_body, r"if \(!EnsureOrdersLoadedLocked\(s\)\)\s+return false;")
        self.assertRegex(give_body, r"if \(!existing\.guildId\)\s+return false;")
        refund = "statements.push_back(RefundCreditSql(record.botGuidLow, carryGuildId, carryGold, now));"
        self.assertLess(give_body.index("carryGold = existing.guildGoldHeld;"), give_body.index(refund))
        delete = "statements.push_back(OrderDeleteKeySql(record.botGuidLow, *replacedKey));"
        upsert = "statements.push_back(OrderUpsertSql(record));"
        transaction = give_body.index("TbCharStore::Transaction(statements);")
        for statement in (delete, refund, upsert):
            self.assertLess(give_body.index(statement), transaction)
        self.assertLess(transaction, give_body.index("s.refunds[RefundKey(carryRefund->"))
        credit = orders.split("std::string RefundCreditSql(", 1)[1].split("\n}", 1)[0]
        self.assertIn("INSERT INTO `tortoise_bots_guild_order_refund`", credit)
        self.assertIn("`gold_owed` + VALUES(`gold_owed`)", credit)

    def test_replacement_checks_the_refund_before_exposing_it(self):
        orders = read("forever/src/host/TbHostGuildOrders.cpp")
        give = orders.split("bool GiveOrderImpl(OrderRecord record)", 1)[1].split("\n}", 1)[0]
        write = give.index("TbCharStore::Transaction(statements);")
        self.assertRegex(give[:write], r"if \(carryGold > UINT32_MAX - currentOwed\)\s+return false;")
        confirm = give[write:give.index("s.refunds[RefundKey(carryRefund->")]
        self.assertIn("ReadRefundOwed(carryRefund->botGuidLow, carryRefund->guildId)", confirm)
        self.assertIn("ReadOrderRow(record.botGuidLow, record.createdAt)", confirm)
        self.assertIn("OrderRowPresence(record.botGuidLow, *replacedKey) != RowPresence::Absent", confirm)
        self.assertIn("ForgetOrderMemoryLocked(s, record.botGuidLow);", confirm)
        self.assertRegex(confirm, r"s\.orderRead\.Finish\(false, kOrderAndRefundReads\);\s+return false;")

        # Reassign must not copy the target row's held gold onto the moved
        # order (it may only read the row to check the refund ledger first).
        reassign = read("forever/src/host/TbHostGuildOrderReassign.cpp")
        self.assertNotIn("= targetRow->guildGoldHeld", reassign)
        self.assertNotIn("targetRow->guildGoldWithdrawn", reassign)
        self.assertIn("moved.guildGoldHeld = 0;", reassign)

        # Separate durable refund migration and pool reset cleanup.
        sql_path = os.path.join(ROOT, "forever/sql/characters/2026_11_27_01_tb_guild_order_refund.sql")
        self.assertTrue(os.path.exists(sql_path), "missing 2026_11_27_01_tb_guild_order_refund.sql")
        sql = read("forever/sql/characters/2026_11_27_01_tb_guild_order_refund.sql")
        for col in ("bot_guid", "guild_id", "gold_owed", "updated_at"):
            self.assertIn(f"`{col}`", sql)
            self.assertIn(f"`{col}`", orders)
        self.assertIn("tortoise_bots_guild_order_refund", read("forever/src/host/pool/TbPoolReset.cpp"))
        self.assertIn("tortoise_bots_guild_order_refund", read("forever/sql/README.md"))


if __name__ == "__main__":
    if "--mutate" in sys.argv:
        MUTATE = True
        sys.argv.remove("--mutate")
    unittest.main()
