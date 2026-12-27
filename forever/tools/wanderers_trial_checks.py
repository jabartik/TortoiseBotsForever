"""Check the spawn ownership and wait of a patrol trial row."""

from collections import defaultdict
from math import ceil, dist

import plan_scout as scout

MARAUDON_WALKERS = range(20056501, 20056506)


def maraudon_patrol_movement():
    movement = scout.read_movement_tsv('')
    movement['formations'] = [(20056501, guid, 515) for guid in MARAUDON_WALKERS]
    movement['speeds'][11784] = (1.55556, 1.14286)
    movement['paths'][800565010] = (0, 0, 0)
    return movement


def assert_patrol(test, map_id, steps, units, key, guids, movement):
    spawns = scout.read_spawns_tsv(scout.DATA, map_id)
    paths = scout.read_paths_tsv(scout.DATA, map_id)
    formations = scout.read_formations_tsv(scout.DATA, map_id) + movement['formations']
    walks = scout.Walks(spawns, paths, formations, movement)
    by_entry = defaultdict(list)
    for spawn in spawns:
        by_entry[spawn['entry']].append(spawn)
    matches, _ = scout.match_plan_units(units, by_entry)
    bound = [u for u in matches if (u['leg'], u['seq']) == key]
    test.assertCountEqual([(u['spawn_id'], u['result']) for u in bound], [(g, 'matched') for g in guids])
    test.assertCountEqual([(u['leg'], u['seq']) for u in matches if u['spawn_id'] in guids], [key] * len(guids))

    row = steps[key]
    test.assertEqual(row['kind'], 'pull')
    test.assertEqual(row['entry'], 0)
    test.assertFalse(row['flags'] & scout.FLAG_STAND_PULL)
    test.assertEqual(row['timeout_s'], 0)
    test.assertEqual(scout.listed_entries(row), {u['entry'] for u in bound})
    centre = tuple(row[axis] for axis in 'xyz')
    rounds = []
    for guid in guids:
        how, leader = walks.walker(walks.by_guid[guid])
        test.assertIn(how, ('path', 'follow'))
        speed = walks.speed(leader)
        test.assertIsNotNone(speed)
        pieces = walks.pieces(leader)
        rounds.append(sum(yards / speed + delay for _, yards, delay in pieces))
        distances = [dist(point, centre) for point, _, _ in pieces]
        test.assertLess(min(distances), row['radius'])
        test.assertGreater(max(distances), row['radius'])
    test.assertEqual(row['patrol_wait_s'], ceil(max(rounds) * 1.1))
    test.assertLessEqual(row['patrol_wait_s'], 300)
