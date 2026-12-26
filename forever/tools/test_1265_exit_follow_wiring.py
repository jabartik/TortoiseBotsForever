#!/usr/bin/env python3
"""No running core follow and no walk of a bot's own leads out of the instance past its master (#1265).

Run: python3 -m unittest forever/tools/test_1265_exit_follow_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text()


STRATEGY = read("ai/playerbot/strategy/generic/FollowMasterStrategy.cpp")
TRIGGERS = read("ai/playerbot/strategy/triggers/RangeTriggers.h")
CONTEXT = read("ai/playerbot/strategy/triggers/TriggerContext.h")
SLICE = read("forever/src/slice/SliceAiObjectContext.cpp")  # the registry the module builds from
MOVES = read("ai/playerbot/strategy/actions/MovementActions.cpp")
FORMATIONS = read("ai/playerbot/strategy/values/Formations.cpp")


class ExitFollowWiring(unittest.TestCase):
    def test_a_running_follow_is_stopped_by_a_reaction_checked_every_tick(self):
        start = STRATEGY.index("void FollowMasterStrategy::InitReactionTriggers(")
        reactions = STRATEGY[start:STRATEGY.index("\n}\n", start)]
        self.assertIn('"exit follow",\n        NextAction::array(0, new NextAction("stop follow"', reactions)
        self.assertIn('creators["exit follow"] = [](PlayerbotAI* ai) { return new ExitFollowTrigger(ai); };', CONTEXT)
        self.assertIn('creators["exit follow"] = [](PlayerbotAI* ai) { return new ExitFollowTrigger(ai); };', SLICE)
        start = TRIGGERS.index("class ExitFollowTrigger")
        trigger = TRIGGERS[start:TRIGGERS.index("class StopFollowTrigger", start)]
        self.assertIn('Trigger(ai, "exit follow", 1)', trigger)
        self.assertIn("FOLLOW_MOTION_TYPE", trigger)
        self.assertIn("ai::FollowNearExit(bot, target, bot->GetCombatReach() + target->GetCombatReach())", trigger)
        # the hold skips a bot on a transport, so a stopped follow there would only start again
        self.assertIn("bot->GetTransport() ||", trigger)

    def test_the_running_follow_is_not_judged_by_the_formations_moved_slot(self):
        # Near formation, follow started mid-room, leader stops with his back 3 yd from the exit: the formation's slot is
        # already moved clear of it, the core follow keeps its own angle and walks into it.
        start = TRIGGERS.index("class ExitFollowTrigger")
        trigger = TRIGGERS[start:TRIGGERS.index("class StopFollowTrigger", start)]
        for slot in ("\"formation\"", "getOffset", "GetAngle", "GetLocation"):
            self.assertNotIn(slot, trigger)
        self.assertNotIn("FollowTouchesExit", FORMATIONS)

    def test_both_launches_judge_the_final_path_before_the_bot_moves(self):
        self.assertEqual(MOVES.count("ai::PathCrossesExit(bot, "), 2)
        for path in ("pointPath", "points"):
            at = MOVES.index("ai::PathCrossesExit(bot, " + path + ")")
            spline = MOVES.index("init.MovebyPath(" + path + ");", at)
            self.assertIn("new DispatchedPathPointGenerator(", MOVES[at:spline])
            self.assertLess(spline, MOVES.index("init.Launch()", at))

    def test_a_master_who_left_is_followed(self):
        start = FORMATIONS.index("bool ai::PathCrossesExit(")
        body = FORMATIONS[start:FORMATIONS.index("\n}\n", start)]
        self.assertIn("master->GetMap() == bot->GetMap()", body)
        self.assertIn("!botAi->PortalFollowActive()", body)
        self.assertIn("ai::ExitPathCrosses(", body)


if __name__ == "__main__":
    unittest.main()
