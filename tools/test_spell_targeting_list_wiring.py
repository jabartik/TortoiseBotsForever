"""The enemy-spell list of host/TbSpellTargetingPure.h (TargetsEnemy) against the spell-audit class list
(forever/data/spell-audit/class-spells.csv: the spell ids each class can learn on Forever, from the client data and the class
trainers). A wrong or missing rank id turns this red: every id of the list must be a rank of one of the named spells, and every
rank of those spells must be listed. The repository carries no effect or target data for player spells, so whether a spell
really aims at an enemy is not decided here (the unit test and the live refusal counts cover that); this proves identity only."""
import csv
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
HEADER = (ROOT / "forever/src/host/TbSpellTargetingPure.h").read_text()
CSV = ROOT / "forever/data/spell-audit/class-spells.csv"

# (class, spell name) of the list's enemy spells, and the ids that belong to no audited spell (older entries).
LISTED = [("mage", "blizzard"), ("hunter", "volley"), ("warlock", "rain of fire"), ("druid", "hurricane"),
          ("hunter", "flare"), ("rogue", "feint"), ("hunter", "disengage"), ("rogue", "slice and dice")]
OLDER = {402927, 1310994, 20271, 415423}
NOT_LISTED = [("warrior", "battle shout"), ("mage", "flamestrike"), ("paladin", "consecration")]


def ranks(cls, name):
    for line in CSV.read_text().splitlines():
        if line.startswith("#") or line.startswith("class,"):
            continue
        row = next(csv.reader([line]))
        if row[0] == cls and row[1] == name:
            return {int(i) for i in row[2].split(";") if i}
    raise AssertionError("no spell-audit row for %s %s" % (cls, name))


def listed_ids():
    start = HEADER.index("inline bool TargetsEnemy(")
    body = HEADER[start:HEADER.index("default:", start)]
    return {int(m) for m in re.findall(r"case (\d+):", body)}


class SpellTargetingListTest(unittest.TestCase):
    def test_every_listed_id_is_a_rank_of_a_named_spell_and_every_rank_is_listed(self):
        ids = listed_ids()
        expected = set()
        for cls, name in LISTED:
            expected |= ranks(cls, name)
        self.assertEqual(ids - OLDER, expected)
        self.assertTrue(OLDER <= ids)

    def test_the_spells_left_out_are_not_listed(self):
        ids = listed_ids()
        for cls, name in NOT_LISTED:
            self.assertFalse(ranks(cls, name) & ids, name)


if __name__ == "__main__":
    unittest.main()
