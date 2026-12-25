#!/usr/bin/env python3
"""Party cures check the cast rank's mana cost before planning a walk."""

import pathlib
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[2]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"


class CureReachMana(unittest.TestCase):
    def test_unaffordable_cure_skips_reach_but_keeps_cast_check_and_fallback(self):
        header = (ACTIONS / "GenericSpellActions.h").read_text(encoding="utf-8")
        start = header.index("class CurePartyMemberAction")
        cure = header[start:header.index("\n    };", start)]
        self.assertIn("NextAction** getPrerequisites() override;", cure)
        self.assertNotIn("isPossible() override", cure)

        source = (ACTIONS / "GenericSpellActions.cpp").read_text(encoding="utf-8")
        start = source.index("NextAction** CurePartyMemberAction::getPrerequisites()")
        body = source[start:source.index("\n}", start)]
        self.assertIn('ai->PayableRank(AI_VALUE2(uint32, "spell id", GetSpellName()))', body)
        self.assertRegex(body, r"TbSpellHelpers::PowerCost\(info, bot\) > uint32\(bot->GetPower\(POWER_MANA\)\)\)"
                               r"\s+return Action::getPrerequisites\(\);")
        self.assertIn("return CastSpellAction::getPrerequisites();", body)


if __name__ == "__main__":
    unittest.main()
