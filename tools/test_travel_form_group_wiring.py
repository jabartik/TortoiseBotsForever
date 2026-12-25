"""A shapeshift travel form drops for a group fight or heal the bot can serve, and only for one.

Run: python3 -m unittest tools/test_travel_form_group_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
CODE = (ROOT / "ai/playerbot/strategy/actions/CheckMountStateAction.cpp").read_text()


def between(start, end):
    i = CODE.index(start)
    return CODE[i:CODE.index(end, i)]


class TravelFormGroupWiringTest(unittest.TestCase):
    def test_only_members_in_reach_count(self):
        counts = between("bool CountsForTravelForm(", "\n}\n")
        self.assertIn("TravelFormGroupMemberCounts(bot->GetDistance(member), sPlayerbotAIConfig.sightDistance, "
                      "inTravelForm)", counts)
        for name in ("bool GroupMemberNeedsHeal(", "bool GroupInFight("):
            self.assertIn("CountsForTravelForm(bot, member, inTravelForm)", between(name, "\n}\n"))

    def test_the_decision_gets_both_facts(self):
        self.assertIn("facts.groupFights = GroupInFight(bot, travelForm);", CODE)
        self.assertIn("facts.groupNeedsHeal = GroupMemberNeedsHeal(bot, travelForm);", CODE)

    def test_a_form_left_for_a_heal_is_blocked_too(self):
        unmount = between("bool CheckMountStateAction::UnMount()", "\n}\n")
        self.assertIn("GroupInFight(bot, true) || GroupMemberNeedsHeal(bot, true);", unmount)


if __name__ == "__main__":
    unittest.main()
