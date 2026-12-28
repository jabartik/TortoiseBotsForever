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
        self.assertIn("WalkLandsInCorpseCloud(*clouds, x, y, z)", verdict)
        landing = body(MOVE, "static bool WalkLandsInCorpseCloud(")
        self.assertIn("cloud.corpseCloud && InsideAoeHazard(", landing)
        self.assertIn("? CloudWalk::FindMeleePoint : CloudWalk::Refuse;", verdict)


if __name__ == "__main__":
    unittest.main()
