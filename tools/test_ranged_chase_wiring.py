"""The ranged chase without a fixed angle (AiPlayerbot.RangedChaseOwnSide): the glue in ChaseTo.

    python3 tools/test_ranged_chase_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


MOVES = read("ai/playerbot/strategy/actions/MovementActions.cpp")
CHASE = MOVES[MOVES.index("bool MovementAction::ChaseTo("):MOVES.index("float MovementAction::MoveDelay(")]


class RangedChaseWiring(unittest.TestCase):
    def test_key_off_by_default(self):
        self.assertIn('rangedChaseOwnSide = config.GetBoolDefault("AiPlayerbot.RangedChaseOwnSide", false);',
                      read("ai/playerbot/PlayerbotAIConfig.cpp"))
        self.assertIn("bool rangedChaseOwnSide = false;", read("ai/playerbot/PlayerbotAIConfig.h"))
        self.assertIn("AiPlayerbot.RangedChaseOwnSide = 0", read("forever/conf/aiplayerbot.conf.dist"))

    def test_only_the_key_changes_the_angle(self):
        ask = CHASE.index("if (sPlayerbotAIConfig.rangedChaseOwnSide)")
        self.assertIn("ai::ChooseChaseBearing(ai->IsRanged(bot) || ai->IsHeal(bot), ai->IsTank(bot),", CHASE[ask:])
        self.assertIn("behind, distance, angle, obj->GetRelativeAngle(bot));", CHASE[ask:])
        # The stay-behind rule is settled first, and the guards plan against the angle chosen here.
        self.assertLess(CHASE.index("angle = GetFollowAngle() / 3 + obj->GetOrientation() + M_PI;"), ask)
        self.assertLess(ask, CHASE.index("HoldChaseOutsideKeepout(obj, distance)"))
        self.assertLess(ask, CHASE.index("obj->ToAbsoluteAngle(angle)"))

    def test_core_gets_no_angle_on_the_own_side(self):
        self.assertIn("else if (ownSide)\n        mm.MoveChase((Unit*)obj, ChaseRange(distance));\n    else\n"
                      "        mm.MoveChase((Unit*)obj, distance, angle);", CHASE)

    def test_out_of_sight_walk_reads_no_angle(self):
        start = CHASE.index("if (distanceToTarget > sPlayerbotAIConfig.sightDistance ||")
        far = CHASE[start:CHASE.index("return MoveTo(targetPosition.GetMapId(), farX, farY, farZ);", start)]
        self.assertNotIn("angle", far)
        self.assertNotIn("ownSide", far)


if __name__ == "__main__":
    unittest.main()
