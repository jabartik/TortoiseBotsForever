"""Check the priest Holy Nova and combat party buff wiring."""

import pathlib
import re
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]
PRIEST = ROOT / "ai/playerbot/strategy/priest"
CONTEXT = (PRIEST / "PriestAiObjectContext.cpp").read_text()
STRATEGY = (PRIEST / "PriestStrategy.cpp").read_text()
TRIGGERS = (PRIEST / "PriestTriggers.cpp").read_text()
TRIGGER_HEADER = (PRIEST / "PriestTriggers.h").read_text()
ACTIONS = (PRIEST / "PriestActions.cpp").read_text()
ACTION_HEADER = (PRIEST / "PriestActions.h").read_text()


def body(text, marker):
    if marker not in text:
        raise AssertionError(f"Missing {marker}")
    start = text.index(marker)
    return text[start:text.index("\n}", start)]


class PriestCombatWiringTest(unittest.TestCase):
    def test_nova_row_checks_the_priests_own_area(self):
        offdps = body(STRATEGY, "void PriestOffdpsStrategy::InitCombatTriggers")
        self.assertRegex(offdps, r'"healer holy nova",\s+NextAction::array\(0, new NextAction\("holy nova"')
        self.assertNotIn("melee medium aoe and healer should attack", offdps)
        self.assertRegex(CONTEXT, r'creators\["healer holy nova"\].*new PriestHolyNovaTrigger\(ai\)')
        trigger = body(TRIGGERS, "bool PriestHolyNovaTrigger::IsActive()")
        self.assertIn("HealerShouldAttackTrigger::IsActive()", trigger)
        self.assertIn("PriestHolyNovaTarget(ai, true, radius)", trigger)
        position = body(TRIGGERS, "Unit* ai::PriestHolyNovaTarget(")
        self.assertIn("EnemyAreaOf(", position)
        self.assertIn("enemy->GetExactDist2d(bot)", position)
        self.assertIn("guard.FightsGroup(enemy)", position)
        self.assertIn("BreakableCcNear(bot, radius)", position)
        self.assertIn("PriestHolyNovaAllowed(", position)

    def test_only_the_two_party_buffs_use_the_combat_gate(self):
        combat = body(STRATEGY, "void PriestBuffStrategy::InitCombatTriggers")
        rest = body(STRATEGY, "void PriestBuffStrategy::InitNonCombatTriggers")
        for spell, trigger, action, rest_bonus in (
            ("power word: fortitude", "PowerWordFortitudeOnPartyTrigger", "CastPowerWordFortitudeOnPartyAction", "3.5f"),
            ("divine spirit", "DivineSpiritOnPartyTrigger", "CastDivineSpiritOnPartyAction", "2"),
        ):
            with self.subTest(spell=spell):
                key = f"{spell} on party"
                self.assertRegex(combat, rf'"{key}",\s+NextAction::array\(0, new NextAction\("{key}", ACTION_DEFAULT\)')
                self.assertRegex(rest, rf'"{key}",\s+NextAction::array\(0, new NextAction\("{key}", '
                                       rf'ACTION_NORMAL \+ {re.escape(rest_bonus)}\)')
                self.assertRegex(CONTEXT, rf'creators\["{key}"\].*new {trigger}\(ai\)')
                self.assertRegex(CONTEXT, rf'creators\["{key}"\].*{action}')
                self.assertIn(f"class {action} : public PriestPartyBuffAction", ACTION_HEADER)
                self.assertIn("PriestPartyBuffAllowed(ai)", TRIGGER_HEADER.split(f"class {trigger}", 1)[1].split("};", 1)[0])
        self.assertEqual(TRIGGER_HEADER.count("PriestPartyBuffAllowed(ai)"), 2)

    def test_nova_resolves_an_enemy_in_its_blast_radius(self):
        nova = ACTION_HEADER.split("class CastHolyNovaAction", 1)[1].split("};", 1)[0]
        self.assertIn(": public CastSpellAction", nova)
        self.assertIn("Unit* GetTarget() override;", nova)
        self.assertNotIn("isPossible() override", nova)
        self.assertNotIn('"self target"', nova)
        target = body(ACTIONS, "Unit* CastHolyNovaAction::GetTarget()")
        self.assertIn("PriestHolyNovaTarget(ai, requirePack, range)", target)

    def test_nova_counts_enemies_whose_combat_reach_overlaps_the_blast(self):
        position = body(TRIGGERS, "Unit* ai::PriestHolyNovaTarget(")
        self.assertIn("SpellHitsUnit(distance, height, radius, enemy->GetCombatReach())", position)

    def test_combat_buff_gate_checks_live_party_and_instance_combat(self):
        self.assertIn("playerOrder || PriestPartyBuffAllowed(ai)", body(ACTIONS, "bool PriestPartyBuffAction::isUseful()"))
        gate = body(TRIGGERS, "bool ai::PriestPartyBuffAllowed(")
        for check in ("BOT_STATE_COMBAT", "GetPowerPct(POWER_MANA)", "LiveGroupMembers(", "GetHealthPct()",
                      "IsDungeon()", "IsRaid()", "GetPvECombatRefs()", "IsElite()", "PriestCombatPartyBuffAllowed("):
            with self.subTest(check=check):
                self.assertIn(check, gate)


if __name__ == "__main__":
    unittest.main()
