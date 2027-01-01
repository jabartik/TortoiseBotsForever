"""Wiring for emergency tank protection in a player-led dungeon."""
import pathlib
import re
import unittest


STRATEGY = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy"
HOST = STRATEGY.parents[2] / "forever/src/host"


class TankPlayerRescueWiringTest(unittest.TestCase):
    def cooldown_rescue(self):
        source = (HOST / "TbHostIdleTank.cpp").read_text()
        self.assertIn("tbhost::TankRescueDuringTauntCooldown(", source)
        return source.split("tbhost::TankRescueDuringTauntCooldown(", 1)[1]

    def test_a_held_dungeon_boss_keeps_the_tank(self):
        rescue = self.cooldown_rescue()
        for target in ("current", "target"):
            self.assertIn(f"({target}->ToCreature() && {target}->ToCreature()->IsDungeonBoss())", rescue)

    def test_two_enemies_taunt_cooling_allows_a_switch_only_with_a_threat_lead(self):
        trigger = (STRATEGY / "triggers/GenericTriggers.cpp").read_text()
        assist = trigger.split("bool TankAssistTrigger::IsActive()", 1)[1].split("\nbool ", 1)[0]
        self.assertIn("return tbhost::TankRescueDuringTauntCooldown(ai, currentTarget, tankTarget,", assist)
        rescue = self.cooldown_rescue()
        self.assertIn("HasCooldown(taunt)", rescue)
        self.assertIn("ai->IsTank(victim)", rescue)
        self.assertIn("current->GetVictim() != bot", rescue)
        self.assertIn("bot->getAttackers()", rescue)
        self.assertRegex(rescue, r"GetThreat\(bot\) <= 1\.3f \* ref->GetThreat\(\)\)\s+return false;")
        self.assertIn("current->GetHealthPct() > 10.0f", rescue)

    def test_sheep_and_sleeping_packs_block_the_whole_route(self):
        rescue = self.cooldown_rescue()
        self.assertIn("StandLeashHoldsMember(ai, bot)", rescue)
        self.assertIn("getPathStepFrom(WorldPosition(bot), bot)", rescue)
        self.assertIn("HealSightWalkWakes(ai, bot, to, &points)", rescue)
        self.assertIn("FindNonCcTargetStrategy::IsCrowdControlled(ai, unit)", rescue)
        self.assertRegex(rescue, r"StandPullSegmentDistanceYd\([\s\S]+?\) < 5\.0f\)\s+return false;")

    def test_only_a_successful_rescue_switch_starts_the_clock(self):
        rescue = self.cooldown_rescue()
        clock = 'time_t, "manual time", "last tank assist"'
        self.assertIn("getMSTime() - last < 4000", rescue)
        self.assertIn(f"AI_VALUE2({clock})", rescue)
        stamp = f"SET_AI_VALUE2({clock}, WorldTimer::getMSTime())"
        self.assertNotIn(stamp, rescue)
        source = (STRATEGY / "actions/ChooseTargetActions.cpp").read_text()
        assist = source.split("bool TankAssistAction::Execute(", 1)[1].split("\nbool ", 1)[0]
        self.assertIn("TankRescueDuringTauntCooldown(ai, current, next, false)", assist)
        self.assertIn("next != bot->GetVictim()", assist)
        self.assertRegex(assist, rf"if \(attacked && rescue && bot->GetVictim\(\) == next\)\s+{re.escape(stamp)}")
        self.assertIn('SET_AI_VALUE(Unit*, "current target", current)', assist)

    def test_chase_guard_does_not_promote_marks_over_loose_adds(self):
        source = (STRATEGY / "values/TankTargetValue.cpp").read_text()
        pick = source.split("Unit* TankTargetValue::Calculate()", 1)[1]
        ordinary_pick = pick[pick.index("if (Unit* const runner = PlayerChaseReturnedRunner") :]
        before_peel = ordinary_pick[:ordinary_pick.index("OffTankPeelsToAdds(")]
        self.assertNotIn("return pickMark(rti)", before_peel)
        self.assertNotIn("PlayerChaseMarked(bot, rti)", ordinary_pick)

    def test_pick_checks_the_party_boss_and_way_before_the_opening(self):
        source = (STRATEGY / "values/TankTargetValue.cpp").read_text()
        self.assertTrue("BotLedRunLeadOfParty(bot)" in source)
        self.assertTrue("leader->getAttackers()" in source)
        self.assertTrue("attacker->GetVictim() == bot && IsBossUnit(attacker)" in source)
        self.assertTrue("HealSightWalkWakes(ai, bot, to, &points)" in source)
        pick = source[source.index("Unit* TankTargetValue::Calculate()") :]
        self.assertLess(pick.index("return pick(opened,"), pick.index("PickPlayerRescue("))
        self.assertIn("FindTankTargetSmartStrategy healerTargets", pick)

    def test_only_sleeping_packs_refuse_the_normal_pick(self):
        source = (STRATEGY / "values/TankTargetValue.cpp").read_text()
        pick = source.split("Unit* TankTargetValue::PickPlayerRescue(", 1)[1].split("\nUnit* ", 1)[0]
        self.assertEqual(pick.count("refusedRescues.push_back(guid)"), 1)
        self.assertRegex(pick, r"HealSightWalkWakes\(ai, bot, to, &points\)\)\s*\{\s*refusedRescues.push_back\(guid\)")

    def test_boss_fight_uses_the_opening_pass_after_ordinary_rescue(self):
        source = (STRATEGY / "values/TankTargetValue.cpp").read_text()
        pick = source.split("Unit* TankTargetValue::Calculate()", 1)[1]
        fallback = pick[pick.index("FindTankTargetSmartStrategy strategy("):]
        self.assertIn("bossFight && opened", fallback)
        self.assertIn("strategy.CheckAttacker(opened,", fallback)

    def test_ground_movement_retry_does_not_end_the_opening(self):
        source = (STRATEGY / "values/TankTargetValue.cpp").read_text()
        opening = source.split("if (opened && !bossFight &&", 1)[1].split("ai->EndPlayerPull();", 1)[0]
        self.assertNotIn("GroundReachHeld(", opening)
        self.assertNotIn("GroundFightHeld(", opening)
        self.assertIn("ReachWalkRefused(opened)", opening)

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
        self.assertIn(f"if (bot->GetClass() == CLASS_WARRIOR && {leap})\n        return true;", action)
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
