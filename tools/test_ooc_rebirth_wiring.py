"""Check which party members can make a druid save Rebirth."""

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

        self.assertRegex(DRUID, r"if \(isRealPlayer\)\s*return member->GetLevel\(\) >= learnLevel;")
        self.assertIn("return memberAi && memberAi->HasSpell(spell);", DRUID)
        for player_class, spell, level in (
            ("PRIEST", "resurrection", 10),
            ("PALADIN", "redemption", 12),
            ("SHAMAN", "ancestral spirit", 12),
        ):
            with self.subTest(player_class=player_class):
                self.assertRegex(DRUID, rf'case CLASS_{player_class}:\s*spell = "{spell}";\s*learnLevel = {level};')


if __name__ == "__main__":
    unittest.main()
