"""A healer walks until he sees his hurt friend, and the stand pull's leash does not take him back.

The rules and their cases are in tools/test_heal_sight_walk.cpp; these pins prove the host code asks them.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
REACH_H = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.h").read_text()
REACH_CPP = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
CONFIG_CPP = (ROOT / "ai/playerbot/PlayerbotAIConfig.cpp").read_text()


def body(text, start, end="\n}"):
    if start not in text:
        raise AssertionError("missing: " + start)
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class HealSightWalkWiringTest(unittest.TestCase):
    def test_key_is_on_by_default(self):
        self.assertIn('healerSightWalk = config.GetBoolDefault("AiPlayerbot.HealerSightWalk", true);', CONFIG_CPP)

    def test_reach_asks_the_sight_walk_before_the_fraction_walk(self):
        move = body(REACH_H, "virtual bool MoveIntoRange(Unit* target, float distance)", "\n        }\n")
        self.assertLess(move.index("if (MoveIntoHealSight(target))"), move.index("MoveIntoRangeAlongPath(target, distance)"))

    def test_the_walk_follows_the_path_and_keeps_its_limits(self):
        fn = body(REACH_H, "bool MoveIntoHealSight(Unit* target)", "\n        }\n")
        self.assertIn("HealSightWalkWanted(HealSightFactsOf(ai, bot, target, range))", fn)
        self.assertIn("targetPosition.getPathStepFrom(botPosition, bot)", fn)
        self.assertIn("SelectHealSightPoint(points, sees, stepOk)", fn)
        self.assertIn("HealSightDrop(from, to)", fn)                 # no ledge, no hop
        self.assertIn("LINEOFSIGHT_CHECK_GOBJECT", fn)               # no closed door
        self.assertIn("InsideAoeEffect(ring, to.x, to.y, to.z)", fn)  # no cloud
        self.assertIn("IsHazardNearPosition(spot)", fn)
        self.assertIn("LeashSourceScope const sightScope(*this, StandLeashSource::HealSight);", fn)
        self.assertIn("lm.reachWalkSight = true;", fn)

    def test_walk_is_checked_every_tick(self):
        fn = body(REACH_CPP, "void ai::RangedReachWalkSupervise(PlayerbotAI* ai, Player* bot)")
        self.assertIn("if (lm.reachWalkSight)", fn)
        self.assertIn("HealSightWalkStops(", fn)

    def test_both_walks_back_ask_first(self):
        back = body(REACH_CPP, "bool ai::StandPullLeashSupervise(")
        self.assertIn("if (HealSightBlindSpot(ai, bot, wx, wy, wz))", back)
        reach = body(REACH_CPP, "// A point move (to the edge toward the target, or back to it)", "\n}")
        self.assertIn("HealSightBlindSpot(ai, bot, wx, wy, wz)", reach)


if __name__ == "__main__":
    unittest.main()
