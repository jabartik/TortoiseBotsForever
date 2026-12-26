#!/usr/bin/env python3
"""Movement routes used by a run member reach the shared shut-door gate."""
from collections import Counter
import re
import unittest

from test_own_step_door_veto_wiring import FOLLOW, MOVES, REACH, REACH_H, ROOT, RUN, function_body, read

ORDERS = "forever/src/host/TbOrders.cpp"
BRAIN = "forever/src/host/TbEngineBrain.cpp"
RAID_TACTICS = "forever/src/host/TbHostRaidTactics.cpp"
BOSS_PLAN = "forever/src/host/TbHostBossPlanFight.cpp"
BOSS_TACTICS = "forever/src/slice/SliceBossTactics.cpp"
ACTIONS = "ai/playerbot/strategy/actions"

MOTION = re.compile(r"(?:\.|->)(Launch|LaunchMoveSpline|MovePoint|MoveFollow|MoveChase|MoveJump|MoveCharge)\(")


class RunWalkDoorWiring(unittest.TestCase):
    def test_inventory_of_direct_engine_launches(self):
        checked = {
            MOVES: {"Launch": 8, "LaunchMoveSpline": 1, "MovePoint": 2, "MoveFollow": 1, "MoveJump": 1},
            REACH: {"Launch": 1},
            FOLLOW: {"MoveJump": 1},
            ORDERS: {"Launch": 1},
            RAID_TACTICS: {"MoveCharge": 1},
            BOSS_TACTICS: {"Launch": 1},
            # Travel launches here board or leave a transport. Camp jobs run outdoors. The last follow is a pet.
            ACTIONS + "/MoveToTravelTargetAction.cpp": {"LaunchMoveSpline": 1, "MovePoint": 1},
            ACTIONS + "/RpgCampAction.cpp": {"MovePoint": 1},
            ACTIONS + "/GenericActions.cpp": {"MoveFollow": 1},
        }
        sources = [str(p.relative_to(ROOT)) for p in (ROOT / "ai/playerbot").rglob("*.cpp")]
        sources.extend((ORDERS, BRAIN, RAID_TACTICS, BOSS_PLAN, BOSS_TACTICS))
        found = {path: hits for path in sources if (hits := Counter(MOTION.findall(read(path))))}
        self.assertEqual(found, checked)

    def test_point_and_spline_launches(self):
        for path, name, launch in (
            (MOVES, "ai::RunDoorPoint", "init.Launch("),
            (MOVES, "MovementAction::LaunchLandWalk", "init.Launch("),
            (MOVES, "MovementAction::DispatchMovement", "init.Launch("),
            (MOVES, "MovementAction::SwimHandoff", "init.Launch("),
            (MOVES, "MovementAction::ChaseTo", "init.Launch("),
            (MOVES, "MovementAction::StepDownOffLedge", "init.Launch("),
            (MOVES, "MovementAction::GuardedFollow", "->MoveFollow("),
            (MOVES, "MovementAction::GuardedChase", "MoveChaseCompat("),
            (MOVES, "JumpAction::DoJump", "->MoveJump("),
            (REACH, "FollowDoorLaunchRound", "init.Launch("),
            (ORDERS, "RunVerb", "init.Launch("),
            (BOSS_TACTICS, "bool Run", "move.Launch("),
        ):
            with self.subTest(name=name):
                body = function_body(read(path), name + r"\(")
                self.assertIn(launch, body)
                gate = "RunWalkDoorVetoed("
                if "Guarded" in name:
                    gate = "RunWalkDoorGate("
                elif name.startswith("JumpAction::"):
                    gate = "OwnStepShutDoorVetoed("
                self.assertLess(body.index(gate), body.index(launch))
                if "init.Launch(" in launch:
                    self.assertEqual(body.count(gate), body.count(launch))
        self.assertIn("RunDoorPoint(", read(ORDERS))
        self.assertIn("RunDoorPoint(", read(BRAIN))
        self.assertIn("RunDoorPoint(", read(BOSS_PLAN))
        raid = read(RAID_TACTICS)
        self.assertLess(raid.index("RunWalkDoorVetoed("), raid.index("->MoveCharge("))

    def test_orders_use_the_checked_walk(self):
        for order, path, signature, call in (
            ("follow", FOLLOW, r"bool FollowAction::Execute\(", "Follow("),
            ("reach leader", FOLLOW, r"bool ReachLeaderFightAction::Execute\(", "MoveTo2("),
            ("formation station", FOLLOW, r"bool FormationStationAction::Execute\(", "MoveTo("),
            ("reach spell", REACH_H, r"class ReachSpellAction :", "ReachTargetAction::Execute(event)"),
            ("reach melee", REACH_H, r"class ReachMeleeAction :", "ReachTargetAction::Execute(event)"),
            ("reach heal", REACH_H, r"class ReachPartyMemberToHealAction :", "ReachTargetAction::Execute(event)"),
            ("loot walk", MOVES, r"bool MoveToLootAction::Execute\(", "MoveTo("),
            ("catch-up", FOLLOW, r"bool FollowAction::RescueStalledOpenFollow\(", "RunDoorPoint("),
            ("rest walk", ORDERS, r"std::string RunVerb\(", "RunDoorPoint("),
        ):
            with self.subTest(order=order):
                self.assertIn(call, function_body(read(path), signature))
        self.assertIn("ChaseTo(", function_body(read(REACH_H), r"class ReachTargetAction :"))
        self.assertIn("GuardedChase(", function_body(read(MOVES), r"bool MovementAction::ChaseTo\("))
        follow = function_body(read(MOVES), r"MovementAction::Follow\(Unit\* target, float distance, float angle\)")
        self.assertIn("GuardedFollow(", follow)

    def test_failed_or_long_follow_uses_the_recent_track_before_dispatch(self):
        moves = read(MOVES)
        move = function_body(moves, r"MovementAction::MoveTo2\(")
        self.assertLess(move.index("RunLeadTrackWalk("), move.index("DispatchMovement("))
        self.assertIn('getName() == "reach leader"', move)
        self.assertIn('getName() == "follow"', move)
        self.assertIn("leadTrackPath = true;", move)
        self.assertIn("!leadTrackPath && !hazardRewrote",
                      function_body(moves, r"MovementAction::DispatchMovement\("))
        self.assertIn("RunLeadTrackWalk(botAi, bot, 0.0f",
                      function_body(moves, r"MovementAction::LaunchLandWalk\("))
        policy = function_body(read("runtime/FollowShutDoorWaitPolicy.h"), r"bool PreferLeadTrack\(")
        self.assertIn("candidateYd > 3.0f * trackYd", policy)

    def test_live_spline_and_bot_scope(self):
        reach = read(REACH)
        gate = function_body(reach, r"bool ai::RunWalkDoorGate\(")
        self.assertIn("!ai->IsRealPlayer()", gate)
        self.assertIn("PlayerbotAIStorage::Instance().GetAI(bot)", gate)
        self.assertIn("OwnerRunRole::BotLed", gate)
        live = function_body(reach, r"void ai::RunWalkDoorNet\(")
        self.assertIn("Running(true)", live)
        self.assertIn("RunRouteDoorVetoed(", live)
        self.assertIn("FollowDoorStop(", live)
        self.assertIn("RunWalkDoorNet(bot)", function_body(read(RUN), r"void Update\(uint32 diffMs\)"))
        refuse = function_body(reach, r"static bool RunRouteDoorVetoed\(")
        self.assertIn("RunNearGates(", refuse)
        self.assertIn("NoteOwnStepDoorVeto(", refuse)
        self.assertIn("return true;", refuse[refuse.index("NoteOwnStepDoorVeto("):])

    def test_refusal_event_has_distance_and_member_limit(self):
        run = function_body(read(RUN), r"void DrainDoorVetoNotes\(")
        self.assertIn("note.yd", run)
        self.assertIn("VetoEventDue(rec->doorVetoEvents, id, nowMs)", run)
        self.assertIn("kVetoEventMs = 5000", read("runtime/OwnStepDoorVetoPolicy.h"))


if __name__ == "__main__":
    unittest.main()
