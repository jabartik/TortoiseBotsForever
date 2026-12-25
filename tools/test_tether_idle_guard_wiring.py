#!/usr/bin/env python3
"""Wiring checks for the fight-tether idle guard (TortoiseBots.Run.TetherIdleGuard, on by default since 1.0; brd-r23-1217 Fix B).

The behaviour is tested in C++ (tools/test_fight_tether_policy.cpp, the ring and wake policy). This file pins the pieces that connect
it: the key read by the run glue with default false, the policy field it sets, its default in the shipped conf, its docs row, the
guard's place in FightTetherSupervise (after the headway note, which a refusal counts as, and before the hazard reads, which it
re-asks after a moved point), and the guard being gated on the key.

No compiler is needed: `python3 -m unittest tools/test_tether_idle_guard_wiring.py`
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.TetherIdleGuard"


def text(rel):
    return (ROOT / rel).read_text()


def function_body(source, signature):
    start_sig = source.index(signature)
    start = source.index("{", start_sig)
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class KeyIsReadAndDefaultsOn(unittest.TestCase):
    def test_run_glue_reads_the_key_with_default_false_and_warns_only_once(self):
        glue = text("forever/src/host/run/TbRun.cpp")
        self.assertIn("static std::atomic<bool> idleGuardQuiet{false};", glue)
        self.assertIn("bool const quiet = idleGuardQuiet.exchange(true, std::memory_order_relaxed);", glue)
        self.assertIn(f'out.idleGuard = sConfigMgr->GetBoolDefault("{KEY}", true, quiet);', glue)

    def test_policy_carries_the_flag_and_defaults_off(self):
        policy = text("ai/playerbot/policy/combat/FightTetherPolicy.h")
        self.assertIn("bool idleGuard = false;", policy)

    def test_shipped_conf_default_is_one(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 1$")

    def test_docs_row_present(self):
        docs = text("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `1` |", docs)


class GuardInTheSupervise(unittest.TestCase):
    def setUp(self):
        self.body = function_body(text("ai/playerbot/strategy/actions/ReachTargetActions.cpp"),
                                  "bool ai::FightTetherSupervise(PlayerbotAI* ai, Player* bot, float& wx, float& wy, float& wz)")

    def test_guard_is_gated_on_the_tether_flag(self):
        self.assertIn("if (tether.idleGuard)", self.body)
        self.assertIn("ai::FightTetherIdleGuardWanted(tether,", self.body)

    def test_guard_picks_its_point_from_the_ring(self):
        self.assertIn("ai::FightTetherIdleRingPick(", self.body)
        self.assertIn("FightTetherRingRadiusYd(tether, m)", self.body)

    def test_guard_runs_after_the_headway_note_and_before_the_hazard_read(self):
        headway = self.body.index("FightTetherNoteWalkHeadway(walked")
        guard = self.body.index("if (tether.idleGuard)")
        hazard_branch = self.body.index("if (hazardNear)")
        self.assertLess(headway, guard)
        self.assertLess(guard, hazard_branch)

    def test_guard_refusal_is_logged_and_moved_point_rechecks_hazards(self):
        self.assertIn("keeps %s off idle %u (%.1f yd): no clear point", self.body)
        self.assertIn("hazardNear = FightTetherHazardNear(ai, bot, wx, wy, wz, hazardAtMember);", self.body)

    def test_the_hazard_flag_is_not_const_any_more(self):
        self.assertIn("bool hazardNear = FightTetherHazardNear(", self.body)

    def test_final_walk_after_hazard_shortening_is_checked_again(self):
        shorten = self.body.index("ShortenOutOfHazards(ai, bot, tether, m, wx, wy, wz)")
        check = self.body.index("FightTetherWalkWakesIdle(bot, wx, wy, wz, packs)", shorten)
        self.assertIn("hazardShortened = true;", self.body[shorten:check])
        gate = self.body.index("if (!FightTetherHoldAwaitsWalk(tether))")
        self.assertLess(check, gate)
        self.assertLess(gate, self.body.index("FightTetherHoldTarget("))

    def test_partial_paths_are_rejected_by_the_wake_and_ring_reads(self):
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        self.assertEqual(reach.count("to.IsPathTo(route)"), 3)
        self.assertIn("bool const reaches = route.size() >= 2 && to.IsPathTo(route);",
                      function_body(reach, "bool ai::BuffWalkRefused("))
        wake = function_body(reach, "static bool FightTetherWalkWakesIdle(")
        self.assertIn("route.size() < 2 || !to.IsPathTo(route)", wake)
        self.assertIn("route.size() < 2 || !to.IsPathTo(route) || FightTetherRouteWakesIdle(route, packs)", self.body)

    def test_ring_resolves_the_landing_floor_before_policy_checks(self):
        floor = self.body.index("auto floorAt = [&](float px, float py, float& pz) -> bool")
        pick = self.body.index("ai::FightTetherIdleRingPick(")
        self.assertLess(floor, pick)
        self.assertIn("pz = groundZ;", self.body[floor:pick])
        self.assertIn("packs.data(), packs.size(), floorAt, accept, ox, oy, oz)", self.body[pick:pick + 300])
        policy = text("ai/playerbot/policy/combat/FightTetherPolicy.h")
        fn = function_body(policy, "inline bool FightTetherIdleRingPick(")
        self.assertLess(fn.index("floorAt(x, y, landingZ)"), fn.index("FightTetherPointAllowed(t, m, x, y, landingZ)"))
        self.assertLess(fn.index("FightTetherPointAllowed(t, m, x, y, landingZ)"), fn.index("FightTetherPointWakesIdle(x, y, landingZ"))
        self.assertIn("oz = landingZ;", fn)

    def test_ring_accept_uses_the_active_stand_leash_clearance(self):
        leashed = self.body.index("bool const leashed = sPlayerbotAIConfig.avoidCreatureAuras && ai::StandLeashHoldsMember(ai, bot);")
        accept = self.body.index("auto accept = [&](float px, float py, float groundZ)")
        self.assertLess(leashed, accept)
        self.assertIn("(leashed ? ai::StandLeashEndRinged(ai, px, py, groundZ) : ai::StandLeashEndKeepout(ai, px, py, groundZ))",
                      self.body[accept:accept + 700])


class RunningWalkSupervision(unittest.TestCase):
    def test_tether_guard_walk_is_remembered_and_supervised_each_tick(self):
        orders = text("forever/src/host/TbOrders.cpp")
        tick = function_body(orders, "void BeforeEngineTick(Player* bot, PlayerbotAI* ai)")
        self.assertIn("ai::FightTetherIdleGuardSupervise(ai, bot);", tick)
        self.assertLess(tick.index("ai::StandLeashRouteSupervise(ai, bot);"), tick.index("ai::FightTetherIdleGuardSupervise(ai, bot);"))
        self.assertLess(tick.index("ai::FightTetherIdleGuardSupervise(ai, bot);"), tick.index("SuperviseFightTether(bot, ai, leashWalked);"))
        walk = function_body(orders, "void SuperviseFightTether(Player* bot, PlayerbotAI* ai, bool leashWalked)")
        self.assertIn("MovePointCompat(*bot->GetMotionMaster(), ai::kFightTetherGuardMoveId,", walk)
        self.assertLess(walk.index("MovePointCompat("), walk.index("ai::FightTetherIdleGuardRemember(ai, bot, wx, wy, wz)"))
        self.assertLess(walk.index("if (!ai::StandLeashWalkBackRemember(ai, bot))"),
                        walk.index("ai::FightTetherIdleGuardRemember(ai, bot, wx, wy, wz)"))

    def test_target_hold_is_committed_only_after_the_walk_checks_pass(self):
        orders = text("forever/src/host/TbOrders.cpp")
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        sup = function_body(reach, "bool ai::FightTetherSupervise(")
        gate = sup.index("if (!FightTetherHoldAwaitsWalk(tether))")
        self.assertLess(gate, sup.index("FightTetherHoldTarget(", gate))
        walk = function_body(orders, "void SuperviseFightTether(Player* bot, PlayerbotAI* ai, bool leashWalked)")
        move = walk.index("MovePointCompat(")
        veto = walk.index("ai::StandLeashWalkBackVetoed(")
        remember = walk.index("ai::StandLeashWalkBackRemember(")
        guard = walk.index("ai::FightTetherIdleGuardRemember(")
        hold = walk.index("ai::FightTetherHoldCurrentTarget(ai, bot);")
        self.assertLess(veto, move)
        self.assertLess(move, remember)
        self.assertLess(remember, guard)
        self.assertLess(guard, hold)
        self.assertLess(walk.index("RecordGuardedPartyWalk("), hold)
        note = function_body(reach, "void ai::FightTetherHoldCurrentTarget(")
        self.assertIn("FightTetherHoldTarget(", note)

    def test_running_walk_checks_the_actual_spline_and_stops_it(self):
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        glue = text("ai/playerbot/FightTetherGlue.h")
        self.assertIn("bool FightTetherIdleGuardRemember(PlayerbotAI* ai, Player* bot, float wx, float wy, float wz);", glue)
        self.assertIn("void FightTetherIdleGuardSupervise(PlayerbotAI* ai, Player* bot);", glue)
        self.assertIn("void FightTetherHoldCurrentTarget(PlayerbotAI* ai, Player* bot);", glue)
        remember = function_body(reach, "bool ai::FightTetherIdleGuardRemember(")
        self.assertIn("FightTetherGuardGenerator(bot)", remember)
        self.assertNotIn("FightTetherRemainingRoute(bot)", remember)
        self.assertNotIn("FightTetherGuardStop(bot,", remember)
        sup = function_body(reach, "void ai::FightTetherIdleGuardSupervise(")
        self.assertIn("PlanFightTetherGuardRecheck(", sup)
        self.assertNotIn("PlanGuardedWalkRecheck(", sup)
        self.assertNotIn("GetDestination(", sup)
        self.assertNotIn("GuardedWalkFlatOffYd(", sup)
        self.assertIn("FightTetherGuardGenerator(bot)", sup)
        self.assertIn("GetCurrentMovementGenerator() == gen", sup)
        self.assertIn("MOVEMENTGENERATOR_FLAG_INITIALIZATION_PENDING", sup)
        self.assertIn("FightTetherLaunchedRouteWakesIdle(route, packs)", sup)
        self.assertIn("bool const launch = !rec.validated;", sup)
        self.assertIn("FightTetherGuardStop(bot, launch ?", sup)
        gen = function_body(reach, "PointMovementGenerator const* FightTetherGuardGenerator(")
        self.assertIn("GetMovementGenerator(", gen)
        self.assertIn("POINT_MOTION_TYPE", gen)
        self.assertIn("FightTetherGuardOwnsMove(", gen)
        self.assertIn("GetId()", gen)
        spline = function_body(reach, "bool FightTetherLaunchedRouteWakesIdle(")
        self.assertIn("route.size() < 2", spline)
        self.assertIn("route.back()", spline)
        self.assertIn("ai::FightTetherSplineWakesIdle(", spline)
        self.assertIn("FightTetherRouteWakesIdle(route, packs)", spline)
        stop = function_body(reach, "void FightTetherGuardStop(Player* bot, char const* reason)")
        for call in ("mm.Clear();", "mm.Clear(MOTION_SLOT_DEFAULT);", "mm.MoveIdle();", "bot->StopMoving();"):
            self.assertIn(call, stop)
        self.assertNotIn("holdOn", stop)

    def test_local_helpers_do_not_hide_policy_functions(self):
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        policy = text("ai/playerbot/policy/combat/FightTetherPolicy.h")
        policy_names = set(re.findall(r"inline\s+[\w:<>\s*&]+\b(FightTether\w+)\s*\(", policy))
        local_defs = set(re.findall(r"(?m)^(?:static\s+)?(?:bool|void|float|int|std::[^ ]+)\s+(FightTether\w+)\s*\(", reach))
        self.assertFalse(policy_names & local_defs)

    def test_generator_downcast_is_checked(self):
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        gen = function_body(reach, "PointMovementGenerator const* FightTetherGuardGenerator(")
        self.assertIn("dynamic_cast<PointMovementGenerator const*>", gen)
        self.assertNotIn("static_cast<PointMovementGenerator", gen)

    def test_target_hold_waits_for_launch_validation_and_never_clears_another_hold(self):
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        note = function_body(reach, "void ai::FightTetherHoldCurrentTarget(")
        self.assertIn("pendingHoldKey", note)
        self.assertIn("!guard->second.validated", note)
        self.assertIn("FightTetherHoldTarget(", note)
        sup = function_body(reach, "void ai::FightTetherIdleGuardSupervise(")
        self.assertIn("if (!rec.validated && rec.pendingHoldKey)", sup)
        self.assertIn("FightTetherHoldTarget(walked, rec.pendingHoldKey, rec.pendingHoldMs)", sup)
        remember = function_body(reach, "bool ai::FightTetherIdleGuardRemember(")
        self.assertIn("rec.pendingHoldKey = 0;", remember)
        self.assertIn("rec.pendingHoldMs = 0;", remember)

    def test_hazard_shortening_that_wakes_idle_tries_the_ring_before_refusing(self):
        body = function_body(text("ai/playerbot/strategy/actions/ReachTargetActions.cpp"),
                             "bool ai::FightTetherSupervise(PlayerbotAI* ai, Player* bot, float& wx, float& wy, float& wz)")
        shorten = body.index("ShortenOutOfHazards(ai, bot, tether, m, wx, wy, wz)")
        after = body[shorten:]
        wake = after.index("FightTetherWalkWakesIdle(bot, wx, wy, wz, packs)")
        pick = after.index("pickIdleRing()", wake)
        refuse = after.index("return false;", wake)
        self.assertLess(pick, refuse)
        self.assertEqual(body.count("pickIdleRing()"), 2)

    def test_guard_records_retire_when_the_tether_or_key_is_gone(self):
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        remember = function_body(reach, "bool ai::FightTetherIdleGuardRemember(")
        self.assertIn("FightTetherIdleGuardActive(tether)", remember)
        self.assertIn("routes.erase(key)", remember)
        sup = function_body(reach, "void ai::FightTetherIdleGuardSupervise(")
        self.assertIn("ReadFightTether(ai, bot, tether, m)", sup)
        self.assertIn("!FightTetherIdleGuardActive(tether)", sup)
        self.assertIn("routes.erase(it);", sup)


class GandlingRoomTeleport(unittest.TestCase):
    """Gandling (Scholomance, map 289): the tank's tank_ignore row names the room's Risen Guardians 11598. The idle guard
    skips that entry, and a walk back whose point has no floor (the room wall) heads to the reference's own spot instead."""

    def setUp(self):
        self.reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        self.body = function_body(
            self.reach, "bool ai::FightTetherSupervise(PlayerbotAI* ai, Player* bot, float& wx, float& wy, float& wz)")

    def test_idle_read_skips_the_ported_add(self):
        idle = function_body(self.reach, "static void FightTetherIdleRead(")
        self.assertIn("FightTetherPortedAdd(bot)", idle)
        self.assertIn("ai::FightTetherIdleCounts(portedAdd, unit->GetEntry())", idle)
        self.assertLess(idle.index("FightTetherPortedAdd(bot)"), idle.index("for ("))

    def test_ported_add_comes_from_the_five_man_tank_ignore_row(self):
        fn = function_body(self.reach, "FightTetherPortedAdd(Player* bot)")
        self.assertIn("IsNonRaidDungeon", fn)
        self.assertIn("BossTacticKind::TankIgnore", fn)
        self.assertIn("GetBossTactics()", fn)
        self.assertIn("BotLedRunLead(bot)", fn)

    def test_the_walk_back_to_the_reference_stands_before_the_headway_note_and_no_floor_log(self):
        block = self.body.index("FightTetherWalksToReference(")
        self.assertLess(block, self.body.index("FightTetherNoteWalkHeadway(walked"))
        self.assertLess(block, self.body.index("no floor at"))
        self.assertIn("FightTetherReference(tether, m", self.body[block:block + 800])
        self.assertIn("WalkEndFloorAt(bot, wx, wy, wz, z)", self.body[block:block + 800])


class PolicyHelpersPresent(unittest.TestCase):
    def test_pure_ring_and_wake_policy_is_declared(self):
        policy = text("ai/playerbot/policy/combat/FightTetherPolicy.h")
        for name in ("FightTetherIdleGuardWanted", "FightTetherIdleGuardActive", "FightTetherGuardOwnsMove",
                     "FightTetherSplineWakesIdle", "PlanFightTetherGuardRecheck", "FightTetherRingRadiusYd",
                     "FightTetherRingPoint", "FightTetherPointWakesIdle", "FightTetherIdleRingPick"):
            self.assertRegex(policy, rf"inline [^\n]*\b{name}\(")

    def test_slack_and_ring_constants_match_the_spec(self):
        policy = text("ai/playerbot/policy/combat/FightTetherPolicy.h")
        self.assertRegex(policy, r"kFightTetherIdleSlackYd = 2\.0f;")
        self.assertRegex(policy, r"kFightTetherRingMarginYd = 3\.0f;")
        self.assertRegex(policy, r"kFightTetherRingPoints = 24;")

    def test_cpp_tests_cover_the_guard(self):
        tests = text("tools/test_fight_tether_policy.cpp")
        for name in ("FightTetherIdleGuardWanted", "FightTetherIdleGuardActive", "FightTetherGuardOwnsMove",
                     "FightTetherSplineWakesIdle", "PlanFightTetherGuardRecheck", "FightTetherPointWakesIdle",
                     "FightTetherIdleRingPick"):
            self.assertIn(name, tests)


if __name__ == "__main__":
    unittest.main()
