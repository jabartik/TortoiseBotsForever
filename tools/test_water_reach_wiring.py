"""Water reach and follow must report actual movement."""
import math
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
REACH = (ACTIONS / "ReachTargetActions.h").read_text()
MOVE = (ACTIONS / "MovementActions.cpp").read_text()
FOLLOW = (ACTIONS / "FollowActions.cpp").read_text()
FORMATIONS = (ACTIONS.parent / "values/Formations.cpp").read_text()


def body(source, signature):
    start = source.index("{", source.index(signature))
    depth = 0
    for i in range(start, len(source)):
        depth += (source[i] == "{") - (source[i] == "}")
        if depth == 0:
            return source[start:i + 1]
    raise AssertionError(signature)


class WaterReachWiring(unittest.TestCase):
    def test_stationary_sight_retry_fails_in_water(self):
        los = body(REACH, "bool MoveIntoRangeToLos(")
        self.assertRegex(los, r"if \(step == RangedLosStep::HoldCooldown && !check.retrying\)\s+{\s+"
                              r"if \(InWaterForApproach\(bot\) \|\| InWaterForApproach\(target\)\)\s+return false;")

    def test_handoff_requires_the_launch(self):
        swim = body(MOVE, "MovementAction::SwimHandoffResult MovementAction::SwimHandoff(")
        launches = swim.split("init.Launch();")[1:]
        self.assertGreaterEqual(len(launches), 3)
        for tail in launches:
            with self.subTest(tail=tail[:140]):
                self.assertRegex(tail, r"^\s*if \(launchMs <= 0\)\s*return launchFailed\(\);")
        self.assertIn("return SwimHandoffResult::Refused;", body(swim, "auto const launchFailed"))
        self.assertIn("bot->movespline->GetId() == splineBefore || bot->movespline->Finalized()", swim)

    def test_water_result_checks_for_a_live_spline_and_its_target(self):
        result = body(MOVE, "bool MovementAction::WaterMovementResult(")
        self.assertRegex(result, r"if \(!moved \|\| !bot->movespline->Initialized\(\) \|\| bot->movespline->Finalized\(\)\)"
                                 r"\s+return false;")
        self.assertIn("return WaterMovementLive(target, following);", result)
        live = body(MOVE, "bool MovementAction::WaterMovementLive(")
        self.assertIn("splineId == waterMovementSplineId && target->GetGUID() == waterMovementTarget", live)
        self.assertIn("sServerFacade.GetChaseTarget(bot) == target", live)

    def test_all_reach_actions_use_the_water_result(self):
        base = REACH.split("class ReachMeleeAction", 1)[0]
        self.assertIn("bool Execute(Event& event) final", base)
        self.assertIn("WaterMovementResult(", body(base, "bool Execute(Event& event) final"))
        contexts = (
            ACTIONS / "ActionContext.h",
            ROOT / "forever/src/slice/SliceAiObjectContext.cpp",
            ROOT / "ai/playerbot/strategy/rogue/RogueAiObjectContext.cpp",
        )
        registered = set()
        for context in contexts:
            registered.update(re.findall(r'creators\["reach [^"]+"\].*?new (\w+)\(ai\)', context.read_text()))
        self.assertGreaterEqual(len(registered), 8)
        registered.add("RangedSightWalkAction")
        rogue = (ROOT / "ai/playerbot/strategy/rogue/RogueActions.h").read_text()
        for action in sorted(registered - {"ReachLeaderFightAction"}):
            with self.subTest(action=action):
                self.assertRegex(REACH + rogue, rf"class {action}\s*:\s*public ReachTargetAction")
        self.assertIn("WaterMovementResult(", body(FOLLOW, "bool ReachLeaderFightAction::Execute("))

    def test_follow_checks_the_spline_instead_of_the_generator(self):
        self.assertIn("WaterMovementResult(", body(FOLLOW, "bool FollowAction::Execute("))
        follow = body(MOVE, "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        self.assertIn("TrySwimApproach(", follow)

    def test_dry_follower_tries_a_shore_leg_only_after_follow_fails_to_move(self):
        execute = body(FOLLOW, "bool FollowAction::Execute(")
        dry = body(execute, "if (!wet && !swimWater)")
        self.assertRegex(dry, r"if \(!trail\)\s+return ExecuteDryFollow\(followTarget\);")
        dry_follow = body(FOLLOW, "bool FollowAction::ExecuteDryFollow(")
        self.assertIn("return ExecuteFollow(target);", dry_follow)
        self.assertLess(dry.index("trail->swimSpline == splineBefore"), dry.index("bool const moved = ExecuteFollow("))
        self.assertRegex(dry, r"if \(moved \|\| !bot->movespline->Finalized\(\)\)\s*\{\s*trail->ResetProgress\(\);")
        self.assertLess(dry.index("trail->ResetProgress()"), dry.index("FollowPlayerSwim("))
        useful = body(FOLLOW, "bool FollowAction::isUseful(")
        self.assertIn("InWaterForApproach(bot) && !WaterMovementLive(followTarget, true)", useful)
        follow = body(MOVE, "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        self.assertIn("return InWaterForApproach(bot) && WaterMovementLive(target, true);", follow)

    def test_blocked_swim_leg_leaves_ordinary_follow_and_reach_available(self):
        swim = body(MOVE, "std::optional<bool> MovementAction::TrySwimApproach(")
        self.assertIn("!InWaterForApproach(bot) || !InWaterForApproach(target)", swim)
        leg = body(MOVE, "std::optional<bool> MovementAction::TrySwimLeg(")
        self.assertRegex(leg, r"if \(!SwimLegClear\([^;]+\)\)\s+return std::nullopt;")
        follow = body(MOVE, "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        reach = body(REACH, "bool MoveIntoRange(Unit* target, float distance)")
        for action, fallback in ((follow, "return GuardedFollow(target, distance, angle);"),
                                 (reach, "if (MoveIntoRangeAlongPath(target, distance, check))")):
            with self.subTest(fallback=fallback):
                dispatch = re.search(r"if \(auto const swim = TrySwimApproach\([^;]+\)\)\s+return \*swim;", action)
                self.assertIsNotNone(dispatch)
                self.assertIn(fallback, action[dispatch.end():])

    def test_stalled_swimmer_tries_a_checked_leg_and_changes_the_failed_goal(self):
        rescue = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        self.assertIn("inWater && bot->GetMap() == followTarget->FindMap() && InWaterForApproach(followTarget)", rescue)
        self.assertIn("SwimRescueLegLimit(", rescue)
        self.assertIn("watch.failedWalks", rescue)
        self.assertLess(rescue.index("TrySwimLeg("), rescue.index("MoveTo2(destination,"))
        self.assertIn("watch.Walked(nowMs, moved);", rescue)
        clear = body(MOVE, "bool MovementAction::SwimLegClear(")
        self.assertIn("bot->GetPhaseShift()", clear)
        self.assertIn("SwimApproachWaterAt(terrain, x, y, z, bodyHeight, allowAboveSurface, playerSwim)", clear)
        self.assertIn("z <= liquid.level", body(MOVE, "bool SwimApproachWaterAt("))
        leg = body(MOVE, "std::optional<bool> MovementAction::TrySwimLeg(")
        self.assertIn("&leg, false, false, nullptr, true, true", leg)

    def test_blocked_rescue_swim_leaves_the_full_walk_available(self):
        rescue = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        swim = body(rescue, 'if (auto const swim = TrySwimLeg(end, "move_follow", false, playerFollow))')
        self.assertIn("moved = *swim;", swim)
        self.assertIn("watch.Walked(nowMs, moved);", swim)
        self.assertIn("return true;", swim)
        self.assertRegex(rescue, r'MoveTo2\(destination, false, false, false, false, nullptr, "move_follow",')
        self.assertNotIn("destination = WorldPosition(start.", rescue)

    def test_wading_keeps_the_rescue_steps_available(self):
        rescue = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        self.assertIn("BotSwimPolicy::IsDeep(", rescue)
        steps = body(rescue, "if (!deepWater)")
        self.assertIn("StepUpToLeaderInDungeon(followTarget, moved, watch)", steps)
        self.assertIn("StepDownOffLedge(followTarget)", steps)

    def test_pool_edge_entry_follows_a_refused_walk_on_the_rescue_clock(self):
        rescue = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        walk = rescue.index("moved = MoveTo2(destination,")
        self.assertIn("TryPlayerSwimEntry(followTarget)", rescue[walk:])
        entry = rescue.index("TryPlayerSwimEntry(followTarget)", walk)
        self.assertLess(rescue.index("if (!ground && !watch.WalkDue(nowMs))"), walk)
        self.assertLess(entry, rescue.index("watch.Walked(nowMs, moved)", entry))
        self.assertRegex(rescue[walk:entry], r"if \(!moved && !inWater\)\s+"
                                            r"moved = RetryRunFollowAfterMagma\([^;]+\);\s+"
                                            r"if \(!moved && !deepWater\)\s+moved = $")

        swim = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        launch = swim.index('MoveTo2(end, false, false, true, false, nullptr, "move_follow", &leg,')
        for guard in ("PlayerDungeonSwimFollow(target)", "movement.gapBlocked != target->GetGUID()",
                      "GroundFollowOnFoot(bot, wading)", "BotLiquidRead(target->ToPlayer()", "InWaterForApproach(target)",
                      "RunSwimWaterOfData(water)", "PlayerSwimEntryAllowed(", "SwimLegClear(end, goal, true, true)",
                      "SwimLegClear(start, end, false, true, true)",
                      "PlayerDungeonShutDoorOnWay(", "PathCrossesExit("):
            with self.subTest(guard=guard):
                self.assertIn(guard, swim[:launch])
        self.assertIn("WaterMovementResult(MoveTo2(", swim)
        self.assertIn("movement.directFollowerSplineId =", swim[launch:])
        leg = body(MOVE, "std::optional<bool> MovementAction::TrySwimLeg(")
        self.assertIn("SwimLegClear(start, end, allowAboveSurface, playerSwim, fromShore)", leg)
        self.assertIn("RunLeadLineBlocked(", body(MOVE, "bool MovementAction::SwimLegClear("))
        move = body(MOVE, "bool MovementAction::MoveTo2(const WorldPosition&")
        self.assertIn("CloudWalkVerdict(clouds, landing.", move)

    def test_pool_shallows_probe_in_order_and_only_wade_downhill(self):
        wader = (-468.5, 258.9, -55.9)
        swimmer = (-505.2, 243.0, -63.0)
        self.assertGreater(math.dist(wader[:2], swimmer[:2]), 39.0)
        self.assertLess(abs(wader[2] - (-55.5)), 0.5)
        entry = body(MOVE, "bool MovementAction::TryPlayerSwimEntry(")
        self.assertIn("BotLiquidRead(bot, level, floor, hazard)", entry)
        self.assertIn("wading ? hazard || BotSwimPolicy::IsDeep(level, floor, height)", entry)
        self.assertIn("std::fabs(start.z - floor) > 0.5f", entry)
        self.assertIn("for (float step = wading ? 1.0f : 6.0f; step <= 6.0f", entry)
        self.assertIn("dive ? start.z : floor", entry)
        self.assertIn("floor = end.z", entry)
        self.assertIn("start.getPathLength(leg) + leg.back().distance(end) > 6.0f", entry)
        self.assertIn("WalkCloudLandingRefused(", entry)
        self.assertIn("TrackedShoreLineClear(", entry)

    def test_surface_detour_prefers_checked_swim_using_the_existing_route(self):
        policy = (ACTIONS.parents[1] / "SwimPathPolicy.h").read_text()
        ratio = re.search(r"kPlayerFollowSwimPathRatio\s*=\s*([\d.]+)f", policy)
        self.assertIsNotNone(ratio)
        start = (-742.1, -98.1, -35.5)
        player = (-778.0, -106.0, -31.4)
        recorded = (start, (-749.6, -100.7, -37.5), (-733.9, -116.4, -34.7),
                    (-706.4, -91.6, -37.2), (-688.9, -53.2, -36.7), (-687.8, -43.9, -36.8))
        distance = math.dist(start, player)
        self.assertEqual(float(ratio[1]), 1.5)
        self.assertGreater(sum(map(math.dist, recorded, recorded[1:])), float(ratio[1]) * distance)

        shortcut = body(MOVE, "MovementAction::PlayerSwimShortcut(")
        self.assertIn("<= kPlayerFollowSwimPathRatio * distance", shortcut)
        self.assertIn("PlayerDungeonSwimFollow(", shortcut)
        self.assertIn("SurfacingForBreath(ai)", shortcut)
        self.assertIn("RunLeadLineBlocked(", body(MOVE, "MovementAction::SwimLegClear("))
        self.assertIn("SwimLegClear(start, goal, true, true", shortcut)
        self.assertIn("PlayerDungeonShutDoorOnWay(", shortcut)
        self.assertIn("UnderwaterEdgeInBand(", shortcut)
        self.assertNotIn("getPathStepFrom(", shortcut)
        scope = body(MOVE, "MovementAction::PlayerDungeonSwimFollow(")
        self.assertIn("OwnerFollowRoleAllowed(", scope)
        approach = body(MOVE, "MovementAction::TrySwimApproach(")
        self.assertLess(approach.index("getPathStepFrom("), approach.index("PlayerSwimShortcut("))
        follow = body(MOVE, "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        self.assertLess(follow.index("pathfinder.GetPath()"), follow.index("PlayerSwimShortcut("))
        move = body(MOVE, "MovementAction::MoveTo2(")
        self.assertLess(move.index("ResolveMovePath("), move.index("PlayerSwimShortcut("))
        rescue = body(FOLLOW, "FollowAction::RescueStalledDungeonFollow(")
        self.assertRegex(rescue, r'MoveTo2\(destination,[^;]+"move_follow",\s*nullptr, false, false, followTarget\)')

    def test_rescue_swim_reconsiders_a_growing_gap_in_three_seconds(self):
        policy = (ACTIONS.parents[1] / "DungeonFollowStallPolicy.h").read_text()
        self.assertRegex(policy, r"kDungeonRescueSwimCheckMs\s*=\s*3000;")
        check = body(policy, "bool Reconsider(")
        self.assertIn("now - checkedMs < kDungeonRescueSwimCheckMs", check)
        self.assertIn("distance > startDistance", check)
        rescue = body(FOLLOW, "FollowAction::RescueStalledDungeonFollow(")
        self.assertLess(rescue.index("rescueSwim.Reconsider("), rescue.index("if (swimming && WaterMovementLive("))
        self.assertLess(rescue.index("ai->StopMoving();"), rescue.index("watch.WalkDue("))
        self.assertIn("SetDuration(kDungeonRescueSwimCheckMs)", rescue)

    def test_targetless_combat_reach_prefers_the_checked_swim(self):
        reach = body(FOLLOW, "bool ReachLeaderFightAction::Execute(")
        self.assertIn('TrySwimApproach(anchor, stop, "reach leader", false, {}, true)', reach)
        self.assertLess(reach.index("SurfacingForBreath(ai)"), reach.index("TrySwimApproach("))
        self.assertLess(reach.index("TrySwimApproach("), reach.index("MoveTo2("))
        approach = body(MOVE, "std::optional<bool> MovementAction::TrySwimApproach(")
        self.assertIn("if (!preferDirect)", approach)
        self.assertIn("goal.getPathStepFrom(", body(approach, "if (!preferDirect)"))
        self.assertIn("return TrySwimLeg(end, site, true);", approach)

    def test_surface_slot_uses_the_water_column_and_a_checked_swim(self):
        settle = body(FORMATIONS, "auto const settle =")
        self.assertIn("SwimFormationSlotZ(", settle)
        self.assertLess(settle.index("SwimFormationSlotZ("), settle.index("FollowSpotGroundRejected("))
        finalize = body(FORMATIONS, "bool ai::FinalizeFollowSpot(")
        self.assertIn("GetLiquidStatus(", finalize)
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        self.assertLess(station.index("SurfacingForBreath(ai)"), station.index("TrySwimLeg("))
        self.assertLess(station.index("TrySwimLeg("), station.index("MoveTo("))

    def test_swim_requires_two_wet_endpoints_and_a_clear_line(self):
        swim = body(MOVE, "std::optional<bool> MovementAction::TrySwimApproach(")
        self.assertIn("!InWaterForApproach(bot) || !InWaterForApproach(target)", swim)
        self.assertIn("!waterAt(start.getX(), start.getY(), start.getZ())", swim)
        self.assertIn("!waterAt(goal.getX(), goal.getY(), goal.getZ())", swim)
        self.assertLess(swim.index("goal.getPathStepFrom("), swim.index("SwimApproachFraction("))
        self.assertIn("start.getZ() + (goal.getZ() - start.getZ()) * fraction", swim)
        self.assertIn("!seesTarget(end)", swim)
        self.assertIn("return TrySwimLeg(end, site, true);", swim)
        leg = body(MOVE, "std::optional<bool> MovementAction::TrySwimLeg(")
        self.assertLess(leg.index("!SwimLegClear("), leg.index("MoveTo2(end,"))
        clear = body(MOVE, "bool MovementAction::SwimLegClear(")
        sees = body(clear, "auto const sees =")
        self.assertRegex(sees, r"return MapLineOfSight\([^;]+\) &&\s+map->isInLineOfSight\(")
        self.assertIn("!sees(0.5f) || (playerSwim && !sees(bodyHeight))", clear)
        self.assertIn("SwimLineInWater(", clear)
        self.assertIn("ShoreSwimLine(", clear)
        self.assertIn("ShoreSample::Refuse", clear)
        self.assertIn("!RunLeadLineBlocked(", clear)

    def test_fixed_swim_leg_keeps_height_and_obeys_doors_and_ledge_lines(self):
        move = body(MOVE, "bool MovementAction::MoveTo2(const WorldPosition&")
        self.assertIn("if (!swimLeg && movePath.GetFront()", move)
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertIn("if (!drop && !swimLeg && !recordedRunFollow)\n            bot->UpdateAllowedPositionZ(", dispatch)
        for gate in ("LedgeHoldRouteRefused(ai, bot, pointPath)", "RunWalkDoorVetoed(ai, bot, pointPath,"):
            self.assertLess(dispatch.index(gate), dispatch.index("init.Launch()"))

    def test_breath_holds_the_approach_until_the_flag_clears(self):
        for source, signature in ((REACH, "bool Execute(Event& event) final"),
                                  (FOLLOW, "bool FollowAction::Execute(")):
            self.assertRegex(body(source, signature), r"if \((?:water && )?SurfacingForBreath\(ai\)\)\s+return false;")
        swim = body(MOVE, "std::optional<bool> MovementAction::TrySwimApproach(")
        self.assertLess(swim.index("SurfacingForBreath(ai)"), swim.index("WaterMovementLive("))

    def test_breath_holds_following_the_healer_to_a_dead_member(self):
        execute = body(FOLLOW, "bool FollowAction::Execute(")
        self.assertRegex(execute, r"^\{\s*if \(SurfacingForBreath\(ai\)\)\s+return false;\s*"
                                  r"if \(Player\* const healer = ai->PartyRaiseCompanyHealer\(\)\)")

    def test_heal_reach_yields_to_a_cast_in_range_and_sight(self):
        useful = body(REACH, "virtual bool isUseful() override")
        self.assertIn("waterSupport ? SightCastSees(bot, target)", useful)
        self.assertIn("walks = !inLos || !IsWithinReach(target);", useful)
        cast = body((ACTIONS / "GenericSpellActions.cpp").read_text(), "bool CastSpellAction::isPossible()")
        self.assertIn("canReach = ai::SpellInCastReach(", cast)

    def test_in_range_heal_retries_after_stopping_a_swim(self):
        cast = body((ACTIONS / "GenericSpellActions.cpp").read_text(), "bool CastSpellAction::isPossible()")
        stop = body(cast, "if (!castable && result == SPELL_FAILED_MOVING")
        self.assertIn("ai->StopMoving();", stop)
        self.assertIn("castable = checkCast();", stop)
        guard = cast[cast.index("if (!castable && result == SPELL_FAILED_MOVING"):cast.index(stop)]
        for check in ('GetReachActionName() == "reach party member to heal"', "InWaterForApproach(bot)",
                      "SightCastSees(bot, spellTarget)", "!SurfacingForBreath(ai)", "!ai::ExitLatchBlocks(ai, bot)"):
            self.assertIn(check, guard)


if __name__ == "__main__":
    unittest.main()
