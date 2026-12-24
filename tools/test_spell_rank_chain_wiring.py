#!/usr/bin/env python3
"""Guard: a bot picks the highest rank of every class spell that has two or more ranks, at every level up to 60.

    python3 -m unittest tools/test_spell_rank_chain_wiring.py

A spell the module's chain table gives no rank number loses to every ranked spell of the same name
(ai/playerbot/SpellPickPolicy.h), so a new top rank without a rank link is learnt and never cast. This rebuilds the
table from the snapshot forever/data/spell-audit/chain-{spells,links}.csv (refresh it with
forever/tools/spell_chain_extract.py) by the rules of forever/src/host/TbSpellChains.cpp, adds the module's own links
(forever/src/host/TbSpellChainLinks.h), teaches a bot the way TbAutoTrain.cpp does and picks by name.

Fix a failure by adding a link to TbSpellChainLinks.h, or, when the lower rank is right, a PINNED row WITH a reason.
"""
import csv
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(ROOT, 'forever', 'data', 'spell-audit')
HOST = os.path.join(ROOT, 'forever', 'src', 'host')
LINKS_HEADER = os.path.join(HOST, 'TbSpellChainLinks.h')

# class id -> (name, SpellClassSet of its spells)
CLASSES = {1: ('warrior', 4), 2: ('paladin', 10), 3: ('hunter', 9), 4: ('rogue', 8), 5: ('priest', 6),
           7: ('shaman', 11), 8: ('mage', 3), 9: ('warlock', 5), 11: ('druid', 7)}
BOT_LEVEL = 60
CLASSIC_ID_END = 100000

# (class, spell name) -> why the bot does not cast the highest rank by name.
PINNED = {
    ('priest', 'dark sacrifice'): 'no action casts it; no trainer sells rank 1, which rank 2 requires, so a bot learns none',
    ('mage', 'conjure food'): 'the conjure actions pick the rank by items per cast, not by name',
    ('mage', 'conjure water'): 'the conjure actions pick the rank by items per cast, not by name',
    ('hunter', 'lacerate'): 'the level-60 rank is sold by no trainer and is on no book list; not taught to bots',
    ('warlock', 'shadow cleave'): 'a rune spell; the module leaves those as they are',
    ('warrior', 'improved shield block'): 'talent ranks, passive: never cast by name',
}


def read_csv(name):
    with open(os.path.join(DATA, name), encoding='utf-8', newline='') as handle:
        return list(csv.DictReader(line for line in handle if not line.startswith('#')))


def read_spells():
    spells = {}
    for row in read_csv('chain-spells.csv'):
        pairs = lambda text: [tuple(int(v) for v in part.split(':')) for part in text.split(';') if part]
        spells[int(row['id'])] = {
            'name': row['name'].strip().lower(), 'rank': int(row['rank']), 'level': int(row['spell_level']),
            'family': int(row['family']), 'flags': tuple(int(v) for v in row['flags'].split(';')),
            'shape': row['shape'], 'lines': set(pairs(row['lines'])), 'trainers': dict(pairs(row['trainers']))}
    return spells


def read_data_links():
    return [(r['source'], int(r['lower']), int(r['higher']), int(r['class_trainer'])) for r in read_csv('chain-links.csv')]


def read_extra_links():
    if not os.path.exists(LINKS_HEADER):
        return []
    with open(LINKS_HEADER, encoding='utf-8') as handle:
        text = handle.read()
    table = text[text.index('kExtraChainLinks[]'):]
    table = table[:table.index('};')]
    return [(int(a), int(b)) for a, b in re.findall(r'\{\s*(\d+),\s*(\d+)\s*\}', table)]


def read_book_spells():
    with open(os.path.join(HOST, 'TbAutoTrainPure.h'), encoding='utf-8') as handle:
        text = handle.read()
    return [(name.lower(), int(level), int(spell)) for name, level, spell in
            re.findall(r'PlayerClass::(\w+)\),\s*(\d+),\s*(\d+)\s*\}', text)]


def trainer_link_accepted(spells, lower, higher, class_trainer):
    """TrainerLinks(true) of TbSpellChains.cpp, rule by rule."""
    a, b = spells[lower], spells[higher]
    if not class_trainer or not any(a['flags']):
        return False
    if not a['lines'] & b['lines']:
        return False
    if a['family'] == 0 or a['family'] != b['family'] or a['flags'] != b['flags']:
        return False
    return a['shape'] == b['shape'] and a['level'] < b['level']


def chain_ranks(spells, extras):
    """{spell id: rank in its chain}; MaterializeSpellChains quarantines every group that is not one straight line."""
    active = [(low, high) for low, high in extras if low in spells and high in spells]
    links = set()
    for source, lower, higher, class_trainer in read_data_links():
        if source == 'trainer' and not trainer_link_accepted(spells, lower, higher, class_trainer):
            continue
        # The module's link wins: a data link out of its lower spell or into its higher spell is dropped.
        if any(low == lower or high == higher for low, high in active):
            continue
        links.add((lower, higher))
    links.update(active)
    after, before = {}, {}
    for lower, higher in links:
        after.setdefault(lower, set()).add(higher)
        before.setdefault(higher, set()).add(lower)
    ranks, seen = {}, set()
    for start in sorted(set(after) | set(before)):
        if start in seen:
            continue
        group, stack = {start}, [start]
        while stack:
            spell = stack.pop()
            for other in after.get(spell, set()) | before.get(spell, set()):
                if other not in group:
                    group.add(other)
                    stack.append(other)
        seen |= group
        heads = [s for s in group if s not in before]
        if len(heads) != 1 or any(len(after.get(s, ())) > 1 or len(before.get(s, ())) > 1 for s in group):
            continue
        spell, rank = heads[0], 1
        while spell is not None and rank <= len(group):
            ranks[spell] = rank
            spell = next(iter(after.get(spell, ())), None)
            rank += 1
    return ranks


def learn_levels(spells, cls):
    """{spell id: the lowest level at which a bot of the class is taught it} (TbAutoTrain.cpp TeachClassSpells)."""
    class_name, family = CLASSES[cls]
    levels = {}
    for spell, row in spells.items():
        found = []
        if cls in row['trainers']:
            found.append(row['trainers'][cls])
        if any(line_class == cls for line_class, _ in row['lines']) and row['level'] and row['family'] == family:
            found.append(row['level'])
        if found:
            levels[spell] = max(1, min(found))
    for name, level, spell in read_book_spells():
        if name == class_name and spell in spells:
            levels[spell] = min(level, levels.get(spell, level))
    return {spell: level for spell, level in levels.items() if level <= BOT_LEVEL}


def unpicked(extras):
    """{(class, name): (first level, picked id, picked rank, best id, best rank)} where the pick is below a
    rank the bot could be taught, at any level up to 60."""
    spells = read_spells()
    ranks = chain_ranks(spells, extras)
    found = {}
    for cls, (class_name, _family) in CLASSES.items():
        by_name = {}
        for spell, level in learn_levels(spells, cls).items():
            by_name.setdefault(spells[spell]['name'], []).append((level, spell))
        for name, taught in by_name.items():
            if len({spells[i]['rank'] for _, i in taught if spells[i]['rank']}) < 2:
                continue
            for bot_level in sorted({level for level, _ in taught}):
                ids = [i for level, i in taught if level <= bot_level]
                best = max(ids, key=lambda i: (spells[i]['rank'], i))
                # A retail-era spell in no chain is not taught (ShouldSkipRetailChainless), unless the class's own
                # trainer sells it (ShouldRemovePostTrain).
                known = [i for i in ids if i in ranks or i < CLASSIC_ID_END or cls in spells[i]['trainers']]
                ranked = [i for i in known if i in ranks]
                pick = max(ranked, key=lambda i: (ranks[i], i)) if ranked else max(known, default=0)
                if spells[best]['rank'] > (spells[pick]['rank'] if pick else 0):
                    found[(class_name, name)] = (bot_level, pick, spells[pick]['rank'] if pick else 0,
                                                 best, spells[best]['rank'])
                    break
    return found


class SpellRankChainTest(unittest.TestCase):
    def test_a_bot_picks_the_highest_rank_up_to_level_60(self):
        found = unpicked(read_extra_links())
        report = ['%s %s at %d: casts rank %d (%d), could know rank %d (%d)' % (c, n, level, r, p, br, b)
                  for (c, n), (level, p, r, b, br) in sorted(found.items()) if (c, n) not in PINNED]
        self.assertEqual(report, [])

    def test_no_stale_pin(self):
        found = unpicked(read_extra_links())
        self.assertEqual(sorted(key for key in PINNED if key not in found), [])

    def test_the_guard_sees_a_missing_link(self):
        found = unpicked([])
        self.assertIn(('mage', 'frostbolt'), found)
        self.assertIn(('mage', 'cone of cold'), found)

    def test_module_links_climb_one_rank_of_one_spell(self):
        spells = read_spells()
        extras = read_extra_links()
        self.assertEqual(len(extras), len(set(extras)))
        for lower, higher in extras:
            with self.subTest(pair=(lower, higher)):
                a, b = spells[lower], spells[higher]
                self.assertEqual(a['name'], b['name'])
                self.assertEqual(a['family'], b['family'])
                self.assertEqual(a['rank'] + 1, b['rank'])
                self.assertLessEqual(a['level'], b['level'])

    def test_the_table_is_in_both_builds_of_the_chains(self):
        with open(os.path.join(HOST, 'TbSpellChains.cpp'), encoding='utf-8') as handle:
            source = handle.read()
        self.assertIn('#include "host/TbSpellChainLinks.h"', source)
        self.assertEqual(source.count('AddModuleLinks('), 3)  # the helper, the strict build and the loose one


if __name__ == '__main__':
    unittest.main()
