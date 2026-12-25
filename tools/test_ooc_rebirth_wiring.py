"""Check which party members can make a druid save Rebirth."""

import csv
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
DRUID = (ROOT / "ai/playerbot/strategy/druid/DruidTriggers.cpp").read_text()


class OocRebirthWiring(unittest.TestCase):
    def test_a_nearby_member_must_be_able_to_resurrect(self):
        start = DRUID.index("bool OocRebirthTrigger::IsTargetValid(")
        trigger = DRUID[start:DRUID.index("bool NoOffdpsTrigger::IsActive(", start)]
        self.assertRegex(
            trigger,
            r"if \(!KnowsNormalResurrection\(member, ai->IsRealPlayer\(member\)\)\)"
            r"\s*continue;\s*state\.livingResurrector = true;",
        )

    def test_real_players_must_know_one_of_the_audited_ranks(self):
        start = DRUID.index("bool KnowsNormalResurrection(")
        helper = DRUID[start:DRUID.index("\n}\n", start)]
        self.assertRegex(helper, r"if \(isRealPlayer\)\s*\{\s*for \(uint32 rank : ranks\)\s*if \(member->HasSpell\(rank\)\)")
        self.assertNotIn("GetLevel()", helper)
        self.assertIn("return memberAi && memberAi->HasSpell(spell);", helper)
        with (ROOT / "forever/data/spell-audit/class-spells.csv").open() as data:
            next(data)
            audited = {(row["class"], row["name"]): row["spell_ids"] for row in csv.DictReader(data)}
        for player_class, spell in (
            ("PRIEST", "resurrection"),
            ("PALADIN", "redemption"),
            ("SHAMAN", "ancestral spirit"),
        ):
            with self.subTest(player_class=player_class):
                ranks = ", ".join(audited[player_class.lower(), spell].split(";"))
                self.assertRegex(helper, rf'case CLASS_{player_class}:\s*return knows\("{spell}", \{{{ranks}\}}\);')


if __name__ == "__main__":
    unittest.main()
