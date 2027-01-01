"""Wiring pins for the meal fight wake: an attack order, damage taken or a fight in the group
ends a meal sleep at once in the engine's one action-clock check; a spell being cast is not cut.

The rule is pure (ai/playerbot/policy/combat/MealSleepPolicy.h) and tools/test_meal_sleep_policy.cpp
exercises it standalone. These pins prove the live engine reaches it.

Run: python3 -m unittest forever/tools/test_meal_fight_wake_wiring.py
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
ENGINE = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
POLICY = (ROOT / "ai/playerbot/policy/combat/MealSleepPolicy.h").read_text()


def compile_and_run(source, binary):
    if shutil.which("g++") is None:
        raise unittest.SkipTest("no g++")
    built = subprocess.run(["g++", "-std=c++20", "-O1", "-Wall", "-Wextra", str(source), "-o", str(binary)],
                           capture_output=True, text=True, timeout=120)
    if built.returncode != 0:
        raise AssertionError("compile failed:\n" + built.stdout + built.stderr)
    return subprocess.run([str(binary)], capture_output=True, text=True, timeout=120)


class MealFightWakeWiring(unittest.TestCase):
    def test_pure_rule_runs(self):
        build = pathlib.Path(tempfile.mkdtemp(prefix="tbmealwake-"))
        try:
            ran = compile_and_run(ROOT / "tools" / "test_meal_sleep_policy.cpp", build / "meal")
            self.assertEqual(0, ran.returncode, ran.stdout + ran.stderr)
        finally:
            shutil.rmtree(build, ignore_errors=True)

    def test_meal_policy_has_the_fight_wake_rule(self):
        self.assertIn("inline bool MealSleepEndsOnFight(", POLICY)
        rule = POLICY.split("inline bool MealSleepEndsOnFight(", 1)[1].split("}", 1)[0]
        for name in ("mealSleep", "waiting", "casting", "botFighting", "attackOrdered", "groupFighting"):
            self.assertIn(name, rule)

    def test_engine_applies_the_wake_at_the_one_delay_check(self):
        update = ENGINE.split("void PlayerbotAI::UpdateAI(uint32 elapsed, bool minimal)", 1)[1]
        head = update.split("if(aiInternalUpdateDelay > elapsed)", 1)[0]
        self.assertIn("ai::MealSleepEndsOnFight(", head)
        # The three facts the brief names: an attack order, damage taken and a group fight.
        self.assertIn('context->GetValue<ObjectGuid>("explicit attack target")->Get()', head)
        # An old selection is no order, and who needs mana drinks on while the others fight.
        self.assertNotIn('"current target"', head)
        self.assertIn("!attackOrdered && !needsMana && (IsGroupMemberNearInCombat()", head)
        self.assertIn("bot->getAttackers()", head)
        self.assertIn("IsGroupMemberNearInCombat()", head)
        self.assertIn("RunFightHolds(", head)
        # A spell being cast is not cut by the wake.
        self.assertIn("bot->IsNonMeleeSpellCast(true)", head)
        # A meal on the bot is stood up and its sleep cleared once.
        self.assertIn("mealSleepSinceMs != 0 ||", head)
        self.assertIn("sPlayerbotAIConfig.globalCoolDown && HasSeatedAura(bot)", head)
        self.assertIn("bot->SetStandState(UNIT_STAND_STATE_STAND);", head)
        self.assertIn("ResetAIInternalUpdateDelay();", head)
        self.assertIn("mealSleepSinceMs = 0;", head)
        self.assertIn('context->GetValue<std::list<ObjectGuid>>("attackers", 1)->Reset();', head)
        self.assertIn('context->GetValue<bool>("has attackers")->Reset();', head)


if __name__ == "__main__":
    unittest.main()
