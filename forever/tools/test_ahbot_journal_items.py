#!/usr/bin/env python3
"""What the auction house's journal may delete after a restart. Cuts the journal's functions out of TbHostAhBot.cpp and
compiles them against an in-memory database (run_give_world.py): calls g++.

Run: python3 -m unittest forever/tools/test_ahbot_journal_items.py
"""
import re
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_give_world  # noqa: E402

SOURCE = run_give_world.ROOT / "forever" / "src" / "host" / "TbHostAhBot.cpp"
# Every journal function a startup or a tick may delete through; the ones a build has are cut, in source order.
FUNCTIONS = (
    "UpgradeBuyoutJournal", "CommitAndWait", "DisposeJournalItems", "AuctionIsTheSales", "FinishListedJournalSale", "WaitForPayouts",
    "NotePaid", "LogHeldRow", "SettleLeftoverSale", "OlderRowBlocks", "HoldOlderRows", "RetryHold", "SettleLeftoverSales", "RecoverBuyouts",
)


def braces_end(source, start):
    depth = 0
    for i in range(source.index("{", start), len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return i + 1
    raise AssertionError("unbalanced braces")


def journal_functions(source):
    spans = []
    for name in FUNCTIONS:
        match = re.search(rf"^[\w:<>, ]+ {name}\(", source, re.M)
        if match:
            spans.append((match.start(), source[match.start():braces_end(source, match.start())] + "\n"))
    enum = re.search(r"^enum class Leftover\n", source, re.M)
    if enum:
        spans.append((enum.start(), source[enum.start():braces_end(source, enum.start())] + ";\n"))
    return "\n".join(text for _, text in sorted(spans))


class JournalAfterARestart(unittest.TestCase):
    def test_only_the_startup_deletes_and_only_the_sales_own(self):
        source = SOURCE.read_text()
        defines = []
        if "void RetryHold(State& state" in source:
            defines.append("HAS_HOLD_RETRY")
        if "bool OlderRowBlocks(State& state" in source:
            defines.append("HAS_OLDER_ROW_CHECK")
        if "void SettleLeftoverSales()" in source:
            defines.append("HAS_LEFTOVER_SALES")
        if "void RecoverBuyouts(State& state)" in source:
            defines.append("HAS_TICK_RECOVERY")
        code, output = run_give_world.run_scenarios("auction_scenarios.cpp", [], defines,
                                                    generated={"journal_functions.inc": journal_functions(source)}, core="auction_core.h")
        self.assertEqual(code, 0, output)


if __name__ == "__main__":
    unittest.main()
