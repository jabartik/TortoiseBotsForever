#!/usr/bin/env python3
"""Wiring pins for the refused travel search (TravelRefusedGoalPolicy.h): the memory only stands in for the search.

A held turn must fail, count and recover as the search it replaces, so MoveTo2 knows nothing of it, and the memory
is the travel action's own, kept only when the search gave no walk and nothing was dispatched.
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1] / "ai" / "playerbot" / "strategy"


def read(name):
    return (ROOT / name).read_text(encoding="utf-8")


def body(src, signature):
    start = src.index(signature)
    return src[start:src.index("\n}\n", start)]


MOVE = read("actions/MovementActions.cpp")
TRAVEL = read("actions/MoveToTravelTargetAction.cpp")


class RefusedGoalWiring(unittest.TestCase):
    def test_the_memory_stands_in_for_the_search_only(self):
        resolve = body(MOVE, "TravelPath MovementAction::ResolveMovePath(")
        self.assertEqual(len(re.findall(r"HeldTravelSearch\(startPosition, endPosition, (?:true|false)\)", resolve)), 2)
        self.assertIn("path = startPosition.GetPathTo(endPosition, bot);", resolve)
        self.assertIn("TravelNodeMap::LastRouteFail() = held->routeFail;", resolve)
        self.assertLess(resolve.index("NoteTravelSearch("),
                        resolve.index("lastMove.lastPath.GetBack().distance(endPosition) <= outMovePath"))

    def test_the_move_itself_knows_nothing_of_it(self):
        move = body(MOVE, "bool MovementAction::MoveTo2(")
        for name in ("travelMemory", "travelMiss", "HeldTravelSearch", "travelGoalHeld", "MOVE_FAIL_GOAL_REFUSED"):
            self.assertNotIn(name, move)

    def test_each_bot_keeps_it_and_only_without_a_dispatch(self):
        execute = body(TRAVEL, "bool MoveToTravelTargetAction::Execute(")
        walk = execute.index('bool canMove = MoveTo(mapId, x, y, z, false, false, false, false, "move_travel");')
        self.assertLess(execute.index("travelMemory = ai::TravelGoalMemoryApplies(ask) ? &refusedGoals : nullptr;"), walk)
        self.assertLess(walk, execute.index("travelMemory = nullptr;"))
        self.assertIn("refusedGoals.Remember(travelMiss, canMove, WorldTimer::getMSTime());", execute)
        self.assertIn('ai::RefusedTravelGoals& refusedGoals = AI_VALUE(LastMovement&, "last movement").refusedGoals;', execute)
        self.assertNotRegex(MOVE, r"(?m)^\s*(static )?ai::RefusedTravelGoals \w+;")

    def test_a_hop_teleport_or_rescue_forgets(self):
        last = read("values/LastMovementValue.h")
        self.assertIn("RefusedTravelGoals refusedGoals;", last)
        clear = last[last.index("void ClearRoute()"):]
        self.assertIn("refusedGoals.Clear();", clear[:clear.index("}")])
        execute = body(TRAVEL, "bool MoveToTravelTargetAction::Execute(")
        step = execute.index("if (!canMove && TryStepTowardTarget(location))")
        self.assertLess(step, execute.index("refusedGoals.Clear();", step))
        # Every acknowledged teleport (mesh hop, rescues) clears the route, pinned by test_teleport_route_invalidation.


if __name__ == "__main__":
    unittest.main()
