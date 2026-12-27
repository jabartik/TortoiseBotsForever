"""Check the bot login gate and its count query against the pinned character schema."""

import os
from pathlib import Path
import re
import sqlite3
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "forever/src"
PIN = (ROOT / "forever/PINNED_CORE").read_text().strip()
CORE = Path(os.environ.get("FOREVER_CORE", Path.home() / "ForeverCore"))


def core_source(path):
    if not CORE.is_dir():
        raise unittest.SkipTest("no core checkout")
    if subprocess.run(["git", "-C", str(CORE), "cat-file", "-e", PIN], capture_output=True).returncode:
        raise unittest.SkipTest("core checkout does not have forever/PINNED_CORE")
    return subprocess.check_output(["git", "-C", str(CORE), "show", f"{PIN}:{path}"], text=True)


def between(source, start, end):
    return source[source.index(start):source.index(end, source.index(start))]


class BotLoginCompleteness(unittest.TestCase):
    def test_policy(self):
        policy = (SRC / "host/TbBotLoginPolicy.h").read_text()
        self.assertIn("return count && (*count == 0 || hasRows);", policy)
        self.assertEqual(re.search(r"delays\[\] = \{ ([\d, ]+) \}", policy)[1], "30, 60, 120, 300")
        self.assertIn("if (failures < std::size(delays))", policy)
        self.assertIn("failures == 3", policy)
        for case in ("Complete(0, false)", "Complete(3, true)", "!Complete(3, false)", "!Complete(std::nullopt, false)"):
            self.assertIn(f"static_assert({case})", policy)

    def test_counts_match_login_sql_and_use_indexes(self):
        source = (SRC / "TbBotSession.cpp").read_text()
        mapping = between(source, "constexpr LoginCount LoginCounts[]", "std::string LoginCountSql(")
        checks = re.findall(r'\{ PLAYER_LOGIN_QUERY_(\w+),\s*"([^"]+)"((?:,\s*"[^"]*")*)\s*\}', mapping)
        self.assertEqual(len(checks), 23)
        holder = core_source("src/server/game/Handlers/CharacterHandler.cpp")
        statements = core_source("src/server/database/Database/Implementation/CharacterDatabase.cpp")
        schema = core_source("sql/base/characters_database.sql")
        sql_builder = between(source, "std::string LoginCountSql(", "char const* MissingLoginTable(")
        self.assertIn('sql += "(SELECT COUNT(*) FROM ";', sql_builder)
        self.assertIn('sql += check.table;', sql_builder)
        self.assertIn('sql += check.join;', sql_builder)
        self.assertIn('sql += check.key;', sql_builder)
        self.assertIn('sql += check.extraFilter;', sql_builder)
        tables = set()

        with sqlite3.connect(":memory:") as db:
            now = 100
            db.create_function("UNIX_TIMESTAMP", 0, lambda: now)

            def add_table(name):
                if name in tables:
                    return
                ddl = re.search(rf"CREATE TABLE `{name}` \((.*?)\) ENGINE=", schema, re.S)[1]
                columns = re.findall(r"^  `(\w+)`", ddl, re.M)
                db.execute(f"CREATE TABLE {name} ({', '.join(columns)})")
                indexes = re.findall(r"^  (?:(PRIMARY KEY)|(?:UNIQUE )?KEY `([^\x60]+)`) \(([^)]+)\)", ddl, re.M)
                for primary, index, keys in indexes:
                    db.execute(f"CREATE INDEX {name}_{index or 'primary'} ON {name} ({keys})")
                tables.add(name)

            queries = []
            for slot, table, options in checks:
                with self.subTest(table=table):
                    overrides = re.findall(r'"([^"]*)"', options)
                    key, extra, join = overrides + ["guid", "", ""][len(overrides):]
                    add_table(table)
                    if join:
                        self.assertEqual(table, "character_inventory")
                        add_table("item_instance")
                    statement = re.search(
                        rf"GetPreparedStatement\((\w+)\);\s+stmt->setUInt64\(0, lowGuid\);\s+"
                        rf"res &= SetPreparedQuery\(PLAYER_LOGIN_QUERY_{slot}, stmt\);", holder
                    )[1]
                    login_sql = next(line for line in statements.splitlines() if f"PrepareStatement({statement}," in line)
                    where = re.search(r" WHERE (.*?)(?: ORDER BY|\x22)", login_sql)[1]
                    self.assertEqual(where.replace("ci.", "").lower(), (f"{key} = ?" + extra).lower())
                    if join:
                        inner_joins = re.findall(r"(?<!LEFT )JOIN (.*?)(?= LEFT JOIN| WHERE)", login_sql)
                        self.assertEqual(inner_joins, ["item_instance ii ON ci.item = ii.guid"])
                        self.assertEqual(join, " JOIN item_instance ii ON character_inventory.item = ii.guid")
                    else:
                        self.assertIn(f" FROM {table} WHERE ", login_sql)
                    count = f"SELECT COUNT(*) FROM {table}{join} WHERE {table}.{key} = 7{extra}"
                    plan = db.execute(f"EXPLAIN QUERY PLAN {count}").fetchall()
                    self.assertTrue(all("SEARCH" in step[3] for step in plan), plan)
                    queries.append(f"({count})")

            sql = "SELECT " + ", ".join(queries)
            db.executescript("""
                INSERT INTO character_inventory (guid, item) VALUES (7, 1), (7, 2), (8, 3);
                INSERT INTO item_instance (guid) VALUES (1), (3);
                INSERT INTO character_queststatus (guid, status) VALUES (7, 0), (7, 1), (8, 1);
                INSERT INTO character_queststatus_rewarded (guid, active) VALUES (7, 0), (7, 1), (8, 1);
                INSERT INTO character_spell_cooldown (guid, time) VALUES (7, 99), (7, 100), (7, 101), (8, 102);
                INSERT INTO character_spell_charges (guid, rechargeEnd) VALUES (7, 99), (7, 100), (7, 101), (8, 102);
            """)
            active = {name for _, name, _ in checks if name in {
                "character_inventory", "character_queststatus", "character_queststatus_rewarded",
                "character_spell_cooldown", "character_spell_charges",
            }}
            self.assertEqual(db.execute(sql).fetchone(), tuple(int(name in active) for _, name, _ in checks))
            now = 101
            active -= {"character_spell_cooldown", "character_spell_charges"}
            self.assertEqual(db.execute(sql).fetchone(), tuple(int(name in active) for _, name, _ in checks))

    def test_refused_login_cannot_reach_save(self):
        source = (SRC / "TbBotSession.cpp").read_text()
        start = between(source, "bool BotSession::StartLogin()", "void BotSession::BeginLoginPass(")
        self.assertLess(start.index("DelayQueryHolder(holder)"), start.index("TbCharStore::QueryAsync("))
        self.assertRegex(start, r"(?s)MissingLoginTable[^\n]+\n\s*\{.*?return;\s*\}\s*_loadedLogin = holder;")
        self.assertEqual(source.count("_loadedLogin = holder;"), 1)
        self.assertEqual(source.count("HandlePlayerLogin(*loaded);"), 1)
        finish = between(source, "void BotSession::FinishLogin()", "void BotSession::SetGuildOfferSink(")
        self.assertLess(finish.index("if (!_loadedLogin || _logoutRequested)"), finish.index("HandlePlayerLogin(*loaded);"))
        self.assertLess(finish.index("real->PlayerLoading()"), finish.index("HandlePlayerLogin(*loaded);"))
        self.assertLess(finish.index("ObjectAccessor::FindConnectedPlayer("), finish.index("HandlePlayerLogin(*loaded);"))
        tick = source[source.index("bool BotSession::Tick("):]
        self.assertRegex(tick, r"if \(GetPlayer\(\)\)\s+LogoutPlayer\(true\);")
        self.assertLess(tick.index("if (_logoutRequested && !GetPlayer())"), tick.index("StartLogin()"))
        self.assertLess(tick.index("now >= _retryAt"), tick.index("StartLogin()"))
        self.assertIn("if (!counts)", between(source, "char const* MissingLoginTable(", "BotSession::EngineTickScope::"))
        manager = (SRC / "TbBotMgr.cpp").read_text()
        notice = between(manager, "if (bot.session->LoginFailureNoticePending())", "Player* me =")
        self.assertLess(notice.index("SendSysMessage("), notice.index("ClearLoginFailureNotice()"))
        core = core_source("src/server/game/Server/WorldSession.cpp")
        self.assertRegex(core, r"WorldSession::~WorldSession\(\)\s*\{[^}]+if \(_player\)\s+LogoutPlayer \(true\);")
        handler = core_source("src/server/game/Handlers/CharacterHandler.cpp")
        client = between(handler, "void WorldSession::HandleContinuePlayerLogin()", "void WorldSession::AbortLogin(")
        self.assertIn("HandlePlayerLogin(static_cast<LoginQueryHolder const&>(holder));", client)


if __name__ == "__main__":
    unittest.main()
