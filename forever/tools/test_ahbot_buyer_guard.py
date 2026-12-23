"""Runs the offline buyer's guard statement (TbHostAhBotPurchase.h GuardSql, TBF #1385), the text the server sends,
against a real MySQL: the transaction goes through only while the listing is as it was checked.

It builds a small printer of that text (g++) and needs a scratch database that may be emptied. Give the client command
in TB_SCRATCH_MYSQL, for example "docker exec -i <container> mysql --protocol=tcp -uroot scratch"; without it the test
is skipped.

Run: TB_SCRATCH_MYSQL="..." python3 -m unittest forever/tools/test_ahbot_buyer_guard.py
"""
import os
import pathlib
import shlex
import subprocess
import tempfile
import time
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]

# Listing 7 as checked: two stacks of 20 and 5.
PRINTER = r"""
#include "forever/src/host/TbHostAhBotPurchase.h"
#include <cstdio>
#include <cstdlib>
int main(int argc, char** argv)
{
    tbhost::ahbot::ListingFacts f;
    f.owner = 10; f.bidder = 20; f.bidAmount = 70; f.minBid = 40; f.buyoutOrUnitPrice = 200; f.deposit = 5;
    f.endTime = argc > 1 ? std::atoll(argv[1]) : 2000000000;
    f.items = { { 501, 2589, 20, 10 }, { 502, 2589, 5, 10 } };
    std::puts(tbhost::ahbot::GuardSql(7, f).c_str());
}
"""

# The core's columns (sql/base/characters_database.sql) the statement and a buyout's removal use.
SETUP = """
DROP TABLE IF EXISTS auctionhouse, auction_items, auction_bidders, item_instance, paid;
CREATE TABLE auctionhouse (id int unsigned PRIMARY KEY, auctionHouseId int unsigned, owner bigint unsigned,
    bidder bigint unsigned, minBid bigint unsigned, buyoutOrUnitPrice bigint unsigned, deposit bigint unsigned,
    bidAmount bigint unsigned, startTime bigint, endTime bigint, serverFlags tinyint unsigned);
CREATE TABLE auction_items (auctionId int unsigned, itemGuid bigint unsigned, PRIMARY KEY (auctionId, itemGuid),
    UNIQUE KEY (itemGuid));
CREATE TABLE auction_bidders (auctionId int unsigned, playerGuid bigint unsigned, PRIMARY KEY (auctionId, playerGuid));
CREATE TABLE item_instance (guid bigint unsigned PRIMARY KEY, itemEntry int unsigned, owner_guid bigint unsigned,
    count int unsigned);
CREATE TABLE paid (who int);
INSERT INTO auctionhouse VALUES (7, 2, 10, 20, 40, 200, 5, 70, 0, 2000000000, 0);
INSERT INTO auction_items VALUES (7, 501), (7, 502);
INSERT INTO auction_bidders VALUES (7, 20);
INSERT INTO item_instance VALUES (501, 2589, 10, 20), (502, 2589, 10, 5), (601, 2589, 10, 1);
"""

STATE = """
SELECT 'a', id, owner, bidder, minBid, buyoutOrUnitPrice, deposit, bidAmount, endTime FROM auctionhouse ORDER BY id;
SELECT 'l', auctionId, itemGuid FROM auction_items ORDER BY itemGuid;
SELECT 'i', guid, count FROM item_instance ORDER BY guid;
SELECT 'p', COUNT(*) FROM paid;
"""

CHANGES = {
    "another bidder": "UPDATE auctionhouse SET bidder = 30",
    "another bid amount": "UPDATE auctionhouse SET bidAmount = 80",
    "another owner": "UPDATE auctionhouse SET owner = 30",
    "another minimum bid": "UPDATE auctionhouse SET minBid = 41",
    "another price": "UPDATE auctionhouse SET buyoutOrUnitPrice = 201",
    "another deposit": "UPDATE auctionhouse SET deposit = 3",
    "another end time": "UPDATE auctionhouse SET endTime = 1999999999",
    "no row": "DELETE FROM auctionhouse",
    "no item row": "DELETE FROM item_instance WHERE guid = 502",
    "no item link": "DELETE FROM auction_items WHERE itemGuid = 502",
    "one more item": "INSERT INTO auction_items VALUES (7, 601)",
    "another count": "UPDATE item_instance SET count = 4 WHERE guid = 502",
    "another entry": "UPDATE item_instance SET itemEntry = 1 WHERE guid = 502",
    "another item owner": "UPDATE item_instance SET owner_guid = 30 WHERE guid = 502",
    "counts exchanged between the items": "UPDATE item_instance SET count = 25 - count WHERE guid IN (501, 502)",
    "an exchanged item with the same count":
        "UPDATE item_instance SET count = 5 WHERE guid = 601; UPDATE auction_items SET itemGuid = 601 WHERE itemGuid = 502",
}

BUYOUT = ("DELETE a, ab, ai FROM auctionhouse a LEFT JOIN auction_items ai ON a.id = ai.auctionId "
          "LEFT JOIN auction_bidders ab ON a.id = ab.auctionId WHERE a.id = 7;\n"
          "INSERT INTO paid VALUES (1);\n")


class GuardStatement(unittest.TestCase):
    def setUp(self):
        # Skipped test by test: a file in which no test ran counts as failed for the tools runner.
        if not os.environ.get("TB_SCRATCH_MYSQL"):
            self.skipTest("no scratch database (set TB_SCRATCH_MYSQL)")

    @classmethod
    def setUpClass(cls):
        command = os.environ.get("TB_SCRATCH_MYSQL")
        if not command:
            return
        cls.client = shlex.split(command)
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        source = pathlib.Path(tmp.name) / "print.cpp"
        source.write_text(PRINTER)
        cls.printer = str(pathlib.Path(tmp.name) / "print")
        subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", f"-I{ROOT}", str(source), "-o", cls.printer],
                       check=True, capture_output=True, text=True)
        cls.guard = cls.guard_for()

    @classmethod
    def guard_for(cls, end=2000000000):
        return subprocess.run([cls.printer, str(end)], check=True, capture_output=True, text=True).stdout.strip()

    def sql(self, script):
        # The client stops at the first error and leaves: the open transaction is rolled back, as the core does.
        return subprocess.run(self.client + ["--batch", "--skip-column-names"], input=script, capture_output=True,
                              text=True, timeout=60)

    def state(self):
        run = self.sql(STATE)
        self.assertEqual(run.returncode, 0, run.stderr)
        return run.stdout

    def purchase(self, change=None, guard=None):
        setup = self.sql(SETUP + (change + ";" if change else ""))
        self.assertEqual(setup.returncode, 0, setup.stderr)
        before = self.state()
        run = self.sql("START TRANSACTION;\n" + (guard or self.guard) + ";\n" + BUYOUT + "COMMIT;\n")
        return run, before, self.state()

    def test_the_listing_as_checked_goes_through(self):
        run, before, after = self.purchase()
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertEqual(run.stdout, "")  # the statement returns no result set
        self.assertIn("a\t7\t", before)
        self.assertNotIn("a\t7\t", after)
        self.assertIn("p\t1", after)

    def test_anything_else_fails_the_whole_transaction(self):
        for name, change in CHANGES.items():
            with self.subTest(name):
                run, before, after = self.purchase(change)
                self.assertNotEqual(run.returncode, 0, f"{name}: the transaction went through")
                self.assertIn("ERROR 1242", run.stderr)
                self.assertEqual(after, before)
                self.assertIn("p\t0", after)

    def test_it_must_end_well_after_the_database_s_clock_when_it_runs(self):
        now = int(self.sql("SELECT UNIX_TIMESTAMP()").stdout)
        for left, through in ((-5, False), (100, False), (200, True)):
            with self.subTest(seconds_left=left):
                end = now + left
                run, before, after = self.purchase(f"UPDATE auctionhouse SET endTime = {end}", self.guard_for(end))
                if through:
                    self.assertEqual(run.returncode, 0, run.stderr)
                    self.assertIn("p\t1", after)
                else:
                    self.assertNotEqual(run.returncode, 0, f"{left} s left: the transaction went through")
                    self.assertIn("ERROR 1242", run.stderr)
                    self.assertEqual(after, before)

    def test_the_row_and_every_item_stay_locked_until_the_transaction_ends(self):
        self.assertEqual(self.sql(SETUP).returncode, 0)
        holder = subprocess.Popen(self.client + ["--batch", "--skip-column-names"], stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        holder.stdin.write("START TRANSACTION;\n" + self.guard + ";\nSELECT SLEEP(20);\nROLLBACK;\n")
        holder.stdin.close()
        try:
            for _ in range(100):
                if "SELECT SLEEP(20)" in self.sql("SHOW PROCESSLIST").stdout:
                    break
                time.sleep(0.1)
            else:
                self.fail("the guard's transaction never got past the guard")
            for change in ("UPDATE auctionhouse SET bidder = 30 WHERE id = 7",
                           "UPDATE item_instance SET count = 4 WHERE guid = 501",
                           "UPDATE item_instance SET count = 4 WHERE guid = 502",
                           "DELETE FROM auction_items WHERE itemGuid = 502"):
                with self.subTest(change):
                    run = self.sql("SET innodb_lock_wait_timeout = 1;\n" + change + ";\n")
                    self.assertIn("ERROR 1205", run.stderr)
        finally:
            holder.kill()
            holder.wait()


if __name__ == "__main__":
    unittest.main()
