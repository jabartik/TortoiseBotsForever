"""The stand pull's tank hold and line-of-sight pause (#1016, AiPlayerbot.DungeonRunStandPullLeash / DungeonRunStandPullLosPause): the
keys' defaults and their copy into the run's facts, the glue's sight answer (UnitFact::losKnown), the tank hold's place in the run's
tick and the host's lift (#846 LiftRunHoldInFight) that must not undo it. The pure rules are in tools/test_dungeon_run_policy.cpp."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
REACH = ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
CONFIG = (ROOT / "ai/playerbot/PlayerbotAIConfig.cpp").read_text()
CONF_DIST = (ROOT / "forever/conf/aiplayerbot.conf.dist").read_text()
FACTS = (ROOT / "forever/src/host/run/TbRunFacts.cpp").read_text()
FACTS_PURE = (ROOT / "forever/src/host/run/TbRunFactsPure.h").read_text()
ORDERS = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
RUN_ORDERS = (ROOT / "forever/src/host/run/TbRunOrders.cpp").read_text()
POLICY = (ROOT / "runtime/DungeonRunPolicy.h").read_text()
STAND_PULL = (ROOT / "ai/playerbot/policy/combat/StandPullLeashPolicy.h").read_text()


def body(text, start, end="\n}\n"):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class StandPullTankHoldWiringTest(unittest.TestCase):
    def test_the_leash_is_on_and_the_sight_pause_off_by_default_everywhere(self):
        for key, on in (("StandPullLosPause", False), ("StandPullLeash", True)):
            word = "true" if on else "false"
            self.assertIn(f'dungeonRun{key} = config.GetBoolDefault("AiPlayerbot.DungeonRun{key}", {word});', CONFIG)
            self.assertRegex(CONF_DIST, rf"(?m)^AiPlayerbot\.DungeonRun{key} = {1 if on else 0}$")

    def test_keys_reach_the_facts_every_tick(self):
        for member, key in (("standPullLosPause", "StandPullLosPause"), ("standPullLeash", "StandPullLeash")):
            self.assertIn(f"c.{member} = sPlayerbotAIConfig.dungeonRun{key};", FACTS)
            self.assertIn(f"f.{member} = c.{member};", FACTS_PURE)
            self.assertIn(f"bool {member} = {'true' if member == 'standPullLeash' else 'false'};", FACTS_PURE)  # the config struct's default is the key's

    def test_the_sight_answer_is_the_stands_and_marks_the_unit_as_asked(self):
        fn = body(FACTS_PURE, "inline std::size_t FillStandPullUnits(")
        self.assertIn("u.losStandKnown = wantLos && o.losStandRead;", fn)
        self.assertLess(fn.index("if (!o.read)"), fn.index("u.losStandKnown ="))  # an unresolved handle is no answer
        # the glue asks it from the stand's point (the plan's move row), not from the tank
        reader = FACTS[FACTS.index("DungeonRun::StandPullRowStand(rec.run)"):]
        reader = reader[:reader.index("StandPatrolsWanted")]
        self.assertIn("IsInLineOfSightCompat(c.lead->GetMap(), sightStand->x, sightStand->y, sightStand->z + 2.0f,", reader)

    def test_the_hold_ticks_after_the_leash_and_the_pull_arms_it(self):
        tick = POLICY[POLICY.index("inline std::string TickBody("):]
        self.assertLess(tick.index("StandLeashTick(r, f, dt);"), tick.index("StandTankHoldTick(r, f, dt);"))
        # the walk goes out after the body, never as an early return that skips the rest of the tick
        self.assertNotIn("if (StandTankHoldTick(", tick)
        after = POLICY.index("StandHoldWalkCommit(r, order);")
        self.assertLess(POLICY.index("order = TickBodyGuarded(r, f, dt, lines, combatForRounds);"), after)
        pull = body(POLICY, "inline void PullUnit(", "\n}\n\n// The step's pull is out")
        self.assertLess(pull.index("ArmStandLeash(r, f,"), pull.index("ArmStandTankHold(r, f,"))
        self.assertIn("StandPullNoLosCheck(r, f, u, hop, body, dt, order)", pull)
        self.assertLess(pull.index("StandPullNoLosCheck("), pull.index("HoldForShot(r, f, u, dt, order, hop)"))
        shot = pull.index('order = body || plain ? "pull "')
        self.assertLess(pull.index("StandPullNoLosCheck("), shot)
        self.assertLess(shot, pull.index("ArmStandLeash(r, f,"))
        # #1057: the run walks the tank to the point the stand's sight needs itself, and only the pause is remembered: the sight is
        # read on every attempt, never skipped from an earlier one's answer (a deferred pull judged on the read that goes out).
        check = body(POLICY, "inline bool StandPullNoLosCheck(", "\n}\n\nTB_RUN_FN ai::StandPullLeash StandLeashFor(")
        self.assertIn("float const walkX = bodyWalkHere ? r.bodyWalkX : u.stepOffX;", check)
        self.assertIn("WalkTo(r, f, walkX, walkY, walkZ, false, dt, order, kStandPullStepOffArriveYd, bodyRow)", check)
        self.assertIn("if (r.standNoLosPaused.count(u.guid))", check)
        self.assertNotIn("standNoLosSeen.insert(u.guid).second)\n        return false", check)
        self.assertIn("float const sightBound = bodyWalkHere ? stepOffBound + kStandPullStepOffArriveYd : stepOffBound;", check)
        self.assertIn("bool const sighted = u.losLead && fromStand <= sightBound;", check)

    def test_the_host_lift_keeps_the_stand_hold(self):
        lift = body(ORDERS, "void LiftRunHoldInFight(Player* bot, PlayerbotAI* ai)")
        # asked through the pure lift rule (behaviour tested in tools/test_dungeon_run_policy.cpp), only for the lead bot of a run, and only
        # once the fight and the mob on a party member are known (the run lookup is not paid by every held bot on every tick)
        self.assertIn("run::RunHoldLiftedInFightForLead(true, isRunLead, runLive, leadInCombat, mobOnPartyMember,", lift)
        self.assertIn("isRunLead && DungeonRun::StandTankHoldKeeps(runRec->run)", lift)
        self.assertLess(lift.index("GroupMemberInCombat(bot)"), lift.index("RunOf(bot)"))

    def test_the_hold_is_kept_only_while_running_and_not_released(self):
        fn = body(POLICY, "TB_RUN_FN bool StandTankHoldKeeps(const Run& r)")
        for part in ("State::Running", "r.standHoldKeeps", "!r.standHoldReleased", "r.standHoldStep == r.step"):
            self.assertIn(part, fn)

    def test_the_walk_back_carries_the_holds_token_and_keeps_the_pull_handoff(self):
        # the walk the stand hold sent is tagged in DoWalk with the hold's token ...
        walk = body(RUN_ORDERS, "OrderAnswer DoWalk(")
        self.assertIn("order == ctx.runRec->run.standHoldSentWalk", walk)
        self.assertIn("batch.Back().standHoldToken = DungeonRun::StandHoldWalkToken(ctx.runRec->run);", walk)
        # ... and the host drops it at execution when the hold is no longer the run's live one, before it resets anything
        run = body(ORDERS, "std::string RunVerb(Player* bot, PlayerbotAI* ai, Order const& o, uint32& directSleepMs)")
        self.assertIn("StandHoldWalkLiveFor(bot, o)", run)
        self.assertIn('return "fail:cancelled";', run[run.index("o.standHoldToken"):])
        self.assertLess(run.index("StandHoldWalkLiveFor(bot, o)"), run.index("ai->Reset();"))
        # the reset keeps the tank's pull handoff (current target, attack target, selection) for that walk only
        self.assertIn("keepHandoff = come.reset && o.standHoldToken && bot->IsInCombat()", run)
        self.assertLess(run.index("handoffTarget = "), run.index("ai->Reset();"))
        self.assertLess(run.index("ai->Reset();"), run.index("->Set(handoffTarget)"))
        self.assertIn("bot->SetSelection(handoffSelection)", run)
        self.assertIn("order.standHoldToken = spec.standHoldToken;", ORDERS)

    def test_the_nearest_left_unit_is_asked_for_the_stands_sight_too(self):
        fn = body(FACTS_PURE, "inline std::size_t FillStandPullUnits(")
        self.assertIn("asks.push_back(nearestLeft);", fn)
        # only the stand's sight is written for it: its patrol read and the tank's sight stay as the step read left them
        self.assertIn("if (!left)\n            u.losLead", fn)
        # #1028 put the patrol read and the lap it feeds in one guarded block: both stay as the step read left them.
        self.assertIn("if (!left)\n        {\n            u.patrols = o.ownWaypoint || o.followsWaypointLeader;\n"
                      "            u.cycleMs = o.cycleMs;", fn)

    def test_a_stale_stand_walk_neither_cancels_the_interrupt_nor_an_errand(self):
        # #1108: a queued stand walk whose hold is gone is dropped before Run, like a stale sight move: no interrupt, no errand, fail:cancelled.
        loop = body(ORDERS, "Order order = std::move(queued.queue.front());", "live->ring.Push(")
        self.assertIn("staleHoldWalk", loop)
        self.assertIn('order.verb == "come" && order.standHoldToken != 0', loop)
        self.assertIn("!StandHoldWalkLiveFor(bot, order)", loop)
        # its dropped-interrupt expression answers 0 before any other order's pending interrupt is cancelled
        drop = loop[loop.index("droppedInterrupt"):]
        self.assertLess(drop.index("staleHoldWalk"), drop.index("tactics::CancelPendingInterrupt(bot)"))
        self.assertIn("staleSightMove || staleHoldWalk || staleRetreat || staleStandReturn ? 0", drop)
        # neither errand is cancelled for it
        for errand in ("tbhost::prof::CancelOrderErrand(bot)", "tbhost::ride::CancelOrderErrand(bot)"):
            self.assertIn("!staleHoldWalk", loop[loop.index(errand) - 120:loop.index(errand)])
        # it runs nothing and keeps the word the run's answer relies on
        self.assertIn('staleHoldWalk ? "fail:cancelled"', loop)
        # the verb dispatch itself still answers a stale walk through the same check
        run = body(ORDERS, "std::string RunVerb(Player* bot, PlayerbotAI* ai, Order const& o, uint32& directSleepMs)")
        self.assertIn("StandHoldWalkLiveFor(bot, o)", run)
        self.assertIn('return "fail:cancelled";', run[run.index("o.standHoldToken"):])

    def test_the_stale_walk_check_is_the_holds_liveness_on_bot_s_run(self):
        fn = body(ORDERS, "bool StandHoldWalkLiveFor(Player* bot, Order const& o)")
        self.assertIn("run::RunRec* const holdRec = RunOf(bot);", fn)
        self.assertIn("holdRec->leader == bot->GetGUID()", fn)
        self.assertIn("DungeonRun::StandHoldWalkLive(holdRec->run, o.standHoldToken)", fn)

    def test_a_replaced_walk_is_settled_by_its_own_outcome(self):
        # #1108 follow-up: a stand walk a newer walk replaced is looked up by its own sequence's outcome, so its fail:cancelled still
        # reaches the hold; and the last walk outlives the hold (a late drop after the hold ended is no other order's refusal).
        late = body(RUN_ORDERS, "void TakeLateFailures(RunRec& rec,")
        self.assertIn("standHoldLastWalk", late)
        self.assertIn("h3::OrderOutcome(", late)
        cleared = body(POLICY, "inline void ClearStandTankHold(Run& r)\n{")
        self.assertNotIn("standHoldLastWalk", cleared)
        # a step change drops the hold but not its last walk: that walk may still be queued, and its late drop must settle as the stand's
        step_reset = body(POLICY, "TB_RUN_FN void ResetStep(Run& r)")
        self.assertNotIn("standHoldLastWalk", step_reset)

    def test_the_hold_leash_is_asked_in_both_tank_paths(self):
        # fu-holdleash: a sweeping hold's own leash on the tank, after the stand-pull hold in the tank's reach, and in the per-tick
        # supervision for a chase under way (a chase that started inside the edge ends once the unit is past it).
        reach = REACH.read_text()
        verdict = body(reach, "int ai::StandPullLeashVerdict(")
        self.assertIn("tank && HoldTankHeld(bot, target)", verdict)  # no stand pull to read
        self.assertLess(verdict.index("StandPullTankHeld(ai, bot, target, leash, facts, wx, wy, wz, &tankPack)"),
                        verdict.index("if (HoldTankHeld(bot, target))"))
        supervise = body(reach, "bool ai::StandPullLeashSupervise(")
        self.assertIn("HoldTankHeld(bot, chased);", supervise)
        self.assertLess(supervise.index("StandPullTankHeld(ai, bot, chased"), supervise.index("HoldTankHeld(bot, chased);"))

    def test_the_hold_leash_reads_the_run_and_ends_only_its_own_chase(self):
        reach = REACH.read_text()
        held = body(reach, "bool HoldTankHeld(Player* bot, Unit* target)")
        self.assertIn("PlayerbotAI::IsTank(bot, true)", held)
        self.assertIn("run::HoldLeashOfTank(bot, leash)", held)
        self.assertIn("ai::HoldTankReach(leash,", held)
        self.assertIn("target->GetPositionZ())", held)  # no victim flag: the reach reads only the target's position
        self.assertNotIn("victimOwner", held)
        # the crew bound frees ANY target inside it (an idle unit the sweep picks, a taunted one), not only one on the crew.
        self.assertIn("if (l.crewYd > 0.0f && d <= l.crewYd)", STAND_PULL)
        self.assertNotIn("victimIsPartyOrFriendlyNpc", STAND_PULL)
        self.assertNotIn("victimIsPartyOrFriendlyNpc", held)
        # only a chase of THIS target under way ends: a dodge, a follow or a run walk is left alone.
        self.assertIn("mm.GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE", held)
        self.assertIn("sServerFacade.GetChaseTarget(bot) == target", held)
        self.assertIn("mm.Clear();", held)

    def test_stand_hold_recall_key_ships_on_and_reads_live(self):
        tb = (ROOT / "forever/conf/tortoisebots.conf.dist").read_text()
        self.assertRegex(tb, r"(?m)^TortoiseBots\.Run\.StandHoldRecallSec = 6$")
        block = tb[:tb.index("TortoiseBots.Run.StandHoldRecallSec = 6")]
        block = block[block.rindex("#    TortoiseBots.Run.StandHoldRecallSec"):]
        self.assertIn(".reload config", block)
        self.assertIn("next tick", block)
        loader = (ROOT / "forever/src/host/run/TbRunTuning.cpp").read_text()
        self.assertIn('SecondsOf("TortoiseBots.Run.StandHoldRecallSec", defaults.standHoldRecallMs, 0, 20, clamped)', loader)
        tuning = (ROOT / "runtime/DungeonRunTuning.h").read_text()
        self.assertIn("std::uint32_t standHoldRecallMs = 6000;", tuning)

    def test_stand_hold_ranged_hit_key_ships_off_and_reads_live(self):
        tb = (ROOT / "forever/conf/tortoisebots.conf.dist").read_text()
        self.assertRegex(tb, r"(?m)^TortoiseBots\.Run\.StandHoldRangedHitKeep = 0$")
        block = tb[:tb.index("TortoiseBots.Run.StandHoldRangedHitKeep = 0")]
        block = block[block.rindex("#    TortoiseBots.Run.StandHoldRangedHitKeep"):]
        self.assertIn(".reload config", block)
        self.assertIn("next tick", block)
        loader = (ROOT / "forever/src/host/run/TbRunTuning.cpp").read_text()
        self.assertIn('sConfigMgr->GetBoolDefault("TortoiseBots.Run.StandHoldRangedHitKeep", defaults.standHoldRangedHitKeep, true)', loader)
        tuning = (ROOT / "runtime/DungeonRunTuning.h").read_text()
        self.assertIn("bool standHoldRangedHitKeep = false;", tuning)
        self.assertIn("Tuning().standHoldRangedHitKeep", POLICY)
        self.assertIn('static_assert(RunTuning{}.standHoldRangedHitKeep == false, "TortoiseBots.Run.StandHoldRangedHitKeep default is off")', POLICY)

    def test_the_recall_walks_a_bot_member_in_the_empty_order_slot(self):
        hold = body(POLICY, "inline void StandTankHoldTick(Run& r, const Facts& f, std::uint32_t dt)")
        self.assertIn("kStandHoldRecallDz", POLICY)
        self.assertIn("Tuning().standHoldRecallMs > 0", hold)
        self.assertIn("f.players.empty()", hold)
        self.assertIn("WalkOrder(hitMember->name, anchor->x, anchor->y, anchor->z)", hold)
        self.assertIn('event.name = "stand-pull-member-recall";', POLICY)
        commit = body(POLICY, "inline void StandHoldRecallCommit(Run& r, std::string& order)")
        self.assertIn("if (!order.empty() || r.state != State::Running || !StandTankHoldKeeps(r))", commit)
        # the recall takes the tick's one order first; it gives way only when it is the tank's turn
        self.assertLess(POLICY.index("StandHoldRecallCommit(r, order);"), POLICY.index("StandHoldWalkCommit(r, order);"))
        self.assertIn("r.standHoldRecallWentLast && !r.standHoldWalkOrder.empty() && r.standHoldWalkOrderAwayYd > kHoldReturnYd", commit)
        members = body(POLICY, "inline bool StandPullFightBackMembersTick(Run& r, const Facts& f, std::string& order)")
        self.assertIn("!r.standHoldRecallOrder.empty() && StandTankHoldKeeps(r)", members)

    def test_every_recall_field_is_cleared_on_hold_clear_and_step_reset(self):
        fields = ("standHoldRecallMs", "standHoldRecallName", "standHoldRecallWalkMs", "standHoldRecallAwayYd",
            "standHoldRecallCount", "standHoldRecallOrder", "standHoldRecallWhy", "standHoldRecallSentWalk",
            "standHoldRecallWentLast", "standHoldHitMs", "standHoldOffHitMs")
        cleared = body(POLICY, "inline void ClearStandTankHold(Run& r)\n{")
        step_reset = body(POLICY, "TB_RUN_FN void ResetStep(Run& r)")
        for f in fields:
            self.assertIn(f, cleared)
            self.assertIn(f, step_reset)

    def test_per_row_way_clearance_uses_the_row_value_and_never_widens(self):
        plan_policy = (ROOT / "ai/playerbot/DungeonPlanPolicy.h").read_text()
        self.assertIn("constexpr std::uint32_t kPlanFlagStandPullPathParam = 128;", plan_policy)
        helper = body(POLICY, "inline float StandPullPathClearYdOf(const PlanStep& s)")
        self.assertIn("std::min(static_cast<float>(s.param), kStandPullPathClearYd)", helper)
        gate = body(POLICY, "inline const UnitFact* PatrolStandPullGate(", "\n}\n\n")
        self.assertIn("float const pathClearYd = StandPullPathClearYdOf(s);", gate)
        self.assertIn("otherPathYd <= pathClearYd", gate)
        self.assertIn("StandPullOtherPatrol(r, f, *pick, clearYd, pathClearYd,", gate)
        self.assertIn("StandPullPathNeverClearLine(*other, rowMs, pathClearYd,", gate)
        self.assertNotIn("Num(kStandPullPathClearYd)", gate)
        other = body(POLICY, "inline const UnitFact* StandPullOtherPatrol(", "\n}\n")
        self.assertIn("float pathClearYd, float& path, bool& anyNearPath)", other)
        self.assertIn("StandPullPatrolNear(r, f, pull, u, clearYd, pathClearYd)", other)
        near = body(POLICY, "inline PatrolNear StandPullPatrolNear(", "\n}\n")
        # The row's way clearance, narrowed at most (#1265: the second hold), never widened.
        self.assertIn("float const wayClearYd = PatrolGateYd(r, f, u, pathClearYd);", near)
        self.assertIn("n.pathYd <= wayClearYd", near)
        self.assertIn("std::min(yd, kPatrolGateEndYd) : yd", body(POLICY, "inline float PatrolGateYd(", "\n}\n"))
        way = body(POLICY, "inline bool StandPullWayHeld(", "\n}\n")
        self.assertIn("float const pathClearYd = StandPullPathClearYdOf(*s);", way)
        self.assertIn("Num(PatrolGateYd(r, f, *other, pathClearYd)) + \" yd clear", way)
        pause = body(POLICY, "inline std::string StandPullPathNeverClearLine(", "\n}\n")
        self.assertIn("Num(pathClearYd)", pause)

    def test_stealth_bait_flag_and_wiring(self):
        plan_policy = (ROOT / "ai/playerbot/DungeonPlanPolicy.h").read_text()
        self.assertIn("constexpr std::uint32_t kPlanFlagStealthBait = 2147483648;", plan_policy)
        self.assertIn("2147483648 kPlanFlagStealthBait", plan_policy)
        mirror = (ROOT / "forever/tools/test_plan_rows_forever.py").read_text()
        self.assertIn("STEALTH_BAIT_FLAG = 2147483648", mirror)
        for field in ("baitStep", "baitArrivedMs", "baitWaitMs"):
            self.assertIn(field, POLICY)
        step_reset = body(POLICY, "TB_RUN_FN void ResetStep(Run& r)")
        for field in ("baitStep", "baitArrivedMs", "baitWaitMs"):
            self.assertIn(field, step_reset)
        self.assertIn("StealthBaitTick(", POLICY)

    def test_stealth_bait_reads_are_bait_rows_only_and_need_a_complete_read(self):
        # Host: the distance to the point and the formation member scan are read on a bait row alone, members once per read.
        self.assertIn("bool const baitRow = DungeonRun::StealthBaitRow(&step);", FACTS)
        self.assertIn("if (baitRow && o.bodyAlive)", FACTS)
        self.assertIn("else if (baitRow && o.alive && group)", FACTS)
        self.assertIn("formationMembers(std::uint32_t(group->GetLeaderSpawnId()))", FACTS)
        # Host: an own spawn not read sets the unread flag the bait reads (no formation is dead on it).
        # Only an unread spawn whose whole formation is read and left to a later row is resolved.
        self.assertIn("f.standPullOwnUnread = f.standPullOwnUnread || unresolved;", FACTS_PURE)
        self.assertIn("if (!resolved)\n                unresolved = true;", FACTS_PURE)
        # Policy: the flag is a Facts field, the death and the clock need a complete read, the engaged test joins by guid.
        self.assertIn("bool standPullOwnUnread = false;", POLICY)
        self.assertIn("if (!anyAlive && !f.standPullOwnUnread)", POLICY)
        self.assertIn("if (!f.standPullOwnRead.empty() && f.standPullOwnAlive.empty() && !f.standPullOwnUnread)", POLICY)
        self.assertIn("StealthBaitFormationOf(f, u.guid)", POLICY)

    def test_stealth_bait_is_the_row_team_only(self):
        fight = body(POLICY, "inline void FightStep(", "\n}\n")
        self.assertIn("if (StealthBaitRow(&s) && ai::StepForTeam(s, f.team))", fight)
        self.assertIn("holding the pull: ", fight)
        self.assertIn("bool const bait = StealthBaitRow(&s) && ai::StepForTeam(s, f.team)", POLICY)


    def test_body_pull_flag_and_tick_are_wired(self):
        plan_policy = (ROOT / "ai/playerbot/DungeonPlanPolicy.h").read_text()
        self.assertIn("constexpr std::uint32_t kPlanFlagStandPullBody = 536870912;", plan_policy)
        i = plan_policy.index("if ((step.flags & kPlanFlagStandPullBody) &&")
        block = plan_policy[i:i + 320]
        for part in ("step.kind != PlanStepKind::Pull", "kPlanFlagStandPull)",
                     "kPlanFlagStandPullNoWalk", "kPlanFlagStandPullFightBack"):
            self.assertIn(part, block)
        self.assertIn("inline bool StandPullBody(const Run& r, const PlanStep& s)", POLICY)
        self.assertIn("inline float StandPullStepOffYdOf(const Run& r, const PlanStep& s)", POLICY)
        self.assertIn("kBodyPullStepOffYd = 18.0f", POLICY)
        self.assertIn("kBodyPullShotWalkYd = kBodyPullStepOffYd + 2.0f", POLICY)
        fight = body(POLICY, "inline void FightStep(", "\n}\n\n")
        self.assertLess(fight.index("StandPullShotWalkBound(r, f, s, dt, order)"),
                        fight.index("BodyPullWalkTick(r, f, dt, order)"))
        reset = body(POLICY, "TB_RUN_FN void ResetStep(Run& r)")
        for field in ("bodyWalkStep", "bodyWalkGuid", "bodyWalkMs", "bodyTries", "bodyPlaceMs", "bodyScanGuid",
                      "bodyJoinPending", "bodyJoinWhy"):
            self.assertIn(field, reset)
        pull = body(POLICY, "inline void PullUnit(", "\n}\n\n// The step's pull is out")
        self.assertIn("r.bodyWalkGuid = 0;", pull)
        self.assertIn("StandLeashRoamDistance(r, f.leadX, f.leadY, f.leadZ)",
                      body(POLICY, "inline void StandLeashTick(", "\n}\n\n"))
        self.assertIn("StandLeashRoamDistance(r, leadX, leadY, leadZ)",
                      body(POLICY, "TB_RUN_FN void StandLeashPausedTick(", "\n}\n\n"))

    def test_body_pull_facts_scan_is_wired(self):
        facts = body(POLICY, "struct Facts", "\n};\n")
        self.assertIn("std::vector<StandPackReach> bodyPullReach;", facts)
        self.assertIn("std::uint64_t bodyPullReachFor = 0;", facts)
        start = FACTS.index("if (rec.run.bodyScanGuid")
        block = FACTS[start:FACTS.index("#1043 f3", start)]
        # The scan reads the stored step-off point the claim made, whatever the claimed unit does (a crossing patrol may have
        # left the band): no gate on the unit's own stepOffKnown, and the handle only picks the skip.
        self.assertIn("ReadRunnerPacksImpl(c.lead, haveSkip ? skip : ObjectGuid(), rec.run.bodyScanX, rec.run.bodyScanY,", block)
        self.assertIn("rec.run.bodyScanZ, DungeonRun::kBodyPullScanYd, packs))", block)
        self.assertIn("c.state->handles.Resolve(rec.run.bodyScanGuid, skip)", block)
        self.assertNotIn("stepOffKnown", block)
        self.assertNotIn("scanUnit", block)
        self.assertIn("DungeonRun::kBodyPullScanYd", block)
        self.assertIn("if (p.inert || p.evading)", block)
        self.assertIn("f.bodyPullReachFor = rec.run.bodyScanGuid;", block)
        # Both patrol sources feed reach.patrols (the stand rule): its own waypoint path or a distinct living waypoint leader.
        self.assertIn("ObjectAccessor::GetCreature(*c.lead, p.guid)", block)
        self.assertIn("WalksWaypointPath(creature)", block)
        self.assertIn("leader != creature && leader->IsAlive() && WalksWaypointPath(leader)", block)
        self.assertIn("reach.patrols = ownWaypoint || followsWaypointLeader;", block)
        self.assertIn("TankWalkOrder", POLICY)
        self.assertIn("StandFightBackPartyNotAtFight", POLICY)
        self.assertIn("BodyPullPartyAtFight", POLICY)
        self.assertLess(block.index("if (ReadRunnerPacksImpl(c.lead"), block.index("f.bodyPullReachFor = rec.run.bodyScanGuid;"))

    def test_body_pull_walks_are_tank_only_and_host_route_checked(self):
        self.assertIn("inline std::string TankWalkOrder(const Facts& f, float x, float y, float z)", POLICY)
        check = body(POLICY, "inline bool StandPullNoLosCheck(", "\n}\n\nTB_RUN_FN ai::StandPullLeash StandLeashFor(")
        self.assertIn("kStandPullStepOffArriveYd, bodyRow)", check)
        walk = POLICY[POLICY.index("inline bool BodyPullWalkTick("):]
        self.assertIn("order = TankWalkOrder(f, stand->x, stand->y, stand->z);", walk)
        # A scan with no walk yet is the scan's tick, and the walk out of the band goes to the stored point; the recall is for walks only.
        self.assertIn("return BodyPullScanTick(r, f, dt, order);", walk)
        self.assertIn("WalkTo(r, f, r.bodyWalkX, r.bodyWalkY, r.bodyWalkZ, false, dt, order, kStandPullStepOffArriveYd, true)", walk)
        self.assertIn("std::uint64_t const unitGuid = r.bodyWalkGuid;", walk)
        self.assertNotIn("std::uint64_t const unitGuid = r.bodyWalkGuid ? r.bodyWalkGuid : r.bodyScanGuid;", walk)
        gate = body(POLICY, "inline const UnitFact* PatrolStandPullGate(", "\n}\n\n")
        self.assertIn("bool const bodyRow = StandPullBody(r, s);", gate)
        self.assertIn("WalkTo(r, f, st->x, st->y, st->z, false, dt, order, kArriveYd, bodyRow)", gate)
        i = RUN_ORDERS.index("OrderAnswer DoWalk(")
        do_walk = RUN_ORDERS[i:RUN_ORDERS.index("OrderAnswer DoRescueMember(", i)]
        self.assertIn("walkRun->bodyWalkGuid != 0 && walkRun->bodyWalkStep == walkRun->step", do_walk)
        self.assertIn("corpseWalk || bodyWalk", do_walk)
        self.assertIn("ReadRunnerPacks(bot, ObjectGuid()", do_walk)
        self.assertIn("passes a live, unpulled pack", do_walk)
        # the row's OWN creatures only (resolved handles of Run::bodyRowGuids), never every creature of the row's entries
        self.assertIn("!pack.inert && !pack.evading && !rowOwn(pack.guid)", do_walk)
        self.assertIn("walkRun->bodyRowGuids", do_walk)
        self.assertNotIn("rowEntry", do_walk)
        # the firing-stand return token rides the tank-only walk as it rides a move
        self.assertIn("batch.Back().standReturnToken = ctx.standReturnToken;", do_walk)
        # route read centres are at most 10 yd apart so the full aggro reach round every route point is read
        self.assertIn("constexpr float kRouteReadStepYd = 10.0f;", RUN_ORDERS)
        self.assertIn("kRouteReadStepYd", do_walk)
        self.assertIn("bool evading = false;", FACTS and (ROOT / "forever/src/host/run/TbRunFacts.h").read_text())
        self.assertIn("fact.evading = p.evading;", FACTS)

    def test_body_pull_r4_fixes_are_wired(self):
        check = body(POLICY, "inline bool StandPullNoLosCheck(", "\n}\n\nTB_RUN_FN ai::StandPullLeash StandLeashFor(")
        # Round 5 (finding 2): a member parks only by a stay at the fight point (not by the bare staying flag)
        self.assertIn("PullManaGateHold(r, f, dt, order)", body(POLICY, "inline bool BodyPullScanTick(Run& r, const Facts& f, std::uint32_t dt, std::string& order)\n{", "\n}\n\n"))
        self.assertIn("BodyPullPartyHold(r, f, *st, *fight, dt, order)", check)
        self.assertIn("StandFightBackStayAtFightPoint(m, st, fight)", body(POLICY, "inline bool BodyPullPartyHold(", "\n}\n\n"))
        # The healer-mana gate runs on the claim's stored point in the scan tick, before the walk starts (and while it holds, the claim
        # stays and no scan clock runs).
        scan = body(POLICY, "inline bool BodyPullScanTick(Run& r, const Facts& f, std::uint32_t dt, std::string& order)\n{", "\n}\n\n")
        self.assertIn("PullManaGateHold(r, f, dt, order)", scan)
        self.assertLess(scan.index("PullManaGateHold(r, f, dt, order)"), scan.index("BodyPullStartWalk(r, f, *u, unit, *st, *fight);"))
        self.assertIn("r.bodyWalkGuid = u.guid;", body(POLICY, "inline void BodyPullStartWalk(", "\n}\n\n"))
        self.assertIn('m.staying = memberAi && memberAi->HasStrategy("stay"', FACTS)
        sup = body(ORDERS, "void SuperviseStandReturnHold(Player* bot, PlayerbotAI* ai)")
        # Round 5 (finding 1): the claim is decided by the pure supervisor; a bot in combat keeps it (KeepForCombat).
        self.assertIn("run::SuperviseStandReturnHold(false, bodyRow, ai->RunHoldActive(), bot->IsInCombat())", sup)
        commit = body(POLICY, "inline void BodyPullOrderCommit(")
        self.assertIn("r.standReturnSerial", commit)


if __name__ == "__main__":
    unittest.main()
