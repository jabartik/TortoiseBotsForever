#!/usr/bin/env python3
"""A failed walk to the planned flight master drops the flight plan.

The boarding master is the nearest one as the crow flies; from Darnassus and Teldrassil that is the Rut'theran master
at the foot of the tree, which the bot cannot walk to. The travel move drops the plan on the first refused walk so the
next move takes the ground route (through the Darnassus portal).
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SRC = (ROOT / "ai/playerbot/strategy/actions/MoveToTravelTargetAction.cpp").read_text()


class FlightPlanDrop(unittest.TestCase):
    def test_bot_at_the_master_keeps_the_plan(self):
        self.assertIn("toMasterYd > 2.0f * INTERACTION_DISTANCE", SRC)

    def test_refused_walk_to_master_drops_plan_before_counting(self):
        body = SRC[SRC.index("bool MoveToTravelTargetAction::Execute(Event& event)"):]
        fail = body[body.index("if (!canMove || noProgress)"):]
        drop = fail.index("if (hasFlightPlan && !canMove && toMasterYd > 2.0f * INTERACTION_DISTANCE)")
        self.assertLess(drop, fail.index("target->IncRetry(true);"))
        block = fail[drop:fail.index("target->IncRetry(true);")]
        for pin in ("ai::ClearFlightPlanForBot(ai);", '"FlightPlanDropped"', "target->SetRetry(true, 0);",
                    "return false;"):
            self.assertIn(pin, block)


if __name__ == "__main__":
    unittest.main()
