"""Wiring pins: a guild claims table without one of its columns says so once, and says what to do.

Such a table never answers a read and the module's CREATE TABLE IF NOT EXISTS (the SQL file too) leaves it as it is, so the
old advice to apply the file changed nothing. The column read itself is proven in pool_reset_check.cpp.

Run: python3 -m unittest forever/tools/test_claim_columns_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
CLAIMS = (ROOT / "forever/src/host/claim/TbClaimLifecycle.cpp").read_text()


def body(start, end):
    i = CLAIMS.index(start)
    return CLAIMS[i:CLAIMS.index(end, i + len(start))]


class ClaimColumnsWiring(unittest.TestCase):
    def test_the_read_failure_names_the_columns_and_the_remedy_once(self):
        read = body("void ClaimLifecycle::Initialize()", "\nbool ClaimLifecycle::ClaimsKnown()")
        self.assertIn("claim::MissingClaimColumns()", read)
        self.assertIn("lacks the column(s) {}", read)
        self.assertIn("running that file does not change an existing table", read)
        self.assertIn("toldMissingColumns = true;", read)
        # a read that only got no answer keeps its own line
        self.assertIn("the guild bot claims could not be read:", read)

    def test_the_start_does_not_advise_the_file_for_a_table_that_is_there(self):
        start = body("void LoadAtStartup()", "ClaimLifecycle::Instance().Initialize();")
        self.assertIn("if (!s_storeReady && claim::MissingClaimColumns().empty())", start)


if __name__ == "__main__":
    unittest.main()
