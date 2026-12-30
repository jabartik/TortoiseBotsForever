"""Summon Hawk is enabled by default on ForeverCore 0.1.45 and newer.

With AiPlayerbot.HunterSummonHawk set to 0, the rotation, player cast orders and GM casts still hold it back.

Run: python3 -m unittest tools/test_hunter_summon_hawk_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text()


def head(text, signature, chars=900):
    """The first lines of the function whose signature starts with `signature`."""
    start = text.index(signature)
    return text[start:start + chars]


SPELLS = read("ai/playerbot/PlayerbotAISpells.cpp")


class SummonHawkHeldWiring(unittest.TestCase):
    def test_every_bot_cast_gate_refuses(self):
        for signature in (
                "bool PlayerbotAI::CanCastSpell(uint32 spellid, Unit* target,",
                "bool PlayerbotAI::CanCastSpell(uint32 spellid, GameObject* goTarget,",
                "bool PlayerbotAI::CanCastSpell(uint32 spellid, float x,",
                "bool PlayerbotAI::CastSpell(uint32 spellId, Unit* target,",
                "bool PlayerbotAI::CastSpell(uint32 spellId, GameObject* goTarget,",
                "bool PlayerbotAI::CastSpell(uint32 spellId, float x,"):
            with self.subTest(signature):
                self.assertRegex(head(SPELLS, signature),
                                 r"HunterHawkHeld\(spell[iI]d, sPlayerbotAIConfig\.hunterSummonHawk\)")

    def test_trigger_and_action_go_through_the_gate(self):
        trigger = head(read("ai/playerbot/strategy/hunter/HunterTriggers.cpp"), "bool SummonHawkTrigger::IsActive()")
        self.assertIn('ai->CanCastSpell("summon hawk", target', trigger)
        self.assertIn('BEGIN_RANGED_SPELL_ACTION(CastSummonHawkAction, "summon hawk")',
                      read("ai/playerbot/strategy/hunter/HunterActions.h"))

    def test_a_players_cast_order_is_refused_with_a_text(self):
        body = head(read("ai/playerbot/strategy/actions/CastCustomSpellAction.cpp"),
                    "bool CastCustomSpellAction::Execute(", 1900)
        held = body.index("HunterHawkHeld(spellId, sPlayerbotAIConfig.hunterSummonHawk)")
        self.assertIn("kHunterHawkHeldText", body[held:held + 500])
        self.assertLess(held, body.index("ai->CastSpell(") if "ai->CastSpell(" in body else len(body))

    def test_the_gm_test_cast_is_refused_too(self):
        source = read("forever/src/TbScripts.cpp")
        start = source.index("static bool HandleCast(ChatHandler*")
        body = source[start:source.index("\n    }\n", start)]
        self.assertLess(body.index("HunterHawkHeldByConfig(spellId)"), body.index("bot->CastSpell("))
        self.assertIn("return ai::HunterHawkHeld(spellId, sPlayerbotAIConfig.hunterSummonHawk);",
                      head(SPELLS, "bool ai::HunterHawkHeldByConfig(", 200))

    def test_shipped_default_is_on_with_version_guidance(self):
        self.assertIn('config.GetBoolDefault("AiPlayerbot.HunterSummonHawk", true)',
                      read("ai/playerbot/PlayerbotAIConfig.cpp"))
        conf = read("forever/conf/aiplayerbot.conf.dist")
        self.assertIn("\nAiPlayerbot.HunterSummonHawk = 1\n", conf)
        self.assertIn("ForeverCore 0.1.45 or newer", conf)
        self.assertIn("because the server can stop", conf)
        docs = read("docs/server/settings/class-behaviour.md")
        hawk = head(docs, "### `AiPlayerbot.HunterSummonHawk`", 500)
        self.assertIn("ForeverCore 0.1.45 or newer", hawk)
        self.assertIn("**Default:** `1`", hawk)


if __name__ == "__main__":
    unittest.main()
