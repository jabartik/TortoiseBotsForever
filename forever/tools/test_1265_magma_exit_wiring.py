"""Wiring pins for the magma trap fix (#1265, The Shaper's Terrace step 119): bots that stand in magma were refused every move out.

A1: the run's own exit walk (LiquidExitTick) is judged by the exit rule in the host's move judge (ExitPrefix: one wet prefix up to 30 yd,
damaging samples only), and only that order, and only while the mover's own spot is damaging. Every other order keeps the step rules.

Run: python3 -m unittest forever/tools/test_1265_magma_exit_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
ORDERS = ROOT / "forever" / "src" / "host" / "run" / "TbRunOrders.cpp"
LIQUID_H = ROOT / "forever" / "src" / "host" / "run" / "TbRunLiquid.h"
POLICY = ROOT / "runtime" / "DungeonRunPolicy.h"
MOVEMENT = ROOT / "ai" / "playerbot" / "strategy" / "actions" / "MovementActions.cpp"
CHASE_MAGMA = "MovementAction::ChaseMagmaResult MovementAction::HoldChaseOutOfMagma("


def body(text, start, end):
    at = text.index(start)
    return text[at:text.index(end, at)]


class ExitWayIsJudgedByTheExitRule(unittest.TestCase):
    def test_check_lead_move_takes_the_exit_judge_only_for_the_exit_order_and_a_wet_mover(self):
        text = ORDERS.read_text()
        check = body(text, "MoveCheck CheckLeadMove(", "// ---- queueing ----")
        self.assertIn("bool keepWay = false, bool exitOrder = false", check)
        self.assertIn("bool const exitWay = exitOrder && liquid::ExitPointWetOnMap(map, ox, oy, oz);", check)
        # the exit judge is the first branch of the route judge, the swim and wade judges follow it
        route = body(check, "if (exitWay)\n", "else if (swim)")
        self.assertIn("liquid::PathExitRefused(way, way.size(), exitWet, &where)", route)
        # the wet destination test and the "already at the point" test read the exit rule too
        self.assertEqual(check.count("exitWay ? liquid::ExitPointWetOnMap(map, point.x, point.y, point.z)"), 2)

    def test_the_move_and_the_walk_name_the_exit_order_by_the_run_state(self):
        text = ORDERS.read_text()
        self.assertEqual(text.count("DungeonRun::IsLiquidExitOrder(ctx.runRec->run, order)"), 2)
        move = body(text, "OrderAnswer DoMove(", "\n}\n")
        walk = body(text, "OrderAnswer DoWalk(", "\n}\n")
        gate = ("bool const exitOrder = ctx.fromRun && ctx.runRec && "
                "DungeonRun::IsLiquidExitOrder(ctx.runRec->run, order);")
        for order_body, mover, gather, keep in (
            (move, "lead", "gather", "raiseWalk"),
            (walk, "bot", "false", "corpseWalk || bodyWalk || sneakGatherWalk"),
        ):
            judge = (f"CheckLeadMove({mover}, wanted, ctx.fromRun, {gather}, wade && !rejoin, swim && !rejoin, "
                     f"{keep} || rejoin, exitOrder)")
            normalized = " ".join(order_body.split())
            self.assertLess(normalized.index(gate), normalized.index(judge))
        self.assertIn("!raiseWalk && !exitOrder && !rejoin", move)

    def test_the_step_rules_keep_their_10_yd_prefix(self):
        self.assertIn("constexpr float kStartPrefixMaxYd = 10.0f;", LIQUID_H.read_text())
        self.assertIn("constexpr float kExitPrefixMaxYd = 30.0f;", LIQUID_H.read_text())

    def test_the_policy_compares_the_exit_order_without_its_stay_range(self):
        policy = POLICY.read_text()
        fn = body(policy, "TB_RUN_FN bool IsLiquidExitOrder(", "}\n")
        self.assertIn("WithoutStayRange(order) == WithoutStayRange(r.liquidExitOrder)", fn)

    def test_the_exit_walk_goes_out_with_its_arrival_range(self):
        policy = POLICY.read_text()
        tick = body(policy, "inline bool LiquidExitTick(", "// The lead bot's body is a gather point")
        self.assertIn("WithStayRange(MoveOrder(x, y, z, false), kLiquidExitArriveYd)", tick)
        self.assertIn("WithStayRange(WalkOrder(wetMember->name, tx, ty, tz), kLiquidExitArriveYd)", tick)
        self.assertIn("constexpr float kLiquidExitArriveYd = 0.5f;", policy)
        self.assertIn("constexpr std::uint32_t kLiquidExitRefusedMs = 1000;", policy)


class DispatcherKeepsTheWayOut(unittest.TestCase):
    """A2: the dispatcher walks a bot in magma out by the leading wet run of the route the route check allowed."""

    def test_dispatch_movement_asks_the_leading_wet_run_not_three_yards(self):
        text = MOVEMENT.read_text()
        loop = body(text, "bool const leadingWetTracked", "// dmn-r9c:")
        self.assertIn("ai::WalkingOutOfMagma(botInMagma, dryWaypointSeen, i + 1 == pointPath.size())", loop)
        # the bot's own spot is read once, up front, and only on a map where magma can be
        self.assertIn("dispatchMagmaGuard && !bot->GetTransport() && MagmaGuardOn(bot)", loop)
        # the leading run ends at the first waypoint whose launched z is dry
        self.assertIn("dryWaypointSeen = !WorldPosition(bot->GetMapId(), p.x, p.y, p.z).isInMagma(dispatchTerrain);", loop)

    def test_a_lone_wet_goal_keeps_the_three_yard_rule(self):
        text = MOVEMENT.read_text()
        single = body(text, "static bool DispatchPointMagmaChecked(", "// The follow slot / chase goal")
        self.assertIn("dx * dx + dy * dy <= kMagmaWalkOutYd * kMagmaWalkOutYd", single)

    def test_the_rule_is_in_the_policy_header(self):
        policy = (ROOT / "ai" / "playerbot" / "MagmaHazardPolicy.h").read_text()
        self.assertIn("inline bool WalkingOutOfMagma(bool botInMagma, bool dryWaypointSeen, bool lastWaypoint)", policy)



class RoundTwoPins(unittest.TestCase):
    """Round 2: the exit is not silenced, not replaced and not walked back into; the pieces that connect it."""

    def setUp(self):
        self.movement = MOVEMENT.read_text()
        self.engine = (ROOT / "ai/playerbot/strategy/ReactionEngine.cpp").read_text()
        self.header = (ROOT / "ai/playerbot/strategy/actions/MovementActions.h").read_text()

    def body(self, signature, text=None):
        text = text or self.movement
        start = text.index(signature)
        return text[start:text.index("\n}\n", start)]

    def test_the_row_is_exempt_from_the_cast_stand_down(self):
        self.assertIn("ReactionExemptFromStandDown() const override { return true; }", self.header)
        self.assertIn("ReactionCastRetryReadyFor(true, action->ReactionExemptFromStandDown()", self.engine)
        self.assertIn("ReactionCastStandDownNoted(reactionAction->ShouldReactionInterruptCast()", self.engine)
        execute = self.body("bool LeaveMagmaAction::Execute")
        self.assertIn("DryExitCacheNoneHeld(dryExit, nowMs, leaveHoldMs)", execute)
        self.assertIn("leaveHoldMs = ai::kLeaveMagmaRetryMs;", execute)
        self.assertIn("leaveHoldMs = ai::kLeaveRefusedRetryMs;", execute)

    def test_the_exit_latch_guards_every_other_move(self):
        for signature in ("bool MovementAction::DispatchMovement(", "bool MovementAction::ChaseTo(", "bool MovementAction::Follow(Unit* target, float distance, float angle)"):
            self.assertIn("ai::ExitLatchBlocks(ai, bot)", self.body(signature), signature)
        move_to2 = self.body("bool MovementAction::MoveTo2(")
        self.assertIn("ai::ExitLatchBlocks(ai, bot)", move_to2)
        self.assertIn("MOVE_FAIL_EXIT_LATCH", move_to2)
        # the exit's own move is the one that starts and passes the latch
        execute = self.body("bool LeaveMagmaAction::Execute")
        self.assertLess(execute.index("latch.Start(nowMs)"), execute.index("latch.own = true"))
        self.assertLess(execute.index("latch.own = true"), execute.index("MoveTo(bot->GetMapId(), exitX"))
        self.assertIn("latch.Abandon()", execute)

    def test_the_latch_is_released_by_a_player_order_and_a_boss_move_and_costs_a_load_when_idle(self):
        block = self.body("bool ai::ExitLatchBlocks(")
        self.assertLess(block.index("if (!latch.started)"), block.index("GetLiquidStatus()"))
        self.assertIn("lastMove.playerOrderMs", block)
        self.assertIn("LeaveBossMoves(ai, bot)", block)
        boss = self.body("static bool LeaveBossMoves")
        self.assertIn("#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1", boss)   # the owner is defined in the slice build only

    def test_the_chase_wait_after_leaving_applies_without_the_key(self):
        route = self.body("bool MovementAction::HoldMeleeChaseRoute")
        self.assertIn("sPlayerbotAIConfig.magmaChaseRouteGuard", route)
        self.assertIn("personalLatch.ChaseGuardOn(", route)
        self.assertIn("personalLatch.sticky = true", route)

    def test_a_revive_held_bot_may_leave(self):
        self.assertIn("virtual bool isPossible() override { return ai->CanMove(true); }", self.header)
        self.assertIn("ai->CanMove(lastMove.exitLatch.own, WalkPurpose())", self.body("bool MovementAction::MoveTo2("))

    def test_an_unknown_map_is_noted_before_the_move(self):
        execute = self.body("bool LeaveMagmaAction::Execute")
        self.assertLess(execute.index("NoteMagmaSeenOnMap(bot->GetMapId())"), execute.index("MoveTo(bot->GetMapId(), exitX"))

    def test_the_exit_route_uses_the_slack_and_the_quiet_exit_comes_first(self):
        route = self.body("static float LeaveExitWayYd")
        self.assertIn("liquid::ExitWayYd(way, way.size(),", route)            # the run's own exit judge, over the real mesh route
        self.assertIn("LeaveLiquidNearAt(terrain, px, py, pz)", route)
        self.assertNotIn("RouteEntersMagma(", route)
        execute = self.body("bool LeaveMagmaAction::Execute")
        self.assertLess(execute.index("quietWayYd, prefer"), execute.index("wayYd, prefer, leaveRejects, leaveSkip, ai::kLeaveExitMaxQueries, exitX, exitY, exitZ, next);\n        }"))
        self.assertIn("idleMobs.Wakes(x, y)", execute)

    def test_a_move_under_way_does_not_silence_the_reaction(self):
        want = self.body("bool ai::LeaveMagmaWantedNow(")
        self.assertNotIn("FinalDestination", want)
        self.assertNotIn("wayOutUnderway", want)
        # where the rule has nothing of its own to walk, a walk the exit judge takes is kept
        party = self.body("bool LeaveMagmaAction::StepTowardsParty")
        self.assertLess(party.index("LeaveExitWayYd(bot, fin.x, fin.y, fin.z) >= 0.0f"), party.index("MoveTo("))

    def test_the_walk_that_starts_and_the_walk_under_way_are_read_the_same_way(self):
        want = self.body("bool ai::LeaveMagmaWantedNow(")
        self.assertIn("gate.walkAllowed = WalkUnderWayAllowed(ai, bot);", want)
        under_way = self.body("static bool WalkUnderWayAllowed")
        self.assertIn("MagmaOnWalk(bot, route)", under_way)
        self.assertIn("_currentSplineIdx()", under_way)                     # the points the core still walks
        self.assertIn("MagmaFollowAllowed(", under_way)
        chase = self.body("bool MovementAction::HoldMeleeChaseRoute")
        self.assertIn("MagmaOnWalk(bot, route)", chase)
        self.assertIn("magmaTurnBacks.Bars(", chase)
        follow = self.body("bool MovementAction::HoldFollowAtMagma")
        self.assertIn("MagmaOnWalk(bot, route)", follow)
        self.assertIn("magmaTurnBacks.Bars(nowMs, bot->GetMapId(), ahead)", follow)
        outdoors = self.body("bool MovementAction::HoldFollowOutOfMagma")
        self.assertIn("if (HoldFollowAtMagma(target, distance, angle))", outdoors)
        execute = self.body("bool LeaveMagmaAction::Execute")
        self.assertIn("bool const turnedBack = !latch.started;", execute)
        self.assertLess(execute.index("bool const turnedBack"), execute.index("latch.Start(nowMs)"))
        self.assertIn("magmaTurnBacks.Note(", execute)

    def test_a_re_pointed_follow_is_not_ordered_back_to_a_wet_slot(self):
        follow = self.body("bool MovementAction::HoldFollowAtMagma")
        # contact alone no longer hands the follow back (which ordered the wet slot again)
        self.assertNotIn("if (!terrain || LeaveContactAt(terrain, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()))", follow)
        self.assertIn("if (wet && engaged)\n        return true;", follow)
        self.assertIn("ai::FindDryBesideLeader(", follow)
        self.assertIn("ai::PlanFollowAtMagma(wet, engaged, slotWet, beside, refused)", follow)
        self.assertNotIn("MoveFollow(target, 0.0f", follow)              # the leader's own spot is not the goal: dry floor beside him is

    def test_the_rest_bars_ranged_chases_and_move_to_too(self):
        chase = body(self.body(CHASE_MAGMA), "if (!MagmaGuardOn(bot))", "\n    }\n")
        self.assertIn("if (rearSlot || !(distance > 0.0f))\n"
                      "            return HoldMeleeChaseRoute(chased) ? ChaseMagmaResult::Handled : ChaseMagmaResult::Allow;",
                      chase)
        self.assertIn("!MagmaRouteResting(MagmaMeshRoute(bot, chased->GetPositionX(), chased->GetPositionY(), "
                      "chased->GetPositionZ())))\n"
                      "            return ChaseMagmaResult::Allow;\n"
                      "        ai->StopMoving();\n"
                      "        return ChaseMagmaResult::Handled;", chase)
        move = self.body("bool MovementAction::MoveTo2(")
        self.assertIn("MagmaRouteResting(route)", move)
        self.assertIn("!orderedNow && !lastMove.exitLatch.own && lastMove.magmaTurnBacks.Resting(", move)

    def test_the_follow_is_reckoned_at_the_speed_he_will_move_at(self):
        follow = self.body("bool MovementAction::HoldFollowAtMagma")
        self.assertNotIn("MagmaFollowAllowed(ahead, bot->GetSpeed(MOVE_RUN)", follow)
        self.assertIn("ai::MagmaFollowSpeed(target->IsWalking(), bot->IsWalking(), bot->GetSpeed(MOVE_WALK),", follow)
        under_way = self.body("static bool WalkUnderWayAllowed")
        self.assertNotIn("GetSpeed(MOVE_RUN)", under_way)
        self.assertIn("bot->movespline->Velocity()", under_way)

    def test_every_wet_stretch_of_a_route_meets_the_resting_place(self):
        for signature, call in (("bool MovementAction::HoldFollowAtMagma", "magmaTurnBacks.Bars(nowMs, bot->GetMapId(), ahead)"),
                                ("bool MovementAction::MagmaRouteResting", "turnBacks.Bars(nowMs, bot->GetMapId(), ahead)"),
                                ("bool MovementAction::HoldMeleeChaseRoute", "magmaTurnBacks.Bars(nowMs, bot->GetMapId(), stretches)")):
            self.assertIn(call, self.body(signature), signature)

    def test_no_route_is_calculated_before_the_rest_is_asked(self):
        chase = body(self.body(CHASE_MAGMA), "if (!MagmaGuardOn(bot))", "\n    }\n")
        self.assertLess(chase.index("magmaTurnBacks.Resting("), chase.index("MagmaMeshRoute("))
        move = self.body("bool MovementAction::MoveTo2(")
        self.assertLess(move.index("magmaTurnBacks.Resting("), move.index("MagmaRouteResting(route)"))

    def test_a_rejected_exit_is_asked_again_once_a_search_runs_out(self):
        execute = self.body("bool LeaveMagmaAction::Execute")
        self.assertIn("if (next == 0)\n                leaveRejects.Clear();", execute)

    def test_the_personal_chase_wait_is_not_limited_to_instances(self):
        chase = body(self.body(CHASE_MAGMA), "if (!MagmaGuardOn(bot))", "\n    }\n")
        self.assertNotIn("if (!MagmaGuardOn(bot))\n        return ChaseMagmaResult::Allow;", chase)
        self.assertIn("return HoldMeleeChaseRoute(chased) ? ChaseMagmaResult::Handled : ChaseMagmaResult::Allow;", chase)
        hold = self.body("bool MovementAction::HoldMeleeChaseRoute")
        self.assertNotIn("!MagmaGuardOn(bot)", hold)
        self.assertIn("MagmaChaseRouteReadApplies(personal || resting, bot->GetMap()->IsDungeon(),", hold)
        # the far or hidden target's walk is held by the same check before it is handed to MoveTo
        chase_to = self.body("bool MovementAction::ChaseTo(")
        self.assertLess(chase_to.index("if (melee && HoldMeleeChaseRoute(chased))\n            return true;"),
                        chase_to.index("return MoveTo(targetPosition.GetMapId(), farX, farY, farZ);"))

    def test_fire_immune_bots_and_riders_are_exempt(self):
        want = self.body("bool ai::LeaveMagmaWantedNow(")
        self.assertIn("bot->GetVehicle()", want)
        self.assertIn("IsImmunedToDamage(SPELL_SCHOOL_MASK_FIRE)", want)

    def test_a_death_by_a_unit_is_no_liquid_round(self):
        policy = POLICY.read_text()
        self.assertIn("!r.killedByUnit.count(name)", policy)
        run = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
        self.assertIn("run.killedByUnit = std::unordered_set<std::string>(rec.killedByUnit.begin()", run)
        self.assertIn("if (cause.killerKnown && !cause.environment)\n        rec.killedByUnit.insert(member);", run)


class RoundThreePins(unittest.TestCase):
    """Round 3: the reaction lasts the whole walk, the revive hold does not stop it, the cause is known on the first tick, the waits are capped."""

    def setUp(self):
        self.movement = MOVEMENT.read_text()
        self.engine = (ROOT / "ai/playerbot/strategy/ReactionEngine.cpp").read_text()
        self.engine_h = (ROOT / "ai/playerbot/strategy/ReactionEngine.h").read_text()
        self.action_h = (ROOT / "ai/playerbot/strategy/Action.h").read_text()
        self.header = (ROOT / "ai/playerbot/strategy/actions/MovementActions.h").read_text()
        self.run = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()

    def body(self, signature, text=None):
        text = text or self.movement
        start = text.index(signature)
        return text[start:text.index("\n}\n", start)]

    def test_the_reaction_books_the_walk_and_ends_when_dry(self):
        execute = self.body("bool LeaveMagmaAction::Execute")
        self.assertIn("SetDuration(sPlayerbotAIConfig.reactDelay)", execute)     # an execution that books nothing keeps the ordinary time
        self.assertIn("SetDuration(ai::ExitBookMs(splineMs", execute)
        self.assertLess(execute.index("MoveTo(bot->GetMapId(), exitX"), execute.index("SetDuration(ai::ExitBookMs"))
        self.assertIn("virtual bool ReactionEndsEarly() const override;", self.header)
        self.assertIn("virtual bool ReactionEndsEarly() const { return false; }", self.action_h)
        self.assertIn("bool EndsEarly() const { return action ? action->ReactionEndsEarly() : false; }", self.engine_h)
        self.assertIn("if (ongoingReaction.Update(elapsed) || ongoingReaction.EndsEarly())", self.engine)
        ends = self.body("bool LeaveMagmaAction::ReactionEndsEarly")
        # a cut walk (stun, knockback, a stop from outside) ends the reaction, before the liquid is read: the rule tries again at once
        cut = "if (!bot->movespline || !bot->movespline->Initialized() || bot->movespline->Finalized())\n        return true;"
        self.assertIn(cut, ends)
        self.assertLess(ends.index(cut), ends.index("GetLiquidStatus()"))
        self.assertIn("ai::kLiquidInBits", ends)
        self.assertIn("LeaveContactAt(", ends)

    def test_the_revive_hold_does_not_stop_the_walk(self):
        ai_cpp = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        stop = ai_cpp.split("// force stop", 1)[1].split("// land after knockback/jump", 1)[0]
        self.assertRegex(stop, r"!IsJumping\(\) && !CanMove\(false, CurrentReclaimWalkPurpose\(\)\) &&"
                               r"\s+\(!ai::ExitLatchBlocks\(this, bot\) \|\| PartyReclaimHeld\(\)\)")
        purpose = self.body("PlayerbotAI::MovePurpose PlayerbotAI::CurrentReclaimWalkPurpose()", ai_cpp)
        self.assertIn("reclaimMagmaWalk_.Owns(", purpose)
        self.assertIn("return MovePurpose::Hazard;", purpose)
        for signature in ("bool LeaveMagmaAction::Execute", "bool LeaveMagmaAction::StepTowardsParty"):
            action = self.body(signature)
            self.assertLess(action.index("splineBefore = bot->movespline->GetId()"), action.index("MoveTo("))
            self.assertLess(action.index("MoveTo("), action.index("ai->NoteReclaimMagmaMove(splineBefore)"))

    def test_a_death_by_a_unit_is_known_on_the_tick_that_counts_it(self):
        peek = self.run.index("Peek(GuidKeyCompat(fallen->GetGUID()), nowMs, cause)")
        self.assertLess(self.run.index("run.killedByUnit = std::unordered_set<std::string>(rec.killedByUnit.begin()"), peek)
        self.assertLess(peek, self.run.index("DungeonRun::Tick(run, facts, dt)"))
        self.assertIn("bool Peek(std::uint64_t victim", (ROOT / "forever/src/host/run/TbRunDeathCause.h").read_text())

    def test_the_chase_wait_is_capped_and_shorter_for_a_boss(self):
        hold = self.body("bool MovementAction::HoldMeleeChaseRoute")
        self.assertIn("personalLatch.ChaseGuardOn(WorldTimer::getMSTime(), chasedIsBoss)", hold)
        self.assertIn("IsDungeonBoss() || chasedCreature->isWorldBoss()", hold)

    def test_a_run_walk_waits_for_the_exit_instead_of_replacing_it(self):
        orders = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
        drain = orders[orders.index("ai::ExitLatchBlocks(ai, bot)") - 200:]
        drain = drain[:drain.index("run::DrainQueues(")]
        self.assertIn("pending.fromRun && (pending.verb == \"move-direct\" || pending.verb == \"come\")", drain)
        self.assertIn("pending.queuedAt = now;", drain)          # delayed, never expired
        self.assertNotIn("erase", drain)                         # and never dropped


if __name__ == "__main__":
    unittest.main()
