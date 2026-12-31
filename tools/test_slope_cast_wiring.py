"""Regression for the approach and retreat recorded below an outdoor slope."""
import math
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
STRATEGY = ROOT / "ai/playerbot/strategy"
REACH = (STRATEGY / "actions/ReachTargetActions.h").read_text()
REACH_CPP = (STRATEGY / "actions/ReachTargetActions.cpp").read_text()
MOVE = (STRATEGY / "actions/MovementActions.cpp").read_text()
TRIGGERS = (STRATEGY / "triggers/RangeTriggers.h").read_text()


def section(source, start, end):
    begin = source.index(start)
    return source[begin:source.index(end, begin + len(start))]


class SlopeCastWiringTest(unittest.TestCase):
    def test_clear_at_19_to_21_yards_and_7_7_yards_below(self):
        outer_range = 26.0 - 0.5
        trigger = section(TRIGGERS, "class EnemyOutOfSpellRangeTrigger", "class PartyMemberToHealOutOfSpellRangeTrigger")
        reach = section(REACH, "virtual bool isUseful()", "virtual std::string GetTargetName()")
        jump = section(MOVE, 'if (options == "chase")', "if (toPosition)")
        for horizontal in (19.0, 20.0, 21.0):
            with self.subTest(horizontal=horizontal):
                self.assertLess(math.hypot(horizontal, 7.7), outer_range)
        self.assertIn("bot->GetDistance(target) > (distance - sPlayerbotAIConfig.contactDistance)", trigger)
        self.assertRegex(reach, r"inLos && bot->GetClass\(\) == CLASS_MAGE.*\n\s+"
                                r"walks = !inLos \|\| !IsWithinReach")
        self.assertRegex(jump, r"!owner && bot->GetClass\(\) == CLASS_MAGE &&\s+"
                               r"bot->IsWithinLOSInMap\(chaseTarget, LINEOFSIGHT_ALL_CHECKS\)\)\s+return false;")

    def test_first_approach_stops_outside_flee_range(self):
        path = section(REACH, "bool MoveIntoRangeAlongPath(", "bool WalkIntoSight(")
        # The first moving frames were 27.9/8.4 and 29.2/8.5 yards (horizontal/height).
        # At 3 yards of combined combat reach both still need the ordinary approach.
        for horizontal, height in ((27.9, 8.4), (29.2, 8.5)):
            self.assertGreater(math.hypot(horizontal, height) - 3.0, 25.5)
        self.assertGreater(26.0 - 3.0 - 0.5, 0.6 * (26.0 + 3.0) - 3.0)
        self.assertRegex(path, r"mageWithSight = bot->GetClass\(\) == CLASS_MAGE && bot->IsHostileTo\(target\) &&\s+"
                               r"bot->IsWithinLOSInMap\(target, LINEOFSIGHT_ALL_CHECKS\)")
        self.assertIn("UseRangedApproach(map->IsDungeon() || partyHunter || mageWithSight", path)
        self.assertIn("distance + (mageWithSight ? bot->GetCombatReach() + target->GetCombatReach() : 0.0f)", path)

    def test_tall_mage_rejects_a_crest_that_blocks_casting_at_a_small_creature(self):
        reach = section(REACH, "virtual bool isUseful()", "virtual std::string GetTargetName()")
        execute = section(REACH, "virtual bool ExecuteReach(Event& event)", "// How a reach action closes")
        path = section(REACH, "bool MoveIntoRangeAlongPath(", "bool WalkIntoSight(")
        ring = section(REACH, "bool MoveIntoRangeToLos(", "// True for reach actions")
        sight = section(REACH_CPP, "bool ai::SightCastSees(", "bool ai::RunHealerReachHeld(")
        stop = section(REACH_CPP, "void ai::RangedReachWalkSupervise(", "void ai::StandLeashRouteSupervise(")
        caster_height, target_height, crest = 2.0, 1.0, 1.3
        edge_distance, spell_range = 25.75, 26.0
        self.assertLess(spell_range - 0.5, edge_distance)
        self.assertLess(edge_distance, spell_range)
        # At the midpoint, the forward ray uses both heights and the cast ray uses the creature's height.
        self.assertGreater((caster_height + target_height) / 2, crest)
        self.assertLess(target_height, crest)
        self.assertGreater(target_height + 1.0 / 2, crest)
        self.assertIn("!IsWithinReach(target) || (!waterSupport && !SightCastSees(bot, target))", reach)
        self.assertIn("target->IsWithinLOSInMap(bot, LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::M2)", sight)
        self.assertRegex(execute, r"inLos = .*CLASS_MAGE.*\?\s+SightCastSees\(bot, target\)")
        self.assertIn("startInSight = mageWithSight ? SightCastSees(bot, target)", path)
        self.assertIn("if (mage ? SightCastSees(bot, target)", ring)
        self.assertIn("if (hostile && bot->GetClass() == CLASS_MAGE && !SightCastSees(bot, target))", stop)
        self.assertRegex(path, r"target->IsWithinLOS\(point\.x, point\.y, point\.z,\s*"
                               r"LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::M2\)")
        self.assertRegex(ring, r"target->IsWithinLOS\(cand\.getX\(\), cand\.getY\(\), cand\.getZ\(\),\s*"
                               r"LINEOFSIGHT_ALL_CHECKS,\s*VMAP::ModelIgnoreFlags::M2\)")

    def test_close_spell_retreat_keeps_3d_range_and_sight(self):
        trigger = section(TRIGGERS, "class EnemyTooCloseForSpellTrigger", "class EnemyTooCloseForShootTrigger")
        flee = section(MOVE, "bool MovementAction::Flee(", "bool MovementAction::FleeAlongLeadTrail(")
        step = section(MOVE, "bool MovementAction::FleeStepAway(", "void MovementAction::ClearIdleState(")
        action = section(MOVE, "bool FleeAction::Execute(", "bool FleeAction::isUseful(")
        # A candidate 28 yards horizontally and 9 yards lower would pass a flat range check.
        self.assertLess(28.0 - 3.0, 25.5)
        self.assertGreater(math.hypot(28.0, 9.0) - 3.0, 25.5)
        self.assertIn("? bot->GetDistance(target) : sServerFacade.GetDistance2d(bot, target)", trigger)
        self.assertIn('event.getSource() == "enemy too close for spell"', action)
        self.assertRegex(flee, r"spellSpacing && bot->GetClass\(\) == CLASS_MAGE &&\s*"
                               r"bot->IsWithinLOSInMap\(target, LINEOFSIGHT_ALL_CHECKS\)")
        self.assertIn("target->GetDistance(cand.getX(), cand.getY(), candZ) > spellRange + bot->GetCombatReach()", step)

    def test_retreat_rejects_a_crest_that_blocks_the_cast(self):
        step = section(MOVE, "bool MovementAction::FleeStepAway(", "void MovementAction::ClearIdleState(")
        sight = re.search(r"target->IsWithinLOS\(cand\.getX\(\), cand\.getY\(\), "
                          r"(candZ(?: \+ bot->GetCollisionHeight\(\))?)[,)]", step)
        self.assertIsNotNone(sight)
        # At mid-ray the old, raised ray passes above the crest.
        cand_z = 0.0
        caster_height, target_height = 2.0, 2.0
        supplied_z = {"candZ": cand_z, "candZ + bot->GetCollisionHeight()": cand_z + caster_height}[sight[1]]
        self.assertLess((target_height + supplied_z + target_height) / 2, 2.5)
        self.assertIn("candZ, LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::M2", step)


if __name__ == "__main__":
    unittest.main()
