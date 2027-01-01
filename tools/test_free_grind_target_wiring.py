"""The free-bot target rule is ForeverCore's, and only a free bot without a real master asks it.

W1's `policy/world/FreeGrindPolicy.h` (a free bot only STARTS a fight with an
ordinary hostile or neutral NPC) answers for a bot whose `RandomBotFacade::IsFreeBot`
is true and that follows no real player. Both new-pull paths of `GrindTargetValue`
test that condition first and only then ask the rule, so a commanded bot reads no
fact and keeps its player's own rules.

The rule itself is `forever/tools/test_free_grind_policy.cpp`; its wiring on
the Forever side is `forever/tools/test_w1_wiring.py`.

The pin is on the branch that calls the rule, not on the file: the idle fallback
also carries the free-bot expression in its wider-scan eligibility test, so a
plain search would still find the gate with the rule's own guard removed.
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
GRIND = (ROOT / "ai/playerbot/strategy/values/GrindTargetValue.cpp").read_text()
FREE_GATE = "sRandomBotFacade.IsFreeBot(bot) && !ai->HasRealPlayerMaster()"
RULE = "TortoiseBots::world::FreeBotMayStartFight("
# The gate opening an `if`: as its whole condition, or as the condition's first conjunct.
GATE_IF = re.compile(r"if \(" + re.escape(FREE_GATE) + r"(?: &&|\))")


def body(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


def closing_paren(text, open_at):
    depth = 0
    for i in range(open_at, len(text)):
        if text[i] == "(":
            depth += 1
        elif text[i] == ")":
            depth -= 1
            if depth == 0:
                return i
    raise ValueError("unbalanced condition")


def if_statement_containing(text, at):
    """The statement of the innermost `if` whose condition holds the character at `at`."""
    opens = [match.start() for match in re.finditer(r"\bif \(", text[:at])]
    for start in reversed(opens):
        open_at = text.index("(", start)
        close_at = closing_paren(text, open_at)
        if not (open_at < at < close_at):
            continue
        i = close_at + 1
        while text[i].isspace():
            i += 1
        if text[i] == "{":
            depth = 0
            for j in range(i, len(text)):
                if text[j] == "{":
                    depth += 1
                elif text[j] == "}":
                    depth -= 1
                    if depth == 0:
                        return text[i:j + 1]
            raise ValueError("unbalanced block")
        return text[i:text.index(";", i) + 1]
    raise AssertionError("the rule is not inside an if condition")


class FreeGrindTargetWiringTest(unittest.TestCase):
    def test_the_gate_is_the_free_bot_without_a_real_master(self):
        self.assertTrue(GATE_IF.search(GRIND))

    def test_both_pull_paths_gate_the_rule_on_that_condition(self):
        for fn in (body(GRIND, "Unit* GrindTargetValue::FindTargetForGrinding(", "\n}\n"),
                   body(GRIND, "Unit* GrindTargetValue::FindIdleFallbackTarget(", "\n}\n")):
            rules = [match.start() for match in re.finditer(re.escape(RULE), fn)]
            self.assertEqual(len(rules), 1)
            for at in rules:
                gates = [match.end() for match in GATE_IF.finditer(fn[:at])]
                self.assertTrue(gates, "the rule runs without the free-bot gate")
                # The rule is still inside the gate's own branch (the block has not closed)...
                self.assertNotIn("}", fn[gates[-1]:at], "the gate's block closed before the rule")
                # ...and is still the condition that gates the pick (a free bot refuses the target).
                self.assertEqual(fn[at - 1], "!", "the rule's refusal is not gated")
                # ...and the refusal really rejects the candidate: its `if` ends in `continue`,
                # so a refused mob cannot fall through to the rest of the selection checks.
                statement = if_statement_containing(fn, at)
                self.assertTrue(statement.rstrip().rstrip("}").rstrip().endswith("continue;"),
                                "the refusal does not skip the candidate: " + statement)


class SoloCampWiringTest(unittest.TestCase):
    def test_camp_count_uses_core_assistance_and_the_bots_condition(self):
        host = (ROOT / "forever/src/host/TbGridHelpers.h").read_text()
        self.assertIn("GrindCampHelpers(", host)
        count = body(host, "GrindCampHelpers(", "\n}\n")
        for check in ("GetHealthPct() < 60", "GetMaxPower(POWER_MANA)", "GetPowerPct(POWER_MANA) < 40",
                      "? 1 : 2", "CONFIG_CREATURE_FAMILY_ASSISTANCE_RADIUS",
                      "IsWithinDistInMap(other, range, true, false, false)",
                      "other == target", "other->IsAlive()", "other->IsInCombat()", "UNIT_STAND_STATE_SLEEP",
                      "target->GetFormation() == other->GetFormation()", "other->IsValidAttackTarget(bot)",
                      "other->CanAssistTo(target, bot)", "target->IsWithinLOSInMap(other)", "++count > limit",
                      "count > bestHelpers"):
            with self.subTest(check=check):
                self.assertIn(check, count)
        self.assertNotIn("Visit", count)

    def test_normal_pick_prefers_the_camp_edge_after_defence_and_orders(self):
        pick = body(GRIND, "Unit* GrindTargetValue::FindTargetForGrinding(", "\n}\n")
        self.assertIn("!group && !ai->HasRealPlayerMaster() && !bot->GetMap()->Instanceable()", pick)
        self.assertIn("checkCamp && creature ? TortoiseBots::units::GrindCampHelpers(creature, bot, targets,", pick)
        count = pick.index("GrindCampHelpers(")
        self.assertLess(pick.index("return attacker;"), count)
        self.assertLess(pick.index("return orderPrey;"), count)
        self.assertIn("if (!helpers) continue;", pick[count:])
        self.assertIn("(!result || *helpers < bestHelpers || newdistance < distance)", pick[count:])
        self.assertIn("!result || *helpers < bestHelpers", pick[count:])

    def test_better_camp_candidates_still_get_the_legacy_pack_verdict(self):
        pick = body(GRIND, "Unit* GrindTargetValue::FindTargetForGrinding(", "\n}\n")
        self.assertIn("if (soloPool &&", pick)
        pack = body(pick, "if (soloPool &&", "if (group)")
        self.assertIn("*helpers < bestHelpers", pack)
        self.assertIn("isRareHunt && !resultIsRare", pack)
        self.assertIn("other->IsHostileTo(bot) && unit->IsWithinDist(other, ai::PACK_RADIUS_YD)", pack)
        self.assertIn("PackPullVerdict(idleNear, (int)unit->GetLevel(), bot->GetLevel(), needForQuest)", pack)
        self.assertIn("newdistance += ai::PACK_NEIGHBOUR_PENALTY_YD", pack)

    def test_melee_approach_and_assistance_count_a_creature_once(self):
        host = (ROOT / "forever/src/host/TbGridHelpers.h").read_text()
        count = body(host, "GrindCampHelpers(", "\n}\n")
        self.assertIn("other->IsHostileTo(bot) && target->IsWithinDist(other, approachRadius)", count)
        self.assertRegex(count, r"(?s)\(nearbyHostile \|\| linkedHelper \|\|.*?&&\s*\(\+\+count > limit")
        self.assertEqual(count.count("++count"), 1)

    def test_ranged_quest_pulls_do_not_count_melee_approach_threats(self):
        pick = body(GRIND, "Unit* GrindTargetValue::FindTargetForGrinding(", "\n}\n")
        self.assertIn("checkCamp && soloPool && !ai->IsRanged(bot)", pick)
        self.assertIn("checkMeleeApproach && !needForQuest", pick)
        self.assertIn("ai::PACK_RADIUS_YD : 0.0f", pick)
        self.assertIn("return ai->GetUnit(guid); }, approachRadius)", pick)

    def test_idle_fallback_counts_its_own_list_with_the_melee_approach_radius(self):
        idle = body(GRIND, "Unit* GrindTargetValue::FindIdleFallbackTarget(", "\n}\n")
        self.assertIn("!bot->GetGroup() && !bot->GetMap()->Instanceable()", idle)
        self.assertIn("soloPool && !ai->IsRanged(bot) && !needForQuest", idle)
        self.assertIn("(int)bot->GetLevel() - ai::PACK_SAFE_LEVELS_BELOW ? ai::PACK_RADIUS_YD : 0.0f", idle)
        self.assertRegex(idle, r"GrindCampHelpers\(\s*creature, bot, units, bestHelpers,.*?, approachRadius\)")
        self.assertIn("if (!helpers ||", idle)
        self.assertIn("*helpers == bestHelpers && !(dist < bestDist)", idle)
        self.assertEqual(idle.count("VisitUnfriendlyUnits("), 1)

    def test_idle_fallback_collects_camp_neighbours_beyond_target_range(self):
        idle = body(GRIND, "Unit* GrindTargetValue::FindIdleFallbackTarget(", "\n}\n")
        scan = body(idle, "std::list<Unit*> units;", "bool const soloPool")
        self.assertIn("VisitUnfriendlyUnits(bot, ai::GRIND_IDLE_FALLBACK_RANGE_YD + campRadius, units);", scan)
        self.assertRegex(scan, r"campRadius = std::max\(ai::PACK_RADIUS_YD,\s*"
                               r"sWorld->getFloatConfig\(CONFIG_CREATURE_FAMILY_ASSISTANCE_RADIUS\)\)")
        self.assertRegex(idle, r"if \(!PossibleAttackTargetsValue::IsPossibleTarget\("
                               r"unit, bot, ai::GRIND_IDLE_FALLBACK_RANGE_YD, false\)\)\s+continue;")

    def test_idle_fallback_skips_or_penalizes_packs_before_ranking(self):
        idle = body(GRIND, "Unit* GrindTargetValue::FindIdleFallbackTarget(", "\n}\n")
        self.assertIn("PackPullVerdict(", idle)
        pack = body(idle, "if (helpers && soloPool)", "if (!helpers ||")
        self.assertIn("bool const soloPool = !bot->GetGroup();", idle)
        self.assertIn('needForQuest = soloPool && AI_VALUE2(bool, "need for quest",', idle)
        self.assertIn("for (Unit* other : units)", pack)
        self.assertIn("other != unit && other->IsCreature() && sServerFacade.IsAlive(other) && !other->IsInCombat()", pack)
        self.assertIn("other->IsHostileTo(bot) && unit->IsWithinDist(other, ai::PACK_RADIUS_YD)", pack)
        self.assertIn("PackPullVerdict(idleNear, (int)unit->GetLevel(), bot->GetLevel(), needForQuest)", pack)
        self.assertRegex(pack, r"if \(pack == ai::PackVerdict::Skip\)\s+continue;")
        self.assertRegex(pack, r"if \(pack == ai::PackVerdict::Penalize\)\s+dist \+= ai::PACK_NEIGHBOUR_PENALTY_YD;")
        self.assertIn("Unit* best = nullptr;", idle)
        self.assertIn("return best;", idle)

    def test_empty_grind_pick_leaves_travel_and_wandering_available(self):
        strategy = (ROOT / "ai/playerbot/strategy/generic/TravelStrategy.cpp").read_text()
        actions = (ROOT / "ai/playerbot/strategy/actions/ChooseTravelTargetAction.cpp").read_text()
        multiplier = body(strategy, "float TravelActionMultiplier::GetValue(", "\n}\n")
        self.assertRegex(multiplier, r'(?s)if \(AI_VALUE\(Unit\*, "grind target"\)\).*?'
                                     r'if \(TravelSearchesStarved\(parked\)\)\s+return 0\.0f;\s*}\s*}\s*return 1\.0f;')
        self.assertRegex(strategy, r'"val::not::travel target active",\s*NextAction::array\(0, '
                                   r'new NextAction\("reset travel target"')
        reset = body(actions, "bool ResetTargetAction::Execute(", "\n}\n")
        self.assertIn("WanderOnEmptyPick(ai, bot);", reset)


TRAVEL = (ROOT / "ai/playerbot/TravelMgr.cpp").read_text()
DENY = "GrindPreyDenied(GetEntry())"
QUEST_VALUES = (ROOT / "ai/playerbot/strategy/values/QuestValues.cpp").read_text()


class NeedForQuestObjectiveWiringTest(unittest.TestCase):
    """The quest exception (#1074) matches only the creature's own objective.

    NeedForQuestValue asks the travel manager per unfinished objective; a search over
    QuestAllObjective returns every objective's creatures, so a creature of a finished
    objective counted as fair prey while any other objective of that quest was open.
    """

    def test_the_destination_search_uses_the_objective_s_own_purpose(self):
        calculate = body(QUEST_VALUES, "bool NeedForQuestValue::Calculate()", "\n}\n")
        self.assertIn("QuestObjectivePurposeBit(objective)", calculate)
        self.assertNotIn("TravelDestinationPurpose::QuestAllObjective", calculate)


class GrindDenyWiringTest(unittest.TestCase):
    """The deny list (#1074) answers in every place a free bot could walk into a listed spawn."""

    def test_the_grind_destination_refuses_the_list(self):
        self.assertIn(DENY, body(TRAVEL, "bool GrindTravelDestination::IsActive(", "\n}\n"))

    def test_autonomous_boss_travel_refuses_the_list(self):
        # The listed Incursion bosses are single-spawn elites, so they also earn a BossTravelDestination; the free bot's
        # target pick refuses the fight, and the trip must not be made at all.
        self.assertIn(DENY, body(TRAVEL, "bool BossTravelDestination::IsPossible(", "\n}\n"))

    def test_the_free_pick_sets_the_fact_from_the_entry(self):
        self.assertIn("facts.deniedPrey = ai::GrindPreyDenied(creature->GetEntry());", GRIND)

    def test_every_automatic_pick_refuses_the_list(self):
        # The deny list is not a free-bot rule: a player-led bot's own grind pick must skip these spawns too, in the normal
        # scan and in the idle fallback (self-defence and explicit orders are other actions).
        self.assertEqual(GRIND.count("ai::GrindPreyDenied(unit->GetEntry())"), 2)
        for fn in (body(GRIND, "Unit* GrindTargetValue::FindTargetForGrinding(", "\n}\n"),
                   body(GRIND, "Unit* GrindTargetValue::FindIdleFallbackTarget(", "\n}\n")):
            self.assertIn("ai::GrindPreyDenied(unit->GetEntry())", fn)
            # A quest that needs the kill keeps it fair prey: the quest gates own that trip.
            self.assertIn('AI_VALUE2(bool, "need for quest", std::to_string(unit->GetEntry()))', fn)
            # The free-bot policy's own deny flag takes the same exception, or a masterless quest would stall here.
            self.assertIn("facts.deniedPrey = false;", fn)


if __name__ == "__main__":
    unittest.main()
