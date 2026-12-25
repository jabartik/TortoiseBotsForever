"""Shaman totems drop for the shaman itself when nobody else is in reach.

A grouped shaman whose groupmates are far away (the arena dummy bench puts the
player in Theramore and the bot on GM Island) used to read every totem row as
USELESS, so Searing Totem, Windfury Totem, Strength of Earth and Mana Spring
were never placed. The solo census keeps the shaman as its own party; each
auto-picked totem row also checks the slot's chosen totem so a wrong row never
lands first (caster subgroups get Grace, melee subgroups get Windfury).

Run: python3 -m unittest tools/test_shaman_totem_self_wiring.py
"""
import pathlib
import unittest

SHAMAN = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/shaman"


def class_body(text, name):
    start = text.index("class " + name)
    end = text.index("\n    };", start)
    return text[start:end]


class ShamanTotemSelfWiring(unittest.TestCase):
    def test_solo_census_and_drop_policy_are_wired(self):
        subgroup = (SHAMAN / "ShamanTotemSubgroup.h").read_text()
        triggers = (SHAMAN / "ShamanTriggers.h").read_text()
        actions = (SHAMAN / "ShamanActions.h").read_text()
        self.assertIn('#include "ShamanTotemSubgroup.h"', triggers)
        self.assertIn("inline TotemSubgroupCensus ReadTotemSubgroup", subgroup)
        self.assertIn("AddShamanSelfToCensus(", subgroup)
        self.assertIn('ai->IsMelee(bot)', subgroup)
        totem_body = class_body(actions, "CastTotemAction")
        self.assertIn("TotemDropForNearbyGroup(", totem_body)
        self.assertIn("UninvolvedEnemyNear(", totem_body)
        self.assertIn("HasManaForBuff()", class_body(actions, "CastSearingTotemAction"))

    def test_auto_totem_rows_check_the_slot_choice(self):
        actions = (SHAMAN / "ShamanActions.h").read_text()
        for cls, slot in (
                ("CastWindfuryTotemAction", 3),
                ("CastGraceOfAirTotemAction", 3),
                ("CastStrengthOfEarthTotemAction", 0),
                ("CastManaSpringTotemAction", 2),
                ("CastHealingStreamTotemAction", 2),
                ("CastSearingTotemAction", 1)):
            body = class_body(actions, cls)
            self.assertIn(f"ShamanTotemSlotWants(ai, bot, {slot}, name)", body, cls)

    def test_enhancement_has_both_water_rows(self):
        enh = (SHAMAN / "EnhancementShamanStrategy.cpp").read_text()
        start = enh.index("void EnhancementShamanTotemsStrategy::InitCombatTriggers")
        combat = enh[start:enh.index("\n}\n", start)]
        self.assertIn('"mana spring totem"', combat)
        self.assertIn('"healing stream totem"', combat)


if __name__ == "__main__":
    unittest.main()
