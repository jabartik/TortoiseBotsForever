"""Elemental on one target: a Searing Totem and, above half mana, Chain Lightning.

Before, the only fire totem row was Magma on 3+ enemies and Chain Lightning on one target was PvP only. With a
second enemy the area row still decides about Chain Lightning, so the party's area threat hold keeps working.

Run: python3 -m unittest tools/test_shaman_elemental_single_target_wiring.py
"""
import pathlib
import unittest

SHAMAN = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/shaman"
TRIGGERS = (SHAMAN / "ShamanTriggers.h").read_text()
CONTEXT = (SHAMAN / "ShamanAiObjectContext.cpp").read_text()
ELEMENTAL = (SHAMAN / "ElementalShamanStrategy.cpp").read_text()


def function(signature):
    start = ELEMENTAL.index("void " + signature)
    return ELEMENTAL[start:ELEMENTAL.index("\n}\n", start)]


class ElementalSingleTargetWiring(unittest.TestCase):
    def test_fire_totem_row_after_the_magma_row(self):
        body = function("ElementalShamanTotemsStrategy::InitCombatTriggers")
        self.assertRegex(body, r'"fire totem",\s*NextAction::array\(0, new NextAction\("searing totem", ACTION_HIGH\)')
        self.assertLess(body.index('"fire totem aoe"'), body.index('"fire totem",'))

    def test_pve_and_raid_cast_chain_lightning_on_one_target(self):
        for spec in ("Pve", "Raid"):
            body = function("ElementalShaman%sStrategy::InitCombatTriggers" % spec)
            self.assertRegex(body, r'"chain lightning single target",\s*NextAction::array\(0, '
                                   r'new NextAction\("chain lightning single", ACTION_NORMAL \+ 1\.5f\)', spec)

    def test_trigger_asks_the_policy(self):
        start = TRIGGERS.index("class ChainLightningSingleTargetTrigger")
        body = TRIGGERS[start:TRIGGERS.index("\n    };", start)]
        self.assertIn("ShamanSingleChainLightningAllows(", body)
        self.assertIn('AI_VALUE(uint8, "attackers count")', body)
        self.assertIn('AI_VALUE2(uint8, "mana", "self target")', body)
        self.assertIn('creators["chain lightning single target"]', CONTEXT)


if __name__ == "__main__":
    unittest.main()
