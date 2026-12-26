#!/usr/bin/env python3
"""Table and host wiring checks for hire thrown weapons."""
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HOST = ROOT / "forever/src/host"


class HireThrownPolicy(unittest.TestCase):
    def test_compiled_table(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / "test_hire_thrown_policy"
            subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", str(Path(__file__).with_suffix(".cpp")),
                            "-o", str(exe)], check=True)
            subprocess.run([str(exe)], check=True)


class HireThrownWiring(unittest.TestCase):
    def test_hire_stock_chooses_a_usable_bagged_weapon_before_the_starter(self):
        kit = (HOST / "TbFieldKit.cpp").read_text()
        grant = kit.split("std::uint32_t Grant(", 1)[1].split("\n}", 1)[0]
        self.assertIn("ChooseHireThrown(", grant)
        self.assertIn("freeammo::CanEquipHireThrown(", grant)
        self.assertLess(grant.index("freeammo::EquipHireThrown("), grant.index("freeammo::GiveStarterThrown("))

    def test_starter_refusal_uses_the_hire_level_and_thrown_skill(self):
        ammo = (HOST / "TbFreeAmmo.cpp").read_text()
        self.assertRegex(ammo, r"GetLevel\(\).*GetSkillValue\(.*kSkillThrown\)")
        self.assertRegex(ammo, r"if \(fieldkit::ThrownRefusalLimitExceeded\(refusals\.size\(\)\)\)\s+refusals\.clear\(\);")
        kit = (HOST / "TbFieldKit.cpp").read_text()
        self.assertIn("freeammo::HasStarterThrownRefusal(bot)", kit)

    def test_only_lasting_refusals_are_remembered_or_logged(self):
        ammo = (HOST / "TbFreeAmmo.cpp").read_text()
        self.assertRegex(
            ammo, r"fieldkit::IsLastingThrownRefusal\(result, EQUIP_ERR_OK,\s*"
            r"EQUIP_ERR_CLIENT_LOCKED_OUT,\s*EQUIP_ERR_GENERIC_STUNNED,\s*"
            r"EQUIP_ERR_NOT_IN_COMBAT,\s*EQUIP_ERR_ITEM_COOLDOWN\)",
        )
        starter = ammo.split("bool GiveStarterThrown(", 1)[1].split("\n}", 1)[0]
        self.assertRegex(starter, r"if \(!given && IsLastingThrownRefusal\(result\)\)\s*\{")
        bagged = ammo.split("bool CanEquipHireThrown(", 1)[1].split("\n}", 1)[0]
        self.assertRegex(bagged, r"if \(IsLastingThrownRefusal\(result\)\)\s+NoteThrownEquipRefused\(bot, result\);")

    def test_refusal_log_clears_after_the_limit(self):
        ammo = (HOST / "TbFreeAmmo.cpp").read_text()
        log = ammo.split("void NoteThrownEquipRefused(", 1)[1].split("\n}", 1)[0]
        self.assertRegex(log, r"if \(fieldkit::ThrownRefusalLimitExceeded\(logged\.size\(\)\)\)\s+logged\.clear\(\);")

    def test_swap_failure_uses_the_once_per_hire_log(self):
        ammo = (HOST / "TbFreeAmmo.cpp").read_text()
        equip = ammo.split("void EquipHireThrown(", 1)[1].split("\n}", 1)[0]
        self.assertRegex(equip, r"if \(!EquipGuardedThrown\(bot, itemGuid\) && bot\)\s+"
                                r"NoteThrownEquipRefused\(bot, EQUIP_ERR_OK\);\s*$")
        log = ammo.split("void NoteThrownEquipRefused(", 1)[1].split("\n}", 1)[0]
        self.assertRegex(log, r"if \(!shouldLog\)\s+return;\s+if \(result == EQUIP_ERR_OK\)")
        self.assertIn("could not equip a thrown weapon although the check allowed it", log)

    def test_refusal_log_includes_the_reason_and_uses_it_to_deduplicate(self):
        ammo = (HOST / "TbFreeAmmo.cpp").read_text()
        log = re.search(r"void NoteThrownEquipRefused\([^\n]+\n\{([^}]+)\}", ammo)[1]
        self.assertIn("InventoryResult result", ammo.split("void NoteThrownEquipRefused", 1)[1].split("\n", 1)[0])
        self.assertIn("logged.emplace(guid, result).second", log)
        self.assertIn("static_cast<unsigned>(result)", log)


if __name__ == "__main__":
    unittest.main()
