#!/usr/bin/env python3
"""Check which movement paths can ask the dungeon walk floor rule."""

import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
MOVE = "ai/playerbot/strategy/actions/MovementActions.cpp"
HOST = "forever/src/host/TbHostWalkFloor.cpp"
KEY = "TortoiseBots.Run.WalkFloorCheck"


def text(path):
    return (ROOT / path).read_text()


def body(path, name):
    source = text(path)
    if name + "(" not in source:
        return ""
    start = source.index(name + "(")
    return source[start:source.index("\n}", start)]


class WalkFloorWiring(unittest.TestCase):
    def test_default_and_log_only(self):
        self.assertIn(f"{KEY} = 0", text("forever/conf/tortoisebots.conf.dist"))
        self.assertIn("walkFloorCheck = 0;", text("runtime/DungeonRunTuning.h"))
        loader = body("forever/src/host/run/TbRunTuning.cpp", "void LoadConfig")
        self.assertIn(f'GetIntDefault("{KEY}", defaults.walkFloorCheck, true)', loader)
        policy = text("forever/src/host/run/TbWalkFloorPolicy.h")
        self.assertIn("mode == 1", policy)
        self.assertRegex(policy, r"mode == 0 \|\| !goal\.run\)\s+return WalkFloorDecision::Walk")

    def test_scope(self):
        member = body("forever/src/host/run/TbRun.cpp", "uint32 WalkFloorRunOfMember")
        for guard in ("IsPlayerLed", "rec->leader", "rec->bound", "IsNonRaidDungeon", "isRaidGroup", "InRunInstance",
                      "PlanStepKind::MoveDirect"):
            self.assertIn(guard, member)
        scope = body(HOST, "std::uint32_t ai::WalkFloorRun")
        for guard in ("IsInCombat()", "IsInWater()", "IsUnderWater()", "GetTransport()"):
            self.assertIn(guard, scope)
        self.assertNotIn("WalkFloor", body(MOVE, "bool MovementAction::GuardedChase"))
        self.assertNotIn("WalkFloor", body(MOVE, "bool MovementAction::ChaseTo"))

    def test_reads_existing_paths_and_ignores_direct_and_swim(self):
        follow = body(HOST, "void ai::WalkFloorFollow")
        self.assertIn("FOLLOW_MOTION_TYPE", follow)
        self.assertIn("GetId()", follow)
        self.assertIn("_Spline()", follow)
        self.assertNotIn("CalculatePath", follow)
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement")
        self.assertIn("pointPath", dispatch)
        self.assertIn("!exactRoute && !swimLeg", dispatch)
        self.assertIn("WalkFloorRefused", dispatch)
        self.assertIn("WalkFloorRefused", body(MOVE, "bool MovementAction::LaunchLandWalk"))
        point = body(MOVE, "bool MovementAction::MoveTo2")
        self.assertIn("!react && !noPath && !exactRoute && !swimLeg && !playerOrdered", point)
        self.assertIn('getName() == "return to stay position"', point)
        self.assertIn("WalkFloorWaiting", body(MOVE, "bool MovementAction::GuardedFollow"))

    def test_off_keeps_orders_events_and_logs(self):
        follow = body(HOST, "void ai::WalkFloorFollow")
        tick = text("forever/src/host/TbOrders.cpp")
        self.assertIn("ai::WalkFloorFollow(ai, bot);", tick)
        self.assertNotIn("WalkFloor", body("forever/src/host/TbOrders.cpp", "std::string RunVerb"))
        self.assertLess(follow.index("if (!mode"), follow.index("WalkFloorFollowGoal("))
        guard = body(HOST, "static bool WalkFloorRefused")
        self.assertLess(guard.index("if (!mode"), guard.index("JudgeWalkFloor("))
        self.assertLess(guard.index("JudgeWalkFloor("), guard.index("sLog.outString("))
        self.assertNotIn("NoteRun", guard + follow)

    def test_a_held_stay_walk_does_not_enter_failure_backoff(self):
        stay = body("ai/playerbot/strategy/actions/PositionAction.cpp", "bool ReturnToStayPositionAction::Execute")
        held = stay[stay.index("MOVE_FAIL_WALK_FLOOR"):stay.index("if (doorHeld)")]
        self.assertIn("lastMove.positionMoveFailMs = 0", held)
        self.assertIn("backoff.attemptOn = false", held)
        self.assertIn("return false", held)


if __name__ == "__main__":
    unittest.main()
