#!/usr/bin/env python3
"""Wiring pins for the Possess 17244 damage-break rule (Baroness Anastari's Possess).

  * SliceCharmYield's no-damage-break mechanic mask keeps crowd control but no longer refuses a snare on a damage
    spell (Frostbolt), while root, stun and polymorph still stand down.
  * The old settle pause is gone from ai/ and forever/src.
  * AttackersValue::CharmBreakAttackerRole lets a tank help only on a five-man map (Map::IsNonRaidDungeon).
  * TankTargetValue::Calculate asks AttackersValue::CharmedAllyDamageBreakTarget after the explicit target and
    before the Fankriss assignments.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


class CharmBreakMechanicMaskWiring(unittest.TestCase):
    def test_snare_is_not_a_no_damage_mechanic(self):
        src = read("forever/src/slice/SliceCharmYield.cpp")
        start = src.index("constexpr std::uint64_t kNoDamageBreakMechanicMask =")
        end = src.index(";", start)
        mask = src[start:end]
        self.assertNotIn("MECHANIC_SNARE", mask)
        for kept in ("MECHANIC_ROOT", "MECHANIC_STUN", "MECHANIC_POLYMORPH"):
            self.assertIn(kept, mask)


class RecoveryRemovedWiring(unittest.TestCase):
    def test_no_recovery_open_left(self):
        for folder in ("ai", "forever/src"):
            for path in (ROOT / folder).rglob("*"):
                if path.suffix not in (".h", ".hpp", ".cpp", ".cc"):
                    continue
                text = path.read_text(encoding="utf-8", errors="replace")
                self.assertNotIn("RecoveryOpen", text, str(path))


class TankAttackerRoleWiring(unittest.TestCase):
    def test_attacker_role_uses_five_man_map_gate(self):
        src = read("ai/playerbot/strategy/values/AttackersValue.cpp")
        match = re.search(r"bool AttackersValue::CharmBreakAttackerRole\(Player\* player, Player\* ally\)\n\{(.*?)\n\}",
            src, re.S)
        self.assertIsNotNone(match)
        body = match.group(1)
        self.assertIn("IsNonRaidDungeon()", body)
        self.assertIn("CharmBreakTankHelps(", body)
        header = read("ai/playerbot/CharmYieldPolicy.h")
        self.assertIn("inline bool CharmBreakTankHelps(", header)
        self.assertIn("return tank && freeDamageDealers == 0u;", header)


class TankTargetWiring(unittest.TestCase):
    def test_tank_takes_possessed_member_only_after_explicit_and_before_fankriss(self):
        src = read("ai/playerbot/strategy/values/TankTargetValue.cpp")
        start = src.index("Unit* TankTargetValue::Calculate()")
        end = src.index("FindTankTargetSmartStrategy strategy", start)
        body = src[start:end]
        explicit = body.index("GetExplicitAttackTarget()")
        charmed = body.index("AttackersValue::CharmedAllyDamageBreakTarget(ai, bot)")
        fankriss = body.index("GetAssignedFankrissTankTarget(ai)")
        self.assertLess(explicit, charmed)
        self.assertLess(charmed, fankriss)
        self.assertIn("getAttackers()", body[charmed:fankriss])
        self.assertIn("CharmedAllyDamageBreakCharmed(attacker, bot)", src)  # the tournament skip stays


if __name__ == "__main__":
    unittest.main()
