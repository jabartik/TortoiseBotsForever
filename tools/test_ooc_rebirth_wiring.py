"""Check which party members can make a druid save Rebirth."""

import csv
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
DRUID = (ROOT / "ai/playerbot/strategy/druid/DruidTriggers.cpp").read_text()
STRATEGY = (ROOT / "ai/playerbot/strategy/druid/DruidStrategy.cpp").read_text()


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
            ("DRUID", "revive"),
        ):
            with self.subTest(player_class=player_class):
                ranks = ", ".join(audited[player_class.lower(), spell].split(";"))
                self.assertRegex(helper, rf'case CLASS_{player_class}:\s*return knows\("{spell}", \{{{ranks}\}}\);')

    def test_a_druid_casts_revive_out_of_combat_and_saves_rebirth(self):
        start = STRATEGY.index("void DruidStrategy::InitNonCombatTriggers(")
        rows = STRATEGY[start:STRATEGY.index("\n}\n", start)]
        self.assertRegex(rows, r'"party member dead",\s*NextAction::array\(0, new NextAction\("revive", ACTION_EMERGENCY\), NULL\)')
        start = DRUID.index("bool OocRebirthTrigger::IsTargetValid(")
        trigger = DRUID[start:DRUID.index("bool NoOffdpsTrigger::IsActive(", start)]
        known = trigger.index('if (ai->HasSpell("revive"))')
        self.assertLess(known, trigger.index('"revive targets"'))

    def test_revive_is_not_tried_without_the_spell_or_the_mana(self):
        actions = (ROOT / "ai/playerbot/strategy/druid/DruidActions.cpp").read_text()
        start = actions.index("bool CastReviveAction::isUseful()")
        useful = actions[start:actions.index("\n}\n", start)]
        self.assertIn("spell && uint32(bot->GetPower(POWER_MANA)) >= TbSpellHelpers::PowerCost(spell, bot)", useful)
        self.assertIn("ResurrectPartyMemberAction::isUseful()", useful)


if __name__ == "__main__":
    unittest.main()
