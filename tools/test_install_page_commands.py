#!/usr/bin/env python3
"""The command blocks of docs/server/install.md are pasted into a terminal as they stand: an empty name must stop them."""
import os
import re
import unittest

PAGE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "server", "install.md")
CHANGING = re.compile(r"(?:^|[;&|(]|\bthen\b|\bdo\b)\s*(?:cp|mv|rm|mysql|mysqldump)\s")
VARIABLE = re.compile(r"(?<!\\)\$(?:\{(\w+)(:\?)?[^}]*\}|([A-Za-z_]\w*))")


def command_blocks(text):
    """Each ```bash block, dedented by its fence, with continued lines joined."""
    for match in re.finditer(r"^([ \t]*)```bash\n(.*?)^\1```", text, re.M | re.S):
        indent, body = match.group(1), match.group(2)
        lines = [line[len(indent):] for line in body.split("\n")]
        yield "\n".join(lines).replace("\\\n", " ")


def unguarded(block):
    """(variable, line) for each name in a cp, mv, rm or mysql line that is neither ${NAME:?} nor set in the block."""
    code = "\n".join(re.sub(r"(^|\s)#.*", "", line) for line in block.split("\n"))
    assigned = set(re.findall(r"(?:^|[;(]|\bthen\b|\bdo\b)\s*(\w+)=", code, re.M))
    assigned |= set(re.findall(r"\bfor (\w+) in\b", code))
    return [(m.group(1) or m.group(3), line.strip())
            for line in code.split("\n") if CHANGING.search(line)
            for m in VARIABLE.finditer(line)
            if not m.group(2) and (m.group(1) or m.group(3)) not in assigned]


class InstallPageCommands(unittest.TestCase):
    def setUp(self):
        with open(PAGE, encoding="utf-8") as page:
            self.text = page.read()

    def test_the_rule_finds_an_unguarded_name(self):
        self.assertEqual([name for name, _ in unguarded('cp -a "$BACKUP"/bin/. "${BIN:?}/"')], ["BACKUP"])
        self.assertEqual(unguarded('for db in a b; do\n  test -s x; mysql "$db"\ndone'), [])

    def test_every_name_in_a_changing_line_is_guarded_or_set(self):
        blocks = list(command_blocks(self.text))
        self.assertGreater(len(blocks), 5)
        self.assertEqual([found for block in blocks for found in unguarded(block)], [])

    def test_updating_blocks_that_change_files_stop_at_the_first_failure(self):
        section = self.text.split("\n## Updating\n", 1)[1]
        for block in command_blocks(section):
            if any(CHANGING.search(line) for line in block.split("\n")):
                self.assertTrue(block.startswith("( set -eu"), block)

    def test_the_first_four_guarded_route_skips_are_reported(self):
        routes = self.text.split('### Dungeon routes you changed', 1)[1].split('\n### ', 1)[0]
        self.assertIn('The server names those four updates when they skip.', routes)
        self.assertNotIn('before the list of skipped files exists', routes)

    def test_update_exports_link_counts_before_changing_the_install(self):
        update = self.text.split('\n## Updating\n', 1)[1]
        backup = update.split('2. **Back up the databases**', 1)[1].split('3. **', 1)[0]
        self.assertIn('mysql --batch "${WORLD_DB:?}"', backup)
        self.assertIn('> "${BACKUP:?}/before.tsv"', backup)
        for ship_type in (3, 7):
            self.assertIn(f'WHERE type = {ship_type}', backup)
        self.assertRegex(update, r'--mode update\s+(?:\\\n\s*)?--before .*before\.tsv')


if __name__ == "__main__":
    unittest.main()
