#!/usr/bin/env python3
"""Character row cleanup at startup, creation and deletion.

The table list check lives in forever/tools/char_rows_check.cpp.

Run: python3 -m unittest forever.tools.test_reused_number_rows_wiring
"""
import pathlib
import re
import shutil
import sqlite3
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SRC = ROOT / "forever/src"
MANAGER = (SRC / "TbBotMgr.cpp").read_text()
SCRIPTS = (SRC / "TbScripts.cpp").read_text()
PROVISION = (SRC / "host/hire/TbHireProvision.cpp").read_text()
LIFECYCLE = (SRC / "host/hire/TbHireLifecycle.cpp").read_text()
RESET = (SRC / "host/pool/TbPoolReset.cpp").read_text()
CREATE = (SRC / "host/pool/TbPoolCreate.cpp").read_text()
STORE = (SRC / "slice/SliceDbStore.cpp").read_text()
ROWS = (SRC / "host/TbCharRows.cpp").read_text()
ROW_TABLES = (SRC / "host/TbCharRows.h").read_text()
ORDERS = (SRC / "host/TbHostGuildOrders.cpp").read_text()
DISENCHANT = (SRC / "host/TbHostGuildOrderDisenchantStore.cpp").read_text()
CALL = re.compile(r"charrows::(?:CreationStatements|PlayerCreationCleanup)\(")
CLASSES = {"warrior": 1, "paladin": 2, "hunter": 3, "rogue": 4, "priest": 5, "shaman": 7, "mage": 8, "warlock": 9, "druid": 11}


def func(text, signature):
    """From the definition line holding `signature` to its closing brace."""
    i = text.index(signature)
    depth = 0
    for k in range(text.index("{", i), len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[i:k + 1]
    raise AssertionError(signature)


def build(tmp, source, *include):
    exe = pathlib.Path(tmp) / "check"
    command = ["g++", "-std=c++17", "-O0", "-Wall", "-Wextra"]
    for directory in include:
        command += ["-I", str(directory)]
    built = subprocess.run(command + [str(source), "-o", str(exe)], capture_output=True, text=True)
    if built.returncode:
        raise AssertionError(built.stderr[:4000])
    return exe


class SavedRows(unittest.TestCase):
    def test_new_player_creation_clears_saved_rows_only_while_startup_cleanup_is_pending(self):
        self.assertIn("void OnCreate(Player* player) override", SCRIPTS)
        create = func(SCRIPTS, "void OnCreate(Player* player) override")
        self.assertIn("CharacterDatabase.CommitTransaction(trans)", create)
        self.assertLess(create.index("charrows::SweepPending()"), create.index("charrows::PlayerCreationCleanup("))
        self.assertIn("player->GetGUID().GetCounter()", create)
        self.assertIn("IsBot()", create)
        self.assertNotRegex(create, r"AsyncCommitTransaction|DirectCommitTransaction|\.get\(")
        cleanup = func(ROWS, "CharacterDatabaseTransaction PlayerCreationCleanup(")
        self.assertIn("g_playerCreationTables", cleanup)
        self.assertNotIn("TbCharStore::", cleanup)

    def test_logins_keep_saved_rows_when_database_is_unavailable(self):
        login = func(SCRIPTS, "void OnLogin(Player* player, bool /*firstLogin*/) override")
        for _ in range(2):
            self.assertNotRegex(login, r"charrows::|PendingCleanup|ClearBeforeLogin")

    def test_login_skips_saved_contract_kills_while_cleanup_is_pending(self):
        tiers = (SRC / "host/hire/TbHireTiers.cpp").read_text()
        login = func(tiers, "void OnLogin(Player* player, bool /*firstLogin*/) override")
        self.assertLess(login.index("LoadKills(GuidLow(player))"), login.index("SyncContracts(player)"))
        load = func(tiers, "bool LoadKills(")
        self.assertRegex(load, r"if \(!guidLow \|\| charrows::SweepPending\(\)\)\s*return false;")
        self.assertLess(load.index("charrows::SweepPending()"), load.index("TbCharStore::Query("))

    def test_contract_kills_pause_before_credit_or_writes(self):
        tiers = (SRC / "host/hire/TbHireTiers.cpp").read_text()
        credit = func(tiers, "void CreditKill(")
        self.assertRegex(credit, r"if \(!AddKill\(GuidLow\(member\), encounter\)\)\s*return;")
        self.assertLess(credit.index("if (!AddKill("), credit.index("member->KilledMonsterCredit("))
        add = func(tiers, "bool AddKill(")
        self.assertRegex(add, r"\{\s*if \(!LoadKills\(guidLow\)\)\s*return false;")

    def test_contract_menu_loads_saved_kills_after_cleanup_even_without_a_new_login(self):
        tiers = (SRC / "host/hire/TbHireTiers.cpp").read_text()
        for name in ("void ShowContractsMenuImpl(", "void ShowContractsCounterMenu(", "void SyncContracts("):
            entry = func(tiers, name)
            self.assertIn("RecordedKills(GuidLow(player))", entry)
            if name != "void SyncContracts(":
                self.assertLess(entry.index("SyncContracts(player)"), entry.index("CounterHave(player, counter)"))
        recorded = func(tiers, "std::vector<uint32> RecordedKills(")
        self.assertRegex(recorded, r"if \(!LoadKills\(guidLow\)\)\s*return \{\};")
        self.assertLess(recorded.index("LoadKills(guidLow)"), recorded.index("lock(g_killMutex)"))

    def test_rolled_back_deletion_keeps_presets_and_kills(self):
        hook = func(SCRIPTS, "void OnDelete(ObjectGuid guid, uint32 /*accountId*/) override")
        kills = (SRC / "host/hire/TbHireTiers.cpp").read_text()
        self.assertNotIn("charrows::Purge(", hook)
        self.assertNotIn("DeleteKills(", kills)

    def test_restorable_characters_keep_their_gear_mode(self):
        gear = (SRC / "host/gear/TbGearMode.cpp").read_text()
        forget = func(gear, "void ForgetGearMode(")
        self.assertIn("Modes().erase(", forget)
        self.assertNotIn("TbCharStore::", forget)

    def test_restart_journals_locked_rows_and_deletes_the_same_keys(self):
        select = func(ROWS, "std::string SelectKeysSql(")
        delete = func(ROWS, "std::string DeleteKeysSql(")
        sweep = func(ROWS, "bool Sweep(")
        self.assertIn("FOR UPDATE", select)
        self.assertIn("tb_character_row_audit", select)
        self.assertIn("a.`guid`", delete)
        self.assertIn("a.`row_key`", delete)
        self.assertLess(sweep.index("Append(SelectKeysSql("), sweep.index("Append(DeleteKeysSql("))
        self.assertLess(sweep.index("Append(DeleteKeysSql("), sweep.index("AsyncCommitTransaction("))
        self.assertIn("cleared saved row", ROWS)

    def test_startup_checks_character_numbers_before_deleting(self):
        sweep = func(ROWS, "bool Sweep(")
        self.assertLess(sweep.index("MAX(`guid`)"), sweep.index("SavedKey("))
        self.assertLess(sweep.index("SavedKey("), sweep.index("BeginTransaction()"))

    def test_preset_reads_writes_and_resets_use_full_character_numbers(self):
        for entry in ("Load", "Save", "SaveExplicit", "Reset", "InvalidateStrategySnapshots"):
            self.assertIn("SavedKey(", func(STORE, f"void PlayerbotDbStore::{entry}("), entry)
        for entry in ("DbStoreQueryValuesCompat", "DbStoreDeleteValuesCompat", "DbStoreQueryPresetsCompat"):
            self.assertIn("SavedKey(guid)", func(STORE, f"{entry}("), entry)
        self.assertIn("SavedKey(guid.GetCounter())", (SRC / "host/TbOrders.cpp").read_text())

    def test_guild_orders_use_full_character_numbers(self):
        for signature in ("std::optional<OrderRecord> FindOrder(", "bool HasOpenOrder(",
                          "bool OrderKeepsBotOnline(", "bool CancelOrder(", "bool ForgetFinishedOrder(",
                          "void SetOrderWorking(", "bool IsOrderWorking(", "void OnBotLogout(",
                          "std::vector<RelistLedgerEntry> RelistEntries(", "bool NoteRelistClaimed(",
                          "bool NoteRelistReceived("):
            self.assertIn("SavedKey(", func(ORDERS, signature), signature)
        self.assertIn("FindOrder(guid)", func(ORDERS, "bool OrderLegDrivesBot("))
        for file, signature in (("Queues", "RefundRun RunGuildBankRefundAt("),
                                ("Disenchant", "void TickDisenchantService("),
                                ("DisenchantStore", "bool DisenchantProtectsItem("),
                                ("Reassign", "bool ReassignOrder(")):
            source = (SRC / f"host/TbHostGuildOrder{file}.cpp").read_text()
            self.assertIn("SavedKey(", func(source, signature), signature)
        for suffix in ("h", "cpp"):
            reassign = (SRC / f"host/TbHostGuildOrderReassign.{suffix}").read_text()
            self.assertIn("bool ReassignOrder(uint64_t fromGuid, uint64_t toGuid,", reassign)

    def test_large_character_numbers_warn_once(self):
        key_header = SRC / "host/TbSavedCharKey.h"
        self.assertTrue(key_header.exists())
        key = func(key_header.read_text(), "SavedKey(")
        self.assertIn("guid <= std::numeric_limits<std::uint32_t>::max()", key)
        self.assertIn("return std::nullopt", key)
        self.assertRegex(key, r"if \(!warned.exchange\(true\)\)\s*WarnUnsupportedSavedKey\(\);")

    def test_gear_and_kill_stores_use_full_character_numbers(self):
        gear = (SRC / "host/gear/TbGearMode.cpp").read_text()
        for name in ("LoadGearMode", "HasGearMode", "GearModeOf", "RememberGearMode", "ForgetGearMode", "ClearGearMode"):
            self.assertIn("SavedKey(guid)", func(gear, f"{name}(std::uint64_t"), name)
        kills = (SRC / "host/hire/TbHireTiers.cpp").read_text()
        self.assertIn("SavedKey(player->GetGUID().GetCounter())", func(kills, "uint32 GuidLow("))
        self.assertIn("SavedKey(slot.guid.GetCounter())", func(kills, "void OnCreatureKill("))
        self.assertIn("SavedKey(guid.GetCounter())", func(kills, "void OnDelete("))
        for signature in ("bool LoadKills(", "void DropKills("):
            self.assertIn("if (!guidLow", func(kills, signature), signature)
        self.assertIn("if (!LoadKills(guidLow))", func(kills, "std::vector<uint32> RecordedKills("))

    def test_failed_startup_retries_on_config_load(self):
        config = func(SCRIPTS, "void OnConfigLoad(bool reload) override")
        self.assertRegex(config, r"if \(!reload \|\| charrows::SweepPending\(\)\)")

    def test_missing_audit_table_names_the_migration_and_paused_services(self):
        migration = "2026_12_27_00_tb_character_row_audit.sql"
        with self.subTest("installation guide"):
            install = (ROOT / "docs/server/install.md").read_text()
            self.assertTrue(f"- `{migration}`" in install, f"Missing {migration} from the manual update list")
        with self.subTest("SQL catalog"):
            catalog = (ROOT / "forever/sql/README.md").read_text()
            self.assertTrue(f"| `characters/{migration}` |" in catalog, f"Missing {migration} from the SQL catalog")
        with self.subTest("startup warning"):
            schema = func(ROWS, "bool AuditTableReady(")
            self.assertRegex(schema, r"present = TbCharStore::HasColumns\(kAuditTable, \{\}, &answered\);")
            self.assertRegex(schema, r'if \(answered\)\s*auditTableWarning = present\s*\? "[^"]+"\s*'
                                     rf': "Apply forever/sql/characters/{re.escape(migration)} ')
            sweep = func(ROWS, "bool Sweep(")
            self.assertRegex(sweep, r"if \(!AuditTableReady\(auditTableWarning\)\)\s*return false;")
            startup = func(ROWS, "bool SweepGone()")
            self.assertIn('auditTableWarning ? auditTableWarning : "Saved character cleanup is incomplete."', startup)
            self.assertIn("Guild orders stay closed", startup)
            self.assertIn("bots spend no gold", startup)

    def test_incomplete_audit_table_names_the_table(self):
        schema = func(ROWS, "bool AuditTableReady(")
        self.assertRegex(schema, r'auditTableWarning = present\s*\? "The tb_character_row_audit table is incomplete\."')

    def test_manual_install_requires_the_audit_migration(self):
        install = (ROOT / "docs/server/install.md").read_text()
        manual = install.split("### Applying a file by hand\n")[1].split("\n## ")[0]
        self.assertIn("Apply `forever/sql/characters/2026_12_27_00_tb_character_row_audit.sql`", manual)

    def test_config_reload_reports_committed_cleanup_without_deleting_again(self):
        config = func(SCRIPTS, "void OnConfigLoad(bool reload) override")
        self.assertRegex(config, r"if \(!reload \|\| charrows::SweepPending\(\)\)\s*charrows::SweepGone\(\);")
        sweep = func(ROWS, "bool Sweep(")
        report_only = re.search(r"static bool (\w+) = false;\s*if \(\1\)\s*return ReportAudit\(\);", sweep)
        self.assertIsNotNone(report_only)
        self.assertLess(report_only.end(), sweep.index("BeginTransaction()"))
        self.assertRegex(sweep, r"AsyncCommitTransaction\(trans\)\.m_future\.get\(\)\)\s*return false;\s*"
                                rf"{report_only[1]} = true;\s*return ReportAudit\(\);")
        report = func(ROWS, "bool ReportAudit()")
        self.assertRegex(report, r"if \(!result\)\s*return false;")


class Creation(unittest.TestCase):
    def test_every_column_of_the_audit_read_has_its_own_name(self):
        audit = func(ROWS, "bool ReadHeldRows(")
        select, sentinel = audit[audit.index("SELECT CAST"):audit.index("if (!result)")].split("UNION ALL")
        for projection in (select, sentinel):
            names = re.findall(r"AS UNSIGNED\) AS (\w+)", projection)
            self.assertEqual(names, ["held_guid", "held_copper", "held_items", "held_guild", "held_key"])
            self.assertEqual(projection.count("CAST("), len(names))

    def test_the_old_rows_go_in_the_creations_own_transaction(self):
        create = func(MANAGER, "std::string BotMgr::CreateCharacter(")
        self.assertIn("charrows::CreationStatements(newGuid, oldRows)", create)
        self.assertLess(create.index("charrows::CreationStatements(newGuid, oldRows)"),
                        create.index("player->Create(newGuid"))
        loop = create.index("for (std::string const& statement : oldRows)")
        append = create.index("characterTransaction->Append(statement.c_str())")
        self.assertLess(create.index("CharacterDatabase.BeginTransaction()"), loop)
        self.assertLess(loop, append)
        self.assertLess(append, create.index("CharacterDatabase.AsyncCommitTransaction(characterTransaction)"))


    def test_bot_creation_evicts_gear_and_guild_snapshots_after_commit(self):
        confirm = func(MANAGER, "void BotMgr::ConfirmCreations()")
        for call in ("gear::ForgetGearMode(", "ForgetCreatedBotOrders("):
            self.assertLess(confirm.index("if (!created)"), confirm.index(call))
        forget = func(ORDERS, "void ForgetCreatedBotOrders(")
        self.assertIn("s.relists.erase(botGuidLow)", forget)
        self.assertIn("ForgetCreatedCharacterDisenchant(", forget)
        self.assertIn("s.rows.erase(botGuidLow)", func(DISENCHANT, "void ForgetCreatedCharacterDisenchant("))

    def test_the_header_is_there_without_the_slice(self):
        self.assertLess(MANAGER.index('#include "host/TbCharRows.h"'),
                        MANAGER.index('#include "runtime/HireLifecycle.h"') - len("#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1\n"))

    def test_no_member_hides_the_core_log_class(self):
        audit = func(ROWS, "struct HeldAudit")
        self.assertNotRegex(audit, r"\bvoid Log\(\)")
        self.assertIn("void Write()", audit)
        self.assertNotIn("audit.Log()", ROWS)
        self.assertIn("audit.Write()", ROWS)

    def test_the_retired_seller_registry_is_not_swept(self):
        table = re.search(r'\{\s*"tortoise_bots_ahbot_seller"[^}]*\}', ROW_TABLES).group(0)
        self.assertRegex(table, r",\s*false\s*\}")
        self.assertIn("if (!table.sweep)", func(ROWS, "bool ReadTables("))


class Deletion(unittest.TestCase):
    def test_pool_and_hire_deletion_evict_gear_modes(self):
        for source in (PROVISION, LIFECYCLE, RESET, CREATE):
            self.assertIn("gear::ForgetGearMode(", source)
            self.assertNotRegex(source, r"charrows::(?:Purge|Delete|CreationStatements)\(")


class Startup(unittest.TestCase):
    def test_sweep_checks_tables_before_starting_transaction(self):
        sweep = func(ROWS, "bool Sweep(")
        transaction = sweep.index("CharacterDatabase.BeginTransaction()")
        before_transaction = sweep[:transaction]
        self.assertRegex(before_transaction, r"if \(!ReadTables\(tables\)\)\s*return false;")
        self.assertRegex(before_transaction, r"if \(!AuditTableReady\(auditTableWarning\)\)\s*return false;")
        read = func(ROWS, "bool ReadTables(")
        self.assertRegex(read, r"if \(!answered\)\s*return false;")
        self.assertRegex(read, r"if \(!present\)\s*continue;")

    def test_sweep_clears_only_gone_characters_in_all_four_guild_tables(self):
        query = func(ROWS, "std::string GoneRows(")
        sql = "".join(re.findall(r'"([^"\n]*)"', query))
        guild_tables = re.findall(r'\{ "(tortoise_bots_guild_(?:order|order_refund|disenchant|relist))", "(\w+)"',
                                  ROW_TABLES)
        self.assertEqual(len(guild_tables), 4)
        with sqlite3.connect(":memory:") as db:
            db.execute("CREATE TABLE characters (guid INTEGER PRIMARY KEY, deleteDate)")
            db.execute("INSERT INTO characters VALUES (1, NULL), (2, 42)")
            for table, column in guild_tables:
                db.execute(f"CREATE TABLE `{table}` (`{column}` INTEGER, held INTEGER)")
                db.execute(f"INSERT INTO `{table}` VALUES (0, 3), (1, 5), (2, 7), (3, 9), "
                           "(4294967295, 11), (4294967296, 13)")
                joined_rows = sql.format(table, column)
                self.assertEqual(db.execute(f"SELECT r.`{column}`{joined_rows}").fetchall(), [(3,), (4294967295,)])
                # SQLite uses a subquery for the target rows of a joined delete.
                db.execute(f"DELETE FROM `{table}` WHERE rowid IN (SELECT r.rowid{joined_rows})")
                self.assertEqual(db.execute(f"SELECT * FROM `{table}` ORDER BY `{column}`").fetchall(),
                                 [(0, 3), (1, 5), (2, 7), (4294967296, 13)], table)

    def test_restart_audits_exact_saved_keys_after_permanent_deletion(self):
        table = "ai_playerbot_db_store"
        gone = "".join(re.findall(r'"([^"\n]*)"', func(ROWS, "std::string GoneRows(")))
        select = "".join(r for r in re.findall(r'"([^"\n]*)"', func(ROWS, "std::string SelectKeysSql("))
                         if "INSERT " in r or " SELECT " in r)
        delete = "".join(r for r in re.findall(r'"([^"\n]*)"', func(ROWS, "std::string DeleteKeysSql("))
                         if "DELETE " in r or " WHERE " in r)
        key_match = " AND r.`id` = CAST(a.`row_key` AS UNSIGNED)"
        with sqlite3.connect(":memory:") as db:
            db.execute("CREATE TABLE characters (guid INTEGER PRIMARY KEY, deleteDate)")
            db.execute("INSERT INTO characters VALUES (1, NULL), (2, 42), (3, NULL)")
            db.execute(f"CREATE TABLE {table} (id INTEGER PRIMARY KEY, guid)")
            db.execute(f"INSERT INTO {table} VALUES (1, 0), (2, 1), (3, 2), (4, 3), (5, 3)")
            db.execute("CREATE TABLE tb_character_row_audit (batch, row_table, guid, row_key, gold, items, guild)")
            db.commit()
            db.execute("DELETE FROM characters WHERE guid = 3")
            db.rollback()
            self.assertEqual(db.execute(f"SELECT r.id{gone.format(table, 'guid')}").fetchall(), [])
            db.execute("DELETE FROM characters WHERE guid = 3")
            db.commit()
            with db:
                db.execute(select.removesuffix(" FOR UPDATE").format(
                    "batch", table, "guid", "r.`id`", "0", "0", "0", gone.format(table, "guid")))
                db.execute(f"INSERT INTO {table} VALUES (6, 3)")
                # SQLite expresses the joined delete as a rowid query.
                matching = delete.format(table, "guid", key_match, "batch", table).replace("DELETE r", "SELECT r.rowid")
                db.execute(f"DELETE FROM {table} WHERE rowid IN ({matching})")
            self.assertEqual(db.execute("SELECT guid, row_key FROM tb_character_row_audit ORDER BY row_key").fetchall(),
                             [(3, 4), (3, 5)])
            self.assertEqual(db.execute(f"SELECT id, guid FROM {table} ORDER BY id").fetchall(),
                             [(1, 0), (2, 1), (3, 2), (6, 3)])

    def test_sweep_runs_before_the_first_store_load(self):
        config = func(SCRIPTS, "void OnConfigLoad(bool reload) override")
        self.assertEqual(config.count("charrows::SweepGone()"), 1)
        self.assertRegex(config, r"if \(!reload \|\| charrows::SweepPending\(\)\)\s*charrows::SweepGone\(\);")
        sweep = config.index("charrows::SweepGone()")
        self.assertLess(config.index("tbhost::livekeys::LoadConfig()"), sweep)
        self.assertLess(sweep, config.index("BotMgr::Instance().LoadConfig()"))
        self.assertNotIn("SweepGone", func(SCRIPTS, "void OnWorldInitialized() override"))
        startup = func(SCRIPTS, "void OnWorldInitialized() override")
        for load in ("guild_orders::LoadOrders()", "LoadGuildRanks()", "guild_orders::LoadDisenchantQueue()",
                     "pool::RefillAtStartup(", "PoolScheduler::StartAtStartup()"):
            self.assertIn(load, startup)
        self.assertIn("ReloadRelistsLocked(s)", func(ORDERS, "void LoadOrders()"))
        self.assertIn("LoadBotRankAtStartup()", func(SCRIPTS, "void LoadGuildRanks()"))

    def test_sweep_tries_once_more_then_keeps_the_stores_closed(self):
        sweep = func(ROWS, "bool SweepGone()")
        self.assertNotIn("ReadRetry", sweep)
        self.assertRegex(sweep, r"complete = Sweep\(auditTableWarning\) \|\| Sweep\(auditTableWarning\);\s*"
                                r"bool const wasPending = g_sweepPending.exchange\(!complete\);")
        self.assertRegex(sweep, r'if \(!wasPending\)\s*TC_LOG_WARN\("tortoisebots",\s*'
                                r'"TortoiseBots contract kills are paused until saved character cleanup finishes\."')
        self.assertIn("configuration load", sweep)

    def test_unanswered_sweep_keeps_the_stores_closed_without_late_retry(self):
        for source, signature in ((ORDERS, "bool LoadOrdersLocked("), (ORDERS, "bool ReloadRelistsLocked("),
                                  (DISENCHANT, "bool LoadLocked(")):
            self.assertRegex(func(source, signature), r"if \(charrows::SweepPending\(\)\)\s*return false;")
        orders = func(ORDERS, "void LoadOrders()")
        self.assertIn("s.orderRead.Defer()", orders)
        self.assertIn("s.relistRead.Defer()", orders)
        self.assertIn("s.read.Defer()", func(DISENCHANT, "void LoadDisenchantQueue()"))
        tick = func(SCRIPTS, "void OnBeforeMapsUpdate(")
        self.assertNotIn("SweepGone", tick)
        for store in ("RetryOrderStoreReads()", "RetryDisenchantQueueRead()"):
            self.assertIn(store, tick)
        self.assertRegex(func(ORDERS, "void RetryOrderStoreReads()"),
                         r"if \(charrows::SweepPending\(\)\)\s*return;")
        self.assertRegex(func(DISENCHANT, "void RetryDisenchantQueueRead()"),
                         r"if \(charrows::SweepPending\(\)\)\s*return;")


class DeletionCallers(unittest.TestCase):
    def test_only_creation_requests_a_character_wipe(self):
        callers = {str(p.relative_to(SRC)): len(CALL.findall(p.read_text()))
                   for p in SRC.rglob("*.cpp") if CALL.search(p.read_text())}
        self.assertEqual(callers, {"TbBotMgr.cpp": 1, "TbScripts.cpp": 1})


class TableList(unittest.TestCase):
    def test_the_check_passes(self):
        if not shutil.which("g++"):
            self.skipTest("no g++")
        with tempfile.TemporaryDirectory(prefix="char-rows-") as tmp:
            exe = build(tmp, ROOT / "forever/tools/char_rows_check.cpp", ROOT / "forever/tools/char_rows_fakes", SRC, ROOT)
            out = subprocess.run([str(exe)], capture_output=True, text=True)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn("RESULT: PASS", out.stdout)

    @unittest.skipUnless(shutil.which("g++"), "no g++")
    def test_player_creation_queues_cleanup_and_logins_skip_saved_kills_while_pending(self):
        create = func(SCRIPTS, "void OnCreate(Player* player) override").replace(") override", ")", 1)
        tables = ROWS[ROWS.index("std::vector<Table> g_playerCreationTables;"):ROWS.index("std::string CharacterRows(")]
        cleanup = ROWS[ROWS.index("CharacterDatabaseTransaction PlayerCreationCleanup("):ROWS.index("bool SweepPending()")]
        setup = f"namespace TortoiseBots::charrows {{\n{tables}\n{cleanup}\n}}\n"
        tiers = (SRC / "host/hire/TbHireTiers.cpp").read_text()
        kill_store = "\n".join(func(tiers, entry) for entry in ("bool LoadKills(", "void DropKills(",
                                                               "bool AddKill(", "std::vector<uint32> RecordedKills("))
        with tempfile.TemporaryDirectory(prefix="player-char-rows-") as tmp:
            source = pathlib.Path(tmp) / "creation.cpp"
            source.write_text(PLAYER_CREATION_FAKES + setup + create + "\n#undef CharacterDatabase\n" +
                              kill_store + PLAYER_CREATION_CASES)
            exe = build(tmp, source, ROOT / "forever/tools/char_rows_fakes", SRC, ROOT)
            subprocess.run([str(exe)], check=True, cwd=tmp)


PLAYER_CREATION_FAKES = r"""
#include "host/TbCharRows.h"
#include <cassert>

namespace charrows = TortoiseBots::charrows;
bool pending = false;
bool charrows::SweepPending() { return pending; }
void charrows::WarnUnsupportedSavedKey() { assert(false); }

std::mutex g_killMutex;
std::map<uint32, std::set<uint32>> g_kills;
bool KillTableReady() { return true; }
namespace GameTime { uint32 GetGameTime() { return 1; } }

struct Session
{
    bool bot = false;
    bool IsBot() const { return bot; }
};
struct Guid { uint64 GetCounter() const { return 1; } };
struct Player
{
    Session session;
    Session* GetSession() { return &session; }
    Guid GetGUID() const { return {}; }
};
struct QueuedDatabase
{
    std::vector<CharacterDatabaseTransaction> queued;
    auto BeginTransaction() { return CharacterDatabase.BeginTransaction(); }
    void CommitTransaction(CharacterDatabaseTransaction const& trans) { queued.push_back(trans); }
} queue;
#define CharacterDatabase queue
"""

PLAYER_CREATION_CASES = r"""
int main()
{
    for (char const* table : {"tortoise_bots_gear_mode", "tortoise_bots_hire_unlock_kills"})
    {
        CharacterDatabase.tables[table].insert("guid");
        for (uint64 guid : {1, 2, 3})
            CharacterDatabase.rows.push_back({table, {{"guid", guid}, {"boss_entry", 101}}});
    }
    charrows::ReadPlayerCreationTables();
    TbCharStore::ForgetColumnCounts();

    Player player;
    OnCreate(&player);
    assert(queue.queued.empty());
    LoadKills(1);
    assert(CharacterDatabase.killReads == 1 && RecordedKills(1) == std::vector<uint32>{101});
    DropKills(1);

    pending = true;
    player.session.bot = true;
    OnCreate(&player);
    assert(queue.queued.empty());

    player.session.bot = false;
    CharacterDatabase.answer = false;
    OnCreate(&player);
    CharacterDatabase.answer = true;
    auto const& rows = CharacterDatabase.rows;
    assert(rows.size() == 6 && queue.queued.size() == 1);
    auto const& statements = queue.queued.front()->statements;
    assert(statements.size() == 2);
    assert(statements.front().find("tortoise_bots_gear_mode") != std::string::npos);
    CharacterDatabase.Apply(statements.front());
    for (int login = 0; login < 2; ++login)
    {
        LoadKills(1);
        assert(CharacterDatabase.killReads == 1 && RecordedKills(1).empty());
        assert(!AddKill(1, 202));
        assert(CharacterDatabase.singles == 0 && rows.size() == 5 && RecordedKills(1).empty());
        DropKills(1);
    }
    LoadKills(2);
    assert(CharacterDatabase.killReads == 1 && RecordedKills(2).empty());
    CharacterDatabase.Apply(statements.back());
    assert(rows.size() == 4);
    for (auto const& row : rows)
        assert(row.columns.at("guid") != 1);

    pending = false;
    CharacterDatabase.answer = false;
    assert(!AddKill(2, 101) && RecordedKills(2).empty());
    CharacterDatabase.answer = true;
    assert(RecordedKills(2) == std::vector<uint32>{101});
    assert(CharacterDatabase.killReads == 2 && RecordedKills(2) == std::vector<uint32>{101});
    assert(!AddKill(2, 101));
    assert(CharacterDatabase.singles == 0);
    assert(AddKill(1, 202));
    assert(CharacterDatabase.singles == 1 && rows.size() == 5);
    DropKills(1);
    LoadKills(1);
    assert(CharacterDatabase.killReads == 4 && RecordedKills(1) == std::vector<uint32>{202});
    assert(!AddKill(1, 202) && CharacterDatabase.singles == 1);
    LoadKills(2);
    assert(CharacterDatabase.killReads == 4 && RecordedKills(2) == std::vector<uint32>{101});
}
"""


DRIVER = """
#include "slice/SliceDbStorePure.h"
#include <cstdlib>
#include <iostream>
int main()
{
    std::string line;
    while (std::getline(std::cin, line))
    {
        std::size_t const tab = line.find('\\t');
        std::string const hit = ai::slice::aistore::ForeignSpecStrategy(std::atoi(line.c_str()), { { "co", line.substr(tab + 1) } });
        std::cout << (hit.empty() ? "kept" : "refused") << '\\n';
    }
}
"""


class LoadGuard(unittest.TestCase):
    def test_load_all_asks_before_it_replaces_an_engine(self):
        load = func(STORE, "void LoadAll(")
        self.assertLess(load.index("ForeignSpecStrategy(ai->GetBot()->GetClass(), rows)"), load.index("ClearStrategies("))
        self.assertIn("foreign.empty() ? BuildLoadPlan(rows) : LoadPlan()", load)

    def test_every_strategy_of_a_class_loads_and_another_classes_specialization_does_not(self):
        if not shutil.which("g++"):
            self.skipTest("no g++")
        def names(folder):
            found = set()
            for path in (ROOT / "ai/playerbot/strategy" / folder).rglob("*.[ch]*"):
                found.update(re.findall(r'"([a-z]+(?: [a-z]+)* (?:pve|pvp|raid))"', path.read_text(errors="replace")))
            return sorted(found)
        cases = []
        for folder, class_id in CLASSES.items():
            own = names(folder)
            self.assertTrue(own, folder)
            cases += [(class_id, name, "kept") for name in own]
            cases += [(class_id, name, "kept") for name in names("generic")]
        for class_id in (1, 7):
            for name in ("destruction pve", "+aoe destruction pve", "~curse destruction raid", "arcane pvp"):
                cases.append((class_id, "tank assist," + name, "refused"))
        cases += [(9, "destruction pve", "kept"), (1, "dps assist,fire resistance,pull back", "kept"), (6, "destruction pve", "kept")]
        with tempfile.TemporaryDirectory(prefix="spec-guard-") as tmp:
            source = pathlib.Path(tmp) / "driver.cpp"
            source.write_text(DRIVER)
            exe = build(tmp, source, SRC, ROOT)
            out = subprocess.run([str(exe)], input="".join(f"{c}\t{n}\n" for c, n, _ in cases), capture_output=True, text=True)
        wrong = [(c, n, want) for (c, n, want), got in zip(cases, out.stdout.split()) if got != want]
        self.assertEqual(len(out.stdout.split()), len(cases))
        self.assertEqual(wrong, [])


if __name__ == "__main__":
    unittest.main()
