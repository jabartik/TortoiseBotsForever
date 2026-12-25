"""A geared warrior or rogue with a bow, gun or crossbow gets matching ammo (a warrior tank's stand pull never fired
with a gun and no ammo). The rule runs in the in-memory world (test_free_ammo_world.py); this file pins it and its callers.

Run:
  python3 tools/test_ranged_ammo.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
HOST = ROOT / "forever/src/host"

def body(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}", start) + 2]


class RangedAmmo(unittest.TestCase):
    def test_ammo_body(self):
        # The rule runs in the in-memory world: forever/tools/run_give_fakes/free_ammo_scenarios.cpp (StarterRoundsAtLogin).
        source = (HOST / "TbFreeAmmo.cpp").read_text()
        self.assertIn("freeammo::EnsureLoginAmmo(bot);", body(source, "void EnsureHunterStarterAmmo(Player* bot)\n{"))
        starter = body(source, "bool EnsureStarterAmmo(Player* bot, bool allowOwn)\n{")
        self.assertIn("bot->GetClass() != CLASS_HUNTER && bot->GetClass() != CLASS_WARRIOR && bot->GetClass() != CLASS_ROGUE", starter)
        self.assertIn("TortoiseBots::HunterStarterAmmoId(isBullet, bot->GetLevel())", starter)
        world = (ROOT / "forever/tools/run_give_fakes/free_ammo_scenarios.cpp").read_text()
        self.assertIn("{ CLASS_WARRIOR, CLASS_ROGUE, CLASS_MAGE }", world)

    def test_gearup_and_hire_kit_supply_ammo(self):
        gearup = (HOST / "TbGearup.cpp").read_text()
        loop = gearup[gearup.index("GearUpTarget(&reply, target, role"):]
        self.assertIn("p11::EnsureHunterStarterAmmo(target);", loop)
        kit = (HOST / "TbFieldKit.cpp").read_text()
        self.assertIn("p11::EnsureHunterStarterAmmo(bot);", body(kit, "Summary Stock(Player* bot)\n{"))

    def test_broken_ranged_weapon_is_a_blocker(self):
        source = (ROOT / "ai/playerbot/strategy/generic/PullStrategy.cpp").read_text()
        blocker = body(source, "PullRangedBlocker PullStrategy::GetRangedBlocker(float distance) const\n{")
        self.assertIn("if (rangedWeapon->IsBroken())\n            return PullRangedBlocker::NoWeapon;", blocker)
        self.assertLess(blocker.index("rangedWeapon->IsBroken()"), blocker.index("GetWeaponBlocker(ai, proto)"))

    def test_thrown_weapon_counts_as_trained_with_the_skill(self):
        source = (ROOT / "ai/playerbot/strategy/generic/PullStrategy.cpp").read_text()
        blocker = body(source, "PullRangedBlocker PullStrategy::GetWeaponBlocker(PlayerbotAI* ai, ItemTemplate const* proto)\n{")
        self.assertIn("kSkillThrown = 176", source)
        self.assertIn(
            "case ITEM_SUBCLASS_WEAPON_THROWN: trained = ai->HasSkill(static_cast<SkillType>(kSkillThrown));",
            blocker)
        self.assertNotIn("ITEM_SUBCLASS_WEAPON_THROWN: trained = false", source)


if __name__ == "__main__":
    unittest.main()
