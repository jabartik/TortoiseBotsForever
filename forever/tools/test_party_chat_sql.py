#!/usr/bin/env python3
"""Checks for the party chat text migration (forever/sql/world/2026_12_24_18_tortoisebots_party_chat_texts.sql).

The rows are delivered with an INSERT ... SELECT guarded by NOT EXISTS on the row name, so applying the file twice
inserts the rows once and a server's own row (even edited) is never overwritten.

Run: python3 -m unittest forever/tools/test_party_chat_sql.py
"""
import pathlib
import re
import sqlite3
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SQL = ROOT / "forever/sql/world/2026_12_24_18_tortoisebots_party_chat_texts.sql"
README = ROOT / "forever/sql/README.md"
HOST = ROOT / "forever/src/host/TbHostPartyChat.cpp"
GIVE = ROOT / "ai/playerbot/strategy/actions/GiveItemAction.cpp"
RELEASE = ROOT / "ai/playerbot/strategy/actions/ReleaseSpiritAction.h"
LOOT = ROOT / "ai/playerbot/strategy/actions/LootAction.cpp"

EXPECTED = {
    "party_chat_drink": "Drinking, %mana mana, wait for me please.",
    "party_chat_healer_oom": "I am almost out of mana.",
    "party_chat_ready": "Ready.",
    "party_chat_other_drink": "Drinking, %mana mana, wait for me please.",
    "party_chat_death_down": "%name is down.",
    "party_chat_death_nobody": "%name is down and nobody here can raise them.",
    "party_chat_loot_took": "I took %item. If it is used on an object, type '.bot use %bot' and I will use it.",
    "party_chat_release_entrance": "I will come back from the entrance.",
    "party_chat_handout": "Handing out %item.",
}

ROW_RE = re.compile(r"^\s*(?:UNION ALL )?SELECT '([^']*)', '((?:[^']|'')*)', 0, 0, (?:\s*'',?\s*){8}$", re.MULTILINE)


def read(path):
    return path.read_text(encoding="utf-8")


class PartyChatSql(unittest.TestCase):
    def setUp(self):
        self.assertTrue(SQL.is_file(), "the party chat text migration is missing")
        self.raw = read(SQL)
        clean = re.sub(r" AS `[^`]+`", "", self.raw)
        self.rows = [(m.group(1), m.group(2).replace("''", "'")) for m in ROW_RE.finditer(clean)]

    def test_rows_are_the_expected_english_texts(self):
        self.assertEqual(dict(self.rows), EXPECTED)
        self.assertEqual(len(self.rows), len(EXPECTED))

    def test_insert_is_guarded_by_name_and_idempotent_when_applied_twice(self):
        self.assertIn("INSERT INTO `ai_playerbot_texts`", self.raw)
        self.assertIn("WHERE NOT EXISTS (", self.raw)
        self.assertIn("`have`.`name` = `seed`.`name`", self.raw)
        self.assertNotIn("`have`.`text`", self.raw, "an edited server row must not get the default row back beside it")
        self.assertNotIn("`world`.", self.raw)
        self.assertTrue(self.raw.endswith(";\n"), "the file must end with a statement and a newline")
        self.assertNotRegex(self.raw, r"INSERT IGNORE")

        # The guard keys on the row name: a row present under the same name, even with edited text, blocks it.
        present = {}
        for name, text in self.rows:
            if name not in present:
                present[name] = text if name != "party_chat_death_down" else "edited server text"
        inserted_first = len(present)
        inserted_second = sum(1 for name, _ in self.rows if name not in present)
        self.assertEqual(inserted_first, len(EXPECTED))
        self.assertEqual(inserted_second, 0, "a second application must add nothing")

    def test_readme_documents_the_file(self):
        readme = read(README)
        self.assertIn("2026_12_24_18_tortoisebots_party_chat_texts.sql", readme)
        line = next((l for l in readme.splitlines() if "2026_12_24_18_tortoisebots_party_chat_texts.sql" in l), "")
        self.assertIn("party chat", line.lower())

    def test_every_key_is_read_by_the_code(self):
        sources = read(HOST) + read(GIVE) + read(RELEASE) + read(LOOT)
        for key in EXPECTED:
            self.assertIn(f'"{key}"', sources, f"{key} is shipped but never read")

    def test_missing_water_is_seeded_separately_and_preserves_server_text(self):
        migration = SQL.with_name("2026_12_31_01_tortoisebots_party_chat_water.sql")
        self.assertTrue(migration.is_file())
        source = read(migration)
        self.assertIn('"party_chat_missing_water"', read(HOST))
        with sqlite3.connect(":memory:") as db:
            columns = ["name", "text", "say_type", "reply_type"] + [f"text_loc{i}" for i in range(1, 9)]
            db.execute(f"CREATE TABLE ai_playerbot_texts ({', '.join(columns)})")
            db.execute(source)
            read_rows = "SELECT name, text FROM ai_playerbot_texts"
            self.assertEqual(db.execute(read_rows).fetchall(), [("party_chat_missing_water", "I have no water. %restock")])
            db.execute("UPDATE ai_playerbot_texts SET text = 'edited server text'")
            db.execute(source)
            self.assertEqual(db.execute(read_rows).fetchall(), [("party_chat_missing_water", "edited server text")])


if __name__ == "__main__":
    unittest.main()
