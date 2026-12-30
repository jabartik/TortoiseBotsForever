#!/usr/bin/env python3
"""Tests for the plan loader and hop input. The native test builds its own mesh."""
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import plan_mesh_holes as mesh


class PlanMeshHoles(unittest.TestCase):
    def test_dump_feeds_consecutive_rows_across_legs(self):
        with tempfile.TemporaryDirectory(dir=HERE) as directory:
            dump = Path(directory) / 'plan.sql'
            dump.write_text(
                "INSERT INTO `ai_dungeon_plan` (`plan`, `map`) VALUES\n('test', 123);\n"
                "INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`) VALUES\n"
                "('test', 1, 0, 'move', 4, 5, 6),\n('test', 0, 6, 'pull', 1, 2, 3),\n"
                "('test', 1, 1, 'rest', 7, 8, 9);\n",
                encoding='utf-8',
            )
            known = Path(directory) / 'known.tsv'
            known.write_text('test\t0:6\t1:0\t1,2,3\t4,5,6\t2026-12-25\tFull run passed\n', encoding='utf-8')
            with patch.object(mesh.subprocess, 'run') as run:
                run.return_value.returncode = 0
                self.assertEqual(mesh.main([
                    '--dump-plan', str(dump), '--mmaps', directory, '--checker', 'checker', '--known', str(known),
                ]), 0)
                self.assertEqual(run.call_args.args[0], ['checker', directory])
                self.assertEqual(run.call_args.kwargs['input'].splitlines(), [
                    '123 test 0:6 1:0 1.0 2.0 3.0 4.0 5.0 6.0\t2026-12-25\tFull run passed',
                    '123 test 1:0 1:1 4.0 5.0 6.0 7.0 8.0 9.0',
                ])

    def test_changed_point_does_not_inherit_a_known_hop(self):
        steps = {(0, 1): dict(x=1.0, y=2.0, z=3.0), (0, 2): dict(x=4.0, y=5.0, z=7.0)}
        known = {('test', '0:1', '0:2', (1.0, 2.0, 3.0), (4.0, 5.0, 6.0)): ('2026-12-25', 'Full run passed')}
        self.assertEqual(list(mesh.hop_lines('test', 123, steps, known)), ['123 test 0:1 0:2 1.0 2.0 3.0 4.0 5.0 7.0'])


if __name__ == '__main__':
    unittest.main()
