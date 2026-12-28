#!/usr/bin/env python3
"""Corpse clouds use the ground hazard reaction and the checked walk."""

import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NEAR = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
MOVE = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class DeadCloudWiringTest(unittest.TestCase):
    def test_applied_ground_aura_recovers_cloud_missed_by_grid_or_geometry(self):
        read = body(NEAR, "static void ReadDamagingDynObjHazards(")
        self.assertIn("bot->GetAppliedAuras()", read)
        self.assertIn("aura->GetDynobjOwner()", read)
        self.assertIn("PushDynObjHazard(ai, bot, dyn, out, creatureCastersOnly, true)", read)
        cloud = body(NEAR, "void PushDynObjHazard(")
        self.assertLess(cloud.index("IsSoughtCloudFor("), cloud.index("hazard.corpseCloud"))
        self.assertIn("SPELL_EFFECT_PERSISTENT_AREA_AURA", cloud)
        self.assertIn("IsPeriodicDamageAura(effect.ApplyAuraName)", cloud)
        caster = body(NEAR, "bool CorpseCloudCaster(")
        self.assertIn("GetCasterGUID().IsCreature()", caster)
        self.assertIn("!caster || !caster->IsAlive()", caster)
        self.assertIn("hazard.affectsBot = applied", cloud)
        step = body(MOVE, "bool AvoidAoeAction::AvoidAuraWithDynamicObj(")
        self.assertIn("!circle.affectsBot && !InsideAoeHazard(", step)

    def test_corpse_clouds_reuse_checked_exit_and_landing_for_every_role(self):
        walk = body(MOVE, "MovementAction::CloudsForWalk(")
        self.assertIn("CreatureGroundCloudsThisTurn(ai, bot, !firmClouds)", walk)
        self.assertIn("LeaveBossMoves(ai, bot)", walk)
        self.assertIn("corpseCloud", body(MOVE, "bool AvoidAoeAction::PackGuardOn()"))
        self.assertIn("keepLanding || corpseCloud", body(MOVE, "bool AvoidAoeAction::Execute("))
        safety = body(MOVE, "bool AvoidAoeAction::StrafeToSafety(")
        self.assertIn("corpseCloud ? AoeWayLength(way) : AoeExitYd(hazardCircle, way)", safety)
        self.assertIn("wakesPack(way)", safety)
        self.assertIn("TankLandingDragsTargetOut(", safety)
        verdict = body(MOVE, "CloudWalk MovementAction::CloudWalkVerdict(")
        self.assertIn("cloud.corpseCloud && InsideAoeHazard(", verdict)
        self.assertIn("? CloudWalk::FindMeleePoint : CloudWalk::Refuse;", verdict)

    def test_timed_follow_detour_checks_clouds_before_replacing_the_spline(self):
        swap = body(MOVE, "static bool SwapFollowDetour(")
        self.assertIn("FollowDetourReplacement(ai, bot, followLeader, points, true, &guard)", swap)
        self.assertLess(swap.index("FollowDetourReplacement("), swap.index("StopMoving("))
        update = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        self.assertIn("CloudWalkVerdict(follow.CloudsForWalk(), end.x, end.y, end.z)", update)
        self.assertIn("SwapFollowDetour(ai, bot, move, guard)", update)
        helper = body(MOVE, "static std::optional<Movement::PointsArray> FollowDetourReplacement(")
        straight = helper[helper.index("auto const straightClear"):helper.index("if (straightClear(points.back()))")]
        self.assertIn("(!guard || (*guard)(line))", straight)

    def test_off_mesh_follow_checks_the_landing_for_clouds(self):
        recovery = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        self.assertIn("auto const* clouds = CloudsForWalk();", recovery)
        self.assertIn("CloudWalkVerdict(clouds, end.x, end.y, end.z) != CloudWalk::Allow", recovery)
        guard = recovery[recovery.index("launchGuard ="):recovery.index("bool const moved =")]
        self.assertIn("safe(points.back())", guard)

    def test_the_dry_walk_to_a_dive_edge_checks_clouds(self):
        dive = body(MOVE, "bool MovementAction::LaunchTrackedDive(")
        self.assertLess(dive.index("trackedShoreDispatch = true"), dive.index("MoveTo2(approaching ? edge : goal"))
        move = body(MOVE, "bool MovementAction::MoveTo2(")
        self.assertIn("(!exactRoute || swimLeg || trackedShoreDispatch)", move)


if __name__ == "__main__":
    unittest.main()
