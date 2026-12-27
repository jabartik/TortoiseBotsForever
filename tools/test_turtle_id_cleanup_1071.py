"""Issue #1071 static checks: the Turtle boss rows are removed by a new migration, and the boot lines no longer
call Forever's own defaults or features Turtle's.

The C++ items (quest ban, seller races, hire tier) have standalone tests in tools/test_quest_log_triage_policy.cpp,
tools/test_ahbot_seller_account_policy.cpp and forever/tools/test_hire_provision_pure.cpp.
"""
import glob
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORLD_SQL = os.path.join(ROOT, "forever/sql/world")
TURTLE_BOSS_ROWS = {(47, 62503), (48, 62530), (189, 61982), (189, 61983)}


def read(rel):
    with open(os.path.join(ROOT, rel), encoding="utf-8") as fh:
        return fh.read()


def cleanup_migrations():
    # The #1071 cleanup itself. A plan's route migration also deletes boss rows (its own plan's) and inserts them again.
    return [(name, text) for name, text in boss_delete_migrations() if "turtle" in name.lower() or "boss" in name.lower()]


def boss_delete_migrations():
    found = []
    for path in sorted(glob.glob(os.path.join(WORLD_SQL, "*.sql"))):
        text = open(path, encoding="utf-8").read()
        if re.search(r"DELETE\s+FROM\s+`?ai_dungeon_boss`?", text, re.IGNORECASE):
            found.append((os.path.basename(path), text))
    return found


class TurtleBossRows(unittest.TestCase):
    def test_new_migration_deletes_the_four_turtle_only_rows(self):
        files = [name for name, text in cleanup_migrations()]
        self.assertTrue(files, "no migration deletes from ai_dungeon_boss")
        text = dict(boss_delete_migrations())[files[-1]]
        pairs = set()
        for m in re.finditer(r"\((\d+)\s*,\s*(\d+)\)", text):
            pairs.add((int(m.group(1)), int(m.group(2))))
        self.assertEqual(TURTLE_BOSS_ROWS, TURTLE_BOSS_ROWS & pairs, "the migration must name all four (map, entry) rows")

    def test_migration_only_deletes_and_never_touches_applied_files(self):
        self.assertTrue(cleanup_migrations(), "no cleanup migration deletes from ai_dungeon_boss")
        name, text = cleanup_migrations()[-1]
        code = "\n".join(line for line in text.splitlines() if not line.lstrip().startswith("--"))
        statements = [s.strip() for s in code.split(";") if s.strip()]
        for stmt in statements:
            head = stmt.split()[0].upper()
            self.assertEqual(head, "DELETE", f"{name}: unexpected statement: {stmt[:60]}")
        self.assertIn("ai_dungeon_boss", text)


class BootLines(unittest.TestCase):
    def test_default_line_does_not_claim_a_turtle_default(self):
        text = read("forever/src/host/TbAltBotHelpers.h")
        self.assertNotIn("uses the Turtle default", text)

    def test_pool_services_row_name_is_not_the_stale_hire_claim(self):
        text = read("ai/playerbot/UnportedFeatures.h")
        self.assertNotIn('X(PoolServices, "pool and hire services"', text)
        self.assertIn('X(PoolServices, "legacy random-bot caches"', text)

    def test_premade_specs_line_is_still_true(self):
        # The talent spec stand-in is still in place (NoteSpecs in SliceLinkStubs.cpp), so the line stays.
        self.assertIn("NoteSpecs", read("forever/src/slice/SliceLinkStubs.cpp"))
        self.assertIn("return false;", read("forever/src/host/TbUnported.h"))


if __name__ == "__main__":
    unittest.main()
