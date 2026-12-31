#!/usr/bin/env python3
"""The wiring of TortoiseBots.Run.HazardWalkOutFirm (#1265): the run's walk out of a ground effect moves the bot itself.

The rule is DungeonRun::HazardFirmJudge / HazardFirmTick (tools/test_dungeon_run_policy.cpp).
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def text(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


class HazardWalkFirmWiring(unittest.TestCase):
    def test_key_is_read_and_listed(self):
        self.assertIn('"TortoiseBots.Run.HazardWalkOutFirm", defaults.hazardWalkOutFirm',
                      text("forever/src/host/run/TbRunTuning.cpp"))
        self.assertIn("\nTortoiseBots.Run.HazardWalkOutFirm = 1\n", text("forever/conf/tortoisebots.conf.dist"))

    def test_walk_order_of_the_run_is_marked(self):
        orders = text("forever/src/host/run/TbRunOrders.cpp")
        self.assertIn("order == walkRun->hazardWalkOrder", orders)
        self.assertIn("batch.Back().precisePoint = true;\n        batch.Back().hazardFirm = walkRun->hazardWalkFirm;", orders)
        self.assertIn("order.hazardFirm = spec.hazardFirm;", text("forever/src/host/TbOrders.cpp"))

    def test_second_order_stops_what_holds_him_before_the_move(self):
        orders = text("forever/src/host/TbOrders.cpp")
        block = orders[orders.index("if (staying && o.fromRun && o.precisePoint"):]
        block = block[:block.index("ai::RunDoorPoint(")]
        for part in ("if (o.hazardFirm)", "InterruptNonMeleeSpells(false)", "SPELL_AURA_FEIGN_DEATH",
                     "UNIT_STAND_STATE_STAND"):
            self.assertIn(part, block)

    def test_facts_name_the_hold_and_skip_the_tried_landing(self):
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("m.hazardHold = HazardHoldOf(memberAi, bot);", facts)
        self.assertIn("return Hold::UrgentHeal;", facts)
        self.assertIn("scan.points[i].floorOk = false;", facts)
        self.assertIn("c.rec->run.hazardFirm.find(e.name)", facts)

    def test_rule_runs_before_the_ordinary_walk_out(self):
        policy = text("runtime/DungeonRunPolicy.h")
        tick = policy[policy.index("inline bool HazardWalkOutTick("):]
        self.assertLess(tick.index("Tuning().hazardWalkOutFirm && !r.hazardRestGaveUp && HazardFirmTick"),
                        tick.index("const MemberFact* pick = nullptr;"))

    def test_no_flee_walks_through_a_cloud(self):
        """The mage of 2026-12-24: "flee from area" ran him back through the cloud his step-out had left."""
        moves = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        self.assertIn("return AoeWalkCrosses(clouds, bot->GetPositionX()", moves)
        start = moves.index("bool MovementAction::Flee(Unit* target,")
        flee = moves[start:moves.index("void MovementAction::ClearIdleState()")]
        # the member it runs to, the manager's spot, the lead's trail and the step away
        for spot in ("fleeTarget->GetPositionX(), fleeTarget->GetPositionY()))", "FleeCrossesCloud(ai, bot, rx, ry))",
                     "FleeCrossesCloud(ai, bot, point.x, point.y))", "FleeCrossesCloud(ai, bot, cand.getX(), cand.getY()))"):
            self.assertIn(spot, flee)

    def test_over_the_ledge_line_only_after_every_landing_on_this_side(self):
        moves = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        step = moves[moves.index("bool AvoidAoeAction::StrafeToSafety("):]
        step = step[:step.index("bool FleeWithPetAction::Execute(")]
        ring = step.index("bool found = !anchorFailed && searchRing();")
        last_resort = step.index("AoeLastResortRun(")
        ledge = step.index("AoeLineExitPick(spots")
        self.assertLess(step.index("return AoeRingSearch("), ring)
        self.assertLess(ring, last_resort)
        self.assertLess(last_resort, ledge)
        self.assertLess(ledge, step.index("*outcome = AoeStepOutcome::LedgeHeld;"))
        self.assertIn("if (!packGuard)\n            readSleepers();", step)

    def test_the_ledge_cloud_exit_checks_candidates_and_the_launched_route(self):
        moves = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        step = moves[moves.index("bool AvoidAoeAction::StrafeToSafety("):moves.index("bool FleeWithPetAction::Execute(")]
        ledge = step[step.index("if (ledgeLeftOut && !hazardIsMine"):]
        self.assertRegex(ledge, r"if \(wakesPack\(way\) \|\| crossesCloud\(way\) \|\| doorVetoed\(x, y, z\)\)\s*continue;")
        self.assertLess(ledge.index("crossesCloud(way)"), ledge.index("spots.push_back(spot);"))

        guard = step[step.index("LaunchGuard const exitAllowed"):step.index("auto guardedMove =")]
        self.assertIn("AoeLaunchAllowed(", guard)
        self.assertIn("return wakesPack(way) || crossesCloud(way);", guard)
        self.assertRegex(ledge, r"LaunchLandWalk\([^;]+&exitAllowed,[^;]+LedgeHoldGate::None")
        self.assertLess(ledge.index("LaunchLandWalk("), ledge.index("bot->InterruptNonMeleeSpells(false);"))
        self.assertRegex(ledge, r"\.free = false;\s*pick = AoeLineExitPick\(spots, botPos.getZ\(\)\);\s*continue;")

    def test_no_meal_drink_or_bandage_inside_a_cloud(self):
        use = text("ai/playerbot/strategy/actions/UseItemAction.h")
        for cls in ("class DrinkAction", "class EatAction", "class UseBandageAction"):
            body = use[use.index(cls):]
            self.assertIn("StandsInGroundCloud(ai, bot)", body[:1200], cls)

    def test_the_walk_reads_the_clouds_and_the_next_landing_must_be_clean(self):
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("c.pathCrossesCloud = ai::AoeWalkCrosses(circles,", facts)
        self.assertIn("c.crossesCloud = firm && c.pathCrossesCloud;", facts)
        self.assertIn("!DungeonRun::HazardRestIsClean(scan.points[static_cast<std::size_t>(pick)])", facts)
        self.assertIn("if (target && target != bot && target->GetHealthPct()", facts)

    def test_key_off_leaves_flee_and_the_stay_walk_as_before(self):
        for rel in ("ai/playerbot/strategy/actions/MovementActions.cpp", "ai/playerbot/strategy/actions/PositionAction.cpp"):
            source = text(rel)
            at = source.index("AoeWalkCrosses(")
            self.assertIn("Tuning().hazardWalkOutFirm", source[at - 400:at], rel)

    def test_the_step_over_the_line_is_exempt_from_the_ledge_net_until_it_is_over(self):
        moves = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        step = moves[moves.index("AoeLineExitPick(spots"):]
        step = step[:step.index("*outcome = AoeStepOutcome::LastResort;")]
        launch = step.index("ai::RunDoorPoint(ai, bot, 0, out.x")
        self.assertLess(step.index("bot->InterruptNonMeleeSpells(false);"), launch)
        self.assertLess(launch, step.index("ai::StandLeashRouteExempt(bot);"))
        self.assertIn("ai::StandLeashRouteExemptEnd(bot);",
                      moves[moves.index("bool AvoidAoeAction::ReactionEndsEarly() const"):moves.index("bool AvoidAoeAction::Execute(")])
        self.assertIn("readClouds && c.pathOk", text("forever/src/host/run/TbRunFacts.cpp"))

    def test_a_ground_cloud_is_judged_on_the_floor_by_its_aura_and_the_tank_wakes_nobody(self):
        near = text("ai/playerbot/strategy/values/NearestGameObjects.cpp")
        self.assertIn("bot->HasAura(dyn->GetSpellId(), dyn->GetCasterGUID())", near)
        self.assertIn("hazardWalkOutFirm && keepLanding)\n"
                      "    {\n        static thread_local", near)
        moves = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        self.assertIn("outRadius = circle.radius + circle.landOutYd;", moves)
        self.assertIn("hazardCircle.flat = hazardFlat;", moves)
        self.assertIn("sPlayerbotAIConfig.avoidAoePackGuard || runRule || corpseCloud,", moves)
        self.assertIn("AoeEndNearSleeper(sleepers, way.front(), way.back(), sleeperEndYd)", moves)
        self.assertIn("if (StandsInGroundCloud(ai, bot))", text("ai/playerbot/strategy/actions/LootAction.cpp"))
        self.assertIn("float const dist = ai::AoeHazardDistance(circle,", text("forever/src/host/run/TbRunFacts.cpp"))

    def test_the_tank_step_is_anchored_before_every_branch(self):
        moves = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        step = moves[moves.index("bool AvoidAoeAction::StrafeToSafety("):]
        anchored = step.index("TortoiseBots::run::TankFightAnchorOfMember(bot, anchorX, anchorY, anchorZ)")
        self.assertLess(anchored, step.index('NotePackStep("ordinary"'))
        self.assertLess(anchored, step.index('char const* ringBranch = "ring";'))
        self.assertIn("bool TankFightAnchorOfMember(Player* member", text("forever/src/host/run/TbRun.cpp"))

    def test_the_anchored_step_widens_keeps_its_reads_small_and_takes_the_next_spot(self):
        moves = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        self.assertIn("float const limit = attempt == 0 ? own : kAoeRangedAnchorYd;", moves)
        self.assertIn("if (!reads.Take())", moves)
        # the way the bot came is judged by its floor and walk (AoeTrailWalks), its path kept
        self.assertIn("AoeLineExit{ point.x, point.y, point.z, 0.0f, true, true }", moves)
        self.assertIn("return trailWalks.Of(k, spots[i], [&]", moves)
        self.assertIn("anchorFailed ? &trailWalks : nullptr,", moves)
        back = moves[moves.index("anchorFailed ? &trailWalks : nullptr,"):]
        self.assertLess(back.index("!LandingInsideHazard(damagingHazards, point.x, point.y, point.z)"), back.index("readTrail("))
        self.assertIn("way = trailWays[i - trailFirst]; // read by walk", moves)
        self.assertIn("free, crosses, walk)) >= 0)", moves)
        self.assertIn("reads.NextTry();", moves)
        self.assertIn("spots[static_cast<std::size_t>(pick)].free = false; // the launch refused it", moves)
        self.assertIn("bool found = !anchorFailed && searchRing();", moves)
        run = text("forever/src/host/run/TbRun.cpp")
        self.assertIn("x = at ? at->x : rec->pullAtX;", run)
        self.assertIn("rec.pullAtKnown = true;", run)


if __name__ == "__main__":
    unittest.main()
