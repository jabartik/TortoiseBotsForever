"""The checked ledge and hazard splines must survive idle initialization."""
import unittest
from pathlib import Path


MOVES = (Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text(
    encoding="utf-8"
)
LEDGE = MOVES.split("bool MovementAction::StepDownOffLedge(", 1)[1].split("\n}\n", 1)[0]


class RawSplineWiring(unittest.TestCase):
    def test_mesh_side_step_is_a_player_follow_fallback_before_the_vetoes(self):
        ledge_search = "SelectLedgeStepDownPoint(from, goal, groundAt, landingSafe, clearLine, pathFromLanding, wakes);"
        side_search = "SelectMeshSideStep(from, goal, groundAt, landingSafe, clearLine, pathFromLanding, wakes);"
        self.assertRegex(LEDGE, r"if \(!ledgeStepDown\.Due\([^\n]+\)\s*return false;")
        self.assertLess(LEDGE.index("if (beingHit)"), LEDGE.index("ledgeStepDown.Due("))
        self.assertRegex(LEDGE, r"bool const ledge = UseLedgeStepDown\(true, incomplete, partialEndDistance, beingHit\);\s*"
                         r'bool const followSideStep = incomplete && getName\(\) == "follow" &&\s*'
                         r"map->IsNonRaidDungeon\(\) && !bot->IsInCombat\(\) &&\s*"
                         r"!ai->IsStateActive\(BotState::BOT_STATE_COMBAT\) &&\s*"
                         r"target == ai::PlayerDungeonRealPlayer\(ai, bot\) &&\s*"
                         r"TortoiseBots::run::RunRoleOf\(bot\) != ai::OwnerRunRole::BotLed;")
        self.assertNotIn("if (!ledge)", LEDGE[:LEDGE.index(side_search)])
        self.assertIn("SelectLedgeRecovery(ledge, followSideStep,", LEDGE)
        self.assertLess(LEDGE.index(ledge_search), LEDGE.index(side_search))
        self.assertRegex(LEDGE[LEDGE.index(side_search):], r"if \(!choice\.valid\)\s*\{\s*"
                         r"ledgeStepDown\.Probed\(nowMs, ledge \? LedgeProbeResult::NoFloor : LedgeProbeResult::NotStuck\);")
        for veto in ("ai::StandLeashRouteVetoed(", "ai::PlayerDungeonFollowRouteBlocked(", "ai::RunWalkDoorVetoed("):
            self.assertLess(LEDGE.index(side_search), LEDGE.index(veto))

    def test_door_vetoes_stamp_the_probe_clock(self):
        self.assertRegex(LEDGE, r"ai::PlayerDungeonFollowRouteBlocked\([^;]+\|\|\s*"
                         r"ai::RunWalkDoorVetoed\([^\n]+\)\s*\{\s*"
                         r"ledgeStepDown\.Probed\(nowMs, LedgeProbeResult::NotStuck\);\s*return false;")

    def test_ledge_event_marks_the_side_step(self):
        self.assertRegex(LEDGE, r'logEvent\(ai, "LedgeStepDown",[^;]+\(sideStep \? "\|side=1" : ""\)\);')

    def test_ledge_starts_idle_before_launching_the_two_legs(self):
        self.assertRegex(LEDGE, r"mm\.MoveIdle\(\);[^\n]*\n\s*mm\.Update\(0\);")
        self.assertLess(LEDGE.index("mm.Update(0);"), LEDGE.index("init.Launch()"))
        self.assertIn("init.MovebyPath(legs);", LEDGE)

    def test_ledge_only_counts_a_successful_launch(self):
        stepped = "ledgeStepDown.Probed(nowMs, LedgeProbeResult::Stepped);"
        self.assertEqual(LEDGE.count(stepped), 1)
        self.assertRegex(LEDGE, r"launchMs = init\.Launch\(\);\s*if \(launchMs <= 0\)\s*\{\s*"
                         r"ledgeStepDown\.Probed\(nowMs, LedgeProbeResult::NotStuck\);\s*return false;\s*\}\s*"
                         r"ledgeStepDown\.Probed\(nowMs, LedgeProbeResult::Stepped\);")
        self.assertRegex(LEDGE, r"if \(ex \* ex[^\n]+\)\s*\{\s*"
                         r"ledgeStepDown\.Probed\(nowMs, LedgeProbeResult::NotStuck\);\s*return false;")

    def test_hazard_detour_starts_idle_before_launch(self):
        chase = MOVES.split("bool MovementAction::ChaseNearTarget(", 1)[1].split("\n}\n", 1)[0]
        hazard = chase.split("if (hazardPath)\n", 1)[1].split("return true;", 1)[0]
        self.assertRegex(hazard, r"mm\.MoveIdle\(\);[^\n]*\n\s*mm\.Update\(0\);")
        self.assertLess(hazard.index("mm.Update(0);"), hazard.index("init.Launch()"))
