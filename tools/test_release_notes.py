#!/usr/bin/env python3
"""Checks the 1.0 release notes' setting names against the templates, and the change list for doubles."""
from decimal import Decimal, InvalidOperation
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NOTES = (ROOT / "docs/server/release-notes-1.0.md").read_text(encoding="utf-8")
DIST = "".join((ROOT / "forever/conf" / name).read_text(encoding="utf-8")
               for name in ("aiplayerbot.conf.dist", "tortoisebots.conf.dist"))
NAME = re.compile(r"`((?:AiPlayerbot|TortoiseBots)\.[A-Za-z0-9_.]+)")
BASELINE = ROOT / "forever/data/switch-keys-0.4.1.txt"
INSTALL = ROOT / "docs/server/install.md"


def active_values():
    values = {}
    for path in sorted((ROOT / "forever/conf").glob("*.conf.dist")):
        for line in path.read_text(encoding="utf-8").splitlines():
            if line.lstrip().startswith(("#", ";", "[")) or "=" not in line:
                continue
            name, value = line.split("=", 1)
            value = value.partition("#")[0].strip()
            if len(value) >= 2 and value[0] == value[-1] and value[0] in "\"'":
                value = value[1:-1]
            if name.strip():
                values[name.strip().lower()] = value
    return values


def baseline_values():
    values = {}
    for line in BASELINE.read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        name, _, value = line.partition("\t")
        values[name.strip().lower()] = value.strip() or None
    return values


def changed_defaults_table():
    section = INSTALL.read_text(encoding="utf-8").split(
        "### Defaults that changed since the last release", 1)[1]
    section = re.split(r"^\d+\. ", section, maxsplit=1, flags=re.M)[0]
    rows = {}
    for line in section.splitlines():
        if not line.lstrip().startswith("| `"):
            continue
        label, before, after, _ = (cell.strip() for cell in line.strip().strip("|").split("|", 3))
        names = NAME.findall(label)
        old = [value.strip("`") for value in before.split(" / ")]
        new = [value.strip("`") for value in after.split(" / ")]
        if len(old) == 1:
            old *= len(names)
        if len(new) == 1:
            new *= len(names)
        for name, previous, current in zip(names, old, new, strict=True):
            rows[name.lower()] = (name, previous, current)
    return rows


def same_value(left, right):
    if left is None or right is None:
        return left is right
    if left == right:
        return True
    try:
        return Decimal(left) == Decimal(right)
    except InvalidOperation:
        return False


def missing_default_rows(current, baseline, table):
    missing = []
    for key, old in sorted(baseline.items()):
        if old is None:
            continue
        new = current.get(key)
        if same_value(old, new):
            continue
        expected = "no line" if new is None else new
        row = table.get(key)
        if row is None or not same_value(row[1], old) or not same_value(row[2], expected):
            missing.append(f"{key}: {old} -> {expected}")
    return missing


def unknown_names(text):
    # A commented "# Key =" line counts: the template names a setting that has no value of its own.
    return sorted(name for name in set(NAME.findall(text))
                  if not re.search(rf"^#? *{re.escape(name)} *=", DIST, re.M))


def not_off(text):
    return sorted(name for name in set(NAME.findall(text))
                  if re.findall(rf"^{re.escape(name)} *= *(.*?) *$", DIST, re.M) != ["0"])


def switched_off():
    return NOTES.split("\n## Off until you turn it on\n", 1)[1].split("\n## ", 1)[0]


class ReleaseNotes(unittest.TestCase):
    def test_player_summary_lists_the_shipped_dungeons(self):
        heading = "\n## What's new for players\n"
        self.assertTrue(NOTES.split("\n## ", 1)[1].startswith(heading.removeprefix("\n## ")))
        summary = NOTES.split(heading, 1)[1].split("\n## ", 1)[0].strip()
        self.assertLessEqual(len(summary.splitlines()), 12)

        reference = (ROOT / "docs/play/dungeon-reference.md").read_text(encoding="utf-8")
        table = reference.split("<!-- BEGIN generated: shipped-plans -->", 1)[1].split("<!-- END", 1)[0]
        shipped = [line.split("|")[1].strip() for line in table.splitlines()
                   if line.startswith("| ")][2:]
        names = summary.split("These dungeons can be run by bots.", 1)[1].split("\n- ", 1)[0]
        listed = " ".join(names.split()).removesuffix(".").split(", ")
        self.assertCountEqual(shipped, listed)

    def test_every_setting_name_is_in_a_template(self):
        self.assertEqual([], unknown_names(NOTES))

    def test_a_made_up_name_is_reported(self):
        self.assertEqual(["TortoiseBots.Run.MadeUp"], unknown_names("Set `TortoiseBots.Run.MadeUp = 1`."))

    def test_switched_off_settings_ship_as_0(self):
        self.assertEqual([], not_off(switched_off()))
        self.assertEqual(["TortoiseBots.World.GatherTrips"], not_off("(`TortoiseBots.World.GatherTrips`)"))

    def test_switched_off_names_the_opt_in_features(self):
        found = NAME.findall(switched_off())
        for name in ("AiPlayerbot.QuestsWithPlayer", "TortoiseBots.PartyChat.Enable",
                     "AiPlayerbot.DungeonRunRaid"):
            self.assertIn(name, found)

    def test_no_change_is_listed_twice_for_1_0(self):
        changes = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
        section = changes.split("\n## Unreleased (1.0)\n", 1)[1].split("\n## ", 1)[0]
        points = [line for line in section.splitlines() if line.startswith("- ")]
        self.assertEqual([], sorted({point for point in points if points.count(point) > 1}))

    def test_changed_defaults_have_an_update_note(self):
        self.assertEqual([], missing_default_rows(active_values(), baseline_values(), changed_defaults_table()))

    def test_updated_defaults_table_has_the_current_values(self):
        current = active_values()
        table = changed_defaults_table()
        stale = []
        for key, (name, _old, new) in sorted(table.items()):
            actual = current.get(key)
            expected = "no line" if actual is None else actual
            if not same_value(new, expected):
                stale.append(f"{name}: table says {new}, template has {expected}")
        self.assertEqual([], stale)

    def test_changed_defaults_test_catches_a_missing_row(self):
        current = {"a.b": "2", "gone": None, "same": "5"}
        baseline = {"a.b": "1", "gone": "3", "same": "5", "unknown": None}
        table = {"a.b": ("a.b", "1", "2"), "same": ("same", "5", "5")}
        self.assertEqual(["gone: 3 -> no line"], missing_default_rows(current, baseline, table))
        del table["a.b"]
        self.assertEqual(["a.b: 1 -> 2", "gone: 3 -> no line"],
                         missing_default_rows(current, baseline, table))


if __name__ == "__main__":
    unittest.main()
