#!/usr/bin/env python3
"""The auction house's startup finish of a sale deletes only the item rows that are still that sale's. Cuts
DisposeJournalItems out of TbHostAhBot.cpp and compiles it against an in-memory database (run_give_world.py):
calls g++.

Run: python3 -m unittest forever/tools/test_ahbot_journal_items.py
"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_give_world  # noqa: E402

SOURCE = run_give_world.ROOT / "forever" / "src" / "host" / "TbHostAhBot.cpp"
SIGNATURE = "void DisposeJournalItems(TbCharStore::BuyoutRecord const& record, bool dropJournal)\n{"


def cut(source, signature):
    start = source.index(signature)
    depth = 0
    for i in range(source.index("{", start), len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1] + "\n"
    raise AssertionError("unbalanced braces")


class JournalItemCleanup(unittest.TestCase):
    def test_only_the_sales_own_item_rows_are_deleted(self):
        function = cut(SOURCE.read_text(), SIGNATURE)
        code, output = run_give_world.run_scenarios("auction_scenarios.cpp", [],
                                                    generated={"dispose_journal_items.inc": function})
        self.assertEqual(code, 0, output)


if __name__ == "__main__":
    unittest.main()
