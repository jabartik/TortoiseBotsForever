#!/usr/bin/env python3
"""Wiring pins for the Possess 17244 damage-break rule (Baroness Anastari's Possess).

  * SliceCharmYield's no-damage-break mechanic mask keeps crowd control but no longer refuses a snare on a damage
    spell (Frostbolt), while root, stun and polymorph still stand down.
  * The old settle pause is gone from ai/ and forever/src.
  * AttackersValue::CharmBreakAttackerRole lets a tank help only on a five-man map (Map::IsNonRaidDungeon).
  * TankTargetValue::Calculate asks AttackersValue::CharmedAllyDamageBreakTarget after the explicit target and
    before the Fankriss assignments, and takes the member only while nothing hurtable is on the tank.
  * The tank's pick is the pure CharmedAllyTankTakesMember helper, compiled here against attacker facts:
    untouchable boss only = member, boss + real add = add, boss touchable again = boss, no attackers = member.
"""
import re
import shutil
import subprocess
import tempfile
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
        guard = body[charmed:fankriss]
        self.assertIn("getAttackers()", guard)
        self.assertIn("bot->IsValidAttackTarget(attacker)", guard)
        self.assertIn("IsImmunedToDamage(SPELL_SCHOOL_MASK_ALL)", guard)
        self.assertIn("CharmedAllyTankTakesMember(", guard)
        self.assertIn("CharmedAllyDamageBreakCharmed(attacker, bot)", src)  # the tournament skip stays


DECISION_HARNESS = r"""
#include "playerbot/CharmYieldPolicy.h"
#include <cstdio>
#include <initializer_list>
#include <string>

struct Attacker
{
    bool alive = true;
    bool validAttackTarget = true;
    bool immuneToAllDamage = false;
    bool add = false;
};

// The guard's rule for an attacker on the tank: alive, a valid attack target, not immune to all damage.
static bool Hurtable(Attacker const& attacker)
{
    return attacker.alive && attacker.validAttackTarget && !attacker.immuneToAllDamage;
}

// "member" when the tank takes the possessed member; otherwise the hurtable attacker the tournament takes (an add
// ahead of the touchable boss), or "none".
static std::string Pick(bool memberOpen, std::initializer_list<Attacker> attackers)
{
    bool hurtable = false;
    for (Attacker const& a : attackers)
        hurtable = hurtable || Hurtable(a);
    if (ai::CharmedAllyTankTakesMember(memberOpen, hurtable))
        return "member";
    for (Attacker const& a : attackers)
        if (Hurtable(a) && a.add)
            return "add";
    for (Attacker const& a : attackers)
        if (Hurtable(a))
            return "boss";
    return "none";
}

int main()
{
    int failed = 0;
    auto check = [&](std::string const& got, char const* want)
    {
        if (got != want)
        {
            std::printf("FAIL: got %s, want %s\n", got.c_str(), want);
            ++failed;
        }
    };
    // Untouchable boss only (invisible, uninteractible, damage immune): the tank takes the member.
    check(Pick(true, { Attacker{ true, false, true, false } }), "member");
    // Boss plus a real add: the tank takes the add.
    check(Pick(true, { Attacker{ true, false, true, false }, Attacker{ true, true, false, true } }), "add");
    // Boss touchable again: the tank goes back to her at once.
    check(Pick(true, { Attacker{ true, true, false, false } }), "boss");
    // No attackers at all: the tank takes the member.
    check(Pick(true, {}), "member");
    return failed ? 1 : 0;
}
"""


class TankTakesMemberDecision(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_tank_pick_through_pure_helper(self):
        with tempfile.TemporaryDirectory(prefix="charm-tank-pick-") as folder:
            cpp = Path(folder) / "test.cpp"
            exe = Path(folder) / "test"
            cpp.write_text(DECISION_HARNESS, encoding="utf-8")
            build = subprocess.run(["g++", "-std=c++17", "-I", str(ROOT / "ai"), "-I", str(ROOT), str(cpp),
                                    "-o", str(exe)], capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr[:6000])
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)


if __name__ == "__main__":
    unittest.main()
