#!/usr/bin/env python3
"""Checks the setting names in the 1.0 release notes against the two settings templates."""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NOTES = (ROOT / "docs/server/release-notes-1.0.md").read_text(encoding="utf-8")
DIST = "".join((ROOT / "forever/conf" / name).read_text(encoding="utf-8")
               for name in ("aiplayerbot.conf.dist", "tortoisebots.conf.dist"))
NAME = re.compile(r"`((?:AiPlayerbot|TortoiseBots)\.[A-Za-z0-9_.]+)")


def unknown_names(text):
    # A commented "# Key =" line counts: the template names a setting that has no value of its own.
    return sorted(name for name in set(NAME.findall(text))
                  if not re.search(rf"^#? *{re.escape(name)} *=", DIST, re.M))


def not_off(text):
    return sorted(name for name in set(NAME.findall(text))
                  if re.findall(rf"^{re.escape(name)} *= *(.*?) *$", DIST, re.M) != ["0"])


def switched_off():
    return NOTES.split("\n## Switched off, for you to try\n", 1)[1].split("\n## ", 1)[0]


class ReleaseNotes(unittest.TestCase):
    def test_every_setting_name_is_in_a_template(self):
        self.assertEqual([], unknown_names(NOTES))

    def test_a_made_up_name_is_reported(self):
        self.assertEqual(["TortoiseBots.Run.MadeUp"], unknown_names("Set `TortoiseBots.Run.MadeUp = 1`."))

    def test_switched_off_settings_ship_as_0(self):
        self.assertEqual([], not_off(switched_off()))
        self.assertEqual(["TortoiseBots.World.GatherTrips"], not_off("(`TortoiseBots.World.GatherTrips`)"))

    def test_switched_off_names_the_new_trials(self):
        found = NAME.findall(switched_off())
        for name in ("TortoiseBots.Player.HunterDeadZone", "TortoiseBots.Run.HoldLeashTankOnly"):
            self.assertIn(name, found)


if __name__ == "__main__":
    unittest.main()
