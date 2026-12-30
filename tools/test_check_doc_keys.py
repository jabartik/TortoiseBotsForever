#!/usr/bin/env python3
"""Run with python3 -m unittest tools/test_check_doc_keys.py."""

from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
import tempfile
import unittest

from tools.check_doc_keys import main


TABLE = '| Key | Default | Meaning |\n| --- | --- | --- |\n'


class DocKeysTest(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)
        self.write('forever/conf/tortoisebots.conf.dist', '')
        self.write('forever/conf/aiplayerbot.conf.dist', '')
        self.write('forever/data/doc-keys-without-effect.tsv', '')

    def write(self, path, content):
        path = self.root / path
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content, encoding='utf-8')

    def check(self, status, *lines, skipped=0, list_rows=False):
        output = StringIO()
        with redirect_stdout(output):
            self.assertEqual(main(self.root, list_rows=list_rows), status)
        self.assertEqual(output.getvalue().splitlines(), [*lines, f'{skipped} setting rows had no default to compare'])

    def test_exists_for_live_commented_and_listed_keys(self):
        self.write('forever/conf/aiplayerbot.conf.dist', 'AiPlayerbot.Live = 1\n# AiPlayerbot.Computed =\n')
        self.write('forever/data/doc-keys-without-effect.tsv', 'AiPlayerbot.Old\tThe old option is ignored.\n')
        self.write('docs/play/guide.md', '`AiPlayerbot.Live` and AiPlayerbot.Computed.\n`AiPlayerbot.Old` does nothing.\n')
        self.check(0)

    def test_unknown_reference_and_stale_exception(self):
        self.write('forever/conf/aiplayerbot.conf.dist', '# AiPlayerbot.Restored = 1\n')
        self.write('forever/data/doc-keys-without-effect.tsv', 'AiPlayerbot.Restored\tThe option was removed.\n')
        self.write('docs/play/guide.md', '`AiPlayerbot.Typo` and `AiPlayerbot.Typo`.\n')
        self.check(1, 'docs/play/guide.md:1: AiPlayerbot.Typo is missing from the shipped templates.',
                   'forever/data/doc-keys-without-effect.tsv:1: AiPlayerbot.Restored ships again.')

    def test_exception_requires_reason(self):
        self.write('forever/data/doc-keys-without-effect.tsv', 'AiPlayerbot.Old\t\n')
        self.check(1, 'forever/data/doc-keys-without-effect.tsv:1: Each entry needs a full key and a reason.')

    def test_description_can_be_a_sentence_or_a_row(self):
        self.write('forever/conf/tortoisebots.conf.dist',
                   'TortoiseBots.Foo = 0\n# TortoiseBots.Bar = 1\nTortoiseBots.Baz = 2\nLogger.tortoisebots = 3\n')
        self.write('docs/server/settings/example.md', 'Set `TortoiseBots.Foo` to turn it on.\n\n'
                   + TABLE + '| `TortoiseBots.Bar` | `1` | Turns it on. |\n\n'
                   '### `TortoiseBots.Baz`\nControls the range.\n')
        self.check(1, 'forever/conf/tortoisebots.conf.dist:4: Logger.tortoisebots needs a description in docs/server.')
        self.write('docs/server/logs.md', TABLE + '| `Logger.tortoisebots` | 3 | Sets the log level. |\n')
        self.check(0)

    def test_every_run_key_needs_a_row_in_the_configuration_page(self):
        self.write('forever/conf/tortoisebots.conf.dist',
                   'TortoiseBots.Run.Foo = 0\n# TortoiseBots.Run.Bar = 1\nTortoiseBots.Other = 2\n')
        described = '`TortoiseBots.Run.Bar` and `TortoiseBots.Other` turn things on.\n\n'
        self.write('docs/server/configuration.md', described + TABLE + '| `TortoiseBots.Run.Foo` | `0` | On. |\n')
        self.check(1, 'forever/conf/tortoisebots.conf.dist:2: TortoiseBots.Run.Bar needs a table row in '
                   'docs/server/configuration.md.')
        self.write('docs/server/configuration.md', described + TABLE + '| `TortoiseBots.Run.Foo` | `0` | On. |\n'
                   '| `TortoiseBots.Run.Bar` | `1` | On. |\n')
        self.check(0)

    def test_bold_reference_and_a_plain_key_in_a_sentence(self):
        self.write('docs/play/guide.md', '**AiPlayerbot.Typo** does nothing.\n')
        self.check(1, 'docs/play/guide.md:1: AiPlayerbot.Typo is missing from the shipped templates.')

    def test_player_docs_and_examples_do_not_replace_a_server_description(self):
        self.write('forever/conf/tortoisebots.conf.dist', 'TortoiseBots.Foo = 0\n')
        self.write('docs/play/guide.md', '`TortoiseBots.Foo` turns it on.\n')
        self.write('docs/server/guide.md', '# `TortoiseBots.Foo`\n\n```ini\nTortoiseBots.Foo = 0\n```\n')
        self.check(1, 'forever/conf/tortoisebots.conf.dist:1: TortoiseBots.Foo needs a description in docs/server.')

    def test_rows_can_repeat_across_pages_with_the_same_default(self):
        self.write('forever/conf/tortoisebots.conf.dist', 'TortoiseBots.Foo = 1\n')
        row = '| [`TortoiseBots.Foo`](#foo) | `1` | Turns it on. |\n'
        self.write('docs/server/guide.md', TABLE + row)
        self.write('docs/play/guide.md', TABLE + row)
        self.check(0)
        self.write('docs/server/guide.md', TABLE + row + '\n' + TABLE + row)
        self.check(1, 'docs/server/guide.md:7: TortoiseBots.Foo already has a table row on line 3.')

    def test_default_column_and_commented_assignments(self):
        self.write('forever/conf/aiplayerbot.conf.dist',
                   'AiPlayerbot.Foo = 1\n# AiPlayerbot.Foo = 2\n# AiPlayerbot.Bar = "some text"\n'
                   '# AiPlayerbot.Computed =\nAiPlayerbot.Empty = ""\n')
        self.write('docs/play/guide.md', '| Key | Proof value | Shipped default | Note |\n| --- | --- | --- | --- |\n'
                   '| `AiPlayerbot.Foo` | 0 | 1 | Works. |\n| `AiPlayerbot.Bar` | other | `some text` | Works. |\n'
                   '| `AiPlayerbot.Computed` | 0 | unset (computed at startup) | Works. |\n'
                   '| `AiPlayerbot.Empty` | other | *(empty)* | Works. |\n')
        self.check(0)
        self.write('docs/server/guide.md', TABLE + '| `AiPlayerbot.Bar` | `other` | Text. |\n')
        self.check(1, "docs/server/guide.md:3: AiPlayerbot.Bar has default 'other' but ships as 'some text'.")

    def test_unrecognized_default_headers_are_reported_without_faults(self):
        self.write('forever/conf/aiplayerbot.conf.dist', 'AiPlayerbot.Foo = 1\n')
        for header in ('Standard', 'Value'):
            with self.subTest(header=header):
                self.write('docs/play/guide.md', TABLE.replace('Default', header) + '| `AiPlayerbot.Foo` | 0 | Test. |\n')
                self.check(0, skipped=1)
                self.check(0, 'docs/play/guide.md:3: no default to compare', skipped=1, list_rows=True)

    def test_grouped_row_reports_unknown_short_keys_and_allows_plain_words(self):
        self.write('forever/conf/aiplayerbot.conf.dist', 'AiPlayerbot.A = 0\n')
        self.write('docs/play/guide.md', TABLE + '| `AiPlayerbot.A` / `Typo` / `wrong.Option` / on / off | 0 | Test. |\n')
        self.check(1, 'docs/play/guide.md:3: unknown setting Typo in a grouped row',
                   'docs/play/guide.md:3: unknown setting wrong.Option in a grouped row')

    def test_standalone_unknown_keys_in_a_table(self):
        self.write('forever/conf/aiplayerbot.conf.dist', 'Logger.bots = 3\n')
        self.write('docs/play/guide.md', TABLE + '| `AiPlayerbot.Typo` | 1 | Test. |\n'
                   '| `TortoiseBots.Typo` | 1 | Test. |\n| [`Logger.typo`](#logs) | 3 | Test. |\n')
        self.check(1, 'docs/play/guide.md:3: AiPlayerbot.Typo is missing from the shipped templates.',
                   'docs/play/guide.md:4: TortoiseBots.Typo is missing from the shipped templates.',
                   'docs/play/guide.md:5: Logger.typo is missing from the shipped templates.')

    def test_grouped_row_reports_unknown_key_with_a_shipped_prefix(self):
        self.write('forever/conf/aiplayerbot.conf.dist', 'Logger.bots = 3\n')
        self.write('docs/play/guide.md', TABLE + '| `Logger.bots` / `Logger.typo` | 3 | Test. |\n')
        self.check(1, 'docs/play/guide.md:3: Logger.typo is missing from the shipped templates.')

    def test_command_and_filename_rows_are_ignored(self):
        self.write('forever/conf/aiplayerbot.conf.dist', 'Logger.bots = 3\n')
        self.write('docs/play/guide.md', TABLE.replace('Key', 'Command')
                   + '| `.bot follow` | | Test. |\n| `Logger status` | | Test. |\n\n'
                   + TABLE.replace('Key', 'File') + '| `aiplayerbot.conf.dist` | | Test. |\n')
        self.check(0)

    def test_additional_namespace_can_have_an_exception(self):
        self.write('forever/conf/aiplayerbot.conf.dist', 'Logger.bots = 3\n')
        self.write('forever/data/doc-keys-without-effect.tsv', 'Logger.old\tThe option was removed.\n')
        self.write('docs/play/guide.md', TABLE + '| `Logger.old` | 3 | Test. |\n')
        self.check(0)

    def test_unknown_key_in_a_developer_page(self):
        self.write('docs/developers/guide.md', TABLE + '| `AiPlayerbot.Typo` | 1 | Test. |\n')
        self.check(1, 'docs/developers/guide.md:3: AiPlayerbot.Typo is missing from the shipped templates.')

    def test_each_key_in_a_group_needs_a_matching_default(self):
        self.write('forever/conf/aiplayerbot.conf.dist', 'AiPlayerbot.A = 0\nAiPlayerbot.B = 1\nAiPlayerbot.C = 2\n')
        self.write('docs/server/guide.md', TABLE + '| `AiPlayerbot.A` / `B` / `C` | 0 / 1 | Changes ranges. |\n')
        self.check(1, 'docs/server/guide.md:3: Give a default for each setting in this row.')

    def test_prefix_wildcard_numbered_keys_and_generated_page(self):
        self.write('forever/conf/aiplayerbot.conf.dist', 'AiPlayerbot.GearProgressionSystem.1.2.3.4 = 123\n')
        self.write('forever/conf/tortoisebots.conf.dist', 'TortoiseBots.Run.First = 1\nTortoiseBots.Run.Last = 2\n')
        self.write('docs/server/config-keys.md', 'AiPlayerbot.GeneratedOnly\n')
        self.write('docs/server/guide.md', 'Use `TortoiseBots.Run` or `AiPlayerbot.Legacy*` for the family.\n'
                   '`AiPlayerbot.GearProgressionSystem.1.2.3.4` selects the item.\n\n'
                   + TABLE.replace('Key', 'Key (`TortoiseBots.Run.`)')
                   + '| `TortoiseBots.Run.First` / `.Last` | `1 / 2` | Turns it on. |\n')
        self.check(0)
        self.write('docs/play/guide.md', '`AiPlayerbot.GearProgressionSystem.1.2.3.5` selects the item.\n')
        self.check(1, 'docs/play/guide.md:1: AiPlayerbot.GearProgressionSystem.1.2.3.5 '
                   'is missing from the shipped templates.')

    def test_install_update_table_checks_current_defaults_and_allows_removed_keys(self):
        self.write('forever/conf/aiplayerbot.conf.dist', 'AiPlayerbot.Foo = 1\n')
        table = '   | Setting | 0.4.1 | 1.0 | What changed |\n   | --- | --- | --- | --- |\n'
        removed = '   | `AiPlayerbot.Old` | 1 | no line | Removed. |\n'
        self.write('docs/server/install.md', table + removed + '   | `AiPlayerbot.Foo` | 0 | 1 | Changed. |\n')
        self.check(0)
        self.write('docs/server/install.md', table + removed + '   | `AiPlayerbot.Foo` | 1 | 0 | Changed. |\n')
        self.check(1, "docs/server/install.md:4: AiPlayerbot.Foo has default '0' but ships as '1'.")
        self.write('forever/conf/aiplayerbot.conf.dist', 'AiPlayerbot.Old = 1\n')
        self.write('docs/server/install.md', table + removed)
        self.check(1, "docs/server/install.md:3: AiPlayerbot.Old has default 'no line' but ships as '1'.")
