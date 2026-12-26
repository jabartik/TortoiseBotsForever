"""Check that recent world and character migrations have SQL README rows."""

import re
import unittest
from pathlib import Path

SQL = Path(__file__).resolve().parent.parent / "forever/sql"
FIRST_DATE = "2026_12_25"
MIGRATION = r"\d{4}_\d{2}_\d{2}_[^/`\s]+\.sql"


class SqlReadmeRowsTest(unittest.TestCase):
    def test_recent_migration_rows_match_files(self):
        readme = (SQL / "README.md").read_text(encoding="utf-8")
        rows = {
            path for path in re.findall(rf"^\|\s*`((?:world|characters)/{MIGRATION})`\s*\|", readme, re.M)
            if Path(path).name[:10] >= FIRST_DATE
        }
        files = {
            path.relative_to(SQL).as_posix()
            for directory in ("world", "characters")
            for path in (SQL / directory).glob("*.sql")
            if path.is_file() and re.fullmatch(MIGRATION, path.name) and path.name[:10] >= FIRST_DATE
        }

        self.assertEqual(
            (sorted(files - rows), sorted(rows - files)), ([], []),
            "Expected no missing README rows and no README rows pointing to missing files, respectively.",
        )


if __name__ == "__main__":
    unittest.main()
