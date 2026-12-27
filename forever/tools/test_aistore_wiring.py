#!/usr/bin/env python3
"""Wiring pins for piece c-store (TBF #133): the persisted "manual saved string" AI value.

What it proves (each is a bug the build alone does not catch):
  * the value is registered through the generator (slice_gen_context.py STORE_KEYS), the generated
    SliceAiObjectContext.cpp is up to date (--check), and its creator line is the full build's own
    (slice_registry_check.py has no complaint);
  * the real PlayerbotDbStore::Load/Save live in forever/src/slice/SliceDbStore.cpp (VALUES only),
    the SliceLinkStubs no-ops are gone, and Reset/InvalidateStrategySnapshots stay undefined (#135's);
  * the store makes no direct database call (tools/test_forever_no_direct_queries.py gate): every
    statement runs after the schema probe, through forever/src/host/TbCharStore.h;
  * the characters migration ships the table TB's schema demands, idempotently, and the module's own
    CREATE names the same columns (the two cannot drift);
  * teardown saves by stored guidLow after reading the default settings in that session;
  * the strategy auto-save gate stays off (co/nc/de edits never reach Save; #135 flips it).

Run:  python3 -m unittest forever/tools/test_aistore_wiring.py
"""
import pathlib
import re
import sqlite3
import subprocess
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
GEN = ROOT / "forever/tools/slice_gen_context.py"
CTX = ROOT / "forever/src/slice/SliceAiObjectContext.cpp"
STUBS = ROOT / "forever/src/slice/SliceLinkStubs.cpp"
STORE_CPP = ROOT / "forever/src/slice/SliceDbStore.cpp"
STORE_H = ROOT / "forever/src/slice/SliceDbStorePure.h"
ENGINE = ROOT / "forever/src/host/TbEngineBrain.cpp"
SQL = ROOT / "forever/sql/characters/2026_11_22_00_tb_aistore.sql"
README = ROOT / "forever/sql/README.md"
FULL_VALUE_CTX = ROOT / "ai/playerbot/strategy/values/ValueContext.h"

CREATE_COLUMNS = ["id", "guid", "preset", "key", "value"]


def code_only(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def create_of(text):
    m = re.search(r"CREATE TABLE IF NOT EXISTS\s+`ai_playerbot_db_store`\s*\((.*?)\)\s*ENGINE", text, re.S)
    assert m, "no CREATE TABLE IF NOT EXISTS `ai_playerbot_db_store`"
    return m.group(1)


def columns_of(create_body):
    return re.findall(r"`(\w+)` (?:bigint|varchar|text|tinyint|int)", create_body)


class Registration(unittest.TestCase):
    def test_value_registered_through_the_generator(self):
        gen = GEN.read_text()
        self.assertIn('"manual saved string"', gen)
        self.assertIn("STORE_KEYS", gen)

    def test_generated_context_is_up_to_date(self):
        proc = subprocess.run([sys.executable, str(GEN), "--check"], capture_output=True, text=True, timeout=120)
        self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)

    def test_registry_check_is_clean(self):
        proc = subprocess.run(
            [sys.executable, str(ROOT / "forever/tools/slice_registry_check.py")],
            capture_output=True, text=True, timeout=120)
        self.assertEqual(proc.returncode, 0, proc.stdout[-2000:] + proc.stderr)

    def test_creator_is_the_full_builds_own(self):
        full = FULL_VALUE_CTX.read_text()
        self.assertIn('creators["manual saved string"]', full)
        generated = CTX.read_text()
        self.assertIn('creators["manual saved string"] = [](PlayerbotAI* ai) { return new StringManualSetSavedValue(ai); };', generated)
        # The count itself is incidental (it moves whenever a slice key is added); the two
        # places it is written must agree, and slice_registry_check proves each creator is the
        # full build's own.
        counts = re.findall(r"ValueContext \((\d+) of its keys\)", generated)
        self.assertEqual(len(counts), 1, "the generated value-context comment is missing")
        k_values = re.search(r"kValues = (\d+)", generated)
        self.assertIsNotNone(k_values, "the generated value count is missing")
        self.assertEqual(counts[0], k_values.group(1), "the value-context comment and kValues disagree")


class StoreWiring(unittest.TestCase):
    def test_ai_reset_keeps_named_preset_values(self):
        custom = ROOT / "forever/src/slice/SliceCustomStrategyPure.h"
        for path, builder in ((custom, "DeleteDefaultValuesSql"), (STORE_H, "BuildDeleteDefaultValuesSql")):
            with self.subTest(builder=builder), sqlite3.connect(":memory:") as db:
                expression = path.read_text().split(f"{builder}(", 1)[1].split("return ", 1)[1].split(";", 1)[0]
                tokens = re.findall(r'"[^"]*"|std::to_string\(guid\)', expression)
                sql = "".join("7" if part == "std::to_string(guid)" else part[1:-1] for part in tokens)
                db.execute("CREATE TABLE ai_playerbot_db_store (guid INTEGER, preset TEXT, key TEXT, value TEXT)")
                kept = [(7, "", "co", "+heal"), (8, "", "value", "wait for attack time>8")]
                for preset in ("dungeons", "solo"):
                    kept.extend([(7, preset, "value", "position>1,2,3"), (7, preset, "value", "wait for attack time>5")])
                defaults = [(7, "", "value", "position>4,5,6"), (7, "", "value", "wait for attack time>3")]
                db.executemany("INSERT INTO ai_playerbot_db_store VALUES (?, ?, ?, ?)", kept + defaults)
                db.execute(sql)
                self.assertCountEqual(db.execute("SELECT * FROM ai_playerbot_db_store").fetchall(), kept)

    def test_load_query_returns_a_marker_even_without_saved_rows(self):
        pure = STORE_H.read_text()
        expression = pure.split("inline std::string SelectValuesSql(", 1)[1].split("return ", 1)[1].split(";", 1)[0]
        literals = re.findall(r'"[^"]*"|std::to_string\(guid\)|\bpreset\b', expression)
        sql = "".join({"std::to_string(guid)": "7", "preset": ""}.get(part, part[1:-1]) for part in literals)
        with sqlite3.connect(":memory:") as db:
            db.execute("CREATE TABLE ai_playerbot_db_store (guid INTEGER, preset TEXT, key TEXT, value TEXT)")
            self.assertEqual(db.execute(sql).fetchall(), [("", "")])
            db.executemany("INSERT INTO ai_playerbot_db_store VALUES (?, ?, ?, ?)", [
                (7, "", "co", "+first"), (7, "other", "co", "+other"),
                (8, "", "co", "+unrelated"), (7, "", "co", "+last"),
            ])
            self.assertEqual(db.execute(sql).fetchall(), [("", ""), ("co", "+first"), ("co", "+last")])
            db.execute("DROP TABLE ai_playerbot_db_store")
            with self.assertRaises(sqlite3.OperationalError):
                db.execute(sql)

    def test_logout_save_requires_a_read_of_that_characters_default_settings(self):
        engine = code_only(ENGINE.read_text())
        dispose = engine.split("void Dispose(Brain* brain)", 1)[1].split("delete brain;", 1)[0]
        self.assertRegex(dispose, r"if \(brain->ai->GetDefaultValuesReadGuid\(\) == brain->guidLow\)\s*"
                         r"ai::slice::aistore::SaveValues")
        load = code_only(STORE_CPP.read_text()).split("void LoadAll(", 1)[1].split("void SaveAll(", 1)[0]
        self.assertRegex(load, r"if \(positionsRead && preset.empty\(\)\)\s*ai->SetDefaultValuesReadGuid\(guid\);")
        rebuild = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text().split("void PlayerbotAI::ResetStrategies(", 1)[1]
        self.assertRegex(rebuild, r"if \(autoLoad && HasPlayerRelation\(\).*sPlayerbotDbStore.Load\(this\)")

    def test_position_load_keeps_valid_entries_and_empty_rows(self):
        positions = code_only((ROOT / "ai/playerbot/strategy/values/PositionValue.cpp").read_text())
        load = positions.split("bool PositionValue::Load(", 1)[1].split("PositionEntry SinglePositionValue", 1)[0]
        self.assertEqual(load.count("continue;"), 2)
        self.assertRegex(load, r"if \(loaded.empty\(\) && !text.empty\(\)\)\s*return false;\s*value.swap")
        action = code_only((ROOT / "ai/playerbot/strategy/actions/PositionAction.cpp").read_text())
        self.assertLess(action.index('name.find_first_of("=^,>")'), action.index("posMap[name]"))

    def test_automatic_default_save_requires_read_and_explicit_save_sets_mark(self):
        store = code_only(STORE_CPP.read_text())
        auto = store.split("void PlayerbotDbStore::Save(", 1)[1].split("void PlayerbotDbStore::", 1)[0]
        self.assertRegex(auto, r"if \(!key \|\| \(preset.empty\(\) && "
                               r"ai->GetDefaultValuesReadGuid\(\) != \*key\)\)\s*return;")
        save_all = store.split("void SaveAll(", 1)[1].split("void ResetAll(", 1)[0]
        self.assertEqual(save_all.count("ai->SetDefaultValuesReadGuid(guid);"), 2)
        for path in ("ai/playerbot/strategy/actions/ResetAiAction.cpp", "forever/src/host/TbAddonAi.cpp"):
            self.assertEqual(code_only((ROOT / path).read_text()).count("sPlayerbotDbStore.SaveExplicit("), 2)

    def test_empty_strategies_recover_after_all_rows_are_replayed(self):
        store = code_only(STORE_CPP.read_text())
        replay = store.split("for (LoadOp const& op : plan.ops)", 1)[1].split("std::list<std::string> values;", 1)[0]
        handler = replay.split("}, [&](char const*)", 1)[1].split("});", 1)[0]
        self.assertNotIn("ClearStrategies", handler)
        self.assertNotIn("ChangeStrategy", handler)
        after = replay.split("});", 1)[1]
        self.assertIn("ai->GetStrategies(state).empty()", after)
        self.assertIn("plan.clearCombat", after)
        self.assertIn("plan.clearNonCombat", after)

    def test_load_save_reset_invalidate_defined_in_slice_store(self):
        store = code_only(STORE_CPP.read_text())
        self.assertIn("void PlayerbotDbStore::Load(PlayerbotAI* ai, std::string preset)", store)
        self.assertIn("void PlayerbotDbStore::Save(PlayerbotAI* ai, std::string preset)", store)
        self.assertIn("void PlayerbotDbStore::Reset(PlayerbotAI* ai, std::string preset)", store)
        self.assertIn("void PlayerbotDbStore::InvalidateStrategySnapshots(PlayerbotAI* ai)", store)
        stubs = code_only(STUBS.read_text())
        self.assertNotIn("PlayerbotDbStore::Load", stubs)
        self.assertNotIn("PlayerbotDbStore::Save", stubs)
        self.assertNotIn("PlayerbotDbStore::Reset", stubs)
        self.assertNotIn("PlayerbotDbStore::InvalidateStrategySnapshots", stubs)

    def test_strategy_lists_saved_and_loaded(self):
        pure = code_only(STORE_H.read_text())
        self.assertIn("BuildSaveAllStatements", pure)
        self.assertIn("BuildInvalidateStrategySnapshotsSql", pure)
        self.assertIn("FormatStrategies", pure)
        store = code_only(STORE_CPP.read_text())
        for key in ('"co"', '"nc"', '"dead"', '"react"'):
            self.assertIn(key, store)
        self.assertIn("ClearStrategies", store)
        self.assertIn("ReleasePullHold", store)

    def test_old_combat_lists_keep_mana_recovery_when_potions_are_on(self):
        store = code_only(STORE_CPP.read_text())
        self.assertIn('ai->ChangeStrategy("+potions", BotState::BOT_STATE_COMBAT);', store)
        restore = store.index('ai->ChangeStrategy("+potions", BotState::BOT_STATE_COMBAT);')
        self.assertLess(store.index('ai->ChangeStrategy(op.value, BotState::BOT_STATE_REACTION)'), restore)
        self.assertRegex(store[:restore], r'if \(plan.clearCombat && !combatPotionsSaved &&\s*'
                         r'!ai->HasStrategy\("potions", '
                         r'BotState::BOT_STATE_COMBAT\)\)\s*$')
        strategy = ROOT / 'ai/playerbot/strategy'
        health = (strategy / 'triggers/HealthTriggers.cpp').read_text()
        actions = (strategy / 'actions/UseItemAction.cpp').read_text()
        self.assertIn('bool const potionsOn = ai->HasStrategy("potions", BotState::BOT_STATE_REACTION);', health)
        self.assertIn('if (!ai->HasStrategy("potions", BotState::BOT_STATE_REACTION)', actions)

    def test_current_snapshots_preserve_an_explicit_combat_potions_removal(self):
        store = code_only(STORE_CPP.read_text())
        self.assertIn('combatPotionsSaved |= key == CombatPotionsKey;', store)
        self.assertRegex(store, r'GroupStrategySnapshot\(state, out\);[\s\S]*'
                         r'combatPotions = std::find\(out.begin\(\), out.end\(\), "potions"\) != out.end\(\);')
        self.assertRegex(store, r'if \(!combatPotions\)\s*'
                         r'stratRows.push_back\(\{ CombatPotionsKey, "off" \}\);')
        self.assertIn('CombatPotionsKey', code_only(STORE_H.read_text()).split('BuildInvalidateStrategySnapshotsSql')[1])

    def test_no_direct_database_call_in_the_store(self):
        # neither the store TU nor the pure header it builds its statements from touches a database pool
        for path in (STORE_CPP, STORE_H):
            text = code_only(path.read_text())
            direct = re.findall(
                r"\b(?:World|Character|Login|Hotfix)Database\s*(?:\.|->)\s*"
                r"(?:Query|PQuery|AsyncQuery|AsyncPQuery|Execute|PExecute|DirectExecute|DirectPExecute|GetPreparedStatement)\b",
                text)
            self.assertEqual(direct, [], path.name)
        store = code_only(STORE_CPP.read_text())
        # every statement runs after the schema probe, through the characters-DB guard
        for func in ("LoadValues", "SaveValues", "LoadAll", "SaveAll", "ResetAll", "InvalidateStrategySnapshots",
                     "QueryValuesOnly", "DeleteDefaultValues", "QueryDistinctPresets"):
            m = re.search(r"(?:void|QueryResult) %s\(.*?\)\n\{(.*?)\n\}\n" % func, store, re.S)
            self.assertIsNotNone(m, func)
            body = m.group(1)
            self.assertIn("SchemaReady()", body, func)
            self.assertLess(body.index("SchemaReady()"), body.index("TbCharStore::"), func)
        self.assertIn("TbCharStore::Transaction(", store)

    def test_teardown_saves_by_stored_guid_and_create_preserves_loaded_movement(self):
        engine = code_only(ENGINE.read_text())
        dispose = engine[engine.index("void Dispose(Brain* brain)"):engine.index("delete brain;", engine.index("void Dispose(Brain* brain)"))]
        self.assertIn("aistore::SaveValues(brain->ai, brain->guidLow, std::string())", dispose)
        self.assertLess(dispose.index("aistore::SaveValues"), dispose.index("RemoveAI"))
        self.assertIn("if (!pai->HasActiveMovementStrategy())", engine)

    def test_strategy_autosave_and_invalidation_wired(self):
        compat = (ROOT / "forever/src/host/TbUnported.h").read_text()
        m = re.search(r"inline bool DbStoreBeginCompat\(.*?\{(.*?)\}", code_only(compat), re.S)
        self.assertIsNotNone(m)
        self.assertIn("return true", m.group(1))
        tbcc = code_only((ROOT / "forever/src/host/TbCc.cpp").read_text())
        self.assertIn("sPlayerbotDbStore.Save(ai)", tbcc)
        orders = code_only((ROOT / "forever/src/host/TbOrders.cpp").read_text())
        self.assertIn("sPlayerbotDbStore.InvalidateStrategySnapshots(ai)", orders)
        self.assertIn("ai::slice::aistore::InvalidateStrategySnapshots", orders)

    def test_reset_actions_compiled_and_registered(self):
        slice_list = (ROOT / "forever/SLICE-W4.txt").read_text()
        self.assertIn("ai/playerbot/strategy/actions/ResetAiAction.cpp", slice_list)
        ctx = CTX.read_text()
        for key in ('"reset ai"', '"reset strats"', '"reset values"', '"reset ai soft"', '"de"', '"react"', '"all"'):
            self.assertIn(key, ctx)


class SqlDelivery(unittest.TestCase):
    def test_migration_shape(self):
        name = SQL.name
        self.assertRegex(name, r"^\d{4}_\d{2}_\d{2}_\d{2}_[a-z0-9_]+\.sql$")
        raw = SQL.read_bytes()
        self.assertTrue(raw.endswith(b";\n"))
        self.assertIn(b"CREATE TABLE IF NOT EXISTS `ai_playerbot_db_store`", raw)
        self.assertIn(b"no ALTER", raw)  # the file's own idempotence note
        self.assertEqual(columns_of(create_of(SQL.read_text())), CREATE_COLUMNS)

    def test_module_create_names_the_same_columns(self):
        self.assertEqual(columns_of(create_of(STORE_CPP.read_text())), CREATE_COLUMNS)

    def test_readme_documents_the_file(self):
        self.assertIn(SQL.name, README.read_text())


if __name__ == "__main__":
    unittest.main()
