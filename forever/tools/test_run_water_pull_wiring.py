"""Checks both engine transitions for a pull ordered under a quiet water combat flag."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]


def body(path, start, end):
    return (ROOT / path).read_text().split(start, 1)[1].split(end, 1)[0]


class WaterPullWiring(unittest.TestCase):
    def test_row_344_order_can_enter_combat_ai_at_each_retry(self):
        # The plain trace ordered 4812 four times while 4827 held the combat flag.
        start = body("ai/playerbot/PlayerbotAI.cpp", "void PlayerbotAI::OnCombatStarted()", "void PlayerbotAI::")
        self.assertIn("!TortoiseBots::run::ActiveRunPull(this)", start.split("AbandonCamp", 1)[0])

    def test_row_344_order_survives_the_next_run_tick(self):
        host = "forever/src/host/run/TbRun.cpp"
        sweep = body(host, "void StopAttackingHeldTargets(", "void ApplyCombatDrops(")
        self.assertIn("rec.run.walkPastHeld && !ActiveRunPull(ai)", sweep)
        self.assertIn("ChangeEngine(BotState::BOT_STATE_NON_COMBAT)", sweep)
        self.assertIn("stopTarget(bot, walkPast)", sweep)
        drops = body(host, "void ApplyCombatDrops(", "bool dropped = false;")
        self.assertLess(drops.index("if (ActiveRunPull(ai))"), drops.index("bot->CombatStopWithPets(true)"))
        active = body(host, "bool ActiveRunPull(PlayerbotAI* ai)", "bool ResetWaterDropBlocked(")
        for guard in ("rec->run.playerLed", "State::Running", "Phase::AwaitPull", "rec->leader", "rec->run.pullGuid",
                      "target->IsAlive()", "AvoidHeldTarget"):
            with self.subTest(guard=guard):
                self.assertIn(guard, active)

    def test_water_targets_use_the_existing_attack_and_spell_checks(self):
        host = "forever/src/host/run/TbRun.cpp"
        avoid = body(host, "bool AvoidHeldTarget(RunRec const&", "bool staticHold")
        self.assertIn("rec.waterTargets", avoid)
        tick = body(host, "void StopAttackingHeldTargets(", "void ApplyCombatDrops(")
        self.assertIn("rec.waterTargets = DungeonRun::WaterTargetsToAvoid(rec.run, facts)", tick)
        self.assertIn("AvoidHeldTarget(rec, *target)", tick)
        self.assertIn("spell->m_spellInfo->IsPositive()", tick)
        pullback = body("ai/playerbot/strategy/triggers/PullTriggers.cpp", "bool PullEndTrigger::IsActive()",
                        "bool PullHoldExpiredTrigger::IsActive()")
        self.assertIn("!ai->AvoidsHeldTarget(attacker)", pullback)

    def test_marked_or_ordered_targets_cannot_bypass_the_water_veto(self):
        picks = ROOT / "ai/playerbot/strategy/values/PossibleAttackTargetsValue.cpp"
        possible = picks.read_text().split("bool PossibleAttackTargetsValue::IsPossibleTarget(", 1)[1]
        self.assertIn("AvoidsHeldTarget(target)", possible.split("IsValidAttackTarget(target)", 1)[0])

    def test_water_veto_requires_a_full_boss_free_combat_read(self):
        avoid = body("runtime/DungeonRunPolicy.h", "WaterTargetsToAvoid(const Run&", "TB_RUN_FN bool StandPull")
        guards = avoid.split("const PlanStep", 1)[0]
        self.assertIn("!f.engagedRead", guards)
        self.assertIn("u.coreBoss || u.engagedCoreBoss", guards)

    def test_a_running_skip_discards_the_old_steps_water_targets(self):
        host = "forever/src/host/run/TbRun.cpp"
        skip = body(host, "skipped = DungeonRun::Skip(rec.run);", "RunRec* RunOfBot(Player* bot)")
        self.assertIn("CancelRunWork(rec, true);", skip)
        cancel = body(host, "void CancelRunWork(RunRec& rec, bool endPulls)\n{\n", "ForgetRunOrders(rec.leader)")
        self.assertTrue(cancel.startswith("    rec.waterTargets.clear();\n"))


if __name__ == "__main__":
    unittest.main()
