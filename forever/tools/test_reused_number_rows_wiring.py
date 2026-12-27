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
CALL = re.compile(r"charrows::(?:Purge|Statements|Delete)\(")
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
        self.assertIn("charrows::Statements(newGuid, oldRows, charrows::Change::Created)", create)
        self.assertLess(create.index("charrows::Statements(newGuid, oldRows, charrows::Change::Created)"),
                        create.index("player->Create(newGuid"))
        loop = create.index("for (std::string const& statement : oldRows)")
        append = create.index("characterTransaction->Append(statement.c_str())")
        self.assertLess(create.index("CharacterDatabase.BeginTransaction()"), loop)
        self.assertLess(loop, append)
        self.assertLess(append, create.index("CharacterDatabase.AsyncCommitTransaction(characterTransaction)"))


    def test_a_players_new_character_starts_without_old_rows(self):
        hook = func(SCRIPTS, "void OnCreate(Player* player) override\n    {\n        if (player && player->GetSession()")
        self.assertIn("charrows::Change::Created", hook)
        self.assertLess(hook.index("!player->GetSession()->IsBot()"), hook.index("charrows::Statements("))
        self.assertLess(hook.index("charrows::AuditCreation("), hook.index("charrows::Delete("))

    def test_creation_forgets_relist_and_disenchant_rows_after_delete_confirmation(self):
        hook = func(SCRIPTS, "void OnCreate(Player* player) override\n    {\n        if (player && player->GetSession()")
        deleted = hook.index("charrows::Delete(")
        confirmed = hook.index("if (!charrows::CreatedGuildRowsCleared(", deleted)
        for forget in ("ForgetCreatedCharacterRelists", "ForgetCreatedCharacterDisenchant"):
            self.assertLess(confirmed, hook.index(forget))
        self.assertIn("return;", hook[confirmed:hook.index("ForgetCreatedCharacterRelists")])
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
        self.assertIn("if (!table.sweep)", func(ROWS, "bool Sweep()"))


class Deletion(unittest.TestCase):
    def test_a_hire_refused_half_way_leaves_no_rows(self):
        unclaimed = func(PROVISION, "void DeleteUnclaimed(")
        self.assertLess(unclaimed.index("Player::DeleteFromDB("), unclaimed.index("charrows::Purge("))

    def test_the_ledger_row_goes_only_after_the_module_rows(self):
        for body in (func(LIFECYCLE, "bool HireLifecycle::RecoverStaleHires("), func(LIFECYCLE, "bool HireLifecycle::ProcessDeletion(")):
            drop = [m.start() for m in re.finditer(r'HireWrite\("DELETE FROM `tb_hire`', body)]
            purge = [m.start() for m in re.finditer(r"charrows::Purge\(guidLow\)", body)]
            self.assertEqual(len(drop), len(purge))
            for p, d in zip(purge, drop):
                self.assertLess(p, d)

    def test_pool_reset_and_prune(self):
        one = RESET[RESET.index("charrows::Statements(target.guid, moduleRows)"):]
        self.assertLess(one.index("Player::DeleteFromDB("), one.index("charrows::Delete(target.guid, moduleRows)"))
        prune = CREATE[CREATE.index("AccountMgr::DeleteAccount(accountId)"):]
        self.assertIn("charrows::Purge(character.guid)", prune[:1200])

    def test_a_character_screen_deletion_keeps_the_rows_of_a_restorable_character(self):
        hook = func(SCRIPTS, "void OnDelete(ObjectGuid guid, uint32 /*accountId*/) override\n    {\n        if (guid.IsEmpty()")
        self.assertLess(hook.index("CONFIG_CHARDELETE_METHOD) == CHAR_DELETE_REMOVE"),
                        hook.index("charrows::Purge(guid.GetCounter())"))
        rows = (SRC / "host/TbCharRows.h").read_text()
        self.assertIn("Statements(guid, statements, Change::Deleted)", func(rows, "inline bool Purge("))


class Startup(unittest.TestCase):
    def test_sweep_checks_tables_and_audit_before_the_transaction(self):
        sweep = func(ROWS, "bool Sweep()")
        characters = sweep.index('HasColumns("characters", { "guid" })')
        table_loop = sweep.index("for (Table const& table : kTables)")
        probe = sweep.index("HasColumns(table.table, { table.column }, &answered)", table_loop)
        fail = sweep.index("if (!answered)", probe)
        skip = sweep.index("if (!present)", fail)
        read = sweep.index("TbCharStore::Query(check)", skip)
        audit = sweep.index("ReadHeldRows(", read)
        delete = sweep.index('statements.push_back("DELETE r" + rows)', audit)
        self.assertLess(characters, table_loop)
        self.assertIn("return false;", sweep[fail:skip])
        self.assertIn("continue;", sweep[skip:read])
        self.assertRegex(sweep[read:audit], r"if \(!result\)\s*return false;")
        self.assertIn("return false;", sweep[audit:delete])
        self.assertIn("HeldAudit audit(50)", sweep)
        self.assertLess(delete, sweep.index("audit.Write()"))
        self.assertLess(sweep.index("audit.Write()"), sweep.index("TbCharStore::Transaction(statements)"))
        self.assertEqual(sweep.count("TbCharStore::Transaction("), 1)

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
                db.execute(f"INSERT INTO `{table}` VALUES (0, 3), (1, 5), (2, 7), (3, 9)")
                joined_rows = sql.format(table, column)
                self.assertEqual(db.execute(f"SELECT r.`{column}`{joined_rows}").fetchall(), [(3,)])
                # SQLite uses a subquery for the target rows of a joined delete.
                db.execute(f"DELETE FROM `{table}` WHERE rowid IN (SELECT r.rowid{joined_rows})")
                self.assertEqual(db.execute(f"SELECT * FROM `{table}` ORDER BY `{column}`").fetchall(),
                                 [(0, 3), (1, 5), (2, 7)], table)

    def test_sweep_runs_in_the_first_config_load_before_the_loads(self):
        config = func(SCRIPTS, "void OnConfigLoad(bool reload) override")
        self.assertEqual(config.count("charrows::SweepGone()"), 1)
        self.assertRegex(config, r"if \(!reload\)\s*charrows::SweepGone\(\);")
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
        self.assertIn("Sweep() || Sweep()", sweep)
        self.assertIn("sweepPending.store(!complete)", sweep)
        self.assertEqual(sweep.count("TC_LOG_WARN"), 1)
        self.assertIn("next server start", sweep)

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
    def test_only_creations_and_deletions_delete_rows(self):
        # A player bot's saved orders live through every login and restart: no other code may delete them this way.
        callers = {str(p.relative_to(SRC)): len(CALL.findall(p.read_text()))
                   for p in SRC.rglob("*.cpp") if CALL.search(p.read_text())}
        self.assertEqual(callers, {
            "TbBotMgr.cpp": 1,                      # CreateCharacter
            "TbScripts.cpp": 3,                     # OnCreate (a player's), OnDelete
            "host/hire/TbHireProvision.cpp": 1,     # DeleteUnclaimed
            "host/hire/TbHireLifecycle.cpp": 3,     # the three places that see the character gone
            "host/pool/TbPoolReset.cpp": 2,         # DeleteOne: asked before, deleted after
            "host/pool/TbPoolCreate.cpp": 1,        # prune
        })


class TableList(unittest.TestCase):
    def test_the_check_passes(self):
        if not shutil.which("g++"):
            self.skipTest("no g++")
        with tempfile.TemporaryDirectory(prefix="char-rows-") as tmp:
            exe = build(tmp, ROOT / "forever/tools/char_rows_check.cpp", ROOT / "forever/tools/char_rows_fakes", SRC, ROOT)
            out = subprocess.run([str(exe)], capture_output=True, text=True)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn("RESULT: PASS", out.stdout)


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
