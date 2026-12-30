#!/usr/bin/env python3
"""#1265: a unit immune to all damage is left alone while another enemy can be hurt, on every road to a target."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
VALUES = "ai/playerbot/strategy/values/"


def body(name, head):
    text = (ROOT / VALUES / name).read_text(encoding="utf-8")
    start = text.index(head)
    return text[start:text.index("\n}\n", start)]


class ImmuneTargetWiring(unittest.TestCase):
    def test_the_target_list_runs_the_tested_strip(self):
        strip = body("PossibleAttackTargetsValue.cpp", "void PossibleAttackTargetsValue::RemoveNonThreating(")
        for token in ("StripTargets(targets, getOne,", "IsImmunedToDamage(SPELL_SCHOOL_MASK_ALL)", "StripKind::ImmuneToAll",
                      "IsFeared(target) ? StripKind::Feared : StripKind::Rooted"):
            self.assertIn(token, strip)

    def test_what_does_no_damage_still_sees_the_immune_unit(self):
        for name in ("InterruptTargetValue.cpp", "AttackerOfNonTankTargetValue.cpp"):
            self.assertIn("PossibleAttackTargetsValue::WithImmune(ai)", (ROOT / VALUES / name).read_text(encoding="utf-8"))
        added = body("PossibleAttackTargetsValue.cpp", "std::list<ObjectGuid> PossibleAttackTargetsValue::WithImmune(")
        for token in ('"attackers"', "IsImmunedToDamage(SPELL_SCHOOL_MASK_ALL)", "IsValid(unit,"):
            self.assertIn(token, added)

    def test_the_tank_keeps_the_one_attacking_him(self):
        rule = body("PossibleAttackTargetsValue.cpp", "bool PossibleAttackTargetsValue::LeftAsImmune(")
        self.assertIn("facts.tankOnHim = PlayerbotAI::IsTank(player) && target->GetVictim() == player;", rule)

    def test_the_rule_reads_the_immunity_the_order_and_the_list(self):
        rule = body("PossibleAttackTargetsValue.cpp", "bool PossibleAttackTargetsValue::LeftAsImmune(")
        for token in ("IsImmunedToDamage(SPELL_SCHOOL_MASK_ALL)", '"explicit attack target"', '"automated attack target"',
                      "IsRunMark", '"possible attack targets"', "LeaveImmuneTarget(facts)"):
            self.assertIn(token, rule)

    def test_the_only_enemy_stays_a_possible_target(self):
        possible = body("PossibleAttackTargetsValue.cpp", "bool PossibleAttackTargetsValue::IsPossibleTarget(")
        self.assertNotIn("SPELL_SCHOOL_MASK_ALL", possible)

    def test_the_old_damage_immunity_gate_is_unchanged(self):
        # It refuses a unit outright, also a player's order and the only enemy: all schools must not be added to it.
        gate = body("PossibleAttackTargetsValue.cpp", "bool PossibleAttackTargetsValue::IsImmuneToDamage(")
        self.assertNotIn("SPELL_SCHOOL_MASK_ALL", gate)

    def test_every_road_that_skips_the_list_asks_the_rule(self):
        for name, head, count in (
                ("InvalidTargetValue.cpp", "bool InvalidTargetValue::Calculate()", 1),
                ("TargetValue.cpp", "Unit* TargetValue::GetExplicitAttackTarget()", 1),
                ("DpsTargetValue.cpp", "Unit* GetGroupTankTarget(", 1),
                ("DpsTargetValue.cpp", "Unit* DpsTargetValue::Calculate()", 1),
                ("DpsTargetValue.cpp", "char const* ai::DamageDealerRefusal(", 1),
                ("DpsTargetValue.cpp", "Unit* DpsAoeTargetValue::Calculate()", 1),
                ("TankTargetValue.cpp", "Unit* TankTargetValue::Calculate()", 1)):
            text = (ROOT / VALUES / name).read_text(encoding="utf-8")
            start = text.index(head)
            end = text.find("\n}\n", start)
            if name == "DpsTargetValue.cpp" and head.startswith("Unit* GetGroupTankTarget"):
                end = text.index("return target;", start)
            self.assertEqual(text[start:end].count("LeftAsImmune("), count, f"{name} {head}")


if __name__ == "__main__":
    unittest.main()
