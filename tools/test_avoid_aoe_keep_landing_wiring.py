#!/usr/bin/env python3
"""Wiring pins for AiPlayerbot.AvoidAoeKeepLanding (#1265): the reaction engine lets a step-out walk finish.

The rule is tools/test_avoid_aoe_policy.cpp's (AoeKeptJudge); these pin the glue no policy test compiles.

Run: python3 -m unittest tools/test_avoid_aoe_keep_landing_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MOVE = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()


def body(signature):
    start = MOVE.index(signature)
    return MOVE[start:MOVE.index("\n}\n", start)]


class AvoidAoeKeepLandingWiringTest(unittest.TestCase):
    def test_no_config_line_is_on_in_a_five_man_run_only(self):
        config = (ROOT / "ai/playerbot/PlayerbotAIConfig.cpp").read_text()
        self.assertIn('avoidAoeKeepLanding = config.GetBoolDefault("AiPlayerbot.AvoidAoeKeepLanding", false);', config)
        self.assertIn('avoidAoeKeepLandingSet = !config.GetStringDefault("AiPlayerbot.AvoidAoeKeepLanding", "").empty();', config)
        conf = (ROOT / "forever/conf/aiplayerbot.conf.dist").read_text()
        # No line in the template: a copied one must not switch raids and parties.
        self.assertNotRegex(conf, r"(?m)^AiPlayerbot\.AvoidAoeKeepLanding =")
        self.assertIn("# AiPlayerbot.AvoidAoeKeepLanding =", conf)
        factory = (ROOT / "forever/src/slice/SliceAiFactory.cpp").read_text()
        gate = factory[factory.index("bool KeepLandingOn(Player* bot)"):factory.index("namespace autocc", factory.index("bool KeepLandingOn(Player* bot)"))]
        self.assertIn("ai::AoeKeepLandingOn(sPlayerbotAIConfig.avoidAoeKeepLanding, sPlayerbotAIConfig.avoidAoeKeepLandingSet,", gate)
        self.assertIn("group && group->isRaidGroup()", gate)
        self.assertIn("run::BotInLiveRun(bot), raid);", gate)  # a paused run keeps the rule
        # Every bot-side read goes through it.
        near = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
        for source in (MOVE, near):
            self.assertNotIn("sPlayerbotAIConfig.avoidAoeKeepLanding", source)

    def test_off_only_records_a_walk_during_the_reclaim_hold(self):
        ends = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        self.assertIn("if (!keptStep.splineId)\n        return false;", ends)
        execute = body("bool AvoidAoeAction::Execute(Event& event)")
        self.assertIn("bool const keepLanding = TortoiseBots::aoe::KeepLandingOn(bot);", execute)
        self.assertIn("(keepLanding && fromEffect) || ai->PartyReclaimHeld()", execute)
        self.assertEqual(MOVE.count("keptStep.splineId = "), 1)

    def test_the_reaction_lasts_the_walk_and_ends_with_it(self):
        execute = body("bool AvoidAoeAction::Execute(Event& event)")
        self.assertIn("SetDuration(bot->movespline->Duration() + sPlayerbotAIConfig.reactDelay);", execute)
        ends = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        for needle in ("bot->movespline->GetId() == keptStep.splineId", "!bot->movespline->Finalized()",
                       "!bot->IsBeingTeleported()", "}, ai->QueuedChatCommandCount() > 0);", "AoeKeptJudge(keptStep, walking,",
                       "CollectDamagingTrapHazards(ai, bot,", "CollectDamagingDynObjHazards(ai, bot,"):
            self.assertIn(needle, ends)

    def test_only_a_step_out_of_a_cloud_or_trap_extends_the_reaction(self):
        execute = body("bool AvoidAoeAction::Execute(Event& event)")
        self.assertIn("bool const fromEffect = AvoidAuraWithDynamicObj(radius, center) || AvoidDamagingTrap(radius, center);",
                      execute)
        self.assertIn("if (keepLanding && fromEffect)\n                SetDuration(bot->movespline->Duration()", execute)
        self.assertLess(execute.index("keptStep = AoeKeptStep{};"), execute.index("StrafeToSafety("))

    def test_an_unsafe_walk_of_ours_is_stopped_and_no_other(self):
        ends = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        self.assertIn("bot->movespline->GetId() == keptStep.splineId", ends)
        self.assertEqual(ends.count("bot->StopMoving()"), 1)
        self.assertIn("if (verdict == AoeKeptVerdict::Stop)\n        bot->StopMoving();", ends)
        step = body("bool AvoidAoeAction::StrafeToSafety(")
        self.assertIn("keptStep.way = way;", step)
        self.assertIn("keptStep.marginYd = packMarginYd;", step)

    def test_the_guard_is_asked_again_with_its_cached_enemies(self):
        ends = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        self.assertIn("PackSleepers(sleepers, units);", ends)
        self.assertIn("AoeWalkWakes(", ends)
        self.assertNotIn("GetCreatureListWithEntryInGrid", ends)

    def test_every_ground_effect_circle_carries_the_bots_reach_under_the_key(self):
        near = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
        key = "AoeCircleRadius(radius, bot->GetCombatReach(), TortoiseBots::aoe::KeepLandingOn(bot))"
        cloud = near[near.index("void PushDynObjHazard("):near.index("void PushAreaTriggerHazard(")]
        self.assertIn("hazard.radius = " + key + ";", cloud)
        self.assertLess(cloud.index("DynObjIsHostileHazard("), cloud.index(key))  # the dodge cap reads the effect's own
        ring = near[near.index("void PushAreaTriggerHazard("):]
        self.assertIn("AoeCircleRadius(info.radius, bot->GetCombatReach(), TortoiseBots::aoe::KeepLandingOn(bot))", ring)
        spin = body("bool AvoidAoeAction::AvoidTriggerNpc(")
        self.assertIn(key + "};", spin)
        self.assertIn("outRadius = circle.radius;", spin)

    def test_a_targets_place_is_read_without_the_bots_reach(self):
        near = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
        self.assertIn("hazard.effectRadius = radius;", near)
        self.assertIn("hazard.effectRadius = hazardRadius;", near)
        reach = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.h").read_text()
        self.assertIn("if (InsideAoeHazard(ring, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()))", reach)
        self.assertIn("if (InsideAoeEffect(ring, reachTarget->GetPositionX(), reachTarget->GetPositionY(),", reach)
        tactics = (ROOT / "forever/src/slice/SliceBossTactics.cpp").read_text()
        self.assertIn("InsideAoeEffect(ring,unit->GetPositionX(),unit->GetPositionY(),unit->GetPositionZ()))", tactics)

    def test_without_a_target_every_direction_is_tried(self):
        step = body("bool AvoidAoeAction::StrafeToSafety(")
        self.assertIn("if (TortoiseBots::aoe::KeepLandingOn(bot))", step)
        self.assertIn("AoeFallbackHeadings(offsets);", step)


if __name__ == "__main__":
    unittest.main()
