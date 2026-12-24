#!/usr/bin/env python3
"""Refresh the spell-chain snapshot: the facts the module's rank chain table is built from.

    python3 -I forever/tools/spell_chain_extract.py --core <ForeverCore checkout at forever/PINNED_CORE> \\
        --dbc <client dbc/enUS dir> [--out-dir forever/data/spell-audit]

No server and no database: the client DB2 files are read with the core's tools/client_diff/wdc5.py, then the rows of
the core's sql/custom/hotfixes are applied over them (hotfix_data removals too); trainer rows are replayed from sql/custom/world in file order.

Writes two CSV files, which tools/test_spell_rank_chain_wiring.py reads:

  chain-spells.csv  one row per class-line or class-trainer spell: id, name, rank (from the rank text, 0 without one),
                    spell_level, family, flags, shape (effect, aura and targets by effect index), lines (class:skill
                    line pairs), trainers (class:lowest required level of that class's trainers)
  chain-links.csv   one row per rank link the data holds: source (skill = SkillLineAbility supersedes, trainer = a
                    trainer row's required spell), lower, higher, class_trainer (1 when a single-class trainer has it)
"""
import argparse
import csv
import glob
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DEFAULT_OUT = os.path.join(ROOT, 'forever', 'data', 'spell-audit')
SKILL_CATEGORY_CLASS = 7
HOTFIX_TABLES = {'spell_name': 'SpellName', 'spell': 'Spell', 'spell_levels': 'SpellLevels',
                 'spell_effect': 'SpellEffect', 'spell_class_options': 'SpellClassOptions',
                 'skill_line_ability': 'SkillLineAbility'}
TRAINER_SPELL_COLUMNS = ['TrainerId', 'SpellId', 'MoneyCost', 'ReqSkillLine', 'ReqSkillRank', 'ReqAbility1',
                         'ReqAbility2', 'ReqAbility3', 'ReqLevel', 'VerifiedBuild']
TRAINER_COLUMNS = ['Id', 'Type', 'Greeting', 'VerifiedBuild']


def read_sql(path):
    with open(path, encoding='utf-8', errors='replace') as handle:
        return re.sub(r'(?m)^\s*--.*$', '', handle.read())


def tuples(text, start):
    """The value tuples of one INSERT ... VALUES statement that begins at `start`."""
    out, i, size = [], start, len(text)
    while i < size:
        char = text[i]
        if char == ';':
            break
        if char != '(':
            i += 1
            continue
        i += 1
        values, buffer, quoted, depth = [], '', False, 0
        while i < size:
            char = text[i]
            if quoted:
                if char == '\\':
                    buffer += text[i + 1]
                    i += 2
                    continue
                if char == "'":
                    if text[i + 1:i + 2] == "'":
                        buffer += "'"
                        i += 2
                        continue
                    quoted = False
                else:
                    buffer += char
            elif char == "'":
                quoted = True
            elif char == '(':
                depth += 1
                buffer += char
            elif char == ')' and depth:
                depth -= 1
                buffer += char
            elif char == ',' and not depth:
                values.append(buffer.strip())
                buffer = ''
            elif char == ')':
                values.append(buffer.strip())
                break
            else:
                buffer += char
            i += 1
        out.append(values)
        i += 1
    return out


def number(text):
    try:
        return int(text)
    except (TypeError, ValueError):
        return text


def read_client(core, dbc_dir):
    sys.path.insert(0, os.path.join(core, 'tools', 'client_diff'))
    from wdc5 import Schemas, read_db2  # noqa: E402
    schemas = Schemas(core)
    wanted = ['SpellName', 'Spell', 'SpellLevels', 'SpellEffect', 'SpellClassOptions', 'SkillLineAbility', 'SkillLine',
              'SkillRaceClassInfo']
    return {name: dict(read_db2(os.path.join(dbc_dir, name + '.db2'), schemas)[0]) for name in wanted}


def apply_hotfixes(tables, core):
    """Hotfix rows replace client rows by ID; a hotfix DELETE drops the row added by an earlier hotfix file."""
    client = {name: dict(rows) for name, rows in tables.items()}
    names = '|'.join(HOTFIX_TABLES)
    pattern = re.compile(r'DELETE FROM `?(%s)`? WHERE `?ID`? *(?:IN *\(([^)]*)\)|= *(\d+))'
                         r'|(?:INSERT|REPLACE)(?: IGNORE)? INTO `?(%s)`? *\(([^)]*)\)\s*VALUES' % (names, names), re.I)
    for path in sorted(glob.glob(os.path.join(core, 'sql', 'custom', 'hotfixes', '*.sql'))):
        text = read_sql(path)
        for match in pattern.finditer(text):
            if match.group(1):
                table = HOTFIX_TABLES[match.group(1).lower()]
                for row_id in re.findall(r'\d+', match.group(2) or match.group(3)):
                    if int(row_id) in client[table]:
                        tables[table][int(row_id)] = client[table][int(row_id)]
                    else:
                        tables[table].pop(int(row_id), None)
                continue
            table = HOTFIX_TABLES[match.group(4).lower()]
            columns = [column.strip(' `\n') for column in match.group(5).split(',')]
            for values in tuples(text, match.end()):
                if len(values) != len(columns):
                    continue
                row = {column: number(value) for column, value in zip(columns, values)}
                old = tables[table].get(row['ID'], {})
                tables[table][row['ID']] = dict(old, **{k: v for k, v in row.items() if v != 'NULL'})


def apply_removals(tables, core, dbc_dir):
    """A record whose last hotfix_data row has status 2 is gone from the client store (the core drops it at load)."""
    hashes = {}
    for table in HOTFIX_TABLES.values():
        with open(os.path.join(dbc_dir, table + '.db2'), 'rb') as handle:
            # WDC5 header: magic, version, 128 bytes of build string, four counts, then the table hash.
            hashes[struct.unpack_from('<I', handle.read(156), 152)[0]] = table
    status = {}
    insert = re.compile(r'(?:INSERT|REPLACE)(?: IGNORE)? INTO `?hotfix_data`? *\(([^)]*)\)\s*VALUES', re.I)
    for path in sorted(glob.glob(os.path.join(core, 'sql', 'custom', 'hotfixes', '*.sql'))):
        text = read_sql(path)
        for match in insert.finditer(text):
            columns = [column.strip(' `\n') for column in match.group(1).split(',')]
            for values in tuples(text, match.end()):
                if len(values) != len(columns):
                    continue
                row = dict(zip(columns, values))
                table = hashes.get(int(row['TableHash'], 0) & 0xffffffff)
                if table:
                    status[(table, int(row['RecordId'], 0))] = int(row['Status'])
    for (table, record), value in status.items():
        if value == 2:
            tables[table].pop(record, None)


def read_trainers(core):
    """({(trainer id, spell id): row}, {trainer id: type}) after replaying the world files in order."""
    spells, types = {}, {}
    pattern = re.compile(
        r'(?:INSERT|REPLACE)(?: IGNORE)? INTO `?(trainer_spell|trainer)`?\s*(?:\(([^)]*)\))?\s*(VALUES|SELECT)'
        r'|DELETE FROM `?(trainer_spell)`? WHERE ([^;]*);'
        r'|UPDATE `?(trainer_spell)`? SET ([^;]*?) WHERE ([^;]*);', re.I)
    select = re.compile(r'\s*DISTINCT `TrainerId`,(.*?)FROM `trainer_spell` WHERE `SpellId` *= *(\d+)', re.I | re.S)

    def ids_of(where, column):
        found = []
        for one, many in re.findall(r'`?%s`? *(?:= *(\d+)|IN *\(([0-9, \n]+)\))' % column, where, re.I):
            found += [int(one)] if one else [int(value) for value in re.findall(r'\d+', many)]
        return set(found)

    def matching(where):
        if re.match(r'\s*\(`TrainerId`, *`SpellId`\) IN', where, re.I):
            return [key for key in ((int(t), int(s)) for t, s in re.findall(r'\((\d+), *(\d+)\)', where)) if key in spells]
        by_spell, by_trainer = ids_of(where, 'SpellId'), ids_of(where, 'TrainerId')
        # The one sub-select form: every trainer that teaches one given spell.
        sub = re.search(r'`TrainerId` IN \(SELECT.*?WHERE `SpellId` *= *(\d+)', where, re.I | re.S)
        if sub:
            taught = int(sub.group(1))
            by_trainer = {trainer for trainer, spell in spells if spell == taught}
            by_spell = ids_of(where[:sub.start()], 'SpellId')
        if not by_spell and not by_trainer:
            return []
        return [key for key in spells
                if (not by_spell or key[1] in by_spell) and (not by_trainer and not sub or key[0] in by_trainer)]

    for path in sorted(glob.glob(os.path.join(core, 'sql', 'custom', 'world', '*.sql'))):
        text = read_sql(path)
        for match in pattern.finditer(text):
            if match.group(1):
                table = match.group(1).lower()
                default = TRAINER_SPELL_COLUMNS if table == 'trainer_spell' else TRAINER_COLUMNS
                columns = [c.strip(' `\n') for c in match.group(2).split(',')] if match.group(2) else default
                if match.group(3).upper() == 'VALUES':
                    rows = [dict(zip(columns, v)) for v in tuples(text, match.end()) if len(v) == len(columns)]
                else:
                    found = select.match(text, match.end())
                    if not found or table != 'trainer_spell':
                        continue
                    constants = [value.strip() for value in found.group(1).split(',')]
                    taught = int(found.group(2))
                    rows = [dict(zip(columns, [str(trainer)] + constants))
                            for trainer in sorted({t for t, s in spells if s == taught})]
                for row in rows:
                    if table == 'trainer':
                        types[int(row['Id'])] = int(row['Type'])
                    elif str(row.get('SpellId', '')).isdigit():
                        spells[(int(row['TrainerId']), int(row['SpellId']))] = {
                            key: number(row.get(key, 0)) for key in
                            ('ReqAbility1', 'ReqAbility2', 'ReqAbility3', 'ReqLevel')}
            elif match.group(4):
                for key in matching(match.group(5)):
                    del spells[key]
            else:
                changes = {name: int(value) for name, value in
                           re.findall(r'`?(ReqAbility[123]|ReqLevel)`? *= *(\d+)', match.group(7))}
                if not changes:
                    continue
                where = match.group(8)
                only_zero = re.search(r'`?ReqLevel`? *= *0\b', where)
                for key in matching(where):
                    if not only_zero or spells[key]['ReqLevel'] == 0:
                        spells[key].update(changes)
    return spells, types


def field(row, *names):
    for name in names:
        if name in row:
            return row[name]
    raise KeyError(names)


def build(tables, trainer_spells, trainer_types):
    name = {r['ID']: r['Name'] for r in tables['SpellName'].values() if r.get('Name')}
    rank_text = {r['ID']: r.get('NameSubtext') or '' for r in tables['Spell'].values()}
    level = {r['SpellID']: r['SpellLevel'] for r in tables['SpellLevels'].values() if r['DifficultyID'] == 0}
    family = {r['SpellID']: (r['SpellClassSet'], [r['SpellClassMask%d' % k] for k in (1, 2, 3, 4)])
              for r in tables['SpellClassOptions'].values()}
    effects = {}
    for r in tables['SpellEffect'].values():
        if r['DifficultyID'] == 0:
            effects.setdefault(r['SpellID'], {})[r['EffectIndex']] = (
                r['Effect'], r['EffectAura'], field(r, 'ImplicitTarget1', 'ImplicitTarget_1'),
                field(r, 'ImplicitTarget2', 'ImplicitTarget_2'))

    def shape(spell):
        found = effects.get(spell, {})
        size = max(found) + 1 if found else 0
        return ' '.join(':'.join(str(v) for v in found.get(i, (0, 0, 0, 0))) for i in range(size))

    class_lines = {}
    for r in tables['SkillRaceClassInfo'].values():
        line = r['SkillID']
        if tables['SkillLine'].get(line, {}).get('CategoryID') != SKILL_CATEGORY_CLASS or r['ClassMask'] <= 0:
            continue
        for cls in range(1, 14):
            if r['ClassMask'] & (1 << (cls - 1)):
                class_lines.setdefault(cls, set()).add(line)
    lines_of = {}
    for r in tables['SkillLineAbility'].values():
        for cls, lines in class_lines.items():
            if r['SkillLine'] in lines and (not r['ClassMask'] or r['ClassMask'] & (1 << (cls - 1))):
                lines_of.setdefault(r['Spell'], set()).add((cls, r['SkillLine']))

    # A trainer teaches the classes that own at least one of its spells (Trainer::GetClassMask).
    classes_of_trainer = {}
    for trainer, spell in trainer_spells:
        classes_of_trainer.setdefault(trainer, set()).update(cls for cls, _ in lines_of.get(spell, ()))
    single = {trainer: next(iter(found)) for trainer, found in classes_of_trainer.items()
              if len(found) == 1 and trainer_types.get(trainer, 0) == 0}

    links = {}
    for r in tables['SkillLineAbility'].values():
        if r['SupercedesSpell'] > 0 and r['Spell'] > 0 and r['SupercedesSpell'] in name and r['Spell'] in name:
            links[('skill', r['SupercedesSpell'], r['Spell'])] = 0
    taught = {}
    for (trainer, spell), row in trainer_spells.items():
        if trainer in single:
            cls = single[trainer]
            taught.setdefault(spell, {})
            taught[spell][cls] = min(row['ReqLevel'], taught[spell].get(cls, 255))
        for key in ('ReqAbility1', 'ReqAbility2', 'ReqAbility3'):
            required = row[key]
            if required and required in name and spell in name:
                pair = ('trainer', required, spell)
                links[pair] = max(links.get(pair, 0), int(trainer in single))

    wanted = set(lines_of) | set(taught)
    wanted |= {spell for _, lower, higher in links for spell in (lower, higher) if lower in wanted or higher in wanted}
    spells = []
    for spell in sorted(wanted):
        if spell not in name:
            continue
        found = re.match(r'Rank (\d+)$', rank_text.get(spell, ''))
        fam, flags = family.get(spell, (0, [0, 0, 0, 0]))
        spells.append([spell, name[spell], int(found.group(1)) if found else 0, level.get(spell, 0), fam,
                       ';'.join(str(flag) for flag in flags), shape(spell),
                       ';'.join('%d:%d' % pair for pair in sorted(lines_of.get(spell, ()))),
                       ';'.join('%d:%d' % pair for pair in sorted(taught.get(spell, {}).items()))])
    known = {row[0] for row in spells}
    link_rows = sorted([source, lower, higher, flag] for (source, lower, higher), flag in links.items()
                       if lower in known and higher in known)
    return spells, link_rows


def write(path, header, rows):
    with open(path, 'w', encoding='utf-8', newline='') as handle:
        handle.write('# Generated by forever/tools/spell_chain_extract.py; do not edit by hand.\n')
        writer = csv.writer(handle, lineterminator='\n')
        writer.writerow(header)
        writer.writerows(rows)


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--core', required=True)
    parser.add_argument('--dbc', required=True)
    parser.add_argument('--out-dir', default=DEFAULT_OUT)
    args = parser.parse_args(argv[1:])
    tables = read_client(args.core, args.dbc)
    apply_hotfixes(tables, args.core)
    apply_removals(tables, args.core, args.dbc)
    spells, links = build(tables, *read_trainers(args.core))
    write(os.path.join(args.out_dir, 'chain-spells.csv'),
          ['id', 'name', 'rank', 'spell_level', 'family', 'flags', 'shape', 'lines', 'trainers'], spells)
    write(os.path.join(args.out_dir, 'chain-links.csv'), ['source', 'lower', 'higher', 'class_trainer'], links)
    print('wrote %d spells and %d links to %s' % (len(spells), len(links), args.out_dir))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
