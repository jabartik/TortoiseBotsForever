#!/usr/bin/env python3
"""Wiring test for the guild-order money rules: guild bank gold follows the
giver's withdraw-gold right (stored on the row at creation), auction buys carry
a market/vendor price ceiling, COD mail is never an order's supply, and a
failed reassign restores the source row without touching the refund ledger.

Run:
  python3 -m unittest forever/tools/test_guild_order_money_wiring.py
  python3 forever/tools/test_guild_order_money_wiring.py --mutate   # must FAIL
"""
import os
import re
import shutil
import sqlite3
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
MUTATE = False
ORDERS = "forever/src/host/TbHostGuildOrders.cpp"
REASSIGN = "forever/src/host/TbHostGuildOrderReassign.cpp"
TOWN = "forever/src/host/TbHostTown.cpp"
COLUMNS = "runtime/GuildOrderStoreColumns.h"
MIGRATION = "forever/sql/characters/2026_11_27_02_tb_guild_order_giver_withdraw.sql"


def read(rel):
    with open(os.path.join(ROOT, rel), "r", encoding="utf-8") as f:
        return f.read()


def body(text, signature):
    start = text.index(signature)
    end = text.index("\n}", start)
    return text[start:end]


def sql_text(source, verb):
    statement = re.search(r'"' + verb + r'[^"\n]*"(?:\s*"[^"\n]*")*', source)
    if statement is None:
        raise AssertionError(verb)
    return "".join(re.findall(r'"([^"\n]*)"', statement.group()))


def compile_and_run(test_source, extra_sources=(), includes=()):
    gxx = shutil.which("g++")
    if not gxx:
        raise unittest.SkipTest("no g++")
    with tempfile.TemporaryDirectory(prefix="guild-order-money-") as tmp:
        exe = os.path.join(tmp, "check")
        cmd = [gxx, "-std=c++17", "-O1", "-Wall", "-Wextra"]
        for inc in includes:
            cmd += ["-I", os.path.join(ROOT, inc)]
        cmd += [os.path.join(ROOT, test_source)]
        cmd += [os.path.join(ROOT, src) for src in extra_sources]
        cmd += ["-o", exe]
        built = subprocess.run(cmd, capture_output=True, text=True, timeout=180)
        if built.returncode != 0:
            return built.returncode, built.stdout + built.stderr
        ran = subprocess.run([exe], capture_output=True, text=True, timeout=60)
        return ran.returncode, ran.stdout + ran.stderr


class TestGuildOrderMoneyWiring(unittest.TestCase):
    def test_pure_money_rules_behave(self):
        code, out = compile_and_run("forever/tools/test_guild_order_money.cpp", includes=["."])
        self.assertEqual(code, 0, out)
        self.assertIn("PASS: test_guild_order_money", out)

    def test_reassign_rollback_behaves(self):
        code, out = compile_and_run(
            "forever/tools/test_guild_order_reassign.cpp",
            extra_sources=["forever/src/host/TbHostGuildOrderReassign.cpp"],
            includes=["forever/tools/guild_order_reassign_fakes", "forever/src", "."],
        )
        self.assertEqual(code, 0, out)
        self.assertIn("PASS: test_guild_order_reassign", out)

    def test_giver_right_is_stored_when_the_order_is_created(self):
        columns = read(COLUMNS)
        self.assertIn('"giver_can_withdraw"', columns)
        self.assertIn("ColGiverCanWithdraw", columns)
        orders = read(ORDERS)
        if MUTATE:
            orders = orders.replace("GiverMayDrawGuildGold", "AlwaysAllowed")
        self.assertIn("bool GiverMayDrawGuildGold(uint32_t guildId, uint32_t giverGuidLow)", orders)
        self.assertIn("GR_RIGHT_WITHDRAW_GOLD", orders)
        self.assertIn("fields[StoreColumns::ColGiverCanWithdraw].GetUInt32() != 0", orders)
        self.assertIn("record.giverCanWithdrawGold ? 1u : 0u", orders)
        # Chat `.tb guildorder create` and the addon order both record it.
        self.assertGreaterEqual(orders.count("GiverMayDrawGuildGold(rec.guildId, rec.giverGuidLow)"), 1)
        addon = read("forever/src/host/TbAddonOrders.cpp")
        self.assertIn("GiverMayDrawGuildGold(record.guildId, record.giverGuidLow)", addon)
        migration = read(MIGRATION)
        self.assertIn("giver_can_withdraw", migration)
        self.assertIn("information_schema.COLUMNS", migration)
        self.assertIn("DEFAULT ''0''", migration)

    def test_bank_gold_needs_the_stored_right_a_live_right_and_a_cap(self):
        orders = read(ORDERS)
        drawable = body(orders, "uint64_t GuildGoldDrawable(uint32_t botGuidLow, Player* bot) const")
        if MUTATE:
            drawable = drawable.replace("!row->hasGoldCap", "false")
        self.assertIn("row->giverCanWithdrawGold", drawable)
        self.assertIn("GiverStillMayDraw(*row)", drawable)
        self.assertIn("!row->hasGoldCap", drawable)
        self.assertIn("GuildGoldDrawableAmount", drawable)
        top_up = body(orders, "bool StepGuildGoldTopUp(")
        self.assertIn("GuildGoldFundsOrder", top_up)
        self.assertIn("row->giverCanWithdrawGold", top_up)
        self.assertIn("GiverStillMayDraw(*row)", top_up)
        self.assertIn("row->hasGoldCap", top_up)
        # The right is checked live at the banker step too, not only as stored.
        self.assertIn("bool GiverStillMayDraw(OrderRecord const& row)", orders)
        self.assertIn("GiverMayDrawGuildGold(row.guildId, row.giverGuidLow)", orders)

    def test_auction_buy_carries_a_price_ceiling(self):
        orders = read(ORDERS)
        if MUTATE:
            orders = orders.replace("PriceCeiling(l.itemId)", "0")
        self.assertIn("static uint64_t PriceCeiling(uint32_t itemId)", orders)
        self.assertIn("ai::AhComputeMaxUnitPrice(tbhost::ah::UnitValue(proto)", orders)
        # One filtered candidate list feeds both the probe and the buy, so the
        # ceiling cannot be enforced on one path and forgotten on the other.
        candidates = body(orders, "std::vector<AuctionListing> CandidatesFrom(")
        self.assertIn("PriceCeiling(l.itemId)", candidates)
        self.assertIn("CandidatesFrom(bot, botGuidLow, listings, 1, maxCopper, drawable)",
                      body(orders, "bool CanBuyOnAuction("))
        self.assertIn("CandidatesFrom(bot, botGuidLow, listings",
                      body(orders, "bool StepBuyOnAuction("))

    def test_cod_mail_is_never_an_orders_supply(self):
        town_h = read("forever/src/host/TbHostTown.h")
        self.assertIn("uint32_t cod = 0;", town_h)
        town = read(TOWN)
        self.assertIn("view.cod = m->COD;", town)
        orders = read(ORDERS)
        self.assertIn("MailOffersOrderItem", orders)
        has_mail = body(orders, "static bool HasMailWithItem(")
        collect = body(orders, "bool TryCollectMailItem(")
        self.assertIn("MailOffersOrderItem", has_mail)
        self.assertEqual(collect.count("MailOffersOrderItem"), 2)
        self.assertNotIn("if (mv.state == 2)\n                continue;", has_mail)

    def test_reassign_is_one_write(self):
        reassign = read(REASSIGN)
        orders = read(ORDERS)
        if MUTATE:
            reassign = reassign.replace("ForgetUnconfirmedMove(toBotGuidLow, fromBotGuidLow, children);", "")
        self.assertIn("OrderRefundStoreAvailable()", reassign)
        # The move is a single store call: the source's stub (when it holds
        # gold) and the destination land together, so a lost write cannot
        # leave the order on both bots or on neither.
        self.assertIn("MoveOrderRow(moved, sourceStub, fromBotGuidLow, original.createdAt, children)", reassign)
        self.assertNotIn("RestoreOrderRow", reassign)
        self.assertNotIn("GiveOrder(moved)", reassign)
        # The availability check runs before the move.
        self.assertLess(reassign.index("OrderRefundStoreAvailable()"),
                        reassign.index("MoveOrderRow(moved"))
        # One transaction writes the destination, the children and the
        # source's stub or delete, and only those keys are reconciled when the
        # read-back cannot answer.
        move_start = orders.index("MoveRowResult MoveOrderRow(")
        move = orders[move_start:orders.index("bool OrderRefundStoreAvailable()", move_start)]
        self.assertIn("TbCharStore::Transaction(statements)", move)
        self.assertIn("OrderUpsertSql(destination)", move)
        self.assertIn("OrderUpsertSql(child)", move)
        self.assertIn("OrderUpsertSql(*sourceStub)", move)
        self.assertIn("OrderDeleteKeySql(sourceBotGuidLow, sourceCreatedAt)", move)
        self.assertIn("ReconcileMoveRowsLocked(", move)
        self.assertIn("MoveRowResult::Unresolved", move)
        self.assertNotIn("LoadOrders();", move)
        # An unresolved move forgets the rows it touched and re-reads the
        # ledger, so no stale stub stays payable beside the table's copy.
        self.assertIn("ForgetUnconfirmedMove(toBotGuidLow, fromBotGuidLow, children);", reassign)
        self.assertIn("MoveRowResult::Unresolved", reassign)

    def test_order_rows_are_written_synchronously(self):
        orders = read(ORDERS)
        # A queued row write could land after a later direct one and undo a
        # move the store already confirmed.
        self.assertNotIn("CharacterDatabase.CommitTransaction", orders)
        self.assertIn("TbCharStore::Transaction(statements)", orders)

    def test_a_reused_character_number_gets_no_old_refund(self):
        orders = read(ORDERS)
        load = body(orders, "bool LoadOrdersLocked(StoreState& s)")
        self.assertIn("characters.try_emplace(refund.botGuidLow", load)
        self.assertLess(load.index("PurgeGoneGuildOrderRows("), load.index("s.refunds = std::move(refunds)"))
        purge = body(orders, "bool PurgeGoneGuildOrderRows(")
        self.assertIn("TbCharStore::Transaction(statements)", purge)
        self.assertIn("OrderDeleteSql(botGuidLow)", purge)
        self.assertIn("order={}", purge)
        with sqlite3.connect(":memory:") as db:
            db.execute("CREATE TABLE tortoise_bots_guild_order (bot_guid, guild_id)")
            db.execute("CREATE TABLE tortoise_bots_guild_order_refund (bot_guid, guild_id, gold_owed)")
            db.execute("INSERT INTO tortoise_bots_guild_order_refund VALUES (1, 2, 37), (3, 2, 17)")
            db.execute(sql_text(body(orders, "std::string OrderDeleteSql("), "DELETE").format(1))
            db.execute(sql_text(purge, "DELETE").format(1))
            db.execute("INSERT INTO tortoise_bots_guild_order VALUES (1, 2)")
            self.assertEqual(db.execute("SELECT bot_guid, gold_owed FROM tortoise_bots_guild_order_refund").fetchall(),
                             [(3, 17)])
    def test_creation_audits_held_guild_value_before_saving(self):
        creation = body(read("forever/src/TbBotMgr.cpp"), "std::string BotMgr::CreateCharacter(")
        self.assertIn("!charrows::AuditCreation(newGuid)", creation)
        self.assertLess(creation.index("charrows::AuditCreation("), creation.index("CharacterDatabase.BeginTransaction()"))
        self.assertRegex(creation, r'!charrows::AuditCreation\(newGuid\)\)\s*return "the characters database did not say '
                                   r'which module tables hold rows of its number";')

    def test_living_orders_survive_startup_with_an_empty_character_cache(self):
        orders = read(ORDERS)
        lookup = body(orders, "CharacterState ReadGuildOrderCharacter(")
        query = sql_text(lookup, "SELECT")
        with sqlite3.connect(":memory:") as db:
            db.execute("CREATE TABLE characters (guid PRIMARY KEY, deleteDate)")
            db.execute("INSERT INTO characters VALUES (1, NULL), (2, 0)")
            for bot in (1, 2):
                self.assertEqual(db.execute(query.format(bot)).fetchone(), (1, 0))
            self.assertEqual(db.execute(query.format(3)).fetchone(), (0, 0))
        self.assertLess(lookup.index("CharacterState::Living"), lookup.index("CharacterState::Gone"))
        load = body(orders, "bool LoadOrdersLocked(StoreState& s)")
        unknown = load[load.index("if (state == CharacterState::Unknown)"):load.index("if (state == CharacterState::Gone)")]
        self.assertIn("return s.orderRead.Finish(false,", unknown)

    def test_a_restorable_character_keeps_orders_and_refunds(self):
        orders = read(ORDERS)
        lookup = body(orders, "CharacterState ReadGuildOrderCharacter(")
        with sqlite3.connect(":memory:") as db:
            db.execute("CREATE TABLE characters (guid PRIMARY KEY, deleteDate)")
            db.execute("INSERT INTO characters VALUES (1, 42)")
            self.assertEqual(db.execute(sql_text(lookup, "SELECT").format(1)).fetchone(), (1, 1))
            table = "tortoise_bots_guild_order"
            db.execute(f"CREATE TABLE {table} (bot_guid, cancelled, guild_gold_held, updated_at, state)")
            db.execute(f"INSERT INTO {table} VALUES (1, 0, 0, 1, 'done')")
            prune = sql_text(body(orders, "std::string FinishedPruneSql("), "DELETE")
            db.execute(prune.format(table, 2, table))
            self.assertEqual(db.execute(f"SELECT bot_guid FROM {table}").fetchall(), [(1,)])
        self.assertIn("entry ? CharacterState::Unknown : CharacterState::Gone", lookup)
        self.assertIn("CharacterState::Restorable", lookup)
        load = body(orders, "bool LoadOrdersLocked(StoreState& s)")
        self.assertIn("state == CharacterState::Gone", load)
        self.assertIn("characters.at(stale.botGuidLow) == CharacterState::Living", load)

    def test_two_bots_wait_for_both_reads_before_work_or_payment(self):
        orders = read(ORDERS)
        load = body(orders, "bool LoadOrdersLocked(StoreState& s)")
        self.assertLess(load.index("ReadRefundsLocked(s, refunds)"), load.index("s.refunds = std::move(refunds)"))
        self.assertLess(load.index("SELECT COUNT(*)"), load.index("s.refunds = std::move(refunds)"))
        self.assertRegex(load, r"if \(!count \|\| count->Fetch\(\)\[ColRowCount\]\.GetUInt64\(\)\)\s+"
                              r"return s\.orderRead\.Finish\(false, kOrderAndRefundReads\);")
        self.assertLess(load.index("s.refunds = std::move(refunds)"), load.index("s.orderRead.Finish(true"))
        retry = body(orders, "void RetryOrderStoreReads()")
        self.assertNotIn("ReloadRefundsLocked(s)", retry)
        self.assertIn("LoadOrdersLocked(s)", retry)
        self.assertIn("IsOrderStoreAvailable()", body(orders, "bool OrderRefundStoreAvailable()"))
        for signature in ("bool StepBuyOnAuction(", "void TickBotOrder(", "GuildBankVisit RunGuildBankVisit("):
            self.assertIn("OrderRefundStoreAvailable()", body(orders, signature))
        queues = read("forever/src/host/TbHostGuildOrderQueues.cpp")
        for signature in ("RefundRun RunGuildBankRefundAt(", "void TickGuildOrderQueues("):
            queue = body(queues, signature)
            self.assertLess(queue.index("OrderRefundStoreAvailable()"), queue.index("FindOrder("))
        for signature in ("bool CanRefundOrderHeldGold(", "uint32_t PendingGuildGoldRefund("):
            self.assertIn("EnsureOrdersLoadedLocked(s)", body(orders, signature))
        self.assertIn("!s.orderRead.Ready()", body(orders, "std::optional<OrderRecord> FindOrder("))
        with sqlite3.connect(":memory:") as db:
            db.execute("CREATE TABLE tortoise_bots_guild_order (bot_guid, guild_id)")
            db.execute("INSERT INTO tortoise_bots_guild_order VALUES (1, 3), (2, 3)")
            db.execute("CREATE TABLE tortoise_bots_guild_order_refund (bot_guid, guild_id, gold_owed, updated_at)")
            db.execute("INSERT INTO tortoise_bots_guild_order_refund VALUES (1, 3, 37, 0), (2, 3, 17, 0)")
            refunds = db.execute(sql_text(body(orders, "bool ReadRefundsLocked("), "SELECT")).fetchall()
            count = db.execute(sql_text(load, "SELECT COUNT")).fetchone()[0]
            self.assertEqual({row[0]: row[2] for row in refunds}, {1: 37, 2: 17})
            self.assertEqual(count, 2)

    def test_bot_buyers_share_the_guild_gold_spending_gate(self):
        orders = read(ORDERS)
        gate = body(orders, "bool MayBotSpend(")
        self.assertIn("s.orderRead.Ready()", gate)
        self.assertIn("s.orderTableMissing", gate)
        for file, signature in (
            ("TbHostAhMarketBuy.cpp", "bool BusyElsewhere("),
            ("TbHostAuction.cpp", "bool BuyItem("),
            ("TbHostAuction.cpp", "bool BuyCommodity("),
            ("TbHostAuction.cpp", "bool PostItem("),
            ("TbHostAuction.cpp", "bool PostCommodity("),
            ("TbHostTown.cpp", "bool BuyItemFromVendorSlot("),
            ("TbHostTown.cpp", "bool BuyBackItem("),
            ("TbHostTown.cpp", "bool TakeMailItem("),
            ("TbHostTown.cpp", "uint32_t RepairAll("),
            ("TbHostTown.cpp", "bool TeachTrainerSpell("),
        ):
            with self.subTest(file=file, action=signature):
                self.assertIn("MayBotSpend()", body(read("forever/src/host/" + file), signature))

    def test_missing_order_table_leaves_bot_creation_and_spending_available(self):
        orders = read(ORDERS)
        load = body(orders, "bool LoadOrdersLocked(StoreState& s)")
        self.assertIn("HasColumns(kOrderTable, {}, &answered)", load)
        self.assertIn("if (!answered)", load)
        self.assertLess(load.index("s.orderTableMissing = true"), load.index("ReadRefundsLocked("))
        self.assertIn("if (s.orderTableMissing)", load)
        self.assertIn("return s.orderTableMissing || s.orderRead.Ready();", body(orders, "bool MayBotSpend("))
        manager = read("forever/src/TbBotMgr.cpp")
        self.assertNotIn("IsOrderStoreAvailable()", body(manager, "char const* BotMgr::CharacterCreationRefusal()"))

    def test_guild_reads_wait_for_a_pending_creation_with_rows(self):
        manager = read("forever/src/TbBotMgr.cpp")
        create = body(manager, "std::string BotMgr::CreateCharacter(")
        self.assertLess(create.index("TrackNewBotCharacter("), create.index("AsyncCommitTransaction("))
        confirm = body(manager, "void BotMgr::ConfirmCreations()")
        self.assertLess(confirm.index("ConfirmNewBotCharacter("), confirm.index("OnPlayerCreate("))
        load = body(read(ORDERS), "bool LoadOrdersLocked(StoreState& s)")
        self.assertRegex(load, r"if \(s\.newCharacters.count\(botGuidLow\)\)\s+return s\.orderRead\.Finish\(false,")
        self.assertLess(load.index("s.newCharacters.count(botGuidLow)"), load.index("state = ReadGuildOrderCharacter("))
        self.assertLess(load.index("PurgeGoneGuildOrderRows("), load.index("s.orderRead.Finish(true"))
        finish = body(read(ORDERS), "void ConfirmNewBotCharacter(")
        self.assertRegex(finish, r"if \(created\)\s+s\.relists\.erase\(botGuidLow\);")

    def test_a_missing_order_table_leaves_no_guild_bank_work(self):
        visit = body(read(ORDERS), "GuildBankVisit RunGuildBankVisit(")
        self.assertRegex(visit, r'if \(!OrderRefundStoreAvailable\(\)\)\s*\{\s*'
                                r'out\.reason = MayBotSpend\(\) \? "no-work" : "refund-store-wait";\s*return out;')

    def test_reassign_keeps_the_full_refund_balance(self):
        orders = read(ORDERS)
        move = body(orders, "MoveRowResult MoveOrderRow(")
        limit = re.search(r"if \((carryGold > UINT32_MAX - currentOwed)\)\s+return MoveRowResult::Refused;", move)
        self.assertIsNotNone(limit)
        self.assertLess(limit.end(), move.index("TbCharStore::Transaction(statements)"))
        self.assertIn("currentOwed + carryGold", move)
        self.assertIn('"The order could not be stored."', body(read(REASSIGN), "bool ReassignOrder("))
        copper_limit = 2**32 - 1
        current_owed = copper_limit - 2
        refusal = re.sub(r"\w+", lambda match: ":" + match.group(), limit.group(1))
        with sqlite3.connect(":memory:") as db:
            for held, refused in ((1, 0), (2, 0), (3, 1)):
                with self.subTest(held=held):
                    result = db.execute("SELECT " + refusal + " AS refused",
                                        dict(carryGold=held, UINT32_MAX=copper_limit, currentOwed=current_owed))
                    self.assertEqual(result.fetchone(), (refused,))

    def test_docs_name_the_giver_right(self):
        settings = read("docs/server/settings/guild-orders.md")
        supply = read("docs/developers/guild-supply.md")
        self.assertIn("withdraw-gold", settings)
        self.assertRegex(settings, r"giver|gave the order")
        self.assertIn("withdraw-gold", supply)

    def test_bank_gold_ships_on(self):
        cfg_cpp = read("ai/playerbot/PlayerbotAIConfig.cpp")
        if MUTATE:
            cfg_cpp = cfg_cpp.replace(
                'GetBoolDefault("AiPlayerbot.GuildOrderBankGold", true)',
                'GetBoolDefault("AiPlayerbot.GuildOrderBankGold", false)',
            )
        self.assertIn(
            'GetBoolDefault("AiPlayerbot.GuildOrderBankGold", true)', cfg_cpp,
            "PlayerbotAIConfig.cpp must default AiPlayerbot.GuildOrderBankGold to true",
        )
        self.assertNotIn(
            'GetBoolDefault("AiPlayerbot.GuildOrderBankGold", false)', cfg_cpp,
            "PlayerbotAIConfig.cpp must not default AiPlayerbot.GuildOrderBankGold to false",
        )

        conf = read("forever/conf/aiplayerbot.conf.dist")
        self.assertRegex(conf, r"(?m)^AiPlayerbot\.GuildOrderBankGold = 1$")

        keys_doc = read("docs/server/config-keys.md")
        self.assertIn("| `AiPlayerbot.GuildOrderBankGold` | `1` |", keys_doc)

        settings = read("docs/server/settings/guild-orders.md")
        self.assertRegex(
            settings,
            r"(?m)^\| \[`AiPlayerbot\.GuildOrderBankGold`\]\(#aiplayerbotguildorderbankgold\) \| `1` \|",
        )
        self.assertNotIn("Off by default; turn it on after your own live check.", settings)
        section = settings[settings.index("### `AiPlayerbot.GuildOrderBankGold`"):]
        self.assertIn("**Default:** `1`", section)
        self.assertIn("Off, orders spend only the bot's own gold.", section)

    def test_refused_bank_withdrawal_hands_the_buy_to_the_purse(self):
        orders = read(ORDERS)
        if MUTATE:
            orders = orders.replace("NoteGoldTopUpFailed(botGuidLow, auctionId);", "", 1)
        give_up = body(orders, "void GiveUpBankerLeg(")
        # A refused/empty bank is remembered for that listing and named on the
        # order, so the next tick does not walk back to the same banker.
        self.assertIn("NoteGoldTopUpFailed(botGuidLow, auctionId)", give_up)
        self.assertIn("OrderReason::BankDenied", give_up)
        # The give-up does not end the tick: the buy below it runs with the
        # bot's own gold instead of stalling on the bank.
        buy = body(orders, "bool StepBuyOnAuction(")
        self.assertLess(buy.index("GiveUpBankerLeg(botGuidLow"), buy.index("ReachCounter("))
        self.assertIn("StepGuildGoldTopUp(", buy)


if __name__ == "__main__":
    if "--mutate" in sys.argv:
        MUTATE = True
        sys.argv.remove("--mutate")
    unittest.main()
