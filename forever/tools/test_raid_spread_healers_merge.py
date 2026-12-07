"""Apply the cross-raid join-set correction without changing existing migrations."""
import pathlib
import sqlite3
import unittest
ROOT = pathlib.Path(__file__).resolve().parents[2]
SQL = ROOT / 'forever/sql/world/2026_12_06_96_tortoisebots_naxxramas_spread_healers.sql'

class SpreadJoinMigration(unittest.TestCase):
    def test_preserves_naxx_healers_without_enrolling_aq_healers(self):
        db = sqlite3.connect(':memory:')
        db.execute('CREATE TABLE ai_boss_tactic(map,boss_entry,kind,target_entry,spell_id,tactic_mode)')
        rows = [(533,15989,'spread',0,0,''),(533,15990,'spread',0,0,''),
                (531,15299,'spread',0,0,''),(533,999,'spread',0,0,''),
                (533,15990,'kill_first',16427,0,''),(533,15990,'spread',123,0,''),
                (533,15990,'spread',0,123,''),(533,15990,'spread',0,0,'other')]
        db.executemany('INSERT INTO ai_boss_tactic VALUES(?,?,?,?,?,?)',rows)
        db.executescript(SQL.read_text())
        expected = [r[:-1]+('with_healers',) if i<2 else r for i,r in enumerate(rows)]
        self.assertEqual(list(db.execute('SELECT * FROM ai_boss_tactic ORDER BY rowid')),expected)
        db.executescript(SQL.read_text())
        self.assertEqual(list(db.execute('SELECT * FROM ai_boss_tactic ORDER BY rowid')),expected)
        db.close()

if __name__ == '__main__':
    unittest.main()
