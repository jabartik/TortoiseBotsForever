"""AiPlayerbot.InterruptKeepForListed: a kick is kept for a listed cast while a listed caster is in the fight.

The rule is tested in tools/test_interrupt_rotation_policy.cpp; this checks that both pick paths ask it, that it does
nothing with the key off, and that the key ships off.

Run: python3 -m unittest tools/test_interrupt_keep_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text()


TARGET = read("ai/playerbot/strategy/values/InterruptTargetValue.cpp")
HEALER = read("ai/playerbot/strategy/values/EnemyHealerTargetValue.cpp")


def body(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}\n", start)]


class InterruptKeepWiring(unittest.TestCase):
    def test_key_ships_off_and_follows_a_reload(self):
        config = read("ai/playerbot/PlayerbotAIConfig.cpp")
        load = body(config, "void PlayerbotAIConfig::LoadDungeonRunKeys()")
        self.assertIn('config.GetBoolDefault("AiPlayerbot.InterruptKeepForListed", false)', load)
        self.assertIn("\nAiPlayerbot.InterruptKeepForListed = 0\n", read("forever/conf/aiplayerbot.conf.dist"))
        self.assertIn("### `AiPlayerbot.InterruptKeepForListed`", read("docs/server/settings/combat.md"))

    def test_off_asks_nothing(self):
        held = body(TARGET, "bool ai::InterruptKeptBack(")
        self.assertLess(held.index("!sPlayerbotAIConfig.interruptKeepForListed"), held.index("GetValue<"))
        self.assertIn("return false;", held[:held.index("GetValue<")])

    def test_both_pick_paths_ask(self):
        pick = body(TARGET, "Unit* InterruptTargetValue::Calculate()")
        rest = pick[pick.index("Unit* best = NULL;"):]
        self.assertIn("InterruptKeptBack(ai, interruptSpell, unit)", rest)
        # the listed pick before it is never held back
        self.assertNotIn("InterruptKeptBack", pick[:pick.index("Unit* best = NULL;")])
        # an enemy healer's pick is for heals, and a heal is never held: it does not ask
        self.assertNotIn("InterruptKeptBack", HEALER)

    def test_heals_and_control_casts_are_never_held(self):
        held = body(TARGET, "bool ai::InterruptKeptBack(")
        for check in ("PlayerbotAI::IsHealSpell(cast->m_spellInfo)", "FindNonCcTargetStrategy::IsCcSpell(cast->m_spellInfo)"):
            self.assertIn(check, held)
            self.assertLess(held.index(check), held.index("GetValue<"))

    def test_a_held_caster_is_skipped_and_all_ask_about_the_same_one(self):
        held = body(TARGET, "bool ai::InterruptKeptBack(")
        for check in ("HasUnitState(UNIT_STATE_CONFUSED)", "HasBreakableByDamageCrowdControlAura()",
                      "IsHeldCcMark(other)", "FightReserve(casters, "):
            self.assertIn(check, held)

    def test_a_short_stun_on_the_caster_does_not_lift_the_hold(self):
        self.assertNotIn("UNIT_STATE_STUNNED", body(TARGET, "bool ai::InterruptKeptBack("))

    def test_stuns_make_no_reserve_while_they_are_not_allowed(self):
        held = body(TARGET, "bool ai::InterruptKeptBack(")
        self.assertIn("sPlayerbotAIConfig.interruptAllowStun", held)
        self.assertIn("if (!stunsCount && !InterruptsWithoutStunSpell(id))", TARGET)
        test = TARGET[TARGET.index("bool InterruptsWithoutStunSpell("):]
        test = test[:test.index("\n    }\n")]
        for effect in ("SPELL_EFFECT_INTERRUPT_CAST", "SPELL_AURA_MOD_SILENCE", "SPELL_AURA_MOD_CONFUSE"):
            self.assertIn(effect, test)
        self.assertNotIn("STUN", test.replace("Stun", ""))
        # the rotation of the listed cast reads the party as before
        pick = body(TARGET, "Unit* InterruptTargetValue::Calculate()")
        self.assertIn("BuildKickers(bot, interruptSpell.c_str(), listed);", pick)

    def test_a_players_order_is_not_held(self):
        self.assertNotIn("InterruptKeptBack", read("forever/src/host/TbTactics.cpp"))
        self.assertNotIn("InterruptKeptBack", read("ai/playerbot/PlayerbotAISpells.cpp"))


if __name__ == "__main__":
    unittest.main()
