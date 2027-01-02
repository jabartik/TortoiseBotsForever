#!/usr/bin/env python3
"""Replay the small 0.1.45 route repairs and check entrance clearance."""
import math
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from plan_clearance import clearance_errors, scope_rows
from test_plan_rows_forever import KROLDOK_CORE_0145, ROOT, apply_migration, final_plan, shipped, zf_xyz


DMW_TORRENT_PATROL = '2027_01_01_01_tortoisebots_plan_dire_maul_west_torrent_patrol.sql'


class Core0145PlanRows(unittest.TestCase):
    def check_route(self, plan, number, step_changes, unit_changes):
        name = f'2026_12_30_{number:02d}_tortoisebots_plan_{plan}_core_0145.sql'
        before, before_units = final_plan(plan, skip=name, upto=name)
        rows, units = final_plan(plan, upto=name)

        def by_key(unit_rows):
            return {(u['leg'], u['seq'], u['idx']): u for u in unit_rows}

        expected = {key: dict(row, **step_changes.get(key, {})) for key, row in before.items()}
        expected_units = by_key(before_units)
        for key, change in unit_changes.items():
            if change is None:
                del expected_units[key]
                continue
            leg, seq, idx = key
            entry, x, y, z, role = change
            original = expected_units.get(key, dict(plan=plan, leg=leg, seq=seq, idx=idx, comment=''))
            expected_units[key] = dict(original, entry=entry, x=x, y=y, z=z, role=role)

        self.assertEqual([key for key in expected if rows.get(key) != expected[key]], [])
        self.assertEqual(rows.keys(), expected.keys())
        self.assertEqual(by_key(units), expected_units)
        self.assertEqual(len(units), len(expected_units))

        sql = (Path(ROOT) / 'sql' / 'world' / name).read_text(encoding='utf-8')
        again, again_units = apply_migration(rows, units, sql, plan, source=name)
        self.assertEqual((again, by_key(again_units)), (rows, expected_units))

        edited = dict(before)
        key = next(iter(step_changes))
        edited[key] = dict(edited[key], x=edited[key]['x'] + 1)
        kept, kept_units = apply_migration(edited, before_units, sql, plan, source=name)
        self.assertEqual((kept, by_key(kept_units)), (edited, by_key(before_units)))

        if unit_changes:
            edited_units = by_key(before_units)
            key = next(iter(unit_changes))
            edited_units[key] = dict(edited_units[key], comment='Local edit')
            kept, kept_units = apply_migration(before, list(edited_units.values()), sql, plan, source=name)
            self.assertEqual((kept, by_key(kept_units)), (before, edited_units))

    def test_ragefire_chasm(self):
        removed = [(6, 4, 2), (7, 3, 2), (7, 4, 3), (7, 5, 3), (7, 6, 2), (8, 5, 3), (8, 6, 3)]
        steps = {key[:2]: {'entries': '11322,11324'} for key in removed}
        steps[(8, 6)] = {'entries': '11324,11322'}
        steps[(4, 16)] = {'patrol_wait_s': 200}
        steps[(7, 1)] = {'x': -247.37, 'y': 140.41, 'z': -18.69, 'flags': 8192, 'patrol_wait_s': 165}
        self.check_route('ragefire_chasm', 0, steps, {
            (4, 16, 0): (11320, -176.762, 11.728, -31.612, 'patrol'),
            (7, 1, 0): (11323, -247.37, 140.41, -18.69, 'pack'),
            (7, 1, 1): (11323, -247.37, 140.41, -18.69, 'patrol'),
            **dict.fromkeys(removed),
        })

    def test_gnomeregan(self):
        self.check_route('gnomeregan', 1, {
            (0, 38): {'x': -440.01, 'y': 40.46, 'z': -208.53, 'timeout_s': 250},
            (2, 28): {'entries': '6226,6227', 'patrol_wait_s': 150},
        }, {
            (0, 38, 0): (7079, -471.277, 47.9361, -208.061, 'boss'),
            (2, 28, 0): (6226, -894.059, 405.467, -272.559, 'patrol'),
            (2, 28, 1): (6227, -894.059, 405.467, -272.559, 'patrol'),
        })

    def test_wailing_caverns(self):
        self.check_route('wailing_caverns', 2, {
            (4, 4): {'kind': 'move', 'entries': '', 'radius': 0, 'comment': 'Walk up the ramp'},
            (4, 12): {'entries': '5755,5048', 'radius': 15, 'patrol_wait_s': 150},
            (5, 2): {'patrol_wait_s': 120},
            (5, 6): {'patrol_wait_s': 140},
            (8, 2): {'patrol_wait_s': 390},
            (10, 7): {'entries': '5056,5756', 'patrol_wait_s': 180},
        }, {
            (4, 4, 0): None,
            (4, 12, 0): (5755, 69.82, 425.52, -63.96, 'patrol'),
            (4, 12, 1): (5048, 69.82, 425.52, -63.96, 'patrol'),
            (5, 2, 2): (5048, -31.93, 468.22, -54.1, 'patrol'),
            (5, 6, 1): (5048, -79.3177, 471.603, -67.0018, 'pack'),
            (5, 6, 2): (5755, -47.66, 464.62, -56.26, 'patrol'),
            (5, 6, 3): (5048, -47.66, 464.62, -56.26, 'patrol'),
            (8, 2, 2): (5761, -174.16, -81.31, -67.74, 'pack'),
            (10, 7, 0): (5056, -313.099, -133.106, -62.0527, 'patrol'),
            (10, 7, 1): (5756, -313.099, -133.106, -62.0527, 'patrol'),
        })


    def test_dire_maul_west_torrent_patrol(self):
        name = DMW_TORRENT_PATROL
        path = Path(ROOT) / 'sql' / 'world' / name
        self.assertTrue(path.exists(), f'{name} is missing')
        before, before_units = final_plan('dire_maul_west', skip=name, upto=name)
        rows, units = final_plan('dire_maul_west', upto=name)
        stand = rows[(3, 24)]
        pull = rows[(3, 25)]
        self.assertEqual(rows[(3, 24)]['kind'], 'move')
        self.assertEqual(rows[(3, 25)]['kind'], 'pull')
        self.assertEqual((int(pull['flags']), pull['patrol_wait_s'], pull['patrol_clear_yd']), (8192, 180, 30))
        self.assertEqual(float(pull['radius']), 8.0)
        dist = math.dist((float(stand['x']), float(stand['y'])), (float(pull['x']), float(pull['y'])))
        self.assertGreater(dist, 25.0)
        self.assertLess(dist, 29.0)
        expected = {key: dict(row) for key, row in before.items()}
        expected[(3, 24)].update(x=stand['x'], y=stand['y'], z=stand['z'], comment=stand['comment'])
        expected[(3, 25)].update(radius=pull['radius'], flags=pull['flags'], patrol_wait_s=pull['patrol_wait_s'],
                                 patrol_clear_yd=pull['patrol_clear_yd'], comment=pull['comment'])
        self.assertEqual(rows, expected)
        self.assertEqual(units, before_units)
        sql = path.read_text(encoding='utf-8')
        again, again_units = apply_migration(rows, units, sql, 'dire_maul_west', source=name)
        self.assertEqual((again, again_units), (rows, units))
        edited = dict(before)
        edited[(3, 25)] = dict(edited[(3, 25)], x=edited[(3, 25)]['x'] + 1)
        kept, kept_units = apply_migration(edited, before_units, sql, 'dire_maul_west', source=name)
        self.assertEqual((kept, kept_units), (edited, before_units))

    def test_stratholme_live(self):
        self.check_route('stratholme_live', 6, {(0, 0): {'x': 3400, 'y': -3379, 'z': 142.7}}, {})

    def test_kroldok_live_rows(self):
        rows, units = final_plan('kroldok_stronghold', upto=KROLDOK_CORE_0145)
        entry_patrol = rows[0, 1]
        self.assertEqual((*zf_xyz(entry_patrol), entry_patrol['radius']), (-7586, -3776, 138, 35))
        boss_lane = rows[1, 6]
        self.assertEqual((boss_lane['flags'], boss_lane['param'], boss_lane['patrol_clear_yd']), (8320, 12, 12))
        self.assertEqual((len(rows), sum(row['kind'] == 'pull' for row in rows.values()), len(units)), (137, 67, 189))
        self.assertEqual((rows[4, 27]['kind'], rows[4, 27]['entry']), ('boss', 264773))
        # The Centurions of seq 24 attacked during the walk to the old stand 6 yards from them.
        before, stand = ((float(rows[4, seq]['x']), float(rows[4, seq]['y'])) for seq in (22, 23))
        for unit in units:
            if (unit['leg'], unit['seq']) == (4, 24):
                for part in range(21):
                    walk = [a + (b - a) * part / 20 for a, b in zip(before, stand)]
                    self.assertGreater(math.dist(walk, (float(unit['x']), float(unit['y']))), 22)
        # Toof attacked during the old walk past him (3 of 3 live tries): the stand and the way to it stay out of his reach.
        near, stand = ((float(rows[4, seq]['x']), float(rows[4, seq]['y'])) for seq in (25, 26))
        for enemy in ((-7166.47, -4441.55), (-7171.59, -4451.16), (-7156.4, -4436.4)):
            for part in range(21):
                walk = [a + (b - a) * part / 20 for a, b in zip(near, stand)]
                self.assertGreater(math.dist(walk, enemy), 28)
        self.assertEqual([rows[4, seq]['kind'] for seq in (28, 29, 30)], ['pull'] * 3)

        skipped = [
            (258687, (-7087.09, -4378.152, 208.174)),
            (257885, (-7044.052, -4365.307, 210.072)),
            (257885, (-7053.684, -4371.266, 209.71)),
        ]
        self.assertTrue(set(skipped).isdisjoint((unit['entry'], zf_xyz(unit)) for unit in units))
        # Keep the skipped packs alive for the clearance check. The map's spawn export predates these rows.
        skipped_spawns = [dict(guid=guid, entry=entry, x=x, y=y, z=z, move=0, path=0)
                          for guid, (entry, (x, y, z)) in enumerate(skipped, 1)]
        self.assertEqual(clearance_errors(rows, units, 3039, scope=scope_rows(4), spawn_data=(skipped_spawns, {})), [])

    def test_shipped_plan_starts_clear_stratholme_exits(self):
        exits = ((3392.518, -3396.645), (3392.913, -3362.072))
        for plan in shipped():
            rows, _ = final_plan(plan)
            start = rows[min(rows)]
            for x, y in exits:
                with self.subTest(plan=plan, exit=(x, y)):
                    self.assertGreater(math.hypot(start['x'] - x, start['y'] - y), 9.0)


if __name__ == '__main__':
    unittest.main()
