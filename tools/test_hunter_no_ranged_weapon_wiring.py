"""A hunter without a ranged weapon must not stay in the ranged kit (TBF #1282, bench 2026-12-14: only the pet hit).

The item cheat answers "has ammo" for every hunter, so the kit switches and Auto Shot read the equipped weapon too
(HunterHasLoadedRangedWeapon). Without it a pool hunter with an empty ranged slot kept the ranged kit and cast an
Auto Shot the core refuses, so it did no damage of its own.

Run:
  python3 tools/test_hunter_no_ranged_weapon_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
HUNTER = ROOT / "ai/playerbot/strategy/hunter"
TRIGGERS = (HUNTER / "HunterTriggers.h").read_text()
ACTIONS = (HUNTER / "HunterActions.cpp").read_text()


def body(text, signature):
    start = text.index(signature)
    open_brace = text.index("{", start)
    depth = 0
    for i in range(open_brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[open_brace:i + 1]
    raise AssertionError("unbalanced body of " + signature)


class HunterNoRangedWeaponWiring(unittest.TestCase):
    def test_switch_triggers_need_a_loaded_weapon(self):
        for name in ("SwitchToRangedTrigger", "SwitchToMeleeTrigger"):
            b = body(TRIGGERS, "class %s : public Trigger" % name)
            self.assertIn("bool hasAmmo = HunterHasLoadedRangedWeapon(ai);", b, name)
            self.assertNotIn('HasCheat(BotCheatMask::item) || AI_VALUE2(uint32, "item count", "ammo")', b, name)

    def test_auto_shot_needs_a_loaded_weapon(self):
        b = body(ACTIONS, "bool CastAutoShotAction::isUseful()")
        self.assertIn("HunterHasLoadedRangedWeapon(ai)", b)
        self.assertNotIn("HunterHasRangedAmmo(ai)", b)


if __name__ == "__main__":
    unittest.main()
