#!/usr/bin/env python3
"""The protection paladin keeps Hammer of Justice for a cast while a caster is among the enemies.

Bench 2026-12-23 (tank-paladin-hoj-caster): the only stun of a 3-minute fight went on the walk to the pull, then
19 Lightning Bolts. Two causes: the "hammer of justice on enemy" trigger reads the paladin himself (a trigger's
default target), so a walking paladin counts as a moving player target; and with the InterruptAllowStun key off
(the default) no stun row ever answers a cast. Without a mana user among the enemies everything is as before.

Bench 2026-12-24 (same trial): the interrupt row never fired at all. It asked the cast probe without letting a stun
count, and Hammer of Justice is nothing but a stun. It now has its own pick ("paladin stun target"): the current
target's cast, and for a tank also another enemy's cast at a party member, when no kick of the party can stop it.

    python3 forever/tools/test_paladin_stun_reserve_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
PALADIN = ROOT / "ai/playerbot/strategy/paladin"
TRIGGERS = (PALADIN / "PaladinTriggers.cpp").read_text(encoding="utf-8")
HEADER = (PALADIN / "PaladinTriggers.h").read_text(encoding="utf-8")
ACTIONS = (PALADIN / "PaladinActions.h").read_text(encoding="utf-8")
CONTEXT = (PALADIN / "PaladinAiObjectContext.cpp").read_text(encoding="utf-8")
VALUES = ROOT / "ai/playerbot/strategy/values"
KICKS = (VALUES / "InterruptTargetValue.cpp").read_text(encoding="utf-8")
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

    def test_the_reserved_stun_row_keeps_only_the_emergency(self):
        body = function("bool HammerOfJusticeOnEnemyTrigger::IsActive()")
        gate = body.index("if (StunKeptForCast(ai))")
        # A cast is the interrupt row's; the emergency stun at low health stays (PaladinStunPolicy.h).
        self.assertIn("return TortoiseBots::PaladinEmergencyStun(", body)
        self.assertIn('AI_VALUE2(uint8, "health", "self target"), AI_VALUE2(uint8, "mana", "self target"),', body)
        self.assertNotIn("IsInterruptableSpellCasting", body)
        # Before the old rule, which stays as it was for a fight without casters.
        self.assertLess(gate, body.index("if (isMoving && target->IsPlayer())"))

    def test_the_runner_stun_waits_too(self):
        body = function("bool HammerOfJusticeSnareTrigger::IsActive()")
        self.assertIn("return !StunKeptForCast(ai) && SnareTargetTrigger::IsActive();", body)

    def test_the_cast_probe_can_count_a_stun_with_the_key_off(self):
        self.assertIn("bool const allowStun = sPlayerbotAIConfig.interruptAllowStun || stunCounts;", SPELLS)


class PaladinStunsACast(unittest.TestCase):
    def test_every_spec_row_casts_at_the_picked_enemy(self):
        for name in ("PaladinStrategy.cpp", "HolyPaladinStrategy.cpp"):
            text = (PALADIN / name).read_text(encoding="utf-8")
            row = text[text.index('"hammer of justice interrupt"'):]
            row = row[:row.index(";")]
            self.assertIn('new NextAction("hammer of justice on casting enemy", ACTION_INTERRUPT)', row, name)
        self.assertIn('creators["hammer of justice on casting enemy"]', CONTEXT)
        self.assertIn('creators["paladin stun target"]', CONTEXT)
        for klass, source in (("class HammerOfJusticeInterruptSpellTrigger", HEADER),
                              ("class CastHammerOfJusticeOnCastingEnemyAction", ACTIONS)):
            body = source[source.index(klass):]
            self.assertIn('"paladin stun target"', body[:body.index("\n    };")], klass)

    def test_the_pick(self):
        start = KICKS.index("Unit* ai::CastStunPick(PlayerbotAI* ai, char const* stunSpell)")
        body = KICKS[start:KICKS.index("\n}\n", start)]
        # A stun counts whatever AiPlayerbot.InterruptAllowStun says; the probe refuses the immune and the bosses.
        self.assertIn("ai->IsInterruptableSpellCasting(unit, stunSpell, true, true)", body)
        # An unpulled mob is left alone: a stun would open the pull.
        self.assertIn("!unit->IsCreature() || unit->IsInCombat()", body)
        # No mana floor of its own: the stun costs less than the threat spell it could displace.
        self.assertNotIn("lowMana", body)
        self.assertIn("TortoiseBots::CastStunConsiders(", body)
        self.assertIn("ai->IsTank(bot)", body)
        self.assertIn("AttackersValue::CharmedAllyForbidsHarmful(unit, bot)", body)
        self.assertIn("ai->CanCastSpell(spellId, unit, 0, true)", body)
        # Never two bots on one cast, and none when a kick of the party can stop it.
        self.assertIn("BuffClaimRegistry::IsClaimedByOther(bot->GetGUID(), unit->GetGUID(), InterruptClaimKey())", body)
        self.assertIn("PartyKickReady(ai, unit)", body)
        # The claim is the cast's, not the pick's: a vetoed cast must not hold a kick off.
        self.assertNotIn("BuffClaimRegistry::Claim(", body)

    def test_the_claim_is_written_when_the_cast_goes_out(self):
        source = (PALADIN / "PaladinActions.cpp").read_text(encoding="utf-8")
        start = source.index("bool CastHammerOfJusticeOnCastingEnemyAction::Execute(Event& event)")
        body = source[start:source.index("\n}\n", start)]
        self.assertLess(body.index("if (!CastSpellAction::Execute(event))"),
                        body.index("BuffClaimRegistry::Claim(bot->GetGUID(), guid, InterruptClaimKey())"))

    def test_a_kick_is_ready_only_when_it_stops_this_cast(self):
        start = KICKS.index("bool ai::PartyKickReady(PlayerbotAI* ai, Unit* unit)")
        body = KICKS[start:KICKS.index("\n}\n", start)]
        self.assertIn('BuildKickers(ai->GetBot(), "", unit, false, true)', body)
        self.assertIn("kicker.ready && !kicker.needsSwap && kicker.inRange", body)
        self.assertIn('if (mustStopCast && !memberAi->IsInterruptableSpellCasting(reference, name, true))', KICKS)

    def test_a_kick_about_to_fire_counts_and_a_kept_one_does_not(self):
        start = KICKS.index("bool InterruptKickerCanCast(")
        body = KICKS[start:KICKS.index("\n    }\n", start)]
        # A global cooldown or a cast under way ends within the enemy's cast.
        self.assertIn("check == SPELL_FAILED_NOT_READY || check == SPELL_FAILED_SPELL_IN_PROGRESS", body)
        self.assertIn("InterruptKickerCanCast(memberAi, id, name, reference, mustStopCast)", KICKS)
        self.assertIn("if (mustStopCast && InterruptKeptBack(memberAi, name, reference))", KICKS)

    def test_the_stun_is_no_kick_of_the_rotation(self):
        start = KICKS.index("char const* const kKickerSpells[]")
        self.assertNotIn('"hammer of justice"', KICKS[start:KICKS.index("};", start)])


if __name__ == "__main__":
    unittest.main()
