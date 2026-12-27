"""Read-before-write checks with a database that misses its first read."""

import pathlib
import re
import sqlite3
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1] / "src/host"


def body(source, signature):
    start = source.index("{", source.index(signature))
    depth = 0
    for end in range(start, len(source)):
        depth += (source[end] == "{") - (source[end] == "}")
        if not depth:
            return source[start:end + 1]
    raise AssertionError(signature)


def sql_in(source, table):
    strings = re.findall(r'"([^"\n]*)"', source)
    start = next(i for i, value in enumerate(strings) if f"INTO `{table}`" in value)
    return "".join(value for value in strings[start:] if value.startswith(
        ("INSERT ", "REPLACE ", "`", "VALUES (", "ON DUPLICATE ", "`updated_at` =")))


class Database:
    def __init__(self, columns, row=None):
        self.db = sqlite3.connect(":memory:")
        self.db.execute("CREATE TABLE stock " + columns)
        if row is not None:
            marks = ",".join("?" for _ in row)
            self.db.execute("INSERT INTO stock VALUES (" + marks + ")", row)
        self.missed = False

    def read(self):
        if not self.missed:
            self.missed = True
            return None
        return self.db.execute("SELECT * FROM stock").fetchall() or None

    def count(self):
        return self.db.execute("SELECT COUNT(*) FROM stock").fetchone()[0]

    def snapshot(self):
        rows = self.read()
        if rows is not None:
            return rows
        return None if self.count() else []


class ReadFirst(unittest.TestCase):
    def setUp(self):
        self.orders = (ROOT / "TbHostGuildOrders.cpp").read_text()

    def test_refund_credit_keeps_prior_debt(self):
        db = Database("(bot_guid, guild_id, gold_owed, updated_at, PRIMARY KEY(bot_guid,guild_id))", (1, 2, 23, 0))
        self.assertIsNone(db.read())
        self.assertEqual(db.count(), 1)
        park = body(self.orders, "bool ParkGuildGoldRefund(")
        if "RefundCreditSql(" in park:
            park = body(self.orders, "std::string RefundCreditSql(")
        sql = sql_in(park, "tortoise_bots_guild_order_refund")
        sql = sql.replace("`tortoise_bots_guild_order_refund`", "stock")
        sql = sql.replace("ON DUPLICATE KEY UPDATE", "ON CONFLICT(bot_guid,guild_id) DO UPDATE SET")
        sql = re.sub(r"VALUES\((`\w+`)\)", r"excluded.\1", sql).replace("LEAST(", "MIN(")
        db.db.execute(sql.format(1, 2, 7, 1))
        self.assertEqual(db.read(), [(1, 2, 30, 1)])
        for signature in ("bool GiveOrderImpl(", "MoveRowResult MoveOrderRow("):
            self.assertIn("RefundCreditSql(", body(self.orders, signature))

    def test_relist_preserves_unsettled_row(self):
        post = body(self.orders, "bool NoteRelistPosted(")
        self.assertIn("INSERT INTO `tortoise_bots_guild_relist`", post)
        sale = body(self.orders, "bool StepRelistOnAuction(")
        self.assertLess(sale.index("RelistStoreAvailable()"), sale.index("PostCommodity("))
        self.assertLess(sale.index("RelistSaleReady(botGuidLow)"), sale.index("PostCommodity("))

        columns = ("bot_guid, seq, guild_id, item_id, count, unit_price, bid, buyout, deposit, "
                   "posted_at, expires_at, state, claim_mail, held_gold, held_count")
        old = (1, 1, 2, 3, 4, 5, 0, 20, 0, 10, 20, 1, 30, 15, 4)
        db = Database("(" + columns + ", PRIMARY KEY(bot_guid,seq))", old)
        self.assertIsNone(db.snapshot())
        self.assertEqual(db.snapshot(), [old])
        sql = sql_in(post, "tortoise_bots_guild_relist").replace("`tortoise_bots_guild_relist`", "stock")
        with self.assertRaises(sqlite3.IntegrityError):
            db.db.execute(sql.format(1, 1, 2, 3, 4, 5, 0, 20, 0, 10, 20))
        db.db.execute(sql.format(1, 2, 2, 3, 4, 5, 0, 20, 0, 10, 20))
        self.assertEqual(db.snapshot()[0], old)
        self.assertEqual(db.snapshot()[1][1], 2)

    def test_orders_wait_before_replacement(self):
        db = Database("(key PRIMARY KEY, held_gold)", (1, 31))
        self.assertIsNone(db.snapshot())
        for signature in ("bool GiveOrderImpl(", "MoveRowResult MoveOrderRow("):
            replace = body(self.orders, signature)
            self.assertIn("EnsureOrdersLoadedLocked(s)", replace)
            self.assertLess(replace.index("EnsureOrdersLoadedLocked(s)"), replace.index("FreshOrderKeyLocked("))
        self.assertEqual(db.snapshot(), [(1, 31)])
        loader = body(self.orders, "bool LoadOrdersLocked(")
        self.assertLess(loader.index("SELECT COUNT(*)"), loader.index("SplitLoadedOrderRows("))
        self.assertIn("s.orderRead.Due() && LoadOrdersLocked(s)", body(self.orders, "void RetryOrderStoreReads("))

    def test_grants_wait_for_verified_rank_tabs_and_rights(self):
        access = (ROOT / "TbHostGuildOrderAccess.cpp").read_text()
        db = Database("(tab PRIMARY KEY, rights, slots)", (0, 7, 12))
        self.assertIsNone(db.snapshot())
        self.assertEqual(Database("(tab PRIMARY KEY, rights, slots)").snapshot(), [])
        self.assertIn("SELECT COUNT(*)", body(access, "std::optional<QueryResult> QueryGuarded("))
        tabs = body(access, "std::optional<std::vector<BankTabState>> ReadBankTabs(")
        self.assertEqual(tabs.count("if (!result)"), 2)
        grants = body(access, "bool EnsureGuildBankAccessIn(")
        self.assertLess(grants.index("if (!read)"), grants.index("PlanBotRankTabGrants("))
        self.assertLess(grants.index("if (!read)"), grants.index("ApplyRankRightsToCore("))
        self.assertEqual(db.snapshot(), [(0, 7, 12)])

    def test_purchased_tabs_wait_for_the_last_row(self):
        access = (ROOT / "TbHostGuildOrderAccess.cpp").read_text()
        event = body(access, "void OnBankEvent(Guild*")
        for core_count in (1, 2, 6):
            with self.subTest(purchased_tab=core_count):
                db = Database("(tab PRIMARY KEY, rights, slots)")
                db.db.executemany("INSERT INTO stock VALUES (?, 7, 12)", ((tab,) for tab in range(core_count - 1)))
                self.assertIsNone(db.read())
                before_commit = db.snapshot()
                db.db.execute("INSERT INTO stock VALUES (?, 0, 0)", (core_count - 1,))
                after_commit = db.snapshot()

                self.assertEqual(len(before_commit), core_count - 1)
                self.assertEqual(len(after_commit), core_count)
                self.assertEqual([tab + 1 for tab, rights, slots in after_commit if not rights or not slots], [core_count])
                self.assertNotIn("tabId", event)
                verify = body(access, "ReadVerifiedBankTabs(Guild const& guild, uint32_t rankId)\n{")
                defer = body(access, "bool DeferBankAccess(uint32_t guildId, bool tabRowPending)\n{")
                self.assertIn("BankTabsMatchCore(*read, guild.GetPurchasedTabsSize())", verify)
                self.assertIn("DeferBankAccess(guildId, true)", verify)
                self.assertIn("tabRowPending && !retry.Waiting() ? 2 : 30", defer)

    def test_late_join_rank_protects_the_guild_master(self):
        access = (ROOT / "TbHostGuildOrderAccess.cpp").read_text()
        apply = body(access, "bool ApplyJoinedBotRank(")
        self.assertIn("std::as_const(guild).GetMember(guid)", apply)
        self.assertIn("BotRankMayMoveMember(", apply)
        self.assertLess(apply.index("BotRankMayMoveMember("), apply.index("guild.ChangeMemberRank("))

    def test_spawn_and_scatter_wait_for_lineage(self):
        spawn = (ROOT / "pool/TbPoolSpawn.cpp").read_text()
        scatter = (ROOT / "pool/TbPoolScatter.cpp").read_text()
        for method, first_use in (
            (body(spawn, "SpawnState Resolve("), "store::IsAlt("),
            (body(scatter, "void ScatterFreshBot("), "TakeFreshSpawnScatter("),
            (body(scatter, "bool ScatterSweepBot("), "AttemptScatter("),
        ):
            self.assertIn("store::Ready()", method)
            self.assertLess(method.index("store::Ready()"), method.index(first_use))

    def test_disenchant_waits_before_intake_or_disposal(self):
        db = Database("(item PRIMARY KEY, pending)", (52, 1))
        self.assertIsNone(db.snapshot())
        store = (ROOT / "TbHostGuildOrderDisenchantStore.cpp").read_text()
        self.assertIn("EnsureLoadedLocked(s)", body(store, "bool SaveDisenchantRow("))
        protected_item = body(self.orders, "bool IsItemReservedForOrder(")
        self.assertIn("DisenchantProtectsItem(", protected_item)
        self.assertIn("s.read.Waiting()", body(store, "bool DisenchantProtectsItem("))
        self.assertEqual(db.snapshot(), [(52, 1)])

    def test_lineage_waits_before_rolling(self):
        db = Database("(alt PRIMARY KEY, founder, class, created)", (21, 11, 4, 1234))
        self.assertIsNone(db.snapshot())
        store = (ROOT / "pool/TbPoolLineageStore.cpp").read_text()
        roll = (ROOT / "pool/TbPoolLineage.cpp").read_text()
        self.assertIn("SELECT COUNT(*)", body(store, "void Load("))
        self.assertLess(roll.index("store::Ready()", roll.index("void Update(")), roll.index("CheckLineageRoll("))
        self.assertEqual(db.snapshot(), [(21, 11, 4, 1234)])


if __name__ == "__main__":
    unittest.main()
