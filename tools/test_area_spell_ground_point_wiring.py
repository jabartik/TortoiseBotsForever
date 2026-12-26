"""The cast-start crowd-control guard judges the ground point the area spell is cast at, with the spell's real reach
(forever tickets: Blizzard, Volley, Rain of Fire, Hurricane and Flamestrike). The pure rules (the point, the radius table, the
2 yd margin, the scan) are in tools/test_cc_area_guard_policy.cpp; this checks that the cast and the guard read ONE helper."""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
SPELLS = (ROOT / "ai/playerbot/PlayerbotAISpells.cpp").read_text()
GENERIC = (ROOT / "ai/playerbot/strategy/actions/GenericSpellActions.cpp").read_text()
CHARM = (ROOT / "forever/src/slice/SliceCharmYield.cpp").read_text()
TARGET = (ROOT / "ai/playerbot/strategy/values/TargetValue.cpp").read_text()
ENEMY_AREA = (ROOT / "ai/playerbot/strategy/actions/EnemyAreaSpell.h").read_text()
POLICY = (ROOT / "ai/playerbot/policy/combat/CcAreaGuardPolicy.h").read_text()


def body(text, start, end="\n}\n"):
    i = re.search(r"^" + re.escape(start) + r"[^;{}]*\n\{", text, re.M).start()
    return text[i:text.index(end, i + len(start))]


class AreaSpellGroundPointWiringTest(unittest.TestCase):
    def test_the_cast_and_the_guard_read_the_same_point(self):
        cast = body(SPELLS, "bool PlayerbotAI::CastSpell(uint32 spellId, Unit* target, Item* itemTarget")
        self.assertIn("ai::AreaSpellGroundPoint(this, pSpellInfo, target, gx, gy, gz)", cast)
        self.assertNotIn('GetValue<WorldPosition>("aoe position")', cast)
        guard = body(GENERIC, "bool BreaksCcInArea(")
        self.assertIn("ai::AreaSpellGroundPoint(ai, info, spellTarget, gx, gy, gz)", guard)
        self.assertIn("ccGuard.AreaSpellBlockedAt(gx, gy, gz, reach, info)", guard)
        self.assertIn("GuardedAreaOf(info, atTarget, radius, reach)", guard)
        self.assertIn("ai::AreaGuardReach(spellInfo->Id, dataRadius)", ENEMY_AREA)

    def test_the_helper_is_the_pure_rule_over_the_aoe_position_value(self):
        helper = body(TARGET, "bool ai::AreaSpellGroundPoint(")
        self.assertIn("TARGET_FLAG_DEST_LOCATION", helper)
        self.assertIn('GetValue<WorldPosition>("aoe position")', helper)
        self.assertIn("AreaGroundPoint(", helper)
        self.assertIn("inline bool AreaGroundPoint(", POLICY)

    def test_the_point_scan_finds_units_that_are_not_attackers(self):
        scan = body(TARGET, "bool CcGuard::AreaSpellBlockedAt(")
        self.assertIn("BreakableCcNear(x, y, z", scan)       # the "possible targets no los" list: a sapped mob is no attacker
        self.assertIn("IgnoredMobNearPoint(x, y, z, radius)", scan)
        self.assertIn("ProtectedEnemyNearImpl(", scan)
        self.assertIn("[z](Unit* unit) { return unit->GetPositionZ() - z; }", scan)  # the point's own height test

    def test_the_charm_veto_knows_the_scripted_areas_and_the_cast_point(self):
        veto = body(CHARM, "bool BlocksAreaSpell(")
        self.assertIn("CharmedAllyScriptedAreaYd(info->Id) > 0.0f", veto)
        self.assertIn("ai::AreaSpellGroundPoint(ai, info, target, x, y, z)", veto)
        self.assertIn("CharmedAllyScriptedAreaVeto(keyOn, charmed.breakBelowPct[i] != 0, info->Id, toPoint)", veto)
        self.assertNotIn('GetValue<WorldPosition>("aoe position")', veto)
        action = body(CHARM, "bool CharmedAllyVeto(")
        self.assertIn("ai::AreaSpellGroundPoint(ai, castInfo, point, sx, sy, sz)", action)
        self.assertIn("CharmedAllyScriptedAreaVeto(keyOn, charmed.breakBelowPct[i] != 0, scriptedId", action)


if __name__ == "__main__":
    unittest.main()
