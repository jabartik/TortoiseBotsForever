"""Builds and runs forever/tools/test_ahbot_buyer_purchase.cpp: the offline buyer's purchase (TBF #1385), the code the
server runs, against a database that commits all or nothing.

Run: python3 -m unittest forever/tools/test_ahbot_buyer_purchase.py
"""
import pathlib
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


class AhBotBuyerPurchase(unittest.TestCase):
    def test_one_purchase_in_one_transaction(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = pathlib.Path(tmp) / "test_ahbot_buyer_purchase"
            subprocess.run(
                ["g++", "-std=c++17", "-O1", "-Wall", "-Wextra", f"-I{ROOT}",
                 str(ROOT / "forever/tools/test_ahbot_buyer_purchase.cpp"), "-o", str(exe)],
                check=True, capture_output=True, text=True)
            run = subprocess.run([str(exe)], check=True, capture_output=True, text=True)
            self.assertIn("PASS:", run.stdout)


if __name__ == "__main__":
    unittest.main()
