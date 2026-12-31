"""Trace the live range trigger, priest rotation, reach and cast gates without a core build."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BOT = ROOT / "ai/playerbot"
STRATEGY = BOT / "strategy"


def section(path, start, end):
    source = path.read_text()
    begin = source.index(start)
    return source[begin:source.index(end, begin + len(start))]


class CasterInstantWiring(unittest.TestCase):
    def test_longer_cast_gets_a_turn_outside_the_instant_range(self):
        trigger = section(STRATEGY / "triggers/RangeTriggers.h", "class EnemyOutOfSpellRangeTrigger",
                          "class PartyMemberToHealOutOfSpellRangeTrigger")
        self.assertIn('ai->GetRange("spell")', trigger)
        self.assertIn("bot->GetDistance(target) > (distance - sPlayerbotAIConfig.contactDistance)", trigger)
        self.assertIn("!bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS)", trigger)
        self.assertIn('creators["enemy out of spell"] = [](PlayerbotAI* ai) { return new EnemyOutOfSpellRangeTrigger(ai);',
                      (STRATEGY / "triggers/TriggerContext.h").read_text())
        slice_context = (ROOT / "forever/src/slice/SliceAiObjectContext.cpp").read_text()
        self.assertIn('creators["reach spell"] = [](PlayerbotAI* ai) { return new ReachSpellAction(ai);', slice_context)

        # The instant landed earlier. The visible target is now past its 25 yd range and inside a 30 yd cast.
        config = (ROOT / "forever/conf/aiplayerbot.conf.dist").read_text()
        generic_range = float(re.search(r"^AiPlayerbot.SpellDistance = (\S+)", config, re.M)[1])
        contact = float(re.search(r"^AiPlayerbot.ContactDistance = (\S+)", config, re.M)[1])
        instant_range, distance, cast_range = 25, 28, 30
        self.assertLess(instant_range, distance)
        self.assertLess(distance, cast_range)
        self.assertGreater(distance, generic_range - contact)

        priorities = {name: float(value) for name, value in re.findall(
            r"(ACTION_\w+)\s*=\s*(\d+)", (STRATEGY / "Strategy.h").read_text())}
        priest = section(STRATEGY / "priest/PriestStrategy.cpp", "void PriestOffdpsStrategy::InitCombatTriggers",
                         "void PriestOffdpsStrategy::InitNonCombatTriggers")
        filler, bonus = re.search(r'new NextAction\("smite", (ACTION_\w+) \+ ([\d.]+)f\)', priest).groups()
        ranged = (STRATEGY / "generic/RangedCombatStrategy.cpp").read_text()
        fallback = re.search(r'"enemy out of spell",\s*NextAction::array\(0, new NextAction\("reach spell", ([^)]+)',
                             ranged)[1]
        if fallback == "reachPriority":
            fallback = re.search(r"CLASS_HUNTER \? ACTION_HIGH : (ACTION_\w+ - [\d.]+)f;", ranged)[1]
        priority, _, penalty = fallback.partition(" - ")
        self.assertLess(priorities[priority] - float(penalty or 0), priorities[filler] + float(bonus))

    def test_qualified_reach_does_not_walk_inside_the_cast_range(self):
        reach = section(STRATEGY / "actions/ReachTargetActions.h", "virtual bool isUseful() override",
                        'virtual std::string GetTargetName() override { return "current target"; }')
        guard = re.search(r"if \(rangedReach && !spellName.empty\(\).*?\n\s+return false;", reach, re.S)
        self.assertIsNotNone(guard)
        self.assertIn("IsWithinReach(target)", guard[0])
        self.assertIn("bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS)", guard[0])
        self.assertIn("sServerFacade.IsHostileTo(bot, target)", guard[0])
        self.assertLess(guard.start(), reach.index("ai->CanCastSpell(spellName"))
        reach_test = section(STRATEGY / "actions/ReachTargetActions.h", "inline bool ReachTargetInRange(",
                             "class ReachTargetAction")
        self.assertIn("return SpellInCastReach(ai, bot, target, spellName, range, info, belowMinRange);", reach_test)

    def test_ready_cast_stops_the_walk_started_before_the_instant(self):
        probe = section(BOT / "PlayerbotAISpells.cpp", "if (ai::CastStartBlockedByMove(",
                        "if (!ignoreRange && bot != target")
        self.assertIn("!bot->movespline->Finalized(), spellNeedsStandStill", probe)
        self.assertIn("*checkResult = SPELL_FAILED_MOVING;", probe)
        cast = section(STRATEGY / "actions/GenericSpellActions.cpp", "bool CastSpellAction::isPossible()",
                       "bool CastSpellAction::RefuseArea")
        retry = re.search(r"if \(!castable && result == SPELL_FAILED_MOVING.*?\n    }", cast, re.S)[0]
        self.assertIn("uint32 const splineId = bot->movespline->GetId();", cast)
        self.assertIn("walk.reachWalkSplineId == splineId", retry)
        self.assertIn("walk.reachWalkTarget == spellTarget->GetGUID()", retry)
        self.assertIn("SightCastSees(bot, spellTarget)", retry)
        self.assertIn("sServerFacade.IsHostileTo(bot, spellTarget)", retry)
        self.assertIn("!ai->IsJumping() && !bot->IsFalling()", retry)
        self.assertIn("!TortoiseBots::bg::BgObjectiveWalkHolds(bot)", retry)
        self.assertLess(cast.index("if(!canReach)"), cast.index(retry))
        self.assertIn("canReach = ai::SpellInCastReach(ai, bot, spellTarget, spellName, range, pSpellInfo);", cast)
        self.assertLess(retry.index("ai->StopMoving();"), retry.index("castable = checkCast();"))
        engine = section(STRATEGY / "Engine.cpp", "bool isPossible = action->isPossible();",
                         "// A non-turn action")
        self.assertIn("actionExecuted = ListenAndExecute(action, event);", engine)

    def test_replanned_chase_still_belongs_to_the_same_enemy(self):
        cast = section(STRATEGY / "actions/GenericSpellActions.cpp", "bool CastSpellAction::isPossible()",
                       "bool CastSpellAction::RefuseArea")
        self.assertRegex(cast, r"ai->IsRanged\(bot\) &&\s+"
                         r"bot->GetMotionMaster\(\)->GetCurrentMovementGeneratorType\(\) == CHASE_MOTION_TYPE &&\s+"
                         r"sServerFacade.GetChaseTarget\(bot\) == spellTarget")


if __name__ == "__main__":
    unittest.main()
