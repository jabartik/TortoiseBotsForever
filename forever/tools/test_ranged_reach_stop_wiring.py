"""A ranged reach's walk ends where its target is first in sight and in reach, outside dungeon runs.

The reach trigger goes quiet once the target is seen and in range, a cast bar is refused while walking and the
engine sleeps through the walk, so without a per-tick check the bot walks on to its booked end: with the chase
fallback, to the target itself. The stop rule is RangedReachWalkStops (tools/test_ranged_approach_policy.cpp);
these pins prove the host code asks it during the walk.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
REACH_H = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.h").read_text()
REACH_CPP = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
ORDERS_CPP = (ROOT / "forever/src/host/TbOrders.cpp").read_text()


def body(text, start, end="\n}"):
    i = text.index(start) if start in text else None
    if i is None:
        raise AssertionError("missing: " + start)
    return text[i:text.index(end, i + len(start))]


class RangedReachStopWiringTest(unittest.TestCase):
    def test_hostile_ranged_reach_remembers_the_walk_it_launched(self):
        execute = body(REACH_H, "virtual bool Execute(Event& event) override", "\n        }\n\n        // How a reach")
        self.assertIn("!isFriend && range > ATTACK_DISTANCE && !RequiresAttackableTarget();", execute)
        # Ranged is asked after the move: the hunter's melee fallback walks from inside it.
        self.assertLess(execute.index("MoveIntoRange(target, chaseDist)"), execute.index("ai->IsRanged(bot)"))
        self.assertIn('ai->HasStrategy("ranged", BotState::BOT_STATE_COMBAT)', execute)
        # Only a spline this reach launched: a flee or follow already under way is not the reach's to stop.
        self.assertIn("bot->movespline->GetId() != splineBefore", execute)
        self.assertIn("lm.reachWalkSplineId = bot->movespline->GetId();", execute)

    def test_walk_stops_once_in_sight_and_in_reach(self):
        fn = body(REACH_CPP, "void ai::RangedReachWalkSupervise(PlayerbotAI* ai, Player* bot)")
        self.assertIn("bot->movespline->GetId() != lm.reachWalkSplineId", fn)
        # The rule itself and its cases: tools/test_ranged_approach_policy.cpp. A hunter gives it Auto Shot's minimum.
        self.assertIn('if (bot->GetClass() == CLASS_HUNTER)\n        ai->GetSpellRange("auto shot", &shotMax, &shotMin);', fn)
        self.assertIn("RangedReachWalkStops(dist, lm.reachWalkRange, shotMin, true, inRun)", fn)
        self.assertRegex(fn, r"RangedReachWalkStops\(dist, lm.reachWalkRange, shotMin,\s+"
                             r"inReach && bot->IsWithinLOSInMap\(target, LINEOFSIGHT_ALL_CHECKS\), inRun\)")
        self.assertIn("bool const inRun = TortoiseBots::run::BotInLiveRun(bot);", fn)
        self.assertIn("ai->StopMoving();", fn)
        # The engine booked a sleep for the whole walk: it wakes to cast.
        self.assertIn("ai->ClearActionClock();", fn)

    def test_every_tick_asks(self):
        tick = body(ORDERS_CPP, "void BeforeEngineTick(Player* bot, PlayerbotAI* ai)")
        self.assertIn("\n    ai::RangedReachWalkSupervise(ai, bot);\n", tick)


if __name__ == "__main__":
    unittest.main()
