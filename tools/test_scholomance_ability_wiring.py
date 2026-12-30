"""Scholomance replay positions and wiring checks for automatic combat actions."""

from math import dist
from pathlib import Path
import re
import unittest


ROOT = Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"


def body(file, start, end):
    source = (ACTIONS / file).read_text()
    offset = source.index(start)
    return source[offset:source.index(end, offset)]


class ScholomanceAbilityWiring(unittest.TestCase):
    def test_shout_near_sleepers_and_thirty_yards_away(self):
        cast = body("GenericSpellActions.cpp", "bool CastSpellAction::Execute(", "bool ResurrectPartyMemberAction::")
        area_check = re.search(r"radius \+ \(rescue \? ([\d.]+)f : ([\d.]+)f\), info, false, "
                               r"0\.0f, 0\.0f, 0\.0f, -1\.0f, true", cast)
        self.assertIsNotNone(area_check)
        self.assertIn('rescue = spellName == "challenging shout" || spellName == "challenging roar"', cast)
        reach, wide = 10.0 + float(area_check[1]), 10.0 + float(area_check[2])
        tank = (218.9, -3.3, 89.0)
        sleepers = ((233.5, -4.9, 84.9), (229.7, -9.9, 85.3), (228.2, 9.5, 85.3), (232.9, 0.1, 84.9))

        def refuses(pack):
            return any(dist(tank[:2], mob[:2]) < reach + 1.5 and abs(tank[2] - mob[2]) <= reach for mob in pack)

        self.assertTrue(refuses(sleepers))
        self.assertFalse(refuses(((248.9, -3.3, 89.0),)))
        # A sleeper 14 yd away is out of the rescue shout's reach: the tank may save his healer. Other shouts keep the wide margin.
        self.assertFalse(refuses(((232.9, -3.3, 89.0),)))
        self.assertLess(reach, wide)
        self.assertIn("EnemyAreaOf(info, atTarget, radius)", cast)
        for spell in (" shout", " roar", "thunder clap"):
            self.assertIn(f'"{spell}"', cast)

    def test_rear_flank_near_sleepers_and_without_sleepers(self):
        flank = body("MovementActions.cpp", "bool RearFlankAction::Execute(", "struct TankFacingSnapshot")
        self.assertIn("TortoiseBots::aoe::PlayerLedDungeon(bot)", flank)
        self.assertIn("CollisionIdlePacksRead(ai, bot, idlePacks)", flank)
        self.assertLess(flank.index("leftWakes"), flank.index("return MoveTo("))
        self.assertIn("if (leftBad && rightBad)", flank)
        start, landing = (238.0, 2.4, 84.8), (249.2, -0.2, 84.8)
        sleepers = ((254.9, 9.4, 85.2), (256.5, 4.3, 84.9))
        wake_range = 12.0
        self.assertTrue(all(dist(start, mob) > wake_range for mob in sleepers))
        self.assertTrue(all(dist(landing, mob) < wake_range for mob in sleepers))
        self.assertFalse(any(dist(landing, mob) < wake_range for mob in ()))

    def test_order_bypasses_new_guards(self):
        cast = body("GenericSpellActions.cpp", "bool CastSpellAction::Execute(", "bool ResurrectPartyMemberAction::")
        flank = body("MovementActions.cpp", "bool RearFlankAction::Execute(", "struct TankFacingSnapshot")
        self.assertRegex(cast, r"if \(!event\.IsPlayerOrder\(\).*?\)\n\s*\{[^}]*\bEnemyAreaOf",)
        self.assertIn("!event.IsPlayerOrder() &&", flank)

    def test_gap_closer_checks_the_route_and_landing(self):
        cast = body("GenericSpellActions.cpp", "bool CastSpellAction::Execute(", "bool ResurrectPartyMemberAction::")
        self.assertIn("GapCloserWakesIdlePack(ai, bot, target,", cast)
        closer = body("ReachTargetActions.cpp", "bool ai::GapCloserWakesIdlePack(",
                      "bool ai::PlayerLeashPositioningApplies(")
        self.assertIn("CollisionIdlePacksRead(ai, bot, packs)", closer)
        self.assertIn("WalkWakesIdlePack(bot, WorldPosition(bot),", closer)
        self.assertIn("target->GetNearPoint(bot, x, y, z,", closer)

    def test_the_new_checks_leave_runs_of_bots_alone_unchanged(self):
        cast = body("GenericSpellActions.cpp", "bool CastSpellAction::Execute(", "bool ResurrectPartyMemberAction::")
        area = cast[cast.index("bool const rescue ="):cast.index('return RefuseArea("idle")')]
        closer = body("ReachTargetActions.cpp", "bool ai::GapCloserWakesIdlePack(",
                      "bool ai::PlayerLeashPositioningApplies(")
        for part in (area, closer):
            self.assertIn("TortoiseBots::aoe::PlayerLedDungeon(bot)", part)
            self.assertNotIn("ClearOfIdleStepsOn", part)

    def test_reselection_checks_the_assist_candidate(self):
        choose = (ACTIONS / "ChooseTargetActions.cpp").read_text().split("bool SelectNewTargetAction::Execute(", 1)[1]
        for check in ("StandPullPlayerOrdered(ai, candidate)", "PlayerChaseMarked(bot, candidate)",
                      "FightsGroup(candidate)", 'mayAssist(AI_VALUE(Unit*, "dps target"))',
                      'mayAssist(AI_VALUE(Unit*, "tank target"))'):
            self.assertIn(check, choose)


if __name__ == "__main__":
    unittest.main()
