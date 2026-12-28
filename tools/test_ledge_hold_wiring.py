#!/usr/bin/env python3
"""Wiring checks for the ledge hold v2 (TortoiseBots.Run.LedgeHold, on by default since 1.0; #1265).

Pure rules: tools/test_dungeon_run_policy.cpp; reload equality: tools/test_dungeon_plan_reload_policy.cpp. This file
pins the key read, the plan column, the chase-only call sites and the absence of the v1 movement/target hooks.

    python3 -m unittest tools/test_ledge_hold_wiring.py
"""
import re
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.LedgeHold"


def text(rel):
    return (ROOT / rel).read_text()


def body(src, pat):
    m = re.search(pat, src, re.S)
    assert m, f"not found: {pat}"
    i = m.end() - 1 if src[m.end() - 1] == "{" else src.index("{", m.end())
    depth = 0
    for j in range(i, len(src)):
        depth += (src[j] == "{") - (src[j] == "}")
        if depth == 0:
            return src[i:j + 1]
    raise AssertionError(f"unbalanced braces: {pat}")


def case_table(tests):
    """The rows of kCases, which main() walks and runs."""
    main = tests[tests.index("int main("):]
    assert "for (auto const& test : kCases)" in main and "test.run();" in main, "main does not run kCases"
    start = tests.index("static constexpr TestCase kCases[] =\n{")
    return tests[start:tests.index("\n};", start)] + "\n"


class KeyAndConf(unittest.TestCase):
    def test_key_read_only_at_load_default_true(self):
        tuning = text("forever/src/host/run/TbRunTuning.cpp")
        self.assertIn(f'ledgeHold = sConfigMgr->GetBoolDefault("{KEY}", true, true);', tuning)
        self.assertIn("bool LedgeHoldOn()", tuning)
        self.assertIn("bool LedgeHoldOn();", text("forever/src/host/run/TbRunTuning.h"))
        for base in ("ai", "forever/src", "runtime"):
            for path in (ROOT / base).rglob("*"):
                if path.suffix in (".h", ".cpp") and path.relative_to(ROOT).as_posix() != "forever/src/host/run/TbRunTuning.cpp":
                    self.assertNotIn(f'GetBoolDefault("{KEY}"', path.read_text(errors="replace"), str(path))
        glue = body(text("forever/src/host/run/TbRun.cpp"), r"bool LedgeHoldOfMember\(Player\* member, ai::LedgeHold& out\)")
        self.assertLess(glue.index("!tuning::LedgeHoldOn()"), glue.index("Table()"))
        self.assertNotIn("sConfigMgr", glue)
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 1$")
        self.assertIn(f"#    {KEY}", conf)
        docs = text("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `1` |", docs)
        play = text("docs/play/dungeon-run-leader.md")
        for needle in ("### Ledge hold", "`ledge`", "Player orders take priority"):
            self.assertIn(needle, play)


class PlanColumn(unittest.TestCase):
    def test_migration_loader_policy_and_reload_equality(self):
        sql = text("forever/sql/world/2026_12_18_00_tortoisebots_step_ledge.sql")
        for needle in ("ADD COLUMN `ledge` varchar(64) DEFAULT NULL", "information_schema.COLUMNS"):
            self.assertIn(needle, sql)
        mgr = text("ai/playerbot/DungeonPlanMgr.cpp")
        for needle in ('WorldSchemaHasCompat("ai_dungeon_step", {"ledge"})', 'stepQuery += ", `ledge`";',
                       'if (haveLedge)\n                step.ledge = fields[28].GetString();',
                       'stepColumns += ", `ledge`";', '{"ai_dungeon_step", stepColumns}'):
            self.assertIn(needle, mgr)
        policy = text("ai/playerbot/DungeonPlanPolicy.h")
        for needle in ("ParsePlanLedgeText", "if (!step.ledge.empty())", "kPlanLedgeMinLengthYd"):
            self.assertIn(needle, policy)
        reload = body(text("ai/playerbot/DungeonPlanReloadPolicy.h"),
                      r"inline bool SamePlanStep\(const PlanStep& a, const PlanStep& b\)")
        self.assertIn("a.ledge == b.ledge", reload)


class LedgeFightMovement(unittest.TestCase):
    def test_ranged_walk_waits_for_range_or_sight_and_rechecks_the_held_target(self):
        src = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        wanted = body(src, r"bool ai::LedgeSightWalkWanted\(")
        for gate in ("LedgeHoldReachBlocked(", "PlayerbotAI::IsTank(", "PlayerbotAI::IsHeal(",
                     "RangedSightInRange(", "SightCastSees("):
            self.assertIn(gate, wanted)
        supervise = body(src, r"void ai::RangedSightSupervise\(")
        self.assertLess(supervise.index("LedgeSightWalkWanted("),
                        supervise.index("if (!TortoiseBots::run::tuning::RangedWalkForSightOn())"))
        action = body(text("ai/playerbot/strategy/actions/ReachTargetActions.h"), r"class RangedSightWalkAction")
        self.assertIn("LedgeSightWalkWanted(", action)
        self.assertIn("RangedSightDue(lm.ledgeSightClock, bound, true, nowMs, kLedgeSightWaitMs)", action)
        self.assertLess(action.index("WalkIntoSight(target, true, &ledge)"),
                        action.index("lm.ledgeSightClock = {bound, nowMs};"))

    def test_ranged_walk_filters_candidates_and_the_launched_route(self):
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.h")
        walk = body(reach, r"bool WalkIntoSight\(")
        self.assertEqual(walk.count("SelectHealSightPoint("), 1)
        self.assertEqual(walk.count("getPathStepFrom("), 1)
        self.assertIn('MoveTo2(spot, false, false, false, false, nullptr, "move_reach", &route, false, false, nullptr, true)', walk)
        for gate in ("LedgeHoldSightGoal(", "LedgeHoldSightFloor(", "LedgeHoldBeyond(", "LINEOFSIGHT_CHECK_GOBJECT",
                     "HealSightWalkWakes(", "LedgeHoldRouteRefused("):
            self.assertIn(gate, walk)
        guard = walk[walk.index("launchGuard = "):]
        self.assertIn("stepOk(", guard)
        self.assertIn("sees(", guard)
        self.assertIn("RouteCrossesShutDoor(", guard)
        self.assertIn("onOwnFloor(to)", walk[walk.index("auto const stepOk"):])

    def test_the_near_side_melee_exception_uses_a_point_move(self):
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.h")
        melee = body(reach, r"class ReachMeleeAction")
        for gate in ("LedgeHoldMeleeLine(", "LedgeHoldMeleeEndAllowed(", "LedgeHoldWalkRefused(", "launchGuard = "):
            self.assertIn(gate, melee)
        self.assertLess(melee.index("LedgeHoldMeleeEndAllowed("), melee.index("MoveTo(spot"))


class ChaseOnlyWiring(unittest.TestCase):
    def test_policy_glue_and_host_read(self):
        policy = text("ai/playerbot/policy/combat/LedgeHoldPolicy.h")
        for symbol in ("kLedgeHoldTargetMarginYd", "struct LedgeHold", "LedgeHoldFromText",
                       "LedgeHoldSignedYd", "LedgeHoldBeyond", "LedgeHoldArmed", "LedgeHoldChaseBlocked"):
            self.assertIn(symbol, policy)
        for removed in ("keyOn", "LedgeHoldPointAllowed", "LedgeHoldRouteAllowed", "LedgeHoldDestinationHeld",
                        "LedgeHoldTargetHeld", "LedgeHoldRunLive"):
            self.assertNotIn(removed, policy)
        glue = body(text("forever/src/host/run/TbRun.cpp"),
                    r"bool LedgeHoldOfMember\(Player\* member, ai::LedgeHold& out\)")
        for needle in ("DungeonRun::Current(rec->run)", "rec->run.standLeashOn", "rec->run.standLeashStep",
                       "step->ledge.empty()", "IsPlayerLed(*rec)", "BotMgr::Instance().IsBot", "lead->IsInCombat()",
                       "member->IsInCombat()", "ai::LedgeHoldArmed(", "ai::LedgeHoldFromText(step->ledge",
                       "ai::InRunInstance(member->GetMapId(), member->GetInstanceId(), rec->run.plan->map, rec->instanceId)"):
            self.assertIn(needle, glue)
        for removed in ("LedgeHoldRunLive", "InCombatWithPet"):
            self.assertNotIn(removed, glue)

    def test_reach_use_useful_gap_and_tick_sites(self):
        header = text("ai/playerbot/strategy/actions/ReachTargetActions.h")
        impl = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        self.assertIn('#include "playerbot/LedgeHoldGlue.h"', header)
        move = body(header, r"virtual bool MoveIntoRange\(Unit\* target, float distance\)")
        self.assertLess(move.index("LedgeHoldReachHeld(ai, bot, target)"),
                        move.index("FightTetherReachHeld(ai, bot, target, range)"))
        execute = body(header, r"class ReachTargetAction : public MovementAction[\s\S]*?"
                       r"virtual bool ExecuteReach\(Event& event\)")
        self.assertIn("!isFriend && LedgeHoldReachHeld(ai, bot, target)", execute)
        self.assertLess(execute.index("LedgeHoldReachHeld(ai, bot, target)"), execute.index("StepDownOffLedge(target, "))
        self.assertLess(execute.index("LedgeHoldReachHeld(ai, bot, target)"), execute.index("MoveNear(target, chaseDist)"))
        self.assertLess(execute.index("LedgeHoldReachHeld(ai, bot, target)"), execute.index("MoveIntoRange(target, chaseDist)"))
        for cls in ("ReachMeleeAction", "ReachSpellAction"):
            exe = body(header, rf"class {cls} : public ReachTargetAction[\s\S]*?bool ExecuteReach\(Event& event\) override")
            self.assertLess(exe.index("LedgeHoldReachHeld(ai, bot, GetTarget())"),
                            exe.index("FightTetherReachHeld(ai, bot, GetTarget()"))
            self.assertLess(exe.index("LedgeHoldReachHeld(ai, bot, GetTarget())"),
                            exe.index("StandPullLeashVerdict(ai, bot, GetTarget()"))
        melee = body(header, r"class ReachMeleeAction : public ReachTargetAction[\s\S]*?bool isUseful\(\) override")
        self.assertIn("LedgeHoldReachBlocked(ai, bot, target)", melee)
        spell = body(header, r"class ReachSpellAction : public ReachTargetAction[\s\S]*?bool isUseful\(\) override")
        self.assertIn("LedgeHoldReachBlocked(ai, bot, target)", spell)
        self.assertIn("Unit* const target = GetTarget();", spell)
        cast = body(header, r"class CastReachTargetSpellAction[\s\S]*?virtual bool isUseful\(\) override")
        self.assertLess(cast.index('LedgeHoldBeyondFor(ai, bot, GetTarget(), "reach-spell")'), cast.index('HasStrategy("stay"'))
        for sig in ("bool ai::LedgeHoldBeyondFor(", "bool ai::LedgeHoldReachBlocked(", "bool ai::LedgeHoldReachHeld(",
                    "void ai::LedgeHoldSupervise("):
            self.assertIn(sig, impl)
        blocked = body(impl, r"bool ai::LedgeHoldReachBlocked\(")
        self.assertIn("LedgeHoldBeyondFor(ai, bot, target, nullptr, line)", blocked)
        self.assertIn("LedgeHoldChaseBlocked(true, RunnerLiquidWalkOutDue(bot, target))", blocked)
        emergency = body(impl, r"bool RunnerLiquidWalkOutDue\(")
        self.assertIn("AttackersValue::IsRunningMob(target)", emergency)
        self.assertIn("RunnerChaseNow(bot, target) == ai::RunnerChase::WalkOut", emergency)
        reach = body(impl, r"bool ai::LedgeHoldReachHeld\(")
        self.assertIn("if (!LedgeHoldReachBlocked(ai, bot, target, source))", reach)
        for needle in ("CHASE_MOTION_TYPE", "mm.Clear();", "mm.Clear(MOTION_SLOT_DEFAULT);", "mm.MoveIdle();", "return true;"):
            self.assertIn(needle, reach)
        self.assertIn("bot->StopMoving();", reach)
        self.assertLess(reach.index("mm.MoveIdle();"), reach.index("bot->StopMoving();"))
        beyond = body(impl, r"bool ai::LedgeHoldBeyondFor\(")
        self.assertIn("StandPullPlayerOrdered(ai, target)", beyond)
        supervise = body(impl, r"void ai::LedgeHoldSupervise\(")
        for needle in ("IsAlive()", "IsInWorld()", "CHASE_MOTION_TYPE", "sServerFacade.GetChaseTarget(bot)",
                       'LedgeHoldReachHeld(ai, bot, chaseTarget, "chase")'):
            self.assertIn(needle, supervise)
        warrior = text("ai/playerbot/strategy/warrior/WarriorGapCloser.cpp")
        self.assertIn('#include "playerbot/LedgeHoldGlue.h"', warrior)
        gap = body(warrior, r"WarriorGapCloser ai::DecideWarriorGapCloser\(")
        self.assertLess(gap.index('SeekMeetPrePlaceHoldsChase(ai, bot, unit, "gapclose")'),
                        gap.index('LedgeHoldBeyondFor(ai, bot, unit, "gapclose")'))
        self.assertNotIn("GetFirstCollisionPosition", gap)
        actions = text("ai/playerbot/strategy/warrior/WarriorActions.h")
        healer = body(actions, r"class CastInterceptOnEnemyHealerAction : public CastSpellOnEnemyHealerAction[\s\S]*?bool isUseful\(\) override")
        self.assertIn('LedgeHoldBeyondFor(ai, bot, GetTarget(), "intercept")', healer)
        snare = body(actions, r"class CastInterceptOnSnareTargetAction : public CastSnareSpellAction[\s\S]*?bool isUseful\(\) override")
        self.assertIn('LedgeHoldBeyondFor(ai, bot, GetTarget(), "intercept")', snare)
        orders = text("forever/src/host/TbOrders.cpp")
        self.assertIn('#include "playerbot/LedgeHoldGlue.h"', orders)
        tick = body(orders, r"void BeforeEngineTick\(")
        self.assertLess(tick.index("SuperviseFightTether(bot, ai, leashWalked)"),
                        tick.index("ai::LedgeHoldSupervise(ai, bot)"))
        through = body(orders, r"bool AttackThroughMark\(")
        self.assertIn('runIssued ? "tb run order" : "tb order"', through)
        run_attack = body(orders, r"bool RunAttackTarget\(")
        self.assertIn('AttackThroughMark(bot, ai, owner ? owner : bot, unit, "attack rti target", fromRun)', run_attack)
        self.assertIn('Event(o.fromRun ? "tb run focus" : "focus skull"', orders)
        attempt = body(orders, r"bool EngagePartyAttackerForLead\(")
        self.assertIn("MarkRunAttackTarget(ai, true, pick.unit->GetGUID());", attempt)

    def test_manual_pull_provenance_exempts_the_hold(self):
        pulls = text("ai/playerbot/strategy/actions/PullActions.cpp")
        request = body(pulls, r"bool PullRequestAction::Execute\(Event& event\)")
        for source in ('"tb order"', '"pull"', '"pullback"', '"pull rti"', '"pull back"'):
            self.assertIn(source, request)
        self.assertNotIn("tb run order", request)
        self.assertIn("strategy->NotePullPlayerOrdered(playerOrdered);", request)
        self.assertLess(request.index("NotePullPlayerOrdered"), request.index("strategy->RequestPull(target)"))
        strategy_h = text("ai/playerbot/strategy/generic/PullStrategy.h")
        self.assertIn("bool IsPullPlayerOrdered() const", strategy_h)
        self.assertIn("void NotePullPlayerOrdered(bool ordered)", strategy_h)
        strategy = text("ai/playerbot/strategy/generic/PullStrategy.cpp")
        ended = body(strategy, r"void PullStrategy::OnPullEnded\(\)")
        self.assertIn("pullPlayerOrdered = false;", ended)
        orders = text("forever/src/host/TbOrders.cpp")
        for verb in ("pull", "pullback"):
            branch = body(orders, rf'if \(o\.verb == "{verb}"\)')
            self.assertIn('Event(o.fromRun ? "tb run order" : "tb order"', branch)
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        order = body(reach, r"bool ai::StandPullPlayerOrdered\(PlayerbotAI\* ai, ObjectGuid const& target\)")
        self.assertIn("pull->IsPullPlayerOrdered()", order)
        self.assertIn("ai::StandPullPlayerPullOrder(", order)

    def test_initial_reach_keeps_the_order_distinction(self):
        attack = text("ai/playerbot/strategy/actions/AttackAction.cpp")
        fn = body(attack, r"bool AttackAction::Attack\(Player\* requester, Unit\* target, float maxDistance, bool acceptCurrentVictim, bool runIssued\)")
        dispatch = fn[fn.index("if (result && maxDistance > 0.0f)"):]
        self.assertIn('context->GetValue<ObjectGuid>("automated attack target")->Set(runIssued ? target->GetGUID() : ObjectGuid());', dispatch)
        self.assertIn('context->GetValue<ObjectGuid>("explicit attack target")->Set(target->GetGUID());', dispatch)
        self.assertLess(dispatch.index('"automated attack target"'), dispatch.index('"attack my target"'))
        self.assertLess(dispatch.index('"explicit attack target"'), dispatch.index('"attack my target"'))
        self.assertIn('context->GetValue<ObjectGuid>("automated attack target")->Set(previousAutomated);', dispatch)
        self.assertIn('context->GetValue<ObjectGuid>("explicit attack target")->Set(previousExplicit);', dispatch)
        rti = body(attack, r"bool AttackRTITargetAction::Execute\(")
        self.assertIn('event.getSource() == "tb run order"', rti)
        self.assertIn('event.getSource() == "tb run focus"', rti)
        self.assertIn("Attack(requester, unit, sPlayerbotAIConfig.reactDistance, true, runIssued)", rti)
        self.assertIn("Attack(requester, rtiTarget, sPlayerbotAIConfig.reactDistance, true, runIssued)", rti)

    def test_v1_movement_hooks_are_not_back(self):
        for rel in ("ai/playerbot/strategy/values/DpsTargetValue.cpp",
                    "ai/playerbot/strategy/values/LastMovementValue.h"):
            body_text = text(rel)
            for symbol in ("LedgeHold", "ledgeExempt", "ledge-hold", "MOVE_FAIL_LEDGE_HOLD"):
                self.assertNotIn(symbol, body_text, f"{rel}: {symbol}")
        # Check ordinary dispatch and the replacement route used by the direct player-follow launch.
        moves = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        for symbol in ("ledgeExempt", "MOVE_FAIL_LEDGE_HOLD", "LedgeHoldPointAllowed", "LedgeHoldRouteAllowed", "LedgeHoldDestinationHeld"):
            self.assertNotIn(symbol, moves, f"MovementActions.cpp: {symbol}")
        dispatch = body(moves, r"bool MovementAction::DispatchMovement\(")
        detour = body(moves, r"static std::optional<Movement::PointsArray> FollowDetourReplacement\(")
        final_line = dispatch[dispatch.index("pointPath.swap(doorPrefix);"):dispatch.index("init.MovebyPath(pointPath);")]
        self.assertRegex(final_line, r"ledgeGate == ai::LedgeHoldGate::Route &&\s*"
                                     r"ai::LedgeHoldRouteRefused\(ai, bot, pointPath\)")
        land = body(moves, r"bool MovementAction::LaunchLandWalk\(")
        final_land = land[land.index("points = std::move(*replacement);"):land.index("init.MovebyPath(points);")]
        self.assertIn("if (LandWalkRouteRefused(botAi, bot, points, ledgeGate, checkCloud))", final_land)
        land_rules = body(moves, r"static bool LandWalkRouteRefused\(")
        self.assertIn("ai::LedgeHoldRouteRefused(botAi, bot, points)", land_rules)
        self.assertIn("ai::LedgeHoldStepOutRefused(botAi, bot, points, true)", land_rules)
        self.assertIn("ai::SideRoomRouteRefused(botAi, bot, points)", land_rules)
        common = body(moves, r"static bool FollowRouteClear\(")
        self.assertIn("!ai::LedgeHoldRouteRefused(ai, bot, line)", common)
        self.assertRegex(detour, r"if \(routeClear\(line\)\)\s*return line;")
        self.assertIn("return routeClear(line);", detour)

    def test_cpp_tests_and_generated_headers(self):
        tests = text("tools/test_dungeon_run_policy.cpp")
        for name in ("TestLedgeHoldBeyondFarSide", "TestLedgeHoldOffWithoutLine", "TestLedgeHoldArmedRules",
                     "TestParsePlanLedgeCommaAndSpace", "TestLedgeHoldChaseBlockedByLiquidEscape"):
            self.assertIn(f"static void {name}()", tests)
            self.assertIn(f"\n    RUN_CASE({name})\n", case_table(tests), f"{name} is not run by main")
        reload_tests = text("tools/test_dungeon_plan_reload_policy.cpp")
        self.assertIn("static void TestReloadSeesLedge()", reload_tests)
        self.assertIn("TestReloadSeesLedge();", reload_tests)
        for tool in ("tools/gen_decision_capture.py", "tools/gen_run_policy_api.py"):
            r = subprocess.run([sys.executable, "-I", tool, "--check"], cwd=ROOT, capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)


class HazardStepOut(unittest.TestCase):
    """The step out of a ground effect or a mine asks the line too (#1265); the way out of a damaging liquid does not."""

    MOVES = "ai/playerbot/strategy/actions/MovementActions.cpp"

    def test_the_dispatch_tests_the_step_strictly_before_both_launches(self):
        dispatch = body(text(self.MOVES), r"bool MovementAction::DispatchMovement\(TravelPath movePath, bool generatePath, bool masterWalking, bool exactRoute")
        lone = dispatch.index("ai::LedgeHoldStepOutWalkRefused(ai, bot, movePosition.getX()")
        self.assertLess(lone, dispatch.index("ai::RunDoorPoint(ai, bot, movePosition.GetMapId(),"))
        self.assertLess(lone, dispatch.index("WalkChecked(movePosition"))
        spline = dispatch.index("ai::LedgeHoldStepOutRefused(ai, bot, pointPath, true)")
        self.assertLess(spline, dispatch.index("mm.Add(new DispatchedPathPointGenerator("))
        for hook in (lone, spline):
            self.assertIn("ledgeGate == ai::LedgeHoldGate::StepOut", dispatch[:hook][-80:])

    def test_only_leave_magma_is_the_way_out_of_a_liquid(self):
        header = text("ai/playerbot/strategy/actions/MovementActions.h")
        self.assertIn("virtual bool LeavesDamagingLiquid() const { return false; }", header)
        magma = body(header, r"class LeaveMagmaAction : public MovementAction")
        self.assertIn("virtual bool LeavesDamagingLiquid() const override { return true; }", magma)
        self.assertEqual(header.count("LeavesDamagingLiquid() const override"), 1)

    def test_the_search_leaves_landings_over_the_line_out_before_the_pick(self):
        strafe = body(text(self.MOVES), r"bool AvoidAoeAction::StrafeToSafety\(")
        wide_at = strafe.index("float headings[kAoeFallbackHeadings]")
        normal, wide = strafe[:wide_at], strafe[wide_at:]
        self.assertLess(normal.index("routeOverLedge(route)"), normal.index("rememberMineExit(route, out, mineExitYd)"))
        self.assertLess(normal.index("stepOverLedge(out)"), normal.index("MoveTo(bot->GetMapId(), out.getX()"))
        self.assertLess(normal.index("!stepOverLedge(away)"), normal.index("MoveTo(bot->GetMapId(), away.getX()"))
        self.assertLess(wide.index("routeOverLedge(route)"), wide.index("rememberMineExit(route, cand, exitYd)"))
        for filtered in ("routeOverLedge(route)", "stepOverLedge(cand)"):
            self.assertLess(wide.index(filtered), wide.index("landings.push_back("))
        ring_search = re.search(r"AoeRingSearch\(damagingHazards, current, corpseCloud \? corpseSteps : steps,\s*"
                                r"ledgeLeftOut, collect, dispatch\)", wide)
        self.assertIsNotNone(ring_search)
        self.assertLess(wide.index("landings.push_back("), ring_search.start())
        self.assertIn("if (refusedOverLedge(out.x, out.y, out.z))", wide)
        self.assertIn("return dispatchLaunched ? ai::AoeDispatch::Refused : ai::AoeDispatch::NotLaunched;", wide)
        self.assertIn("AoeStepOutcome::LedgeHeld", wide)

    def test_the_glue_reads_the_row_and_its_exemptions(self):
        impl = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        read = body(impl, r"bool LedgeHoldStepOutRead\(")
        for needle in ("TortoiseBots::run::LedgeHoldRowOfMember(bot, hold)", "ai::LedgeHoldStepOutExempt(", "bot->IsAlive()",
                       "UNIT_STATE_FLEEING | UNIT_STATE_CONFUSED", "ai::LedgeHoldMemberInPit(", "ai::LedgeHoldMemberOnNoFloor(bot)"):
            self.assertIn(needle, read)
        verdict = body(impl, r"bool LedgeHoldStepOutVerdict\(")
        self.assertIn("ai::LedgeHoldStepOutCrosses(", verdict)
        self.assertNotIn("NoteLedgeHold", verdict)          # candidates the search leaves out are not events
        self.assertIn('NoteLedgeHold(bot, "hazard", 0, ', body(impl, r"void ai::LedgeHoldStepOutNote\("))
        moves = text(self.MOVES)
        self.assertIn("ai::LedgeHoldStepOutNote(bot, ledgeStayX", body(moves, r"void AvoidAoeAction::LogLedgeStay\(\)"))
        dispatch = body(moves, r"bool MovementAction::DispatchMovement\(TravelPath movePath, bool generatePath, bool masterWalking, bool exactRoute")
        for needle in ("ledgeStepRefused |= stepOverLine;", "ledgeStepRefused |= stepRouteOverLine;"):
            self.assertIn(needle, dispatch)
        for sig in (r"bool ai::LedgeHoldStepOutRefused\(", r"bool ai::LedgeHoldStepOutWalkRefused\("):
            self.assertIn("LedgeHoldStepOutRead(bot, hold)", body(impl, sig))

    def test_a_step_on_a_ledge_row_breaks_a_cast_only_once_it_launched(self):
        moves = text(self.MOVES)
        move = body(moves, r"bool MovementAction::MoveTo2\(")
        for needle in ("ai::LedgeHoldDefersCastCut(", "ai::LedgeHoldStepOutArmed(ai, bot)",
                       "if (!castCutWaits && bot->IsNonMeleeSpellCast(true, false, true))",
                       "if (castCutWaits && dispatchLaunched && bot == mover && bot->IsNonMeleeSpellCast(true, false, true))"):
            self.assertIn(needle, move)
        # the reaction's pick breaks no cast either
        pick = body(text("ai/playerbot/PlayerbotAI.cpp"), r"bool PlayerbotAI::UpdateAIReaction\(uint32 elapsed, bool minimal, bool isStunned\)")
        self.assertIn("!reaction->DefersCastBreak() && ReactionCastBreakDue(", pick)
        self.assertIn("virtual bool ReactionDefersCastBreak() const { return false; }", text("ai/playerbot/strategy/Action.h"))
        self.assertIn("return action ? action->ReactionDefersCastBreak() : false;", text("ai/playerbot/strategy/ReactionEngine.h"))
        self.assertIn("ai::LedgeHoldStepOutArmed(ai, bot)",
                      body(moves, r"bool AvoidAoeAction::ReactionDefersCastBreak\(\) const"))

    def test_a_walk_the_core_dropped_breaks_no_cast_and_is_no_step(self):
        # MoveSplineInit::Launch returns 0 for a path that collapsed to the corrected start: nothing walks.
        moves = text(self.MOVES)
        land = body(moves, r"bool MovementAction::LaunchLandWalk\(")
        self.assertIn("int32 const launchMs = init.Launch();", land)
        self.assertIn("*launchMsOut = launchMs;", land)
        self.assertIn("*launchMsOut = bot->movespline->Duration();", land)   # the walk under way that is kept
        checked = body(moves, r"bool MovementAction::WalkChecked\(")
        self.assertIn("dispatchLaunched = launchMs > 0;", checked)
        dispatch = body(moves, r"bool MovementAction::DispatchMovement\(TravelPath movePath, bool generatePath, bool masterWalking, bool exactRoute")
        self.assertIn("dispatchLaunched = true;", dispatch)
        self.assertLess(dispatch.index("int32 const launchMs = init.Launch();"), dispatch.index("dispatchLaunched = launchMs > 0;"))
        move = body(moves, r"bool MovementAction::MoveTo2\(")
        veto = move.index("if ((swimLeg || ledgeStep || launchGuard) && !dispatchLaunched)")
        self.assertLess(move.index("if (!DispatchMovement("), veto)
        self.assertLess(veto, move.index("if (castCutWaits && dispatchLaunched && bot == mover"))
        self.assertIn("return false;", move[veto:veto + 250])
        self.assertIn("ai::AoeDispatch::NotLaunched", body(moves, r"bool AvoidAoeAction::StrafeToSafety\("))

    def test_a_held_step_and_a_reaction_step_are_named_in_the_trace(self):
        moves = text(self.MOVES)
        execute = body(moves, r"bool AvoidAoeAction::Execute\(Event& event\)")
        self.assertIn("AoeStepOutcome::LedgeHeld", execute)
        self.assertIn("LogLedgeStay()", execute)
        stay = body(moves, r"void AvoidAoeAction::LogLedgeStay\(\)")
        for needle in ("ai::LedgeHoldStayLineDue(", "sLog.outBasic(", "NoteReactionStep("):
            self.assertIn(needle, stay)
        engine = body(text("ai/playerbot/strategy/ReactionEngine.cpp"), r"bool ReactionEngine::ListenAndExecute\(")
        for needle in ("movespline->GetId() != splineBefore", "movespline->Finalized()", "NoteReactionStep(ai, action->getName()"):
            self.assertIn(needle, engine)
        note = body(text("runtime/RunTrace.cpp"), r"void RunTraceSession::NoteReactionStep\(")
        for needle in ('e.ev = "reaction_step"', "e.a = guid", "e.s = action", "e.s2 = detail", "scopeGuids_.Contains(guid)"):
            self.assertIn(needle, note)
        route = body(text("runtime/RunTrace.cpp"), r"void RunTraceService::NoteReactionStep\(")
        self.assertIn("SessionForBot(guid)", route)
        self.assertIn("session->NoteReactionStep(ai, action, detail)", route)


class HazardRestKeepsTheLine(unittest.TestCase):
    """The hazard rest's walk-out (TortoiseBots.Run.HazardRest) keeps to the row's ledge line, between rows too (#1265)."""

    def test_the_scan_drops_exits_and_walks_over_the_line(self):
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        read = body(facts, r"void ReadMemberHazard\(")
        self.assertIn("LedgeHoldHazardRowOfMember(bot, line)", read)
        self.assertLess(read.index("ai::LedgeHoldExitAllowed(line,"), read.index("scan.points.push_back(c);"))
        self.assertIn("ReadHazardWalk(bot, from, scan.points[at], idle, line, circles);", read)
        self.assertIn("!sameLine", read)
        self.assertIn("pending, checkOwed, line.on ? &hereClearYd : nullptr,", read)
        policy = text("runtime/DungeonRunPolicy.h")
        self.assertIn("HazardRestNearEdge(points, readMs, nowMs, *lineHereClearYd, read, pending);", policy)
        walk = body(facts, r"void ReadHazardWalk\(")
        self.assertIn("c.pathOk = ai::LedgeHoldExitAllowed(line,", walk)

    def test_a_cached_pick_is_read_again_before_it_is_returned(self):
        policy = text("runtime/DungeonRunPolicy.h")
        tick = body(policy, r"TB_RUN_FN int HazardRestScanTick\(")
        near = tick.index("pick = HazardRestNearEdge(points, readMs, nowMs, *lineHereClearYd, read, pending);")
        self.assertLess(near, tick.index("recheck(at);"))              # the near-edge pick takes the same last check
        # A last check without a read never orders, with a line or without: the unread pick is owed a read instead.
        self.assertLess(tick.index("if (!read(at))"), tick.index("checkOwed = true;"))
        # The wait limit is used once, for the edge beside a shut door, never for a pick that is not read again.
        self.assertEqual(tick.count("kHazardRestFallbackWaitMs"), 1)
        self.assertIn("addDoorEdge && (allRead || insideMs < kHazardRestFallbackWaitMs)", tick)
        walk = body(text("forever/src/host/run/TbRunFacts.cpp"), r"void ReadHazardWalk\(")
        self.assertIn("ai::LedgeHoldExitAllowed(line, {from.getX(), from.getY()}, way)", walk)

    def test_between_rows_the_row_just_fought_holds(self):
        host = text("forever/src/host/run/TbRun.cpp")
        row = body(host, r"bool RowLedgeHold\(Player\* member, ai::LedgeHold& out, bool forPets, bool betweenRows = false\)")
        for needle in ("betweenRows &&", "DungeonRun::Phase::Begin", "DungeonRun::Phase::Rest", "DungeonRun::Phase::Gather",
                       "ai::LedgeHoldRowBefore("):
            self.assertIn(needle, row)
        self.assertIn("return RowLedgeHold(member, out, false, true);",
                      body(host, r"bool LedgeHoldHazardRowOfMember\("))
        self.assertIn("bool LedgeHoldHazardRowOfMember(Player* member, ai::LedgeHold& hold);",
                      text("forever/src/host/run/TbRunPlan.h"))


class V3NoReleaseEventPetAndPause(unittest.TestCase):
    """Ledge hold v3 (stage 1): no release on a ledge row, the pet, the `ledge-hold` event and the calm-fight pause."""

    def test_tuning_field_and_ledge_row(self):
        tuning = text("runtime/DungeonRunTuning.h")
        self.assertIn("bool ledgeHold = true; ", tuning)
        self.assertIn("a.ledgeHold == b.ledgeHold", tuning)
        loader = body(text("forever/src/host/run/TbRunTuning.cpp"), r"void LoadConfig\(\)")
        self.assertIn("tuning.ledgeHold = ledgeHold;", loader)
        policy = text("runtime/DungeonRunPolicy.h")
        self.assertIn('static_assert(RunTuning{}.ledgeHold == true', policy)
        row = body(policy, r"inline bool LedgeRow\(const Run& r\)")
        for needle in ("Tuning().ledgeHold", "r.standLeashStep", "ai::LedgeHoldFromText("):
            self.assertIn(needle, row)

    def test_stand_leash_for_never_releases_a_ledge_row(self):
        policy = text("runtime/DungeonRunPolicy.h")
        leash = body(policy, r"TB_RUN_FN ai::StandPullLeash StandLeashFor\(const Run& r\)")
        self.assertIn("bool const released = r.standLeashReleased && !LedgeRow(r);", leash)
        self.assertIn("l.tankReleased = released;", leash)
        self.assertIn("(r.standLeashRoamMs > 0 || released)", leash)
        self.assertIn("fightBackSplit || released)", leash)
        self.assertNotIn("l.tankReleased = r.standLeashReleased", leash)
        self.assertEqual(leash.count("r.standLeashReleased"), 1)
        retreat = body(policy, r"inline bool StandFightBackRetreatActive\(const Run& r\)\n\{")
        self.assertIn("(r.standLeashReleased && !LedgeRow(r))", retreat)

    def test_calm_clock_runs_in_the_away_tick_and_clears(self):
        policy = text("runtime/DungeonRunPolicy.h")
        away = body(policy, r"inline void StandLeashAwayTick\(Run& r, const Facts& f, std::uint32_t dt\)")
        self.assertLess(away.index("LedgeHoldCalmTick(r, f, dt);"), away.index("if (!any)\n        return;"))
        calm = body(policy, r"inline void LedgeHoldCalmTick\(")
        for needle in ("m.healthPct", "ai::LedgeHoldBeyond(line, u.x, u.y)", "ai::kLedgeHoldCalmPauseMs",
                       '" stays beyond the ledge, "', "r.ledgeHoldPauseWhy.empty()"):
            self.assertIn(needle, calm)
        tick = text("runtime/DungeonRunPolicy.h")
        self.assertLess(tick.index("StandLeashTick(r, f, dt); // #945"), tick.index("Pause(r, why);\n        return order;"))
        for fn in (r"inline void ClearStandLeash\(Run& r\)", r"TB_RUN_FN void ResetStep\(Run& r\)",
                   r"TB_RUN_FN void EndRunEarly\(Run& r, const std::string& note\)"):
            self.assertIn("ClearLedgeHoldClock(r);", body(policy, fn))
        arm = body(policy, r"inline void ArmStandLeash\(Run& r, const Facts& f, bool fromStand\)")
        self.assertIn("ClearLedgeHoldClock(r);", arm)

    def test_b1_route_test_sits_in_dispatch_movement_before_the_spline(self):
        moves = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        dispatch = body(moves, r"bool MovementAction::DispatchMovement\(TravelPath movePath, bool generatePath, bool masterWalking, bool exactRoute")
        hook = dispatch.index("ai::LedgeHoldRouteRefused(ai, bot, pointPath)")
        self.assertLess(hook, dispatch.index("mm.Add(new DispatchedPathPointGenerator("))
        self.assertIn("ledgeGate == ai::LedgeHoldGate::Route", dispatch[dispatch.rindex("if (", 0, hook):hook])
        contract = dispatch[dispatch.index("ai::LedgeHoldGateFor("):]
        contract = contract[:contract.index(";")]
        for needle in ("StandLeashSource::Hazard", "LeavesDamagingLiquid()", "StandLeashSource::Blink",
                       "StandPullPlayerOrdered(ai, leashOrderedTarget)"):
            self.assertIn(needle, contract)
        self.assertIn("MOVE_FAIL_STAND_LEASH", dispatch[hook:hook + 450])
        impl = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        refused = body(impl, r"bool ai::LedgeHoldRouteRefused\(")
        for needle in ("TortoiseBots::run::LedgeHoldRowOfMember(bot, hold)", "LedgeHoldRouteVerdict(bot, hold, path)"):
            self.assertIn(needle, refused)
        verdict = impl[impl.index("bool LedgeHoldRouteVerdict("):]
        for needle in ("ai::LedgeHoldRouteCrosses(hold, route)", 'NoteLedgeHold(bot, "route", 0, vertices.back().x'):
            self.assertIn(needle, verdict[:verdict.index("\n}\n")])
        self.assertNotIn("LedgeHoldOfMember(", refused)  # the combat-armed read is not this one
        row = body(text("forever/src/host/run/TbRun.cpp"), r"bool RowLedgeHold\(Player\* member, ai::LedgeHold& out, bool forPets, bool betweenRows = false\)")
        self.assertLess(row.index("!tuning::LedgeHoldOn()"), row.index("Table()"))
        self.assertIn("ai::LedgeHoldRowActive(", row)
        for combat in ("IsInCombat", "LedgeHoldArmed("):
            self.assertNotIn(combat, row)
        self.assertIn("bool LedgeHoldRowOfMember(Player* member, ai::LedgeHold& hold);", text("forever/src/host/run/TbRunPlan.h"))
        policy = text("ai/playerbot/policy/combat/LedgeHoldPolicy.h")
        for symbol in ("LedgeHoldRouteCrosses", "kLedgeHoldRouteMarginYd = 3.0f", "LedgeHoldRowActive"):
            self.assertIn(symbol, policy)

    # ---- Round 2 (review of the stage-1 branch) ----
    def test_r2_reach_chase_and_supervise_read_the_row_in_and_out_of_combat(self):
        impl = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        beyond = body(impl, r"bool ai::LedgeHoldBeyondFor\(")
        self.assertIn("LedgeHoldRowOfMember(bot, hold)", beyond)
        self.assertNotIn("LedgeHoldOfMember(", beyond)       # the combat-armed read is the pet's only
        self.assertIn("ai::LedgeHoldMemberInPit(hold, bot->GetPositionZ())", beyond)
        # Supervise and the reach glue go through BeyondFor, so they read the same row
        self.assertIn("LedgeHoldReachHeld(ai, bot, chaseTarget", body(impl, r"void ai::LedgeHoldSupervise\("))

    def test_r2_chase_to_tests_the_walk_before_the_sinking_floor_move_and_the_core_chase(self):
        moves = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        chase = body(moves, r"bool MovementAction::ChaseNearTarget\(")
        hook = chase.index("ai::LedgeHoldWalkRefused(ai, bot, obj->GetPositionX()")
        self.assertRegex(chase[hook - 120:hook], r"\(!playerOrdered &&\s*$")
        self.assertIn("return false;", chase[hook:hook + 200])
        # round 4: the SLOT (distance + angle) is tested too, and a MoveTo that was refused ends the chase instead of falling through
        slot = chase.index("ai::LedgeHoldWalkRefused(ai, bot, slotX, slotY, slotZ)", hook)
        self.assertIn("obj->GetNearPoint(bot, slotX, slotY, slotZ, distance, obj->ToAbsoluteAngle(angle))", chase[hook:slot])
        moveto = chase.index("if (MoveTo(obj->GetMapId(), destX, destY, destZ))")
        refused = chase.index("ai::LedgeHoldWalkRefused(ai, bot, destX, destY, destZ)")
        chased = chase.index("GuardedChase(chased, distance, angle, behind)")
        self.assertLess(hook, moveto)
        self.assertLess(slot, moveto)
        self.assertLess(moveto, refused)
        self.assertLess(refused, chased)
        self.assertIn("return false;", chase[refused:refused + 160])

    def test_r2_the_hold_stays_armed_while_the_run_is_paused_on_the_row(self):
        host = text("forever/src/host/run/TbRun.cpp")
        for name in (r"bool LedgeHoldOfMember\(Player\* member, ai::LedgeHold& out\)",
                     r"bool RowLedgeHold\(Player\* member, ai::LedgeHold& out, bool forPets, bool betweenRows = false\)"):
            read = body(host, name)
            self.assertIn("rec->run.state != State::Running && rec->run.state != State::Paused", read)
            self.assertNotIn("rec->run.state == State::Running", read)
            self.assertIn("hold.rowZ = step->z", read)

    def test_r2_the_lone_point_branch_is_tested_too(self):
        moves = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        dispatch = body(moves, r"bool MovementAction::DispatchMovement\(TravelPath movePath, bool generatePath, bool masterWalking, bool exactRoute")
        hook = dispatch.index("ai::LedgeHoldWalkRefused(ai, bot, movePosition.getX()")
        self.assertLess(hook, dispatch.index("ai::RunDoorPoint(ai, bot, movePosition.GetMapId(),"))
        self.assertLess(hook, dispatch.index("WalkChecked(movePosition"))
        self.assertIn("ledgeGate == ai::LedgeHoldGate::Route", dispatch[dispatch.rindex("if (", 0, hook):hook])

    def test_r2_a_member_on_the_link_is_never_stopped_and_the_pit_is_never_refused(self):
        impl = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        held = body(impl, r"bool ai::LedgeHoldReachHeld\(")
        self.assertLess(held.index("LedgeHoldMemberOnNoFloor(bot)"), held.index("bot->StopMoving()"))
        verdict = impl[impl.index("bool LedgeHoldRouteVerdict("):]
        verdict = verdict[:verdict.index("\n}\n")]
        self.assertIn("ai::LedgeHoldMemberInPit(hold, bot->GetPositionZ())", verdict)
        # the route starts at the member's own spot, not the dispatch's first vertex
        self.assertIn("route.push_back(ai::LedgeHoldXY{bot->GetPositionX(), bot->GetPositionY()})", verdict)

    def test_r2_the_event_is_throttled_per_member_and_source(self):
        note = body(text("forever/src/host/run/TbRun.cpp"), r"void NoteLedgeHold\(Player\* member, char const\* source")
        self.assertIn('std::to_string(member->GetGUID().GetCounter()) + ":" + source', note)

    def test_r3_the_walk_test_completes_a_short_route_with_the_target(self):
        impl = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        walk = body(impl, r"bool ai::LedgeHoldWalkRefused\(")
        self.assertIn("ai::LedgeHoldRouteEndsShort(vertices.size(), vertices.back().x, vertices.back().y, x, y)", walk)
        self.assertLess(walk.index("LedgeHoldRouteEndsShort("), walk.index("LedgeHoldRouteVerdict(bot, hold, vertices)"))
        self.assertIn("vertices.push_back(G3D::Vector3(x, y, z))", walk)

    def test_r3_the_stand_pull_tank_hold_leaves_a_member_on_the_link_alone(self):
        impl = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        held = body(impl, r"ai::StandPullReach StandPullTankHeld\(")
        self.assertLess(held.index("ai::LedgeHoldKeepsWalk(bot)"), held.index("mm.MoveIdle()"))
        keeps = body(impl, r"bool ai::LedgeHoldKeepsWalk\(")
        self.assertLess(keeps.index("LedgeHoldRowOfMember(bot, hold)"), keeps.index("LedgeHoldMemberOnNoFloor(bot)"))  # key off: no change

    # ---- Round 4: the net, and the policy's M1-M3 ----
    def test_r4_the_net_runs_in_the_ai_update_after_the_supervise_call(self):
        orders = text("forever/src/host/TbOrders.cpp")
        sup = orders.index("ai::LedgeHoldSupervise(ai, bot);")
        net = orders.index("ai::LedgeHoldNet(ai, bot);")
        self.assertLess(sup, net)
        self.assertLess(net - sup, 300)   # the same per-member AI update, not the run's 1 s tick

    def test_r4_the_net_reads_the_real_motion_and_is_cheap(self):
        impl = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        net = body(impl, r"void ai::LedgeHoldNet\(PlayerbotAI\* ai, Player\* bot\)")
        # key and row first, no path query, no event without a stop
        self.assertLess(net.index("LedgeHoldRowOfMember(bot, hold)"), net.index("mm.GetCurrentMovementGeneratorType()"))
        for banned in ("GetPathTo(", "PathGenerator", "GetHeightCompat"):
            self.assertNotIn(banned, net)
        for needle in ("ai::LedgeHoldNetStops(hold, bot->GetPositionX()", "ai::LedgeHoldPetNetStops(petHold, pet->GetPositionX()",
                       "UNIT_STATE_CHARGING", "EFFECT_MOTION_TYPE", "StandLeashExemptMoves()", "StandPullPlayerOrdered(ai, chased)",
                       'std::string("net:") + name', 'std::string("net:pet-") + petName',
                       "ai::LedgeHoldNetPetRecall(ai, bot, pet,", "mm.MoveIdle()", "bot->StopMoving()"):
            self.assertIn(needle, net)
        remaining = body(impl, r"bool LedgeHoldNetRemaining\(")
        for needle in ("_currentSplineIdx()", "isFalling()", "CHASE_MOTION_TYPE", "GetChaseTarget(mover)"):
            self.assertIn(needle, remaining)
        pet = text("ai/playerbot/strategy/actions/GenericActions.cpp")
        recall = body(pet, r"void ai::LedgeHoldNetPetRecall\(")
        self.assertIn("pet->StopMoving()", recall)
        self.assertIn("COMMAND_FOLLOW", recall)

    def test_r5_a_chasing_pet_is_ended_between_two_recalls(self):
        # Inside the 2 s pause a stopped pet that still chases paths again on the target's next step and creeps over the line.
        pet = body(text("ai/playerbot/strategy/actions/GenericActions.cpp"), r"void ai::LedgeHoldNetPetRecall\(")
        pause = pet[pet.index("now - last->second < 2000"):pet.index("lastNetRecall.size() > 4096")]
        order = [pause.index(n) for n in ("CHASE_MOTION_TYPE", "pet->AttackStop();", "Clear();", "MoveIdle();", "return;")]
        self.assertEqual(order, sorted(order))

    def test_r4_the_lone_point_test_serves_the_no_path_caller_too(self):
        moves = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        dispatch = body(moves, r"bool MovementAction::DispatchMovement\(TravelPath movePath, bool generatePath, bool masterWalking, bool exactRoute")
        hook = dispatch.index("ai::LedgeHoldWalkRefused(ai, bot, movePosition.getX()")
        self.assertLess(hook, dispatch.index("if (!generatePath)"))    # the generatePath=false MovePoint is behind the test
        glue = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        walk = body(glue, r"bool ai::LedgeHoldWalkRefused\(")
        self.assertIn("LedgeHoldRouteEndsShort(", walk)      # a NOPATH read (the seed alone) is completed with the target

    def test_r4_the_calm_clock_is_bot_only_per_unit_and_runs_without_a_leash(self):
        policy = text("runtime/DungeonRunPolicy.h")
        calm = body(policy, r"inline void LedgeHoldCalmTick\(Run& r, const Facts& f, std::uint32_t dt\)")
        for needle in ("!Tuning().ledgeHold", "r.playerLed", "r.ledgeHoldPlayers", "f.players.empty()", "r.ledgeHoldEnemyHp", "r.ledgeHoldMemberPct"):
            self.assertIn(needle, calm)
        self.assertNotIn("partyPct", calm)   # no sums
        row = body(policy, r"inline bool LedgeRow\(const Run& r\)")
        self.assertIn("r.playerLed || r.ledgeHoldPlayers", row)
        tick = body(policy, r"TB_RUN_FN Orders Tick\(Run& r, const Facts& f\)") if re.search(r"TB_RUN_FN Orders Tick\(Run& r, const Facts& f\)", policy) else policy
        self.assertIn("if (!r.standLeashOn)\n    {\n        r.ledgeHoldPlayers = r.playerLed || !f.players.empty();\n        LedgeHoldCalmTick(r, f, dt);", tick)

    # ---- Round 5 ----
    def test_r5_can_pet_attack_says_no_beyond_the_line_before_any_attack_start(self):
        src = text("ai/playerbot/strategy/actions/AttackAction.cpp")
        can = body(src, r"bool AttackAction::CanPetAttack\(PlayerbotAI\* ai, Pet\* pet, Unit\* target\)")
        self.assertIn('ai::LedgeHoldBeyondFor(ai, bot, target, "pet")', can)
        self.assertLess(can.index("StandLeashPetHeld(ai, bot, target)"), can.index("LedgeHoldBeyondFor("))
        self.assertIn("creatureAI->AttackStart(target)", src[src.index("CanPetAttack(ai, pet, target))") - 80:][:200])

    def test_r5_the_run_s_own_crossing_registers_an_exemption(self):
        orders = text("forever/src/host/TbOrders.cpp")
        direct = orders[orders.index('if (o.verb == "move-direct")'):orders.index('if (o.verb == "pullback")')]
        self.assertEqual(direct.count("ai::StandLeashRouteExempt(bot);"), 2)   # the follower's spline and the lead's walk
        self.assertLess(direct.index("init.Launch()"), direct.index("ai::StandLeashRouteExempt(bot);"))
        launch = direct.index('ai::RunDoorPoint(ai, bot, 0, o.x, o.y, o.z, false, "move-direct")')
        self.assertLess(launch, direct.rindex("ai::StandLeashRouteExempt(bot);"))
        net = body(text("ai/playerbot/strategy/actions/ReachTargetActions.cpp"), r"void ai::LedgeHoldNet\(PlayerbotAI\* ai, Player\* bot\)")
        self.assertIn("ignored->second.splineId == bot->movespline->GetId()", net)
        self.assertIn("ignored->second.generator == mm.GetCurrentMovementGenerator()", net)

    def test_r5_a_follow_without_a_spline_is_no_motion_and_the_recall_cannot_repeat(self):
        impl = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        remaining = body(impl, r"bool LedgeHoldNetRemaining\(")
        tail = remaining[remaining.index("A chase generator without a spline yet"):]
        self.assertIn("if (type == CHASE_MOTION_TYPE)", tail)
        self.assertNotIn("type == FOLLOW_MOTION_TYPE", tail)
        net = body(impl, r"void ai::LedgeHoldNet\(PlayerbotAI\* ai, Player\* bot\)")
        self.assertIn("ai::LedgeHoldPetRecallAllowed(petHold, pet->GetPositionX()", net)
        pet = body(text("ai/playerbot/strategy/actions/GenericActions.cpp"), r"void ai::LedgeHoldNetPetRecall\(")
        self.assertIn("if (!follow)", pet)
        self.assertLess(pet.index("if (!follow)"), pet.index("COMMAND_FOLLOW"))
        self.assertIn("now - last->second < 2000", pet)

    def test_pet_refuses_beyond_the_line_and_is_not_recalled_off_the_bridge(self):
        generic = text("ai/playerbot/strategy/actions/GenericActions.cpp")
        self.assertIn('#include "playerbot/LedgeHoldGlue.h"', generic)
        useful = body(generic, r"bool PetAttackAction::isUseful\(\)")
        self.assertLess(useful.index('ai::LedgeHoldBeyondFor(ai, bot, target, "pet")'),
                        useful.index("AttackAction::CanPetAttack("))
        supervise = body(generic, r"void ai::StandLeashPetSupervise\(PlayerbotAI\* ai, Player\* bot\)")
        self.assertLess(supervise.index("ai::LedgeHoldPetOnNoFloor(ai, bot, bot->GetPet())"),
                        supervise.index("StandLeashPetStayStep("))
        impl = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        floor = body(impl, r"bool ai::LedgeHoldPetOnNoFloor\(")
        for needle in ("TortoiseBots::run::LedgeHoldOfMember(bot, hold)", "GetHeightCompat(", "ai::LedgeHoldFloorBelow("):
            self.assertIn(needle, floor)
        policy = text("ai/playerbot/policy/combat/LedgeHoldPolicy.h")
        for symbol in ("kLedgeHoldFloorBelowYd = 3.0f", "LedgeHoldFloorBelow", "kLedgeHoldCalmPauseMs = 90000"):
            self.assertIn(symbol, policy)

    # The fourth live try: `.tb pet order defensive` marked the pet as player-ordered and the net skipped it for good.
    def test_the_net_reads_every_pet_and_guardian_whatever_ordered_it(self):
        impl = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        net = body(impl, r"void ai::LedgeHoldNet\(PlayerbotAI\* ai, Player\* bot\)")
        self.assertNotIn("PlayerPetOrdered", net)
        self.assertIn("bot->m_Controlled", net)
        self.assertIn("LedgeHoldPetRowOfMember(bot, petHold)", net)
        host = text("forever/src/host/run/TbRun.cpp")
        self.assertIn("rec->run.ledgeHoldFightStep",
                      body(host, r"bool RowLedgeHold\(Player\* member, ai::LedgeHold& out, bool forPets, bool betweenRows = false\)"))
        calm = body(text("runtime/DungeonRunPolicy.h"), r"inline void LedgeHoldCalmTick\(Run& r, const Facts& f, std::uint32_t dt\)")
        self.assertIn("ai::LedgeHoldFightStepNext(", calm)

    def test_a_ranged_pet_keeps_its_shot_and_a_stay_order_stays(self):
        impl = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        remaining = body(impl, r"bool LedgeHoldNetRemaining\(")
        self.assertIn("ai::LedgeHoldChaseWaitingMotion(mover->ToPlayer() != nullptr", remaining)
        recall = body(text("ai/playerbot/strategy/actions/GenericActions.cpp"), r"void ai::LedgeHoldNetPetRecall\(")
        self.assertIn("HasStayCommand()", recall)
        self.assertIn("stays ? COMMAND_STAY : COMMAND_FOLLOW", recall)

    def test_a_pet_that_only_holds_ends_its_attack(self):
        recall = body(text("ai/playerbot/strategy/actions/GenericActions.cpp"), r"void ai::LedgeHoldNetPetRecall\(")
        hold = recall[recall.index("if (!follow)"):]
        self.assertIn("pet->AttackStop();", hold[:hold.index("return;")])

    def test_every_refusal_is_named_in_the_ledge_hold_event(self):
        impl = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        beyond = body(impl, r"bool ai::LedgeHoldBeyondFor\(")
        self.assertIn("if (beyond && source)", beyond)
        blocked = body(impl, r"bool ai::LedgeHoldReachBlocked\(")
        self.assertIn("LedgeHoldNote(bot, target, source);", blocked)
        note = body(impl, r"void ai::LedgeHoldNote\(")
        self.assertIn("TortoiseBots::run::NoteLedgeHold(bot, source, target->GetEntry(), target->GetPositionX()", note)
        plan = text("forever/src/host/run/TbRunPlan.h")
        self.assertIn("void NoteLedgeHold(Player* member, char const* source, std::uint32_t targetEntry, float x, float y, float z);", plan)
        run = text("forever/src/host/run/TbRun.cpp")
        queue = body(run, r"void NoteLedgeHold\(Player\* member, char const\* source, uint32 targetEntry, float x, float y, float z\)")
        self.assertIn("ai::LedgeHoldEventDue(", queue)
        self.assertLess(queue.index("ai::LedgeHoldEventDue("), queue.index("notes.push_back(note);"))
        drain = body(run, r"void DrainLedgeHoldNotes\(\)")
        self.assertIn('"ledge-hold"', drain)
        update = body(run, r"void Update\(uint32 diffMs\)")
        self.assertIn("DrainLedgeHoldNotes();", update)
        # the call sites: every place that refuses on the verdict names its source
        header = text("ai/playerbot/strategy/actions/ReachTargetActions.h")
        self.assertIn('LedgeHoldBeyondFor(ai, bot, GetTarget(), "reach-spell")', header)
        actions = text("ai/playerbot/strategy/warrior/WarriorActions.h")
        self.assertEqual(actions.count('LedgeHoldBeyondFor(ai, bot, GetTarget(), "intercept")'), 2)
        gap = text("ai/playerbot/strategy/warrior/WarriorGapCloser.cpp")
        self.assertIn('LedgeHoldBeyondFor(ai, bot, unit, "gapclose")', gap)

    def test_a_step_that_failed_on_a_ledge_row_is_tried_again_after_a_second(self):
        move = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()

        def part(signature):
            start = move.index(signature)
            return move[start:move.index("\n}\n", start)]

        self.assertIn("return PackGuardOn() || ai::LedgeHoldStepOutArmed(ai, bot);",
                      part("bool AvoidAoeAction::ReactionExemptFromStandDown() const"))
        backoff = part("bool AvoidAoeAction::PackSearchBackedOff() const")
        self.assertIn("return AoeStayBackedOff(ledgeStay, nowMs) && ai::LedgeHoldStepOutArmed(ai, bot);", backoff)
        execute = part("bool AvoidAoeAction::Execute(Event& event)")
        self.assertIn("AoeStayNote(ledgeStay, moved, WorldTimer::getMSTime());", execute)

    def test_the_pick_leaves_the_walk_under_way_on_a_ledge_row(self):
        move = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
        header = (ROOT / "ai/playerbot/strategy/actions/MovementActions.h").read_text()
        cls = header[header.index("class AvoidAoeAction"):header.index("enum class AoeStepOutcome")]
        self.assertIn("virtual bool ShouldReactionInterruptMovement() const override;", cls)
        start = move.index("bool AvoidAoeAction::ShouldReactionInterruptMovement() const")
        self.assertIn("return AoeStepStopsAtPick(ai::LedgeHoldStepOutArmed(ai, bot));", move[start:move.index("\n}\n", start)])
        step = move[move.index("bool AvoidAoeAction::StrafeToSafety("):]
        self.assertNotIn("StopMoving()", step[:step.index("\n}\n")])


if __name__ == "__main__":
    unittest.main()
