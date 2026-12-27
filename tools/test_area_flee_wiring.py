"""Keep the area-flee trigger, the live hazards and the step-out in agreement."""

from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1] / "ai/playerbot/strategy"


def body(path, signature):
    source = (ROOT / path).read_text()
    return source.split(signature, 1)[1].split("\n}", 1)[0]


class AreaFleeWiringTest(unittest.TestCase):
    def test_own_blizzard_and_friendly_rain_are_rejected_before_an_aura_match(self):
        debuff = body("values/AoeValues.cpp", "bool HasAreaDebuffValue::Calculate()")
        for caster, spell in (("go->GetCasterGUID()", "go->GetSpellId()"), ("info.casterGuid", "info.spellId")):
            with self.subTest(caster=caster):
                gate = f", {caster}, spellProto)"
                match = f"checkTarget->HasAura({spell}, {caster})"
                self.assertIn(gate, debuff)
                self.assertIn(match, debuff)
                self.assertLess(debuff.index(gate), debuff.index(match))

    def test_pending_flee_rechecks_that_the_area_can_still_hurt(self):
        flee = body("actions/MovementActions.cpp", "bool FleeFromAreaAction::Execute(")
        self.assertIn('AI_VALUE2(bool, "has area debuff", "self target") && FleeAction::Execute(event)', flee)

    def test_enemy_fire_reaches_the_step_out_while_channeling(self):
        actions = "actions/MovementActions.cpp"
        step = body(actions, "bool AvoidAoeAction::AvoidAuraWithDynamicObj(")
        execute = body(actions, "bool AvoidAoeAction::Execute(")
        self.assertIn("CollectDamagingDynObjHazards(ai, bot, clouds);", step)
        self.assertIn("InsideAoeHazard(circle, bot->GetPositionX()", step)
        self.assertIn("StrafeToSafety(center, radius, &outcome)", execute)
        self.assertNotIn("MoveBlockedByCast", execute)
        self.assertNotIn("IsNonMeleeSpellCast", execute)

    def test_hostile_pvp_area_reaches_the_trigger_and_step_out(self):
        trigger = body("triggers/GenericTriggers.cpp", "bool AoeThreatNearbyTrigger::IsActive()")
        self.assertIn("CollectDamagingDynObjHazards(ai, bot, clouds);", trigger)
        near = "values/NearestGameObjects.cpp"
        harm = body(near, "bool ai::AreaEffectCanHarm(")
        self.assertIn("caster->IsHostileTo(target) && caster->IsValidAttackTarget(target, spell)", harm)
        for signature in ("void PushDynObjHazard(", "void PushAreaTriggerHazard("):
            with self.subTest(signature=signature):
                self.assertIn("AreaEffectCanHarm(bot,", body(near, signature))


if __name__ == "__main__":
    unittest.main()
