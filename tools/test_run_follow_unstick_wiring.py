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
    def test_only_free_followers_in_bot_dungeon_runs_count_successes(self):
        follow = body(FOLLOW, "bool FollowAction::ExecuteDryFollow(")
        for check in ('getName() == "follow"', "GroundFollowOnFoot(bot)", "ai->CanMove()", "MOVEMENTFLAG_ROOT",
                      'HasStrategy("stay"', "RunHoldActive()", "StandLeashHoldsMember(", "HasSeatedMeal(",
                      "FollowShutDoorRoundHasPriority(", "PartyHoldFollow(", "SPELL_AURA_MOD_STEALTH"):
            self.assertIn(check, follow)
        self.assertLess(follow.index("ExecuteFollow(target)"), follow.index("NoteSuccess()"))
        self.assertIn("return ExecuteDryFollow(followTarget);", body(FOLLOW, "bool FollowAction::Execute(Event&)"))

    def test_run_scope_respects_players_raids_and_waits(self):
        scope = body(HOST, "std::optional<uint32> BotRunFollowUnstickId(")
        for check in ("PartyHasPlayer(", "isRaidGroup()", "rec->raid", "IsNonRaidDungeon()", "IsPlayerLed(",
                      "State::Running", "InRunInstance(", "Phase::Rest", "Phase::Wait", "Phase::Hold",
                      "StealthBaitRow(", "PlanStepKind::Sneak", "PartyGroupInCombat("):
            self.assertIn(check, scope)

    def test_recovery_clears_movement_and_requests_a_guarded_floor_walk(self):
        walk = body(MOVE, "bool MovementAction::WalkRunFollowUnstick(")
        for check in ("ClearRoute()", "splineId = 0", "StopMoving(false)", "UNIT_STAND_STATE_STAND",
                      "getPathStepFrom(", "SameLevelFloorHeight(", "FollowGroundLineClear(", '"follow-unstick"',
                      "flags", "stand", "finalized", "root", "reach < 3.0f || reach > 6.0f"):
            self.assertIn(check, walk)
        self.assertIn("WalkChecked(goal, false, true, false, nullptr, false, true) && dispatchLaunched", walk)
        self.assertNotIn("Teleport", walk)


if __name__ == "__main__":
    unittest.main()
