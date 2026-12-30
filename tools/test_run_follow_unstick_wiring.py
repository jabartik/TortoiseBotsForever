"""The bot-only run follow recovery uses the guarded walking path."""
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
FOLLOW = (ACTIONS / "FollowActions.cpp").read_text()
MOVE = (ACTIONS / "MovementActions.cpp").read_text()
HOST = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()


def body(source, signature):
    start = source.find(signature)
    if start < 0:
        raise AssertionError(f"Missing {signature}")
    return source[start:source.index("\n}\n", start)]


class RunFollowUnstickWiring(unittest.TestCase):
    def test_blocked_followers_are_observed_without_running_a_recovery(self):
        follow = body(FOLLOW, "bool FollowAction::ExecuteDryFollow(")
        for check in ('getName() != "follow"', "GroundFollowOnFoot(bot)", "ai->CanMove(", "MOVEMENTFLAG_ROOT",
                      'HasStrategy("stay"', "RunHoldActive()", "StandLeashHoldsMember(", "HasSeatedMeal(",
                      "FollowShutDoorRoundHasPriority(", "PartyHoldFollow(", "SPELL_AURA_MOD_STEALTH"):
            self.assertIn(check, follow)
        self.assertIn('TakeStallReport(now, block != nullptr)', follow)
        self.assertIn('"follow-stall"', follow)
        self.assertIn('if (observeOnly)', follow)
        self.assertLess(follow.rindex("ExecuteFollow(target)"), follow.index("NoteSuccess(now)"))
        self.assertIn("return trail ? ExecuteFollow(followTarget) : ExecuteDryFollow(followTarget);",
                      body(FOLLOW, "bool FollowAction::Execute(Event&)"))

    def test_run_scope_keeps_rest_wait_and_hold_in_the_same_watch(self):
        scope = body(HOST, "std::optional<uint32> BotRunFollowUnstickId(")
        for check in ("PartyHasPlayer(", "isRaidGroup()", "rec->raid", "IsNonRaidDungeon()", "IsPlayerLed(",
                      "State::Running", "InRunInstance(", "Phase::Rest", "Phase::Wait", "Phase::Hold",
                      "StealthBaitRow(", "PlanStepKind::Sneak", "PartyGroupInCombat("):
            self.assertIn(check, scope)
        follow = body(FOLLOW, "bool FollowAction::ExecuteDryFollow(")
        self.assertIn("waiting = rec->run.phase == Phase::Rest || rec->run.phase == Phase::Wait", scope)
        self.assertIn("return rec->runId;", scope)
        self.assertIn("RunFollowUnstickPause(distance, waiting, target->isMoving()", follow)

    def test_recovery_clears_movement_and_requests_a_guarded_floor_walk(self):
        walk = body(MOVE, "bool MovementAction::WalkRunFollowUnstick(")
        for check in ("ClearRoute()", "splineId = 0", "StopMoving(false)", "UNIT_STAND_STATE_STAND",
                      "getPathStepFrom(", "SameLevelFloorHeight(", "FollowGroundLineClear(",
                      "reach < 3.0f || reach > 6.0f", "retryPoint", "MoveTo2(goal"):
            self.assertIn(check, walk)
        self.assertIn("!dispatchLaunched", walk)
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertIn("RunDoorPoint(", dispatch[dispatch.index("if (runUnstickPointWalk)"):])
        self.assertNotIn("Teleport", walk)

    def test_trace_records_the_path_handed_to_the_core(self):
        trace = body(MOVE, "std::string MovementAction::RunFollowStallState(")
        for field in ("flags", "stand", "finalized", "rooted", "stunned", "confused", "noFreeMove",
                      "runSpeed"):
            self.assertIn(field, trace)
        trace = body(MOVE, "void MovementAction::NoteRunFollowStall(")
        for field in ("points", "length", "launchMs", "priorFollow"):
            self.assertIn(field, trace)
        self.assertIn("runFollowLaunch.Record(pointPath, launchMs)", MOVE)
        # The land walk records a dropped launch (0 ms) too, outside the repair's own condition.
        self.assertRegex(MOVE, r"if \(launchMs > 0\)\s*\{\s+RememberFollowFloorRepair\("
                              r"bot, following, lastMove, points, repair\);\s+"
                              r"if \(refusedPrefix\)\s+RememberRefusedFollowPrefix\(bot, leader, lastMove, "
                              r"points\.back\(\)\);\s+"
                              r"else if \(SameRefusedFollow\(bot, lastMove, following\)\)\s+"
                              r"lastMove\.refusedFollowWalk = \{\};\s+\}\s+"
                              r"(?:if \(launchMs > 0 && leader && lastMove\.gapBlocked == leader->GetGUID\(\)\)\s+"
                              r"lastMove\.followRefusal\.unsupportedSinceMs\.reset\(\);\s+)?"
                              r"if \(followLaunch\)\s+followLaunch->Record\(points, launchMs\);")


if __name__ == "__main__":
    unittest.main()
