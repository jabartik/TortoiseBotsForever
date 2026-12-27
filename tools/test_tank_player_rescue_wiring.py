"""Wiring for emergency tank protection in a player-led dungeon."""
import pathlib
import unittest


STRATEGY = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy"


class TankPlayerRescueWiringTest(unittest.TestCase):
    def test_sustained_pickup_uses_live_victims_and_a_clear_way(self):
        source = (STRATEGY / "values/TankTargetValue.cpp").read_text()
        pickup = source.split("Unit* TankTargetValue::PickLooseEnemy(", 1)
        self.assertEqual(len(pickup), 2, "missing the sustained pickup")
        pick = pickup[1].split("\nUnit* ", 1)[0]
        self.assertIn("unit->GetVictim()", pick)
        self.assertIn("loosePickup.Observe(", pick)
        self.assertIn("PlayerDungeonEnemyBehindDoor(ai, bot, unit)", pick)
        self.assertIn("PlayerRescueWay(unit)", pick)
        self.assertIn("TankLoosePickupEnabled(sPlayerbotAIConfig.playerDungeonTankPickup, botLed)", source)

    def test_dead_leader_only_disables_emergency_pickup(self):
        source = (STRATEGY / "values/TankTargetValue.cpp").read_text()
        dispatch = source.split("Player* const leader = ai::PlayerDungeonRealPlayer(ai, bot);", 1)[1]
        self.assertTrue(dispatch.lstrip().startswith("if (leader && !leader->IsBeingTeleported())"))
        self.assertIn("bool const urgent = leader->IsAlive() && TankPlayerRescueWanted(", dispatch)

    def test_sustained_pickup_taunts_in_place_before_using_the_walk(self):
        source = (STRATEGY / "actions/ChooseTargetActions.cpp").read_text()
        assist = source.split("bool TankAssistAction::Execute(Event& event)", 1)[1].split("\nbool ", 1)[0]
        taunt = "TryTankLoosePickupTaunt(target, event)"
        self.assertIn(taunt, assist)
        self.assertLess(assist.index(taunt), assist.index("MoveTo("))
        value = (STRATEGY / "values/AttackerOfNonTankTargetValue.cpp").read_text()
        self.assertIn("std::exchange(pickupTauntTarget, target->GetGUID())", value)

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
        way = source.split("bool TankTargetValue::PlayerRescueWay(", 1)[1].split("\nUnit* ", 1)[0]
        self.assertEqual(way.count("refusedRescues.push_back(unit->GetGUID())"), 1)
        self.assertRegex(way, r"HealSightWalkWakes\(ai, bot, to, &points\)\)\s*return true;\s*if \(rememberRefusal\)")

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
        leap = "TryWarriorRescueGapCloser(ai, target, event)"
        self.assertIn(f"if (!loosePickup && bot->GetClass() == CLASS_WARRIOR && {leap})\n        return true;", action)
        self.assertLess(action.index(leap), action.index("MoveTo("))
        self.assertIn("return !HealSightWalkWakes(ai, bot, end, &path)", action)
        warrior = (STRATEGY / "warrior/WarriorGapCloser.cpp").read_text()
        closer = warrior.split("bool ai::TryWarriorRescueGapCloser(", 1)[1].split("\n}", 1)[0]
        self.assertLess(closer.index('ai->CastSpell("intervene", victim)'), closer.index('ai->DoSpecificAction("charge",'))
        self.assertIn('clearLeap(victim) && ai->CastSpell("intervene", victim)', closer)
        self.assertIn('clearLeap(target) && ai->DoSpecificAction("charge", event, true)', closer)
        self.assertIn("!HealSightWalkWakes(ai, bot, WorldPosition(landing), &line)", closer)

    def test_both_warrior_gap_closers_guard_the_shared_taunt_pick(self):
        source = (STRATEGY / "warrior/WarriorGapCloser.cpp").read_text()
        decision = source.split("WarriorGapCloser ai::DecideWarriorGapCloser(", 1)[1]
        before_pick = decision[:decision.index('"attacker of non-tank target"')]
        self.assertRegex(before_pick,
                         r"if \(isTank && TankPlayerRescueKeepsBoss\(ai\)\)\s+return WarriorGapCloser::None;")


if __name__ == "__main__":
    unittest.main()
