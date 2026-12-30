#!/usr/bin/env python3
"""Check the route backup across the world updater's release boundaries."""

from contextlib import ExitStack, closing
import math
import re
import unittest

from gen_route_upgrade_backup import NOTES, REPORT, RESTORE, SAVE, generate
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
        return {tuple(row) for row in replay.db.execute(f'SELECT scope, leg, ready FROM {NOTES}')}

    def apply(self, replay, names):
        for name in names:
            replay.apply_path(WORLD / name)
            replay.db.execute('INSERT OR IGNORE INTO updates (name) VALUES (?)', (name,))

    def test_checked_in_backup_matches_generator(self):
        self.assertLess((WORLD / SAVE).stat().st_size, 3_000_000)
        for name, sql in generate().items():
            self.assertTrue((WORLD / name).read_text(encoding='utf-8') == sql, f'regenerate {name}')

    def test_edited_legs_are_saved_before_pending_updates(self):
        case = self.replay(source=self.old)
        case.db.execute("""
            UPDATE ai_dungeon_step SET comment = 'local edit'
            WHERE seq = (SELECT MIN(seq) FROM ai_dungeon_step s WHERE s.plan = ai_dungeon_step.plan
                         AND s.leg = ai_dungeon_step.leg)
        """)
        case.db.execute("UPDATE ai_dungeon_step SET radius = 12 WHERE plan = 'razorfen_kraul' AND leg = 0 AND seq = 2")
        self.apply(case, [SAVE])
        notes = self.note_rows(case)
        self.assertIn(('razorfen_kraul', 0, 0), notes)
        self.assertIn(('blackrock_depths', 3, 0), notes)
        saved = case.db.execute("""
            SELECT radius FROM ai_route_upgrade_ai_dungeon_step
            WHERE plan = 'razorfen_kraul' AND leg = 0 AND seq = 2
        """).fetchone()
        self.assertEqual(saved[0], 12)
        self.assertFalse(case.db.execute(
            "SELECT 1 FROM ai_dungeon_step WHERE plan = 'razorfen_kraul' AND leg = 0 AND radius = 12 AND seq = 2 "
            "AND comment = 'local edit'"
        ).fetchone())
        self.apply(case, [SAVE, *self.pending, REPORT])
        ready_notes = {(scope, leg, 1) for scope, leg, _ in notes}
        self.assertEqual(self.note_rows(case), ready_notes)
        self.assertIn(('razorfen_downs', 1, 1), ready_notes)
        self.assertTrue(case.db.execute(
            "SELECT 1 FROM ai_route_upgrade_ai_dungeon_step WHERE plan = 'razorfen_downs' AND leg = 1 "
            "AND comment = 'local edit'"
        ).fetchone())
        self.assertFalse(case.db.execute(f'SELECT 1 FROM {RESTORE}').fetchone())
        self.assertFalse(case.db.execute('SELECT 1 FROM ai_route_skip WHERE skipped = 1').fetchone())
        self.apply(case, [SAVE, REPORT])
        untouched = case.db.execute("""
            SELECT plan, leg, seq FROM ai_dungeon_step WHERE comment = 'local edit'
        """).fetchall()
        self.assertTrue(untouched)
        self.assertIn(('blackfathom_deeps', 0, 0), map(tuple, untouched))
        self.assertTrue(all((plan, leg, 1) not in ready_notes for plan, leg, _ in untouched))
        for plan, leg, seq in untouched:
            comment = self.shipped.db.execute(
                'SELECT comment FROM ai_dungeon_step WHERE plan = ? AND leg = ? AND seq = ?', (plan, leg, seq)
            ).fetchone()
            self.assertIsNotNone(comment, (plan, leg, seq))
            case.db.execute('UPDATE ai_dungeon_step SET comment = ? WHERE plan = ? AND leg = ? AND seq = ?',
                            (comment[0], plan, leg, seq))
        self.assertEqual(difference(self.shipped.db, case.db, include=G.COLUMNS.keys()), {})

    def test_unedited_release_and_fresh_install_keep_shipped_rows(self):
        for case, names in (
            (self.replay(source=self.old), [SAVE, *self.pending, REPORT]),
            (self.replay(), sorted([SAVE, *self.pre_files, REPORT])),
        ):
            self.apply(case, names)
            self.assertEqual(self.note_rows(case), set())
            backups = case.db.execute("SELECT name FROM sqlite_master WHERE name GLOB 'ai_route_upgrade_*'")
            for table, in backups:
                self.assertFalse(case.db.execute(f'SELECT 1 FROM `{table}`').fetchone(), table)
            self.assertEqual(difference(self.shipped.db, case.db), {})

    def test_shared_world_delivers_each_ready_notice_once(self):
        source = WORLD.parents[1] / 'src/host/run/TbRun.cpp'
        startup = source.read_text(encoding='utf-8').split('void LoadPlans()', 1)[1].split('\n}', 1)[0]
        statements = [''.join(part[1:-1] for part in re.findall(LITERAL, match.group()))
                      for match in QUERY.finditer(startup)]
        reads = [sql for sql in statements if sql.startswith('SELECT `scope`, `leg`')]
        claims = [sql for sql in statements if sql.startswith(f'UPDATE `{NOTES}` ')]
        self.assertEqual(len(reads), 1)
        self.assertEqual(len(claims), 1)

        case = self.replay([SAVE], source=self.old)
        case.db.executemany(f'INSERT INTO `{NOTES}` (scope, leg, ready) VALUES (?, ?, ?)',
                            [('razorfen_kraul', 0, 1), ('blackrock_depths', 3, 0)])
        # Both servers can see pending work before either one claims it.
        case.db.execute(claims[0].format('first'))
        case.db.execute(claims[0].format('second'))
        self.assertEqual(list(map(tuple, case.db.execute(reads[0].format('first')))), [('razorfen_kraul', 0)])
        self.assertEqual(list(case.db.execute(reads[0].format('second'))), [])
        self.assertEqual(self.note_rows(case), {('razorfen_kraul', 0, 1), ('blackrock_depths', 3, 0)})

    def test_prerelease_and_manual_database_keep_current_edits(self):
        for source in (self.shipped, self.old):
            case = self.replay(source=source)
            if source is self.old:
                case.db.execute('DELETE FROM updates')
            case.db.execute("UPDATE ai_dungeon_step SET comment = 'local edit' WHERE plan = 'razorfen_kraul'")
            edited = self.replay(source=case)
            self.apply(case, [SAVE, REPORT])
            self.assertEqual(self.note_rows(case), set())
            self.assertEqual(difference(edited.db, case.db, include=G.COLUMNS.keys()), {})

    def test_dump_rounding_does_not_save_unedited_rows(self):
        case = self.replay(source=self.old)
        case.db.create_function('dump_float', 1, lambda v: None if v is None else float(format(v, '.6g')))
        for table, columns in G.COLUMNS.items():
            present = {row[1] for row in case.db.execute(f'PRAGMA table_info(`{table}`)')}
            floats = [f'`{name}` = dump_float(`{name}`)' for name, kind, _ in columns if kind == 'f' and name in present]
            if floats:
                case.db.execute(f'UPDATE `{table}` SET ' + ', '.join(floats))
        self.apply(case, [SAVE, *self.pending, REPORT])
        self.assertEqual(self.note_rows(case), set())
        self.assertFalse(case.db.execute('SELECT 1 FROM ai_route_skip WHERE skipped = 1').fetchone())
        for table, spec in G.COLUMNS.items():
            expected_columns, expected = rows(self.shipped.db, table)
            actual_columns, actual = rows(case.db, table)
            self.assertEqual(actual_columns, expected_columns, table)
            self.assertEqual(actual.keys(), expected.keys(), table)
            floating = {col for col, kind, _ in spec if kind == 'f'}
            for key, want in expected.items():
                for (col, *_), before, after in zip(expected_columns, want, actual[key]):
                    if col in floating and before is not None and after is not None:
                        self.assertTrue(after == G._restored_float(before)
                                        or math.isclose(before, after, rel_tol=0, abs_tol=G.FLOAT_TOLERANCE),
                                        (table, key, col))
                    else:
                        self.assertEqual(before, after, (table, key, col))

    def test_interrupted_save_rolls_back_route_and_backup_rows(self):
        case = self.replay(source=self.old)
        case.db.execute("DELETE FROM ai_dungeon_step WHERE plan = 'razorfen_kraul' AND leg = 0 AND seq = 2")
        edited = self.replay(source=case)
        text = (WORLD / SAVE).read_text(encoding='utf-8').removesuffix('COMMIT;\n')
        with self.assertRaisesRegex(ValueError, 'open transaction'):
            case.apply(SAVE, text)
        self.assertEqual(difference(edited.db, case.db), {})
        self.assertFalse(case.db.execute('SELECT 1 FROM ai_route_upgrade_ai_dungeon_step').fetchone())
        self.assertEqual(self.note_rows(case), set())
        self.apply(case, [SAVE])
        self.assertIn(('razorfen_kraul', 0, 0), self.note_rows(case))


if __name__ == '__main__':
    unittest.main()
