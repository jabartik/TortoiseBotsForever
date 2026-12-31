"""A Protection warrior alone attacks normally instead of ranged pulling and waiting.

AttackAnythingAction enters the pull path for any bot carrying the Protection
kit and a loaded ranged weapon. Alone, with no other living party member near,
there is no party to wait for, so it must fall through to the normal attack
order. Pins the nearby-member gate and its existing helper.

Run: python3 -m unittest tools/test_solo_warrior_pull_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
CHOOSE = ROOT / "ai/playerbot/strategy/actions/ChooseTargetActions.cpp"
TRIGGERS = ROOT / "ai/playerbot/strategy/triggers/GenericTriggers.cpp"


def body(text, signature):
    start = text.index(signature)
    opening = text.index("{", start)
    depth = 1
    index = opening + 1
    while depth:
        depth += (text[index] == "{") - (text[index] == "}")
        index += 1
    return text[start:index]


def flat(text):
    return re.sub(r"\s+", " ", text)


class SoloWarriorPullWiringTest(unittest.TestCase):
    def setUp(self):
        self.choose = CHOOSE.read_text()
        self.triggers = TRIGGERS.read_text()
        self.execute = body(self.choose, "bool ai::AttackAnythingAction::Execute(")

    def test_pull_path_requires_another_living_group_member_near(self):
        pull = self.execute[self.execute.index('if (ai->HasStrategy("pull"'):]
        pull = pull[:pull.index('Event pullEvent("attack anything"')]
        condition = flat(pull[pull.index("if (strategy->CanDoPullAction"):])
        self.assertIn("!NoGroupMemberNear(bot)", condition)
        self.assertLess(condition.index("strategy->CanDoPullAction"), condition.index("!NoGroupMemberNear(bot)"))
        self.assertLess(condition.index("!NoGroupMemberNear(bot)"), condition.index('"item count", "ammo"'))

    def test_skipping_pull_falls_through_to_normal_attack(self):
        pull = self.execute.index('ai->DoSpecificAction("pull my target"')
        fallback = self.execute[pull:]
        normal_order = fallback.index('context->GetValue<ObjectGuid>("attack target")->Set(grindTarget->GetGUID())')
        reach = fallback.index('ai->DoSpecificAction(rangedKit ? "reach spell" : "reach melee"')
        self.assertLess(normal_order, reach)

    def test_near_helper_means_another_living_member_on_the_same_map(self):
        helper = flat(body(self.triggers, "bool ai::NoGroupMemberNear(Player* bot)"))
        self.assertIn("Group* const group = bot ? bot->GetGroup() : nullptr;", helper)
        self.assertIn("if (!group) return true;", helper)
        self.assertIn("member != bot", helper)
        self.assertIn("member->IsInWorld()", helper)
        self.assertIn("member->IsAlive()", helper)
        self.assertIn("member->GetMapId() == bot->GetMapId()", helper)
        self.assertIn("sServerFacade.GetDistance2d(bot, member) <= sPlayerbotAIConfig.sightDistance", helper)
        self.assertIn("return false;", helper)
        self.assertIn("return true;", helper)

    def test_attack_source_includes_the_near_helper_declaration(self):
        self.assertIn('#include "playerbot/strategy/triggers/GenericTriggers.h"', self.choose)


if __name__ == "__main__":
    unittest.main()
