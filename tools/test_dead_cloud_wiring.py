#!/usr/bin/env python3
"""Corpse clouds use the ground hazard reaction and the checked walk."""

import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NEAR = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
MOVE = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
POLICY = (ROOT / "ai/playerbot/AvoidAoePolicy.h").read_text()


def body(source, signature, indent=""):
    start = source.index(signature)
    return source[start:source.index(f"\n{indent}}}\n", start)]


class DeadCloudWiringTest(unittest.TestCase):
    def test_applied_ground_aura_recovers_cloud_missed_by_grid_or_geometry(self):
        read = body(NEAR, "static void ReadDamagingDynObjHazards(")
        self.assertIn("bot->GetAppliedAuras()", read)
        self.assertIn("aura->GetDynobjOwner()", read)
        self.assertIn(
            "PushDynObjHazard(ai, bot, dyn, out, creatureCastersOnly, playerLedDungeon, keepLanding, true)",
            read)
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
        self.assertIn("return GroundWalkClouds(ai, bot);", walk)
        clouds = body(MOVE, "static std::vector<AoeHazardCircle> const* GroundWalkClouds(")
        self.assertIn("CreatureGroundCloudsThisTurn(ai, bot, !firmClouds)", clouds)
        self.assertIn("LeaveBossMoves(ai, bot)", clouds)
        self.assertIn("corpseCloud", body(MOVE, "bool AvoidAoeAction::PackGuardOn()"))
        self.assertIn("keepLanding || corpseCloud", body(MOVE, "bool AvoidAoeAction::Execute("))
        safety = body(MOVE, "bool AvoidAoeAction::StrafeToSafety(")
        self.assertIn("corpseCloud ? AoeWayLength(way) : AoeExitYd(hazardCircle, way)", safety)
        self.assertIn("wakesPack(way)", safety)
        self.assertIn("TankLandingDragsTargetOut(", safety)
        verdict = body(MOVE, "CloudWalk MovementAction::CloudWalkVerdict(")
        self.assertIn("CorpseCloudWalkEnters(", verdict)
        self.assertIn("? CloudWalk::FindMeleePoint : CloudWalk::Refuse;", verdict)

    def test_another_cloud_does_not_waive_the_corpse_cloud_landing_check(self):
        verdict = body(MOVE, "CloudWalk MovementAction::CloudWalkVerdict(")
        self.assertIn("if (!entersCorpseCloud && !CloudWalkEnters(true,", verdict)
        self.assertLess(verdict.index("CorpseCloudWalkEnters(*clouds, from, to)"), verdict.index("CloudWalkEnters(true,"))
        entry = body(POLICY, "inline bool CorpseCloudWalkEnters(", "    ")
        self.assertIn("AoeHazardDistance(cloud, from.x, from.y, from.z) < CloudContactRadius(cloud)", entry)

    def test_corpse_cloud_exit_checks_flat_crossings_at_their_own_height(self):
        step = body(MOVE, "bool AvoidAoeAction::StrafeToSafety(")
        self.assertIn("RouteEntersAoeHazard(hazard, way)", step)
        segment = body(POLICY, "inline bool WalkEntersAoeHazard(", "    ")
        self.assertIn("if (hazard.flat)", segment)
        flat = segment[segment.index("if (hazard.flat)"):segment.index("float const len2 = dx * dx + dy * dy + dz * dz;")]
        self.assertIn("hazard.flatDzYd", flat)
        self.assertIn("float flatDzYd = kAoeFlatDzYd;", (ROOT / "ai/playerbot/AvoidAoePolicy.h").read_text())
        self.assertIn("dx * dx + dy * dy", flat)

    def test_off_mesh_follow_checks_the_landing_for_clouds(self):
        recovery = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        self.assertIn("auto const* clouds = CloudsForWalk();", recovery)
        self.assertIn("CloudWalkVerdict(clouds, end.x, end.y, end.z) != CloudWalk::Allow", recovery)
        guard = recovery[recovery.index("launchGuard ="):recovery.index("bool const moved =")]
        self.assertIn("safe(points.back(), blocked)", guard)
        self.assertIn("points != rim", guard)
        self.assertIn("&& clearLeg(a, b, true)", recovery)

    def test_the_dry_walk_to_a_dive_edge_checks_clouds(self):
        dive = body(MOVE, "bool MovementAction::LaunchTrackedDive(")
        self.assertLess(dive.index("trackedShoreDispatch = true"), dive.index("MoveTo2(approaching ? edge : goal"))
        move = body(MOVE, "bool MovementAction::MoveTo2(")
        self.assertIn("(!exactRoute || swimLeg || trackedShoreDispatch || runUnstickPointWalk)", move)


if __name__ == "__main__":
    unittest.main()
