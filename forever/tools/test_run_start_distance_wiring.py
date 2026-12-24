"""Wiring pins for TBF #836: `.tb run start` refuses a party that does not stand at the step the run starts at.

The first order of a bot-led start is a move to that step, and the executor refuses a move past `AiPlayerbot.ReactDistance` from the
lead bot: a lead teleported to the wrong dungeon or wing used to start the run and only pause on that first order, pretending nothing
was wrong. The bot-led start now refuses `too-far` and names the distance. The pure rule is proven by
`forever/tools/test_run_start_check.cpp`; this file pins the one call site, its place before anything changes, and that a player-led
run (which follows the player, so the plan step is not a spot the tank must stand on) is left out.

Run: python3 -m unittest forever/tools/test_run_start_distance_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


def text(rel):
    return (ROOT / rel).read_text()


class RunStartDistance(unittest.TestCase):
    def test_the_bot_led_start_asks_the_pure_rule(self):
        run = text("forever/src/host/run/TbRun.cpp")
        start = run[run.index("StartOutcome StartRun("):run.index("StartOutcome StartPlayerLedRun(")]
        self.assertIn('#include "host/run/TbRunStartPure.h"', run)
        self.assertIn("startcheck::CheckStartDistance(place, leader->GetName(),", start)
        self.assertIn("plan->name, fromStep + (playerSteps ? 1 : 0));", start)
        self.assertIn('return refuse("too-far", far.detail);', start)
        self.assertIn("place.maxYd = sPlayerbotAIConfig.reactDistance;", start)
        self.assertIn("place.otherMap = leader->GetMapId() != plan->map;", start)

    def test_the_refusal_comes_before_the_start_changes_anything(self):
        run = text("forever/src/host/run/TbRun.cpp")
        start = run[run.index("StartOutcome StartRun("):run.index("StartOutcome StartPlayerLedRun(")]
        self.assertLess(start.index("CheckStartDistance"), start.index("Group* group = leader->GetGroup();"))

    def test_the_player_led_start_is_left_out(self):
        # A player-led run follows the player: the plan step is a target the party pulls near him, not where the tank must stand.
        run = text("forever/src/host/run/TbRun.cpp")
        player = run[run.index("StartOutcome StartPlayerLedRun("):run.index("StopOutcome StopRun(")]
        self.assertNotIn("CheckStartDistance", player)

    def test_the_refusal_is_documented(self):
        self.assertIn("`too-far`", text("forever/docs/TB-COMMANDS.md"))
        self.assertIn("too-far", text("docs/play/dungeon-run-leader.md"))
        self.assertIn("too-far", text("docs/play/commands/commander.md"))


if __name__ == "__main__":
    unittest.main()
