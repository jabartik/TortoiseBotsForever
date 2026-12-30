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

    def test_manual_sql_section_sets_folder_names_and_applies_every_file(self):
        manual = self.text.split("### Applying a file by hand\n", 1)[1].split("\n## ", 1)[0]
        self.assertIn("module checkout", manual)
        self.assertIn("file-name order", " ".join(manual.split()))
        for name in ("WORLD_DB", "CHARACTERS_DB", "HOTFIXES_DB"):
            self.assertRegex(manual, rf"(?m)^{name}=")
        blocks = list(command_blocks(manual))
        for folder, db in (("world", "WORLD_DB"), ("characters", "CHARACTERS_DB"), ("hotfixes", "HOTFIXES_DB")):
            matches = [block for block in blocks if f"forever/sql/{folder}/*.sql" in block]
            self.assertEqual(len(matches), 1, folder)
            block = matches[0]
            self.assertTrue(block.startswith("( set -eu"), folder)
            self.assertIn("LC_ALL=C", block, folder)
            self.assertIn(f'for file in forever/sql/{folder}/*.sql', block, folder)
            self.assertIn(f'mysql "${{{db}:?}}" < "$file"', block, folder)

    def test_checking_startup_commands_use_the_module_path(self):
        section = self.text.split("### Checking startup and saved ship links", 1)[1].split("\n### ", 1)[0]
        self.assertIn("Set the names from the start of [Updating](#updating)", section)
        blocks = [block for block in command_blocks(section) if "start_verdict.py" in block]
        self.assertEqual(len(blocks), 2)
        for block in blocks:
            self.assertIn('"${CORE:?}/src/modules/TortoiseBots/tools/start_verdict.py"', block)

    def test_updater_copy_names_the_module_folder(self):
        section = self.text.split("### Delivering it through the core updater", 1)[1].split("\n### ", 1)[0]
        self.assertIn("From the module checkout", section)

    def test_fresh_install_imports_core_before_module_sql(self):
        database = self.text.split("\n## Database\n", 1)[1].split("\n## ", 1)[0]
        steps = (
            "TDB_full_world_forever_2026_10_14.sql",
            "TDB_full_hotfixes_forever_2026_10_14.sql",
            "worldserver -u",
            "Restart the database service",
            "INSERT IGNORE INTO updates_include",
        )
        positions = []
        for step in steps:
            with self.subTest(step=step):
                self.assertIn(step, database)
                positions.append(database.index(step))
        self.assertEqual(positions, sorted(positions))

        with open(os.path.join(os.path.dirname(PAGE), "first-hour.md"), encoding="utf-8") as page:
            first_hour = page.read()
        self.assertRegex(first_hour, r"(?s)install\.md#first-import-on-a-fresh-install.*install\.md#delivering-it")

    def test_realm_and_client_checks_name_the_files_and_database_fields(self):
        page = " ".join(self.text.split())
        for expected in (
            "SELECT id, name, address, gamebuild FROM realmlist",
            "`RealmID = 70`",
            "`Realm.AlsoAcceptBuilds` in both `worldserver.conf` and `bnetserver.conf`",
            "`LoginREST.ExternalAddress` in `bnetserver.conf`",
            "`Missing client build auth key`",
        ):
            with self.subTest(expected=expected):
                self.assertIn(expected, page)

    def test_first_start_timing_and_log_checks(self):
        for expected in ("7 to 11 minutes", "37 to 50 minutes", "`fk_battlenet_item_appearances`"):
            with self.subTest(expected=expected):
                self.assertIn(expected, self.text)


if __name__ == "__main__":
    unittest.main()
