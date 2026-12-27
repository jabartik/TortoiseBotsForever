#!/usr/bin/env python3
"""Tests for the offline Varrox area-radius source check."""
from contextlib import redirect_stderr, redirect_stdout
import io
from pathlib import Path
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import varrox_area as area

EFFECT_HEADER = (
    'SpellID\tDifficultyID\tEffectIndex\tEffect\tImplicitTarget1\tImplicitTarget2\t'
    'EffectRadiusIndex1\tEffectRadiusIndex2'
)
RADIUS_HEADER = 'ID\tRadius\tRadiusPerLevel\tRadiusMin\tRadiusMax'


def effect_row(spell=1246364, difficulty=0, index=0, effect=2, t1=16, t2=0, r1=7, r2=0, extra=()):
    fields = [spell, difficulty, index, effect, t1, t2, r1, r2, *extra]
    return '\t'.join(str(field) for field in fields)


def radius_row(rid=7, radius='12', per_level='0', minimum='0', maximum='12', extra=()):
    fields = [rid, radius, per_level, minimum, maximum, *extra]
    return '\t'.join(str(field) for field in fields)


def table(header, *rows):
    return '\n'.join((header, *rows)) + '\n'


class VarroxAreaTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=Path(__file__).parent)
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)

    def run_cli(self, effects, radii, effect_header=EFFECT_HEADER, radius_header=RADIUS_HEADER):
        paths = []
        for name, text in (('effects.tsv', effects), ('radii.tsv', radii)):
            path = self.folder / name
            path.write_text(text, encoding='utf-8')
            paths.append(path)
        return self.report(paths[0], paths[1])

    def report(self, *paths):
        out, err = io.StringIO(), io.StringIO()
        argv = []
        for flag, path in zip(('--effects', '--radii'), paths):
            argv.extend((flag, str(path)))
        with redirect_stdout(out), redirect_stderr(err):
            try:
                code = area.main(argv)
            except SystemExit as exc:
                code = exc.code
        return code, out.getvalue().splitlines(), err.getvalue()

    def test_each_area_slot_uses_its_own_radius_id(self):
        # The two slots carry different radius ids; only the enemy-area slot supplies the number.
        cases = (
            ((0, 16, 900, 7), 7, '12'),
            ((15, 1, 7, 900), 7, '12'),
        )
        for (t1, t2, r1, r2), used, radius in cases:
            with self.subTest(t1=t1, t2=t2):
                effects = table(EFFECT_HEADER, effect_row(t1=t1, t2=t2, r1=r1, r2=r2))
                radii = table(
                    RADIUS_HEADER,
                    radius_row(7, radius, '0', '0', radius),
                    radius_row(900, '99', '0', '0', '99'),
                )
                code, lines, err = self.run_cli(effects, radii)
                self.assertEqual((code, err), (0, ''))
                self.assertEqual(len(lines), 2)
                self.assertIn('spell 1246364', lines[0])
                self.assertIn(f'radius id {used}', lines[0])
                self.assertIn('Radius=12 RadiusPerLevel=0 RadiusMin=0 RadiusMax=12', lines[0])
                self.assertEqual(lines[1], 'STATIC BASE RADIUS 12 yd')

    def test_target_slot_and_radius_id_are_reported(self):
        effects = table(EFFECT_HEADER, effect_row(index=1, t1=0, t2=16, r1=8, r2=7))
        radii = table(RADIUS_HEADER, radius_row(7, '12.5', '0', '0', '12.5'))
        code, lines, _ = self.run_cli(effects, radii)
        self.assertEqual(code, 0)
        self.assertIn('effect 1', lines[0])
        self.assertIn('target slot 2', lines[0])
        self.assertIn('target 16', lines[0])
        self.assertIn('radius id 7', lines[0])
        self.assertEqual(lines[1], 'STATIC BASE RADIUS 12.5 yd')

    def test_second_slot_zero_radius_falls_back_to_first(self):
        effects = table(EFFECT_HEADER, effect_row(index=0, t1=1, t2=16, r1=7, r2=0))
        radii = table(RADIUS_HEADER, radius_row(7, '12', '0', '0', '12'))
        code, lines, _ = self.run_cli(effects, radii)
        self.assertEqual(code, 0)
        self.assertIn('radius id 7', lines[0])
        self.assertEqual(lines[1], 'STATIC BASE RADIUS 12 yd')

    def test_first_slot_zero_radius_does_not_fall_back(self):
        effects = table(EFFECT_HEADER, effect_row(index=0, t1=15, t2=1, r1=0, r2=7))
        radii = table(RADIUS_HEADER, radius_row(7, '12', '0', '0', '12'))
        code, lines, _ = self.run_cli(effects, radii)
        self.assertEqual(code, 3)
        self.assertEqual(len(lines), 1)
        self.assertIn('NOT CHECKED', lines[0])
        self.assertIn('missing radius id', lines[0])

    def test_missing_radius_record(self):
        effects = table(EFFECT_HEADER, effect_row(t1=16, t2=0, r1=99, r2=0))
        radii = table(RADIUS_HEADER, radius_row(7, '12', '0', '0', '12'))
        code, lines, _ = self.run_cli(effects, radii)
        self.assertEqual(code, 3)
        self.assertIn('NOT CHECKED', lines[0])
        self.assertIn('missing radius record', lines[0])
        self.assertIn('99', lines[0])

    def test_missing_radius_id_after_fallback(self):
        effects = table(EFFECT_HEADER, effect_row(t1=1, t2=16, r1=0, r2=0))
        radii = table(RADIUS_HEADER, radius_row(7, '12', '0', '0', '12'))
        code, lines, _ = self.run_cli(effects, radii)
        self.assertEqual(code, 3)
        self.assertIn('NOT CHECKED', lines[0])
        self.assertIn('missing radius id', lines[0])

    def test_level_dependent_radius_is_not_a_static_base(self):
        effects = table(EFFECT_HEADER, effect_row(t1=16, r1=7))
        radii = table(RADIUS_HEADER, radius_row(7, '12', '2', '0', '12'))
        code, lines, _ = self.run_cli(effects, radii)
        self.assertEqual(code, 3)
        self.assertIn('NOT CHECKED', lines[0])
        self.assertIn('level-dependent', lines[0])
        self.assertIn('RadiusPerLevel=2', lines[0])

    def test_radius_must_match_max_and_be_positive(self):
        cases = (
            (radius_row(7, '5', '0', '0', '12'), 'not static'),
            (radius_row(7, '0', '0', '0', '0'), 'not positive'),
        )
        for row, reason in cases:
            with self.subTest(row=row):
                effects = table(EFFECT_HEADER, effect_row(t1=16, r1=7))
                radii = table(RADIUS_HEADER, row)
                code, lines, _ = self.run_cli(effects, radii)
                self.assertEqual(code, 3)
                self.assertIn('NOT CHECKED', lines[0])
                self.assertIn(reason, lines[0])

    def test_two_area_slots_are_ambiguous(self):
        effects = table(EFFECT_HEADER, effect_row(index=1, t1=15, t2=16, r1=7, r2=8))
        radii = table(
            RADIUS_HEADER,
            radius_row(7, '12', '0', '0', '12'),
            radius_row(8, '20', '0', '0', '20'),
        )
        code, lines, _ = self.run_cli(effects, radii)
        self.assertEqual(code, 3)
        self.assertIn('NOT CHECKED', lines[0])
        self.assertIn('ambiguous', lines[0])
        self.assertIn('slot 1', lines[0])
        self.assertIn('slot 2', lines[0])

    def test_two_area_effects_are_ambiguous_and_sorted(self):
        rows = (
            effect_row(index=2, t1=0, t2=16, r1=0, r2=8),
            effect_row(index=1, t1=15, t2=0, r1=7, r2=0),
        )
        radii = table(
            RADIUS_HEADER,
            radius_row(7, '12', '0', '0', '12'),
            radius_row(8, '20', '0', '0', '20'),
        )
        outputs = set()
        for order in (rows, tuple(reversed(rows))):
            code, lines, _ = self.run_cli(table(EFFECT_HEADER, *order), radii)
            self.assertEqual(code, 3)
            self.assertIn('ambiguous', lines[0])
            self.assertLess(lines[0].index('effect 1'), lines[0].index('effect 2'))
            outputs.add(tuple(lines))
        self.assertEqual(len(outputs), 1)

    def test_conflicting_duplicates_are_rejected(self):
        cases = (
            (
                table(EFFECT_HEADER, effect_row(t1=16, r1=7), effect_row(t1=16, r1=8)),
                table(RADIUS_HEADER, radius_row(7, '12', '0', '0', '12'),
                      radius_row(8, '20', '0', '0', '20')),
                'conflicting duplicate',
            ),
            (
                table(EFFECT_HEADER, effect_row(t1=16, r1=7)),
                table(RADIUS_HEADER, radius_row(7, '12', '0', '0', '12'),
                      radius_row(7, '13', '0', '0', '13')),
                'conflicting duplicate',
            ),
        )
        for effects, radii, reason in cases:
            with self.subTest(reason=reason):
                code, lines, err = self.run_cli(effects, radii)
                self.assertEqual(code, 2)
                self.assertEqual(lines, [])
                self.assertIn(reason, err)

    def test_identical_duplicates_are_accepted(self):
        effects = table(EFFECT_HEADER, effect_row(t1=16, r1=7), effect_row(t1=16, r1=7))
        radii = table(RADIUS_HEADER, radius_row(7, '12', '0', '0', '12'),
                      radius_row(7, '12.0', '0', '0', '12.0'))
        code, lines, err = self.run_cli(effects, radii)
        self.assertEqual((code, err), (0, ''))
        self.assertEqual(lines[-1], 'STATIC BASE RADIUS 12 yd')

    def test_malformed_input_is_rejected(self):
        cases = (
            ('header', table('SpellID\tEffectIndex', effect_row(t1=16)), table(RADIUS_HEADER, radius_row())),
            ('fields', table(EFFECT_HEADER, '1246364\t0\t0'), table(RADIUS_HEADER, radius_row())),
            ('integer', table(EFFECT_HEADER, effect_row(spell='abc')), table(RADIUS_HEADER, radius_row())),
            ('number', table(EFFECT_HEADER, effect_row(t1=16, r1=7)),
             table(RADIUS_HEADER, radius_row(7, 'NaN', '0', '0', '12'))),
            ('negative', table(EFFECT_HEADER, effect_row(t1=16, r1=7)),
             table(RADIUS_HEADER, radius_row(7, '12', '-1', '0', '12'))),
        )
        for name, effects, radii in cases:
            with self.subTest(name=name):
                code, lines, err = self.run_cli(effects, radii)
                self.assertEqual(code, 2)
                self.assertEqual(lines, [])
                self.assertIn('ERROR', err)

    def test_missing_file_is_rejected(self):
        effects = self.folder / 'effects.tsv'
        radii = self.folder / 'radii.tsv'
        effects.write_text(table(EFFECT_HEADER, effect_row(t1=16, r1=7)), encoding='utf-8')
        code, lines, err = self.report(effects, radii)
        self.assertEqual(code, 2)
        self.assertEqual(lines, [])
        self.assertIn('ERROR', err)

    def test_unrelated_spell_rows_are_ignored(self):
        effects = table(
            EFFECT_HEADER,
            effect_row(spell=1246456, t1=15, t2=16, r1=8, r2=9),
            effect_row(spell=1246364, difficulty=1, t1=15, r1=8),
            effect_row(spell=1246364, effect=3, t1=15, r1=8),
            effect_row(spell=1246364, index=1, t1=16, r1=7),
        )
        radii = table(
            RADIUS_HEADER,
            radius_row(7, '12', '0', '0', '12'),
            radius_row(8, '99', '0', '0', '99'),
            radius_row(9, '77', '0', '0', '77'),
        )
        code, lines, _ = self.run_cli(effects, radii)
        self.assertEqual(code, 0)
        self.assertIn('radius id 7', lines[0])
        self.assertEqual(lines[1], 'STATIC BASE RADIUS 12 yd')

    def test_aura_marker_row_alone_is_not_the_damage_spell(self):
        effects = table(EFFECT_HEADER, effect_row(spell=1246456, t1=16, r1=7))
        radii = table(RADIUS_HEADER, radius_row(7, '12', '0', '0', '12'))
        code, lines, _ = self.run_cli(effects, radii)
        self.assertEqual(code, 3)
        self.assertIn('NOT CHECKED', lines[0])
        self.assertIn('missing effect', lines[0])
        self.assertIn('1246364', lines[0])

    def test_forty_yard_selector_cannot_enter_the_calculation(self):
        # A selector column of 40 on the export row is not a radius input.
        extra_header = EFFECT_HEADER + '\tSelectorRange'
        effects = table(extra_header, effect_row(t1=16, r1=7, extra=(40,)))
        radii = table(RADIUS_HEADER, radius_row(7, '12', '0', '0', '12'))
        code, lines, _ = self.run_cli(effects, radii)
        self.assertEqual(code, 0)
        self.assertEqual(lines[-1], 'STATIC BASE RADIUS 12 yd')
        self.assertNotIn('40', '\n'.join(lines))
        # Without a radius id, the selector range does not stand in for one.
        effects = table(extra_header, effect_row(t1=16, r1=0, r2=0, extra=(40,)))
        code, lines, _ = self.run_cli(effects, radii)
        self.assertEqual(code, 3)
        self.assertIn('missing radius id', lines[0])
        self.assertNotIn('40', '\n'.join(lines))

    def test_output_is_stable_when_unrelated_rows_are_reordered(self):
        effects = table(
            EFFECT_HEADER,
            effect_row(spell=1246456, index=5, t1=15, r1=8),
            effect_row(spell=1246364, index=1, t1=16, r1=7),
            effect_row(spell=999, index=0, t1=16, r1=9),
        )
        radii = table(
            RADIUS_HEADER,
            radius_row(9, '77', '0', '0', '77'),
            radius_row(7, '12', '0', '0', '12'),
            radius_row(8, '99', '0', '0', '99'),
        )
        lines_a = effects.splitlines()
        lines_r = radii.splitlines()
        effects_reordered = '\n'.join((lines_a[0], lines_a[3], lines_a[1], lines_a[2])) + '\n'
        radii_reordered = '\n'.join((lines_r[0], lines_r[2], lines_r[3], lines_r[1])) + '\n'
        first = self.run_cli(effects, radii)
        second = self.run_cli(effects_reordered, radii_reordered)
        self.assertEqual(first, second)
        self.assertEqual(first[0], 0)

    def test_help_shows_headers_and_synthetic_example(self):
        out = io.StringIO()
        with redirect_stdout(out):
            with self.assertRaises(SystemExit) as raised:
                area.main(['--help'])
        self.assertEqual(raised.exception.code, 0)
        text = out.getvalue()
        for word in ('SpellID', 'DifficultyID', 'EffectIndex', 'ImplicitTarget1',
                     'EffectRadiusIndex2', 'RadiusPerLevel', 'RadiusMax', '1246364', 'STATIC BASE RADIUS'):
            self.assertIn(word, text)


if __name__ == '__main__':
    unittest.main()
