"""The host code asks the rule of tools/test_tank_reach_enemy_policy.cpp.

That test compiles the real functions; these pins cover what it cannot: the call sites, what the glue counts as a
refused walk and as a stronger pick, the key and its default, and that the melee dealers follow the tank's victim.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
AI = ROOT / "ai/playerbot"
TANK = (AI / "strategy/values/TankTargetValue.cpp").read_text()
DPS = (AI / "strategy/values/DpsTargetValue.cpp").read_text()
TRIGGERS = (AI / "strategy/triggers/GenericTriggers.cpp").read_text()
TUNING = (ROOT / "forever/src/host/run/TbRunTuning.cpp").read_text()
CONF = (ROOT / "forever/conf/tortoisebots.conf.dist").read_text()


def body(text, start, end="\n}"):
    if start not in text:
        raise AssertionError("missing: " + start)
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class TankReachEnemyWiringTest(unittest.TestCase):
    def test_the_key_is_off_by_default_and_read_first(self):
        self.assertIn('GetBoolDefault("TortoiseBots.Run.TankTakesReachEnemy", false, true)', TUNING)
        self.assertIn("\nTortoiseBots.Run.TankTakesReachEnemy = 0\n", CONF)
        glue = body(TANK, "Unit* TankTargetValue::ReachStandIn(")
        self.assertLess(glue.index("TankTakesReachEnemyOn()"), glue.index('"possible attack targets"'))
        self.assertIn("!map->IsNonRaidDungeon()", glue)
        self.assertIn("BotLedRunLead(bot).IsEmpty()", glue)

    def test_every_tank_pick_goes_through_the_rule_once(self):
        calc = body(TANK, "Unit* TankTargetValue::Calculate()")
        self.assertIn("if (Unit* const standIn = ReachStandIn(unit))", calc)
        self.assertLess(calc.index("ReachStandIn(unit)"), calc.index("NoteTargetPick("))
        self.assertEqual(calc.count("ReachStandIn("), 1)

    def test_the_walk_questions_are_the_reach_actions(self):
        refused = body(TANK, "bool TankTargetValue::ReachWalkRefused(")
        for ask in ("StandPullLeashHoldsTarget(", "LedgeHoldBeyondFor(", "FightTetherHoldsTarget(",
                    "IdleClearReachHeld(", "OwnStepShutDoorPathVetoed(", '"stay"'):
            self.assertIn(ask, refused)

    def test_what_stays_stronger(self):
        stronger = body(TANK, "bool TankTargetValue::ReachPickStronger(")
        for ask in ("StandPullPlayerOrdered(", "MarkHasTankHoldRow(picked)", "BossTacticKind::KillFirst",
                    "IsRunMark(", "TankPostLatchedUnit(", "RunKillFirstBoss(bot)"):
            self.assertIn(ask, stronger)
        glue = body(TANK, "Unit* TankTargetValue::ReachStandIn(")
        self.assertIn("enemy.crowdControlled = probe.Waits(unit);", glue)
        self.assertIn("HeldBossLetsTankTake(ai, bot, heldBoss, unit)", glue)

    def test_the_assist_switches_without_holding_the_current_target(self):
        assist = body(TRIGGERS, "bool TankAssistTrigger::IsActive()")
        self.assertLess(assist.index("BoundKillFirstBoss(ai, bot)"), assist.index("ReachSwitches("))
        self.assertLess(assist.index("ReachSwitches("), assist.index("TankPeelsToLooseAdd("))

    def test_under_the_focus_order_only_melee_dealers_follow(self):
        glue = body(TANK, "Unit* TankTargetValue::FollowReachEnemy(")
        self.assertLess(glue.index("TankTakesReachEnemyOn()"), glue.index("LiveGroupMembers(group)"))
        self.assertIn("ai->IsTank(bot) || PlayerbotAI::IsHeal(bot) || ai->IsRanged(bot) || ai::StandPullPlayerOrdered(ai, focus)",
                      glue)
        self.assertIn("value->StandInIs(victim)", glue)
        self.assertIn("DamageDealerRefusal(ai, bot, victim)", glue)
        self.assertIn("ReachWalkRefused(focus)", glue)
        # Both dealer picks ask it before they answer the order, so neither assist pulls him back.
        for calc in ("Unit* DpsTargetValue::Calculate()", "Unit* DpsAoeTargetValue::Calculate()"):
            picked = body(DPS, calc)
            self.assertLess(picked.index("GetExplicitAttackTarget()"),
                            picked.index("TankReachFollowEnemy(context, explicitTarget)"))

    def test_the_melee_dealers_follow_the_tanks_victim(self):
        tank_read = body(DPS, "Unit* GetGroupTankTarget(PlayerbotAI* ai, Player** tankOut = nullptr)", "\n    }")
        self.assertIn("tank->GetVictim()", tank_read)


if __name__ == "__main__":
    unittest.main()
