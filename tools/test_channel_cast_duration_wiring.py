"""A channeled spell's AI wait uses the shortened channel duration, not the spell info base.

Missile Barrage shortens Arcane Missiles; the bot used to sleep for the full base channel and sat idle after it.

Run: python3 -m unittest tools/test_channel_cast_duration_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
SPELLS = (ROOT / "ai/playerbot/PlayerbotAISpells.cpp").read_text()


def cast_duration_body():
    start = SPELLS.index("uint32 PlayerbotAI::GetSpellCastDuration")
    return SPELLS[start:SPELLS.index("\n}", start)]


class ChannelCastDurationWiring(unittest.TestCase):
    def test_channel_uses_the_spell_instance_duration(self):
        body = cast_duration_body()
        self.assertIn(
            "SpellChannelDurationMs(spell->GetChannelDuration(), pSpellInfo->GetDuration())", body)
        self.assertNotIn("int32 duration = pSpellInfo->GetDuration();", body)
        self.assertIn("playerbot/policy/combat/ChannelCastDurationPolicy.h", SPELLS)


if __name__ == "__main__":
    unittest.main()
