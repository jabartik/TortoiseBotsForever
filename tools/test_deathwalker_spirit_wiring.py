import re
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
VALUES = "ai/playerbot/strategy/values/"
RUN = "forever/src/host/run/"
CHECK = "PossibleTriggersValue::IsHazardOnly"


def body(path, signature):
    source = (ROOT / path).read_text(encoding="utf-8")
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class DeathwalkerSpiritWiring(unittest.TestCase):
    def test_spirit_registers_as_an_aura_free_keepout_for_every_role(self):
        policy = (ROOT / "ai/playerbot/policy/loot/CreatureAuraKeepoutPolicy.h").read_text(encoding="utf-8")
        row = re.search(r"\{ 109, 8317, 0, ([\d.]+)f, ([\d.]+)f, false, true \}", policy)
        self.assertIsNotNone(row)
        pulse, keepout = map(float, row.groups())
        self.assertGreaterEqual(pulse, 5.0)
        self.assertGreater(keepout, pulse)
        self.assertLess(keepout, 15.0)
        self.assertIn("(!isExplicitAttackTarget || row->hazardOnly)", policy)
        step_out = body("ai/playerbot/strategy/actions/MovementActions.cpp", "bool AvoidAoeAction::AvoidTriggerNpc(")
        self.assertIn("if (!row->hazardOnly && bot->IsInCombat()", step_out)

    def test_attack_checks_refuse_the_spirit_before_chase_or_retaliation(self):
        source = (ROOT / VALUES / "PossibleTargetsValue.cpp").read_text(encoding="utf-8")
        self.assertTrue(f"bool {CHECK}(" in source)
        lookup = body(VALUES + "PossibleTargetsValue.cpp", f"bool {CHECK}(")
        self.assertIn("FindCreatureAuraKeepout(unit->GetMapId(), unit->GetEntry())", lookup)
        self.assertIn("return row && row->hazardOnly;", lookup)
        set_aside = body(VALUES + "AttackersValue.cpp", "bool AttackersValue::IsKeepoutSetAside(")
        self.assertLess(set_aside.index(CHECK), set_aside.index('"keepout set aside"'))
        possible = body(VALUES + "PossibleAttackTargetsValue.cpp", "bool PossibleAttackTargetsValue::IsPossibleTarget(")
        self.assertIn(f"{CHECK}(target)", possible)
        defence = body("ai/playerbot/PlayerbotAI.cpp", "bool PlayerbotAI::WalkIgnoresUnattackable(")
        self.assertLess(defence.index(CHECK), defence.index("Tuning().ignoreUnattackable"))
        direct = body("ai/playerbot/strategy/actions/AttackAction.cpp", "bool AttackAction::IsTargetValid(")
        self.assertIn(f"{CHECK}(target)", direct)

    def test_run_omits_the_spirit_and_treats_its_combat_link_as_ambient(self):
        facts = RUN + "TbRunFacts.cpp"
        self.assertTrue(f"{CHECK}(other)" in body(facts, "void AddEngaged("))
        ambient = body(facts, "bool IsAmbientCritter(")
        self.assertIn(f"{CHECK}(unit)", ambient)
        engaged = body(facts, "void ReadEngaged(")
        self.assertIn("if (!IsAmbientCritter(unit))", engaged)
        self.assertIn("complete && fx::CritterOnlyCombat(partners)", engaged)
        guard = body(facts, "void ReadGuard(")
        self.assertIn(f"{CHECK}(attacker)", guard)
        self.assertRegex(guard, rf"!ai::{CHECK}\(attacker\) &&\s+DungeonRun::ReachAggroCounts")


if __name__ == "__main__":
    unittest.main()
