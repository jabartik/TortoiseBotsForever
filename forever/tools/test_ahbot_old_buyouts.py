"""Settling an older version's unfinished purchases (TBF #1385, forever/src/host/TbHostAhBotOld.h).

The first test builds and runs test_ahbot_old_buyouts.cpp. The second runs the statements the server sends against a
real MySQL, which needs a scratch database that may be emptied: give the client command in TB_SCRATCH_MYSQL, as for
test_ahbot_buyer_guard.py; without it that test is skipped.

Run: python3 -m unittest forever/tools/test_ahbot_old_buyouts.py
"""
import os
import pathlib
import shlex
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]

PRINTER = r"""
#include "forever/src/host/TbHostAhBotOld.h"
#include <cstdio>
int main()
{
    using namespace tbhost::ahbot::old;
    Row row;
    row.auctionId = 7; row.seller = 10; row.bidder = 20; row.refund = 70; row.itemEntry = 2589; row.writtenAt = 5000;
    std::printf("%s\n%s\n%s\n", EvidenceSql(row).c_str(), LoadSql(kTables[0]).c_str(),
        MarkSql(kTables[0], 7, Mark::Paid).c_str());
}
"""

# The core's columns (sql/base/characters_database.sql) the statements use, and the journal as release 0.4.1 made it
# plus the mark.
SETUP = """
DROP TABLE IF EXISTS auctionhouse, mail, characters, tortoise_bots_ahbot_buyout_old;
CREATE TABLE auctionhouse (id int unsigned PRIMARY KEY, owner bigint unsigned, bidder bigint unsigned);
CREATE TABLE mail (id bigint unsigned AUTO_INCREMENT PRIMARY KEY, messageType tinyint unsigned, receiver bigint unsigned,
    subject longtext CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci, money bigint unsigned);
CREATE TABLE characters (guid bigint unsigned PRIMARY KEY, createTime bigint NOT NULL DEFAULT '0',
    logout_time bigint NOT NULL DEFAULT '0');
CREATE TABLE tortoise_bots_ahbot_buyout_old (auction_id bigint unsigned NOT NULL, house_id int unsigned NOT NULL,
    kind tinyint unsigned NOT NULL DEFAULT 0, seller_guid bigint unsigned NOT NULL,
    buyer_guid bigint unsigned NOT NULL, bidder_guid bigint unsigned NOT NULL DEFAULT 0,
    refund bigint unsigned NOT NULL DEFAULT 0, total bigint unsigned NOT NULL, buyout_price bigint unsigned NOT NULL,
    deposit bigint unsigned NOT NULL, item_entry int unsigned NOT NULL, item_count int unsigned NOT NULL,
    pet_species int unsigned NOT NULL DEFAULT 0, item_context tinyint unsigned NOT NULL DEFAULT 0,
    bonus_ids varchar(255) NOT NULL DEFAULT '', item_guids text NOT NULL,
    created_at timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP, tb_settled tinyint unsigned NOT NULL DEFAULT 0,
    PRIMARY KEY (auction_id));
INSERT INTO tortoise_bots_ahbot_buyout_old (auction_id, house_id, seller_guid, buyer_guid, total, buyout_price, deposit,
    item_entry, item_count, item_guids) VALUES (7, 2, 10, 900, 200, 200, 5, 2589, 1, '501');
INSERT INTO characters VALUES (10, 100, 4000), (20, 6000, 0);
"""

# What is in the database -> the evidence row: listed, listed bidder, the seller's mails of the sale, his commodity
# mails of the item, the bidder's mails of the sale, his emptied outbid mails of it, the two logout times.
CASES = {
    "": "0 NULL 0 0 0 0 4000 NULL",
    "INSERT INTO auctionhouse VALUES (7, 10, 20)": "1 20 0 0 0 0 4000 NULL",
    "INSERT INTO auctionhouse VALUES (7, 11, 20)": "0 NULL 0 0 0 0 4000 NULL",   # the number, given out again
    "INSERT INTO mail (messageType, receiver, subject, money) VALUES "
    "(2, 10, '2589:0:2:7:1:0:0:0:0:0:0:0:', 195), (2, 10, '2589:0:2:70:1:0:0:0:0:0:0:0:', 1), "
    "(2, 10, '25:0:2:7:1:0:0:0:0:0:0:0:', 1), (0, 10, '2589:0:2:7:1:0:0:0:0:0:0:0:', 1)": "0 NULL 1 0 0 0 4000 NULL",
    "INSERT INTO mail (messageType, receiver, subject, money) VALUES "
    "(2, 10, '2589:0:2:0:5:0:0:0:0:0:0:0:', 9)": "0 NULL 0 1 0 0 4000 NULL",
    "INSERT INTO mail (messageType, receiver, subject, money) VALUES "
    "(2, 20, '2589:0:0:7:1:0:0:0:0:0:0:0:', 70), (2, 20, '2589:0:0:7:1:0:0:0:0:0:0:0:', 50), "
    "(2, 20, '2589:0:1:7:1:0:0:0:0:0:0:0:', 0)": "0 NULL 0 0 2 0 4000 NULL",     # this refund and a won mail
    # An outbid mail of this listing with no money left.
    "INSERT INTO mail (messageType, receiver, subject, money) VALUES "
    "(2, 20, '2589:0:0:7:1:0:0:0:0:0:0:0:', 0)": "0 NULL 0 0 0 1 4000 NULL",
}


class AhBotOldPurchases(unittest.TestCase):
    def test_called_at_server_start(self):
        scripts = (ROOT / "forever/src/TbScripts.cpp").read_text()
        startup = scripts.split("void OnStartup() override", 1)[1].split("void OnBeforeMapsUpdate(", 1)[0]
        self.assertIn("tbhost::ahbot::SettleOldPurchases();", startup)

    def test_settled_once(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = pathlib.Path(tmp) / "test_ahbot_old_buyouts"
            subprocess.run(
                ["g++", "-std=c++17", "-O1", "-Wall", "-Wextra", f"-I{ROOT}",
                 str(ROOT / "forever/tools/test_ahbot_old_buyouts.cpp"), "-o", str(exe)],
                check=True, capture_output=True, text=True)
            run = subprocess.run([str(exe)], check=True, capture_output=True, text=True)
            self.assertIn("PASS:", run.stdout)

    @unittest.skipUnless(os.environ.get("TB_SCRATCH_MYSQL"), "no scratch MySQL (TB_SCRATCH_MYSQL)")
    def test_statements_on_mysql(self):
        client = shlex.split(os.environ["TB_SCRATCH_MYSQL"]) + ["-N", "-B"]

        def mysql(sql):
            run = subprocess.run(client, input=sql, capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stderr)
            return [line.split("\t") for line in run.stdout.splitlines()]

        with tempfile.TemporaryDirectory() as tmp:
            source = pathlib.Path(tmp) / "printer.cpp"
            source.write_text(PRINTER)
            exe = pathlib.Path(tmp) / "printer"
            subprocess.run(["g++", "-std=c++17", f"-I{ROOT}", str(source), "-o", str(exe)],
                           check=True, capture_output=True, text=True)
            evidence, load, mark = subprocess.run(
                [str(exe)], check=True, capture_output=True, text=True).stdout.splitlines()

        for change, expected in CASES.items():
            mysql(SETUP + (change + ";" if change else ""))
            self.assertEqual(" ".join(mysql(evidence + ";")[0]), expected, change or "nothing landed")

        mysql(SETUP)
        rows = mysql(load + ";")
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0][:10], ["7", "2", "0", "10", "900", "0", "0", "200", "200", "5"])
        self.assertLessEqual(abs(int(rows[0][15]) - int(rows[0][16])), 5)
        mysql(mark + ";")
        self.assertEqual(mysql(load + ";"), [])


if __name__ == "__main__":
    unittest.main()
