#!/usr/bin/env python3
"""The protection paladin keeps Hammer of Justice for a cast while a caster is among the enemies.

Bench 2026-12-23 (tank-paladin-hoj-caster): the only stun of a 3-minute fight went on the walk to the pull, then
19 Lightning Bolts. Two causes: the "hammer of justice on enemy" trigger reads the paladin himself (a trigger's
default target), so a walking paladin counts as a moving player target; and with the InterruptAllowStun key off
(the default) no stun row ever answers a cast. Without a mana user among the enemies everything is as before.

    python3 forever/tools/test_paladin_stun_reserve_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
PALADIN = ROOT / "ai/playerbot/strategy/paladin"
TRIGGERS = (PALADIN / "PaladinTriggers.cpp").read_text(encoding="utf-8")
SPELLS = (ROOT / "ai/playerbot/PlayerbotAISpells.cpp").read_text(encoding="utf-8")


def function(signature):
    start = TRIGGERS.index(signature)
    return TRIGGERS[start:TRIGGERS.index("\n}\n", start)]


class PaladinStunReserve(unittest.TestCase):
    def test_the_reserve_is_protection_with_a_mana_user_attacking(self):
        body = function("bool StunKeptForCast(PlayerbotAI* ai)")
        self.assertIn('HasStrategy("protection", BotState::BOT_STATE_COMBAT)', body)
        self.assertIn('"attackers"', body)
        self.assertIn("GetPowerType() == POWER_MANA", body)
        self.assertIn("GetMaxPower(POWER_MANA) > 0", body)

    def test_the_stun_row_then_answers_only_a_cast_on_the_current_target(self):
        body = function("bool HammerOfJusticeOnEnemyTrigger::IsActive()")
        gate = body.index("if (StunKeptForCast(ai))")
        self.assertIn('ai->IsInterruptableSpellCasting(AI_VALUE(Unit*, "current target"), "hammer of justice", '
                      'true, true),', body)
        # The emergency stun at low health stays (PaladinStunPolicy.h).
        self.assertIn("return TortoiseBots::PaladinKeptStunFires(", body)
        self.assertIn('AI_VALUE2(uint8, "health", "self target"), AI_VALUE2(uint8, "mana", "self target"),', body)
        # Before the old rule, which stays as it was for a fight without casters.
        self.assertLess(gate, body.index("if (isMoving && target->IsPlayer())"))

    def test_the_runner_stun_waits_too(self):
        body = function("bool HammerOfJusticeSnareTrigger::IsActive()")
        self.assertIn("return !StunKeptForCast(ai) && SnareTargetTrigger::IsActive();", body)

    def test_the_cast_probe_can_count_a_stun_with_the_key_off(self):
        self.assertIn("bool const allowStun = sPlayerbotAIConfig.interruptAllowStun || stunCounts;", SPELLS)


if __name__ == "__main__":
    unittest.main()
