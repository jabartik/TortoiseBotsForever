"""A shaman bot gets its totem items when its level reaches them, not only at login.

The core refuses a totem cast without the totem item. A hired shaman logs in at level 1 and is leveled afterwards, so
with the login grant alone it carried none and placed no totem until it next logged in.

Run: python3 -m unittest tools/test_shaman_starter_totem_wiring.py
"""
import pathlib
import unittest

SCRIPTS = (pathlib.Path(__file__).resolve().parents[1] / "forever/src/TbScripts.cpp").read_text()


def hook(signature):
    start = SCRIPTS.index(signature)
    return SCRIPTS[start:SCRIPTS.index("\n    }\n", start)]


class ShamanStarterTotemWiring(unittest.TestCase):
    def test_login_grants_the_totem_items(self):
        self.assertIn("EnsureShamanStarterTotems(player)", hook("void OnLogin(Player* player"))

    def test_a_level_change_grants_them_too(self):
        self.assertIn("EnsureShamanStarterTotems(player)", hook("void OnLevelChanged(Player* player"))


if __name__ == "__main__":
    unittest.main()
