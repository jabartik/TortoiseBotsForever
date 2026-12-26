"""Wiring for emergency tank protection in a player-led dungeon."""
import pathlib
import unittest


STRATEGY = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy"


class TankPlayerRescueWiringTest(unittest.TestCase):
    def test_pick_checks_the_party_boss_and_way_before_the_opening(self):
        source = (STRATEGY / "values/TankTargetValue.cpp").read_text()
        self.assertTrue("BotLedRunLeadOfParty(bot)" in source)
        self.assertTrue("leader->getAttackers()" in source)
        self.assertTrue("attacker->GetVictim() == bot && IsBossUnit(attacker)" in source)
        self.assertTrue("HealSightWalkWakes(ai, bot, to, &points)" in source)
        pick = source[source.index("Unit* TankTargetValue::Calculate()") :]
        self.assertLess(pick.index("PickPlayerRescue("), pick.index("ai->PlayerPullTarget()"))
        self.assertIn("FindTankTargetSmartStrategy healerTargets", pick)

    def test_only_sleeping_packs_refuse_the_normal_pick(self):
        source = (STRATEGY / "values/TankTargetValue.cpp").read_text()
        pick = source.split("Unit* TankTargetValue::PickPlayerRescue(", 1)[1].split("\nUnit* ", 1)[0]
        self.assertEqual(pick.count("refusedRescues.push_back(guid)"), 1)
        self.assertRegex(pick, r"HealSightWalkWakes\(ai, bot, to, &points\)\)\s*\{\s*refusedRescues.push_back\(guid\)")

    def test_assist_checks_rescue_before_the_held_enemy_rule(self):
        source = (STRATEGY / "triggers/GenericTriggers.cpp").read_text()
        trigger = source.split("bool TankAssistTrigger::IsActive()", 1)[1].split("\nbool ", 1)[0]
        self.assertLess(trigger.index("TankPlayerRescueTarget(ai)"), trigger.index("TankPeelsToLooseAdd("))
        taunt = (STRATEGY / "values/AttackerOfNonTankTargetValue.cpp").read_text()
        self.assertIn("unit == rescue && bot->IsWithinMeleeRange(unit) && AttackerOfNonTankUsable(candidate)", taunt)

    def test_failed_gap_closers_fall_through_to_a_checked_walk(self):
        source = (STRATEGY / "actions/ChooseTargetActions.cpp").read_text()
        action = source.split("bool TankAssistAction::Execute(Event& event)", 1)[1].split("\nbool ", 1)[0]
        self.assertIn("TankPlayerRescueTarget(ai)", action)
        self.assertLess(action.index('"intervene"'), action.index('"charge"'))
        self.assertLess(action.index('"charge"'), action.index("MoveTo("))
        self.assertIn("return !HealSightWalkWakes(ai, bot, end, &path)", action)

    def test_both_warrior_gap_closers_guard_the_shared_taunt_pick(self):
        source = (STRATEGY / "warrior/WarriorGapCloser.cpp").read_text()
        decision = source.split("WarriorGapCloser ai::DecideWarriorGapCloser(", 1)[1]
        before_pick = decision[:decision.index('"attacker of non-tank target"')]
        self.assertRegex(before_pick,
                         r"if \(isTank && TankPlayerRescueKeepsBoss\(ai\)\)\s+return WarriorGapCloser::None;")


if __name__ == "__main__":
    unittest.main()
