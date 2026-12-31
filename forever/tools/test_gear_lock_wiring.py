#!/usr/bin/env python3
"""Wiring pins for the level-60 gear lock shown in the addon and the automatic equip pass.

An own alt at level 60 and a claimed guild bot at level 60 with
AiPlayerbot.ClaimedBotSelfEquip off are locked: the automatic equip pass
stops, while an explicit player equip order still works. The roster reports
the same lock state.

Run:
  python3 -m unittest forever/tools/test_gear_lock_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
POLICY = (ROOT / "runtime/policy/hire/ClaimedBotPolicy.h").read_text()
ROSTER = (ROOT / "forever/src/host/TbAddonRoster.cpp").read_text()
EQUIP = (ROOT / "ai/playerbot/strategy/actions/EquipAction.cpp").read_text()


def function_body(source, signature_regex):
    m = re.search(signature_regex, source)
    if not m:
        raise AssertionError("function not found: %s" % signature_regex)
    start = source.index("{", m.start())
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


def check(policy_src, roster_src, equip_src):
    gate = function_body(policy_src, r"inline bool IsGearLocked\([^)]*\)\s*\{")
    for needle in ("botLevel >= kMaxVanillaPlayerLevel", "if (isOwnAlt)", "MayClaimedBotSelfEquip("):
        if needle not in gate:
            raise AssertionError("ClaimedBotPolicy.h IsGearLocked missing: %s" % needle)

    claimed = function_body(roster_src, r"ClaimedRow ToClaimedRow\([^)]*\)\s*\{")
    if "row.gearLocked = row.level >= 60 ? 1 : 0;" in claimed:
        raise AssertionError("TbAddonRoster.cpp still derives the lock from level alone")
    for needle in ("IsGearLocked(", "sPlayerbotAIConfig.claimedBotSelfEquip", "isAlt"):
        if needle not in claimed:
            raise AssertionError("TbAddonRoster.cpp ToClaimedRow missing: %s" % needle)

    if "bool EquipUpgradesAction::Execute" not in equip_src:
        raise AssertionError("EquipAction.cpp missing EquipUpgradesAction::Execute")
    upgrade = equip_src[equip_src.index("bool EquipUpgradesAction::Execute"):]
    for needle in ("IsGearLocked(", "AltBotService::Instance().IsAutonomous(",
                   "sPlayerbotAIConfig.claimedBotSelfEquip", "ExplicitEquipOrderFlag()"):
        if needle not in upgrade:
            raise AssertionError("EquipUpgradesAction missing: %s" % needle)
    explicit = equip_src[:equip_src.index("bool EquipUpgradesAction::Execute")]
    if "IsGearLocked(" in explicit:
        raise AssertionError("explicit EquipAction must not apply the automatic gear lock")


class GearLockWiring(unittest.TestCase):
    def test_lock_is_shared_and_respected_by_automatic_equip(self):
        check(POLICY, ROSTER, EQUIP)

    def test_mutations_fail(self):
        with self.assertRaises(AssertionError):
            check(POLICY, ROSTER.replace("IsGearLocked(", "MayClaimedBotSelfEquip("), EQUIP)
        with self.assertRaises(AssertionError):
            check(POLICY, ROSTER, EQUIP.replace("IsGearLocked(", "false", 1))


if __name__ == "__main__":
    unittest.main()
