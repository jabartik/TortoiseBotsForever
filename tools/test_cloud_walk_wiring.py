#!/usr/bin/env python3
"""Cloud landing checks on ordinary movement entry points."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MOVE = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()


def body(signature, source=MOVE):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class CloudWalkWiringTest(unittest.TestCase):
    def test_turn_cache_and_existing_switches(self):
        walk = body("MovementAction::CloudsForWalk(")
        self.assertIn("return GroundWalkClouds(ai, bot);", walk)
        clouds = body("static std::vector<AoeHazardCircle> const* GroundWalkClouds(")
        self.assertIn("hazardWalkOutFirm", clouds)
        self.assertIn("KeepLandingOn(bot)", clouds)
        self.assertIn("StandLeashSource::Hazard", walk)
        self.assertIn("IsReaction()", walk)
        self.assertIn('ai->RunHoldActive() && getName() == "return to stay position"', walk)
        self.assertIn('!AI_VALUE(LastMovement&, "last movement").stayWalk.reached', walk)
        self.assertIn("CreatureGroundCloudsThisTurn(ai, bot, !firmClouds)", clouds)
        near = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
        cache = body("::CreatureGroundCloudsThisTurn(", near)
        self.assertLess(cache.index("UpdateTick()"), cache.index("ReadDamagingDynObjHazards("))

    def test_point_walk_checks_before_pathfinding_and_before_launch(self):
        move = body("bool MovementAction::MoveTo2(")
        self.assertLess(move.index("CloudWalkVerdict("), move.index("ResolveMovePath("))
        self.assertIn("movePath.addPath(cloudRoute)", move)
        dispatch = body("bool MovementAction::DispatchMovement(")
        self.assertLess(dispatch.index("CloudWalkVerdict(clouds, checkedX"), dispatch.index("ai::RunDoorPoint("))
        self.assertIn("CloudWalkVerdict(clouds, pointPath.back()", dispatch)

    def test_native_follow_and_chase_check_before_starting(self):
        follow = body("bool MovementAction::Follow(Unit* target, float distance, float angle)")
        self.assertLess(follow.index("CloudWalkVerdict("), follow.index("return GuardedFollow("))
        self.assertIn("->MoveFollow(", body("bool MovementAction::GuardedFollow("))
        chase = body("bool MovementAction::ChaseNearTarget(")
        self.assertLess(chase.index("CloudWalkVerdict("), chase.index("if (!GuardedChase("))
        self.assertIn("MoveChaseCompat(", body("bool MovementAction::GuardedChase("))

    def test_cloud_blocked_follow_keeps_the_leader_in_reach_and_sight(self):
        follow = body("bool MovementAction::Follow(Unit* target, float distance, float angle)")
        self.assertIn("FollowOutsideCloud(target, x, y, z)", follow)
        self.assertIn("FollowOutsideCloud(target, fx, fy, clampedSlotZ)", follow)
        move = body("bool MovementAction::MoveTo2(")
        self.assertIn("FindCloudFollowRoute(*clouds, followTarget, endPos)", move)
        route = body("MovementAction::FindCloudFollowRoute(")
        self.assertNotIn('ai->GetRange("heal")', route)
        self.assertIn("target->IsWithinLOS(", route)
        self.assertLess(route.index("usable(from)"), route.index("getPathStepFrom("))
        follow_actions = (ROOT / "ai/playerbot/strategy/actions/FollowActions.cpp").read_text()
        for action in ("RescueStalledDungeonFollow", "FollowHoldingBeforePacks"):
            self.assertIn("nullptr, false, false, followTarget", body(f"FollowAction::{action}(", follow_actions))
        self.assertIn("nullptr, false, false, anchor", body("ReachLeaderFightAction::Execute(", follow_actions))

    def test_cloud_blocked_follow_uses_the_clear_prefix_without_reach_or_sight(self):
        route = body("MovementAction::FindCloudFollowRoute(")
        self.assertIn("CloudFollowStopOnSegment(clouds,", route)
        self.assertIn("route.resize(i)", route)
        self.assertIn("route.size() < 2", route)

    def test_follow_can_see_a_cloud_by_a_leader_40_yards_away(self):
        near = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
        scan = body("float GroundEffectScanRange(", near)
        self.assertIn("hazardWalkOutFirm && TortoiseBots::aoe::KeepLandingOn(bot)", scan)
        self.assertIn("std::max(range, 50.0f)", scan)
        for sensor in ("NearestDynamicObjects::Calculate(", "NearestAreaTriggers::Calculate("):
            self.assertIn("GroundEffectScanRange(bot, range)", body(sensor, near))

    def test_patient_at_29_yards_uses_the_margin_to_read_the_cloud_at_35(self):
        reach = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
        target = body("Unit* ai::HealSightTarget(", reach)
        check = target[target.index("auto const clearOfClouds"):target.index("Player* best")]
        self.assertIn("CollectDamagingDynObjHazardsAt(ai, bot, x, y, z,", check)
        self.assertNotIn("kTrapScanRangeYd", check)
        self.assertIn("InsideAoeEffect(ring, x, y, z)", check)
        near = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
        collect = body("void ai::CollectDamagingDynObjHazardsAt(", near)
        self.assertIn("cachedYd = kTrapScanRangeYd - kTrapDestMarginYd", collect)
        self.assertIn("VisitGridObjectsAt(x, y, map,", collect)
        policy = (ROOT / "ai/playerbot/AvoidAoePolicy.h").read_text()
        scan = float(re.search(r"kTrapScanRangeYd = ([0-9.]+)f", policy)[1])
        margin = float(re.search(r"kTrapDestMarginYd = ([0-9.]+)f", near)[1])
        self.assertLessEqual(29, scan)
        self.assertGreater(29, scan - margin)
        self.assertGreater(35, scan)
        self.assertLess(35 - 29, 10)

    def test_healers_use_corpse_cloud_checks_only(self):
        gate = "CloudWalkAppliesTo(PlayerbotAI::IsHeal(bot, true))"
        clouds = body("static std::vector<AoeHazardCircle> const* GroundWalkClouds(")
        self.assertIn(gate, clouds)
        self.assertLess(clouds.index(gate), clouds.index("CreatureGroundCloudsThisTurn("))
        verdict = body("CloudWalk MovementAction::CloudWalkVerdict(")
        self.assertIn("if (!clouds)\n        return CloudWalk::Allow;", verdict)
        self.assertNotIn("party member to heal", verdict)
        self.assertIn("healed->GetHealthPct() < 35.0f", body("static bool HealsOtherInNeed("))

        near = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
        self.assertIn(gate, body("float GroundEffectScanRange(", near))
        self.assertIn(gate, body("void ai::CollectDamagingDynObjHazards(", near))

        follow = body("bool MovementAction::Follow(Unit* target, float distance, float angle)")
        fallback = follow[follow.index("float destX = slotSameFloor"):]
        self.assertIn(f"if (!{gate} && !clouds)\n                    return MoveTo(target->GetMapId(),", fallback)


if __name__ == "__main__":
    unittest.main()
