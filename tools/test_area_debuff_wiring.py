#!/usr/bin/env python3
"""Replays same-spell ground effects through the reactive caster checks."""

from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
VALUES = (ROOT / "ai/playerbot/strategy/values/AoeValues.cpp").read_text()
HOST = (ROOT / "forever/src/host/TbAreaTriggers.cpp").read_text()
DEBUFF = VALUES[VALUES.index("bool HasAreaDebuffValue::Calculate()"):]
CLOUDS, RINGS = DEBUFF.split("std::list<ObjectGuid> nearestRings", 1)
BOT, FRIEND, ENEMY = 1, 2, 3


class AreaDebuffWiringTest(unittest.TestCase):
    def check_areas(self, areas, expected):
        for source, arguments, aura in (
            (CLOUDS, "checkTarget, go->GetCaster(), go->GetCasterGUID(), spellProto",
             "checkTarget->HasAura(go->GetSpellId(), go->GetCasterGUID())"),
            (RINGS, "checkTarget, info.caster, info.casterGuid, spellProto", "checkTarget->HasAura(info.spellId)"),
        ):
            with self.subTest(aura=aura):
                guard = re.search(rf"if \(.*IsHarmlessAreaCaster\({re.escape(arguments)}\)\)\s+continue;", source)
                self.assertIn(f"if ({aura})\n", source)
                if guard:
                    self.assertLess(guard.start(), source.index(aura))
                    self.assertIn(
                        "return casterGuid == target->GetGUID() ||",
                        HOST,
                    )
                    self.assertIn(
                        "(caster && caster->IsFriendlyTo(target) && !caster->IsValidAttackTarget(target, spell));",
                        HOST,
                    )
                reacted = any(
                    not guard or not (guid == BOT or (loaded and friendly and not can_attack))
                    for guid, loaded, friendly, can_attack in areas
                )
                self.assertEqual(reacted, expected)

    def test_own_area(self):
        self.check_areas([(BOT, True, True, False)], False)
        self.check_areas([(BOT, False, False, False)], False)

    def test_friends_area(self):
        self.check_areas([(FRIEND, True, True, False)], False)

    def test_enemy_area_in_player_combat_and_duels(self):
        self.check_areas([(ENEMY, True, False, True)], True)
        self.check_areas([(FRIEND, True, True, True)], True)

    def test_own_and_enemy_areas_of_the_same_spell(self):
        areas = [(BOT, True, True, False), (ENEMY, True, False, True)]
        self.check_areas(areas, True)
        self.check_areas(areas[::-1], True)

    def test_unavailable_caster_can_leave_a_hazard(self):
        self.check_areas([(0, False, False, False)], True)
        self.check_areas([(ENEMY, False, False, False)], True)


if __name__ == "__main__":
    unittest.main()
