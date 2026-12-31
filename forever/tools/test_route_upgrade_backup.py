#!/usr/bin/env python3
"""Check the route backup across the world updater's release boundaries."""

from contextlib import ExitStack, closing
from pathlib import Path
import re
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))

from gen_route_upgrade_backup import CHECK, NOTES, REPORT, SAVE, SNAPSHOT, generate
from test_query_column_names import LITERAL, QUERY
from test_route_update import G, MANIFEST, PRERELEASE_MANIFEST, WORLD, Replay, difference, released_files, rows


class RouteUpgradeBackup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.connections = ExitStack()
        cls.addClassCleanup(cls.connections.close)
        cls.release = list(released_files(MANIFEST))
        cls.pre_files = list(released_files(PRERELEASE_MANIFEST))
        cls.pending = sorted(set(cls.pre_files) - set(cls.release))
        cls.old = cls.replay(cls.release)
        cls.shipped = cls.replay(cls.pre_files)

    @classmethod
    def replay(cls, names=(), source=None):
        replay = Replay(schema_ready=False)
        cls.connections.enter_context(closing(replay.db))
        if source is not None:
            source.db.backup(replay.db)
        for name in names:
            replay.apply_path(WORLD / name)
            replay.db.execute('INSERT INTO updates (name) VALUES (?)', (name,))
        return replay

    def note_rows(self, replay):
        return {tuple(row) for row in replay.db.execute(f'SELECT plan, map, boss_entry FROM {NOTES}')}

    def apply(self, replay, names):
        for name in names:
            replay.apply_path(WORLD / name)
            replay.db.execute('INSERT OR IGNORE INTO updates (name) VALUES (?)', (name,))

    def test_checked_in_backup_matches_generator(self):
        for name, sql in generate().items():
            self.assertLess((WORLD / name).stat().st_size, 4_000_000)
            self.assertTrue((WORLD / name).read_text(encoding='utf-8') == sql, f'regenerate {name}')

    def test_all_shipped_edits_are_saved_before_pending_updates(self):
        case = self.replay(source=self.old)
        case.db.executescript("""
            UPDATE ai_dungeon_step SET x = x + 0.005 WHERE plan = 'blackrock_depths' AND leg = 3 AND seq = 0;
            UPDATE ai_dungeon_step SET radius = 10.005 WHERE plan = 'razorfen_kraul' AND leg = 0 AND seq = 2;
            UPDATE ai_dungeon_step SET comment = 'local step' WHERE plan = 'razorfen_downs' AND leg = 1 AND seq = 63;
            INSERT INTO ai_dungeon_step (plan, leg, seq, kind) VALUES ('razorfen_downs', 2, 60000, 'rest');
            INSERT INTO ai_dungeon_leg_need (plan, leg, item, mode) VALUES ('wailing_caverns', 0, 12345, 0);
            UPDATE ai_dungeon_step SET comment = 'local step' WHERE plan = 'blackfathom_deeps' AND leg = 0 AND seq = 0;
            DELETE FROM ai_dungeon_boss WHERE map = 33 AND entry = 3886;
            UPDATE ai_boss_stand SET comment = 'local stand' WHERE map = 289 AND boss_entry = 11622;
            INSERT INTO ai_dungeon_plan (plan, map) VALUES ('owner_plan', 999);
            INSERT INTO ai_dungeon_step (plan, leg, seq, kind) VALUES ('owner_plan', 0, 0, 'move');
            INSERT INTO ai_dungeon_boss (map, entry, name) VALUES (289, 999999, 'local boss');
        """)
        edited = self.replay(source=case)
        self.apply(case, [SAVE])
        for table in G.COLUMNS:
            saved_columns, saved = rows(case.db, f'ai_route_upgrade_{table}')
            old_columns, original = rows(edited.db, table)
            self.assertEqual(saved_columns, old_columns, table)
            self.assertEqual(saved, original, table)
        self.assertIsNone(case.db.execute('SELECT 1 FROM sqlite_master WHERE name = ?', (NOTES,)).fetchone())
        case.db.execute('DELETE FROM updates WHERE name = ?', (SAVE,))
        self.apply(case, [SAVE, *self.pending, REPORT])
        self.assertEqual(self.note_rows(case), {
            ('blackfathom_deeps', 0, 0), ('blackrock_depths', 0, 0), ('razorfen_downs', 0, 0),
            ('razorfen_kraul', 0, 0), ('wailing_caverns', 0, 0), ('', 33, 3886), ('', 289, 11622),
        })
        for table in ('ai_dungeon_plan', 'ai_dungeon_step'):
            self.assertEqual(case.db.execute(f"SELECT COUNT(*) FROM {table} WHERE plan = 'owner_plan'").fetchone()[0], 1)
            case.db.execute(f"DELETE FROM {table} WHERE plan = 'owner_plan'")
        self.assertEqual(case.db.execute('SELECT name FROM ai_dungeon_boss WHERE map = 289 AND entry = 999999')
                         .fetchone()[0], 'local boss')
        case.db.execute('DELETE FROM ai_dungeon_boss WHERE map = 289 AND entry = 999999')
        self.assertFalse(case.db.execute('SELECT 1 FROM ai_route_skip WHERE skipped = 1').fetchone())
        self.assertEqual(difference(self.shipped.db, case.db), {})

    def test_unedited_release_and_fresh_install_keep_shipped_rows(self):
        for case, names, backup_expected in (
            (self.replay(source=self.old), [SAVE, *self.pending, REPORT], True),
            (self.replay(), sorted([SAVE, *self.pre_files, REPORT]), False),
        ):
            self.apply(case, names)
            self.assertEqual(self.note_rows(case), set())
            for table in G.COLUMNS:
                _, saved = rows(case.db, f'ai_route_upgrade_{table}')
                _, original = rows(self.old.db, table)
                self.assertEqual(saved, original if backup_expected else {}, table)
            self.assertEqual(difference(self.shipped.db, case.db), {})

    def test_published_prerelease_plan_count(self):
        self.assertEqual(self.shipped.db.execute('SELECT COUNT(*) FROM ai_dungeon_plan').fetchone()[0], 41)

    def test_install_guide_restores_shipped_routes(self):
        guide = (WORLD.parents[2] / 'docs/server/install.md').read_text(encoding='utf-8')
        procedure = guide.split('**Going back to the shipped rows.**', 1)[1].split('```bash\n', 1)[1].split('```', 1)[0]
        tables = re.search(r'for table in (.*); do', procedure)[1].split()
        pattern = re.search(r"grep -lE '([^']+)'", procedure)[1]
        world_files = sorted(WORLD.glob('*.sql'))
        route_files = [path for path in world_files if re.search(pattern, path.read_text(encoding='utf-8'))]
        installed = self.replay(path.name for path in world_files)
        for starting, case in (
            ('fresh install', self.replay(source=installed)),
            ('update', self.replay((path.name for path in world_files if path.name not in self.release), source=self.old)),
        ):
            with self.subTest(starting=starting):
                for table in tables:
                    case.db.execute(f'DELETE FROM `{table}`')
                for path in route_files:
                    case.apply_path(path)
                self.assertEqual(difference(installed.db, case.db), {})

    def test_later_plan_and_boss_keys_are_reported_when_the_owner_used_them(self):
        case = self.replay(source=self.old)
        case.db.executescript("""
            INSERT INTO ai_dungeon_plan (plan, map, comment) VALUES ('hall_of_thanes', 3065, 'local plan');
            INSERT INTO ai_boss_tactic (map, boss_entry, kind, spell_id, comment) VALUES
                (109, 5271, 'interrupt', 1, 'local tactic'),
                (429, 11444, 'interrupt', 1, 'local tactic'),
                (109, 999999, 'interrupt', 1, 'owner-only tactic');
        """)
        self.apply(case, [SAVE, *self.pending, REPORT])
        self.assertEqual(self.note_rows(case), {('hall_of_thanes', 0, 0), ('', 109, 5271), ('', 429, 11444)})
        self.assertEqual(case.db.execute('SELECT comment FROM ai_boss_tactic WHERE map = 109 AND boss_entry = 999999')
                         .fetchone()[0], 'owner-only tactic')

    def test_notices_are_printed_before_being_marked_shown(self):
        source = WORLD.parents[1] / 'src/host/run/TbRun.cpp'
        startup = source.read_text(encoding='utf-8').split('void LoadPlans()', 1)[1].split('\n}', 1)[0]
        statements = [''.join(part[1:-1] for part in re.findall(LITERAL, match.group()))
                      for match in QUERY.finditer(startup)]
        reads = [sql for sql in statements if sql.startswith('SELECT `plan`, `map`, `boss_entry`')]
        marks = [sql for sql in statements if sql.startswith(f'UPDATE `{NOTES}` ')]
        self.assertEqual(len(reads), 1)
        self.assertEqual(len(marks), 1)
        warning = startup.index('OutMessage("server.loading", LOG_LEVEL_WARN')
        self.assertRegex(startup[:startup.index(reads[0].split(' FROM ')[0])],
                         r'if \(!Log::instance\(\)->ShouldLog\("server.loading", LOG_LEVEL_WARN\)\)\s+return;')
        self.assertLess(startup.index(reads[0].split(' FROM ')[0]), warning)
        self.assertLess(warning, startup.index(marks[0]))
        self.assertRegex(startup, r'if \(plan\.empty\(\) && map == 0 && boss == 0\)\s+Log::instance\(\)->OutMessage')
        self.assertIn('The route backup left your saved routes alone', startup)
        message = re.search(r'OutMessage\("server\.loading", LOG_LEVEL_WARN,\s*"([^"]+)"\s*"([^"]+)"', startup)
        self.assertEqual(message.group(1) + message.group(2),
                         'Your own changes to {} before the update are saved in the tables ai_route_upgrade_*. '
                         'Compare them with the rows in use now and put back only what is missing.')
        sentence = ('Your own changes to <name> before the update are saved in the tables ai_route_upgrade_*. '
                    'Compare them with the rows in use now and put back only what is missing.')
        for page in ('install.md', 'release-notes-1.0.md'):
            text = (WORLD.parents[2] / 'docs/server' / page).read_text(encoding='utf-8')
            self.assertIn(sentence, ' '.join(text.split()), page)
        case = self.replay([SAVE, REPORT], source=self.old)
        notes = [('razorfen_kraul', 0, 0), ('', 33, 3886)]
        case.db.executemany(f'INSERT INTO `{NOTES}` (plan, map, boss_entry) VALUES (?, ?, ?)', notes)
        self.assertEqual({tuple(row) for row in case.db.execute(reads[0])}, set(notes))
        case.db.execute(marks[0].format(*notes[0]))
        self.assertEqual(list(map(tuple, case.db.execute(reads[0]))), [notes[1]])
        case.db.execute(marks[0].format(*notes[1]))
        self.assertEqual(list(case.db.execute(reads[0])), [])

    def test_prerelease_partial_and_manual_database_keep_current_edits(self):
        for source, history in ((self.shipped, ()), (self.old, ('clear',)), (self.old, (self.pending[-1],))):
            case = self.replay(source=source)
            if history == ('clear',):
                case.db.execute('DELETE FROM updates')
            elif history:
                self.assertNotEqual(history[0], self.pending[0])
                case.db.execute('INSERT INTO updates (name) VALUES (?)', history)
            case.db.execute("UPDATE ai_dungeon_step SET comment = 'local edit' WHERE plan = 'razorfen_kraul'")
            edited = self.replay(source=case)
            self.apply(case, [SAVE, REPORT])
            self.assertEqual(self.note_rows(case), set())
            self.assertFalse(case.db.execute(f'SELECT 1 FROM {SNAPSHOT}').fetchone())
            self.assertEqual(difference(edited.db, case.db, include=G.COLUMNS.keys()), {})

    def test_prerelease_columns_prevent_backup_and_reset_with_release_history(self):
        for source in (self.old, self.shipped):
            with self.subTest(full_prerelease=source is self.shipped):
                case = self.replay(source=source)
                case.db.executemany('DELETE FROM updates WHERE name = ?', ((name,) for name in self.pending))
                if source is self.old:
                    case.db.execute('ALTER TABLE ai_dungeon_step ADD COLUMN ledge TEXT DEFAULT NULL')
                    column, edit = 'ledge', 'owner ledge'
                else:
                    column, edit = 'stand_leash_yd', 12.0
                case.db.execute(f"UPDATE ai_dungeon_step SET {column} = ? WHERE plan = 'razorfen_kraul' "
                                'AND leg = 0 AND seq = 2', (edit,))
                edited = self.replay(source=case)
                self.apply(case, [SAVE, REPORT])
                self.assertEqual(difference(edited.db, case.db), {})
                for table in G.COLUMNS:
                    self.assertEqual(rows(case.db, f'ai_route_upgrade_{table}')[1], {}, table)
                self.assertEqual(self.note_rows(case), {('', 0, 0)})
                case.db.execute(f'UPDATE {NOTES} SET shown = 1')
                self.apply(case, [SAVE, REPORT])
                self.assertEqual(list(map(tuple, case.db.execute(f'SELECT * FROM {NOTES}'))), [('', 0, 0, 1)])

    def test_unrecognized_route_columns_prevent_backup_and_reset(self):
        for change in (
            "ALTER TABLE ai_dungeon_step ADD COLUMN owner_note TEXT; "
            "UPDATE ai_dungeon_step SET owner_note = 'local note' WHERE plan = 'razorfen_kraul' AND leg = 0 AND seq = 2;",
            "ALTER TABLE ai_dungeon_plan DROP COLUMN interrupt_spells;",
            "ALTER TABLE ai_boss_stand RENAME COLUMN comment TO owner_note;",
        ):
            with self.subTest(change=change):
                case = self.replay(source=self.old)
                case.db.execute("UPDATE ai_dungeon_step SET radius = 12 "
                                "WHERE plan = 'razorfen_kraul' AND leg = 0 AND seq = 2")
                case.db.executescript(change)
                edited = self.replay(source=case)
                self.apply(case, [SAVE, REPORT])
                self.assertEqual(difference(edited.db, case.db), {})
                for table in G.COLUMNS:
                    self.assertEqual(rows(case.db, f'ai_route_upgrade_{table}')[1], {}, table)
                self.assertEqual(self.note_rows(case), {('', 0, 0)})

    def test_dump_rounding_leaves_the_shipped_routes_in_use(self):
        case = self.replay(source=self.old)
        case.db.create_function('dump_float', 1, lambda v: None if v is None else float(format(v, '.6g')))
        for table, columns in G.COLUMNS.items():
            present = {row[1] for row in case.db.execute(f'PRAGMA table_info(`{table}`)')}
            floats = [f'`{name}` = dump_float(`{name}`)' for name, kind, _ in columns if kind == 'f' and name in present]
            if floats:
                case.db.execute(f'UPDATE `{table}` SET ' + ', '.join(floats))
        self.apply(case, [SAVE, *self.pending, REPORT])
        self.assertEqual(difference(self.shipped.db, case.db), {})
        self.assertFalse(case.db.execute('SELECT 1 FROM ai_route_skip WHERE skipped = 1').fetchone())

    def test_interruption_after_copy_rolls_back_and_can_retry(self):
        case = self.replay(source=self.old)
        case.db.execute("DELETE FROM ai_dungeon_step WHERE plan = 'razorfen_kraul' AND leg = 0 AND seq = 2")
        edited = self.replay(source=case)
        text = (WORLD / SAVE).read_text(encoding='utf-8').split('SET @route_copy_ok := 0;', 1)[0]
        with self.assertRaisesRegex(ValueError, 'open transaction'):
            case.apply(SAVE, text)
        self.assertEqual(difference(edited.db, case.db), {})
        self.assertFalse(case.db.execute('SELECT 1 FROM ai_route_upgrade_ai_dungeon_step').fetchone())
        self.assertFalse(case.db.execute(f'SELECT 1 FROM {SNAPSHOT}').fetchone())
        self.apply(case, [SAVE, REPORT])
        self.assertEqual(self.note_rows(case), {('razorfen_kraul', 0, 0)})
        case.db.execute(f'UPDATE {NOTES} SET shown = 1')
        self.apply(case, [SAVE, REPORT])
        self.assertEqual(self.note_rows(case), {('razorfen_kraul', 0, 0)})
        self.assertEqual(case.db.execute(f'SELECT shown FROM {NOTES}').fetchone()[0], 1)

    def test_incomplete_copy_stops_before_any_live_delete(self):
        case = self.replay(source=self.old)
        text = (WORLD / SAVE).read_text(encoding='utf-8').split('START TRANSACTION;', 1)[0]
        case.apply(SAVE, text)
        case.db.executescript("""
            CREATE TRIGGER suppress_copy BEFORE INSERT ON ai_route_upgrade_ai_dungeon_step
            WHEN NEW.plan = 'razorfen_kraul' AND NEW.leg = 0 AND NEW.seq = 2
            BEGIN SELECT RAISE(IGNORE); END;
        """)
        with self.assertRaisesRegex(ValueError, f'UNIQUE constraint failed: {CHECK}'):
            self.apply(case, [SAVE])
        self.assertEqual(difference(self.old.db, case.db), {})
        self.assertFalse(case.db.execute(f'SELECT 1 FROM {SNAPSHOT}').fetchone())


if __name__ == '__main__':
    unittest.main()
