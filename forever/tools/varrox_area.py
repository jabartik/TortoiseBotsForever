#!/usr/bin/env python3
"""Report a static base radius for Varrox's damage spell from local spell exports.

The check is read-only and needs no world database. It reads UTF-8 tab-separated exports of spell
effects and spell radii, checks damage spell 1246364 at DifficultyID 0 and Effect 2, and looks at
its enemy-area target slots 15 (source area enemy) and 16 (destination area enemy).
"""
import argparse
from decimal import Decimal, InvalidOperation
from pathlib import Path
import sys

SPELL_ID = 1246364
AURA_MARKER = 1246456
DIFFICULTY_ID = 0
DAMAGE_EFFECT = 2
ENEMY_AREA_TARGETS = (15, 16)
EFFECT_HEADERS = (
    'SpellID', 'DifficultyID', 'EffectIndex', 'Effect', 'ImplicitTarget1', 'ImplicitTarget2',
    'EffectRadiusIndex1', 'EffectRadiusIndex2',
)
RADIUS_HEADERS = ('ID', 'Radius', 'RadiusPerLevel', 'RadiusMin', 'RadiusMax')
RADIUS_FIELDS = ('Radius', 'RadiusPerLevel', 'RadiusMin', 'RadiusMax')
SLOTS = (
    (1, 'ImplicitTarget1', 'EffectRadiusIndex1'),
    (2, 'ImplicitTarget2', 'EffectRadiusIndex2'),
)

EPILOG = (
    'Exit codes: 0 for a static base radius, 2 for bad input, 3 for missing or insufficient source evidence.\n'
    '\n'
    'Effects export header:\n'
    '  SpellID  DifficultyID  EffectIndex  Effect  ImplicitTarget1  ImplicitTarget2  '
    'EffectRadiusIndex1  EffectRadiusIndex2\n'
    'Radii export header:\n'
    '  ID  Radius  RadiusPerLevel  RadiusMin  RadiusMax\n'
    'Extra columns are allowed. When the second slot has radius id zero, its lookup uses the first '
    'slot\'s radius id, as the core does.\n'
    'A static base radius is source evidence only, not a movement override.\n'
    '\n'
    'Synthetic example (tab-separated):\n'
    '  effects.tsv:\n'
    '    SpellID\tDifficultyID\tEffectIndex\tEffect\tImplicitTarget1\tImplicitTarget2\t'
    'EffectRadiusIndex1\tEffectRadiusIndex2\n'
    '    1246364\t0\t1\t2\t16\t0\t7\t0\n'
    '  radii.tsv:\n'
    '    ID\tRadius\tRadiusPerLevel\tRadiusMin\tRadiusMax\n'
    '    7\t12\t0\t0\t12\n'
    '  prints:\n'
    '    spell 1246364 damage effect 1 target slot 1 target 16 radius id 7: '
    'Radius=12 RadiusPerLevel=0 RadiusMin=0 RadiusMax=12\n'
    '    STATIC BASE RADIUS 12 yd\n'
)


class InputError(Exception):
    """The export files cannot be read as the required tables."""


def build_parser():
    parser = argparse.ArgumentParser(
        description=(
            f'Check local spell exports for a static base radius on damage spell {SPELL_ID} '
            f'(DifficultyID 0, Effect {DAMAGE_EFFECT}) at enemy-area targets 15 or 16. '
            f'The aura marker {AURA_MARKER} is a different spell and is not checked here. '
            'No world database is read and nothing is downloaded.'
        ),
        epilog=EPILOG,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument('--effects', required=True, metavar='FILE', help='spell effects TSV export')
    parser.add_argument('--radii', required=True, metavar='FILE', help='spell radii TSV export')
    return parser


def dec_text(value):
    text = format(value.normalize(), 'f')
    return '0' if text == '-0' else text


def read_table(path, required):
    try:
        text = Path(path).read_text(encoding='utf-8')
    except (OSError, UnicodeDecodeError) as exc:
        raise InputError(f'{path}: {exc}') from exc
    lines = [(number, line) for number, line in enumerate(text.splitlines(), 1) if line.strip()]
    if not lines:
        raise InputError(f'{path}: empty file')
    header_number, header_line = lines[0]
    headers = [name.strip() for name in header_line.split('\t')]
    if len(set(headers)) != len(headers):
        raise InputError(f'{path}:{header_number}: duplicate column name')
    missing = [name for name in required if name not in headers]
    if missing:
        raise InputError(f'{path}:{header_number}: missing header {", ".join(missing)}')
    index = {name: headers.index(name) for name in required}
    rows = []
    for number, line in lines[1:]:
        fields = line.split('\t')
        if len(fields) != len(headers):
            raise InputError(f'{path}:{number}: expected {len(headers)} fields, got {len(fields)}')
        rows.append((f'{path}:{number}', {name: fields[index[name]].strip() for name in required}))
    return rows


def parse_int(value, where, name):
    try:
        number = int(value, 10)
    except ValueError:
        raise InputError(f'{where}: {name} is not an integer: {value!r}') from None
    if number < 0:
        raise InputError(f'{where}: {name} must be nonnegative: {value!r}')
    return number


def parse_number(value, where, name):
    try:
        number = Decimal(value)
    except InvalidOperation:
        raise InputError(f'{where}: {name} is not a number: {value!r}') from None
    if not number.is_finite() or number < 0:
        raise InputError(f'{where}: {name} must be finite and nonnegative: {value!r}')
    return number


def load_effects(path):
    rows = {}
    for where, values in read_table(path, EFFECT_HEADERS):
        row = {}
        for name in EFFECT_HEADERS:
            row[name] = parse_int(values[name], where, name)
        key = (row['SpellID'], row['DifficultyID'], row['EffectIndex'])
        content = (
            row['Effect'], row['ImplicitTarget1'], row['ImplicitTarget2'],
            row['EffectRadiusIndex1'], row['EffectRadiusIndex2'],
        )
        if key in rows and rows[key] != row:
            raise InputError(
                f'{where}: conflicting duplicate effect row for spell {key[0]} '
                f'difficulty {key[1]} effect index {key[2]}')
        if key not in rows:
            rows[key] = row
    return rows


def load_radii(path):
    rows = {}
    for where, values in read_table(path, RADIUS_HEADERS):
        radius_id = parse_int(values['ID'], where, 'ID')
        content = tuple(parse_number(values[name], where, name) for name in RADIUS_FIELDS)
        row = dict(zip(RADIUS_FIELDS, content))
        if radius_id in rows and rows[radius_id] != row:
            raise InputError(f'{where}: conflicting duplicate radius row for id {radius_id}')
        if radius_id not in rows:
            rows[radius_id] = row
    return rows


def evaluate(effects, radii):
    matches = sorted(
        (row for row in effects.values()
         if row['SpellID'] == SPELL_ID and row['DifficultyID'] == DIFFICULTY_ID
         and row['Effect'] == DAMAGE_EFFECT),
        key=lambda row: row['EffectIndex'],
    )
    if not matches:
        return 3, [
            f'NOT CHECKED missing effect: no spell {SPELL_ID} difficulty {DIFFICULTY_ID} '
            f'damage effect {DAMAGE_EFFECT} row']
    candidates = []
    for row in matches:
        for slot, target_key, radius_key in SLOTS:
            if row[target_key] in ENEMY_AREA_TARGETS:
                candidates.append((row['EffectIndex'], slot, row[target_key], row[radius_key], row))
    candidates.sort(key=lambda item: (item[0], item[1]))
    if not candidates:
        return 3, [
            f'NOT CHECKED missing target: spell {SPELL_ID} difficulty {DIFFICULTY_ID} '
            f'damage effect {DAMAGE_EFFECT} has no enemy-area target 15 or 16']
    if len(candidates) > 1:
        detail = '; '.join(
            f'effect {effect} slot {slot} target {target} radius id {radius_id}'
            for effect, slot, target, radius_id, _ in candidates)
        return 3, [f'NOT CHECKED ambiguous: {len(candidates)} enemy-area slots: {detail}']
    effect_index, slot, target, radius_id, row = candidates[0]
    if slot == 2 and radius_id == 0:
        radius_id = row['EffectRadiusIndex1']
    context = f'effect {effect_index} slot {slot} target {target}'
    if radius_id == 0:
        return 3, [f'NOT CHECKED missing radius id: damage spell {SPELL_ID} {context}']
    entry = radii.get(radius_id)
    if entry is None:
        return 3, [f'NOT CHECKED missing radius record: radius id {radius_id} ({context})']
    reasons = []
    if entry['RadiusPerLevel'] != 0:
        reasons.append(f'level-dependent RadiusPerLevel={dec_text(entry["RadiusPerLevel"])}')
    if entry['Radius'] <= 0:
        reasons.append(f'not positive Radius={dec_text(entry["Radius"])}')
    if entry['Radius'] != entry['RadiusMax']:
        reasons.append(
            f'not static Radius={dec_text(entry["Radius"])} RadiusMax={dec_text(entry["RadiusMax"])}')
    if reasons:
        return 3, [f'NOT CHECKED {"; ".join(reasons)} (radius id {radius_id}, {context})']
    detail = (
        f'spell {SPELL_ID} damage effect {effect_index} target slot {slot} target {target} '
        f'radius id {radius_id}: Radius={dec_text(entry["Radius"])} '
        f'RadiusPerLevel={dec_text(entry["RadiusPerLevel"])} '
        f'RadiusMin={dec_text(entry["RadiusMin"])} '
        f'RadiusMax={dec_text(entry["RadiusMax"])}')
    return 0, [detail, f'STATIC BASE RADIUS {dec_text(entry["Radius"])} yd']


def main(argv=None):
    args = build_parser().parse_args(argv)
    try:
        effects = load_effects(args.effects)
        radii = load_radii(args.radii)
    except InputError as exc:
        print(f'ERROR: {exc}', file=sys.stderr)
        return 2
    code, lines = evaluate(effects, radii)
    for line in lines:
        print(line)
    return code


if __name__ == '__main__':
    sys.exit(main())
