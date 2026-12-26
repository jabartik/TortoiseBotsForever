#!/usr/bin/env python3
"""Wiring pins for TortoiseBots.Run.FollowShutDoorWaitSec (default 30; 0 = off = the base).

Pure rules: tools/test_follow_shut_door_wait_policy.cpp; the follow path with the run, executed:
tools/test_follow_shut_door_wait_tick.cpp. Pinned here: what only the host can do. The key is read first, only a
bot-led five-man run asks and the lead bot never does; the follow, the leader-follow and the formation station walk
ask before they move; the policy controls when to search; the run reads the wait into its facts and writes
one `gate-wait` event per wait.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.FollowShutDoorWaitSec"
REACH = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
FOLLOW = "ai/playerbot/strategy/actions/FollowActions.cpp"
MOVES = "ai/playerbot/strategy/actions/MovementActions.cpp"
FACADE = "ai/playerbot/ServerFacade.cpp"
ORDERS = "forever/src/host/TbOrders.cpp"
FACTS = "forever/src/host/run/TbRunFacts.cpp"
RUN = "forever/src/host/run/TbRun.cpp"
POLICY = "runtime/DungeonRunPolicy.h"
PURE = "runtime/FollowShutDoorWaitPolicy.h"
TUNING = "forever/src/host/run/TbRunTuning.cpp"
TUNING_H = "forever/src/host/run/TbRunTuning.h"


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def function_body(source, signature_regex):
    m = re.search(signature_regex, source)
    assert m, "function not found: %s" % signature_regex
    start = source.index("{", m.end() - 1 if source[m.end() - 1] == "{" else m.end())
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class KeyAndDocs(unittest.TestCase):
    def test_key_default_thirty_and_docs(self):
        tuning = read(TUNING)
        self.assertIn('sConfigMgr->GetIntDefault("TortoiseBots.Run.FollowShutDoorWaitSec", 30, true), 0, 600', tuning)
        self.assertIn("int FollowShutDoorWaitSec()", read(TUNING_H))
        conf = read("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 30$")
        self.assertIn(f"#    {KEY}", conf)
        docs = read("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `30` |", docs)
        leader = read("docs/play/dungeon-run-leader.md")
        self.assertIn("| `FollowShutDoorWaitSec` | `30` | 0-600 |", leader)
        defaults = read("forever/tools/test_shipped_defaults.py")
        self.assertIn(f"'{KEY}': '30'", defaults)
        self.assertNotIn(f"'{KEY}'", defaults[defaults.index("UNPROVEN = ("):defaults.index("NEEDED_OFF = {")])
        changelog = read("CHANGELOG.md")
        section = changelog.split("\n### Dungeons\n", 1)[1].split("\n### ", 1)[0]
        line = next((l for l in section.splitlines() if KEY in l), None)
        self.assertIsNotNone(line)
        self.assertLessEqual(len(line), 250)
        for text in (conf, docs, leader, changelog):
            self.assertNotIn("/home/", text)
            self.assertNotIn("runner=", text)


class BotLedOnly(unittest.TestCase):
    def test_the_leash_edge_walk_keeps_its_plain_name_outside_a_bot_led_run(self):
        follow = read("ai/playerbot/strategy/actions/FollowActions.cpp")
        self.assertIn("if (TortoiseBots::run::tuning::FollowShutDoorWaitSec() > 0 && !bot->GetMap()->IsRaid() &&\n"
                      "                TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed)", follow)


class PureAndTests(unittest.TestCase):
    def test_a_walk_round_with_no_safe_step_waits_without_sending(self):
        policy = read(PURE)
        self.assertIn("if (way.size() < 2 && !arrived)\n        return false;", policy)
        table = read("tools/test_follow_shut_door_wait_policy.cpp")
        test = function_body(table, r"void TestTheWalkRoundStopsBeforeAPack\(")
        self.assertIn("CHECK(!other.roundSend && other.round.empty());", test)
        self.assertIn("CHECK(!HoldsWalkBack(other,", test)

    def test_header_and_tests(self):
        policy = read(PURE)
        for needle in ("kSampleMs = 250", "kReachYd = 12.0f", "kAheadYd = 8.0f", "kStopShortYd = 3.0f",
                       "kNearCheckYd = 40.0f", "kRouteEveryMs = 1000"):
            self.assertIn(needle, policy)
        table = read("tools/test_follow_shut_door_wait_policy.cpp")
        self.assertIn('#include "../runtime/FollowShutDoorWaitPolicy.h"', table)
        tick = read("tools/test_follow_shut_door_wait_tick.cpp")
        for needle in ("Door::BeforeFollow(", "Door::Net(", "Tick(r, f)"):
            self.assertIn(needle, tick)


class Glue(unittest.TestCase):
    def test_refused_return_keeps_retrying_the_trail_when_follow_cannot_act(self):
        read_wait = function_body(read(REACH), r"void NoteRunWalkWait\([^;]+\)\s*\{")
        self.assertIn("WaitForRefusedReturn(", read_wait)
        judge = function_body(read(PURE), r"bool JudgeWay\(")
        self.assertIn("e.refusedReturn", judge)
        self.assertLess(judge.index("e.refusedReturn"), judge.index("world.WayToLead()"))

    def test_open_door_tries_the_strict_round_before_releasing_the_wait(self):
        reconcile = function_body(read(PURE), r"bool Reconcile\(")
        opening = reconcile[reconcile.index("if (!world.Shut(e.spot)"):]
        self.assertIn("if (!(refused && active))", opening)
        opening = opening[:opening.index("Why::Open")]
        self.assertIn("if (e.waiting && e.refusedReturn && !active)", opening)
        self.assertIn("WalkRoundAt(memory, member, e.spot, gate.waitMs, nowMs, world, out, false, true)", opening)

    def test_round_search_requires_a_complete_path_to_the_point(self):
        reach = read(REACH)
        path = function_body(reach, r"std::vector<FollowDoorWait::Point> RoundPathTo\(")
        for flag in ("NORMAL", "NOPATH", "INCOMPLETE", "SHORTCUT", "NOT_USING_PATH", "FARFROMPOLY_END"):
            self.assertIn("PATHFIND_" + flag, path)
        for check in ("PathGenerator path(bot)", "PathCalculateCompat(", "PathActualEndCompat(", "1.5f"):
            self.assertIn(check, path)
        self.assertNotIn("GetPathTo(", path)

    def test_a_target_turn_leaves_a_running_round_outside_combat(self):
        facing = function_body(read(FACADE), r"void ServerFacade::SetFacingTo\(Unit\* unit, float angle, bool force\)")
        self.assertRegex(facing, r"if \(ai::FollowShutDoorKeepsFacing\(unit->ToPlayer\(\)\)\)\s*return;")
        self.assertLess(facing.index("FollowShutDoorKeepsFacing("), facing.index("unit->SetFacingTo("))
        keeps = function_body(read(REACH), r"bool ai::FollowShutDoorKeepsFacing\(Player\* bot\)")
        self.assertIn("FollowDoorInFight(bot)", keeps)
        self.assertIn("FollowDoorRoundRunning(bot, door)", keeps)

    def test_ordinary_walks_yield_to_running_and_pending_rounds(self):
        position = "ai/playerbot/strategy/actions/PositionAction.cpp"
        guard = r"if \((?:ai::)?FollowShutDoorRoundHasPriority\(ai, bot\)\)\s*return (?:true|false);"
        for source, signature, next_step in (
            (position, r"bool ai::StayWalkDueNow\(", "CollectDamagingDynObjHazards("),
            (FOLLOW, r"bool FollowAction::ExecuteFollow\(", "FollowShutDoorWaitBeforeFollow("),
            (FOLLOW, r"bool ReachLeaderFightAction::Execute\(", "TrySwimApproach("),
            (FOLLOW, r"bool FormationStationAction::Execute\(", "ai->StopMoving("),
        ):
            with self.subTest(action=signature):
                body = function_body(read(source), signature)
                self.assertRegex(body[:body.index(next_step)], guard)
        priority = function_body(read(REACH), r"bool ai::FollowShutDoorRoundHasPriority\(")
        for check in ("RoundPending(door)", "door.roundSplineId", "FollowDoorShut(", "FollowDoorWait::Free(",
                      "FollowDoorFightAllowsRound(", "roundTeleportGeneration", "stayWalk.doorRound"):
            self.assertIn(check, priority)

    def test_run_time_limit_ends_a_paused_round(self):
        run = read(RUN)
        self.assertRegex(run, r"if \(run.state != State::Done && DungeonRun::RunTimeLimitReached\([^\n]+\)\)\n"
                              r"\s+StopRun\(rec, nowMs, DungeonRun::RunTimeLimitNote\(maxMinutes\)\);")
        stop = function_body(run, r"StopOutcome StopRun\(RunRec& rec,")
        self.assertIn("Finish(rec,", stop)
        finish = function_body(run, r"uint32 Finish\(RunRec& rec,")
        self.assertIn("ai::FollowShutDoorEndRun(bot)", finish)

    def test_door_wait_end_uses_the_wait_clock(self):
        end = function_body(read(REACH), r"std::vector<std::string> ai::FollowShutDoorEndRun\(")
        self.assertIn("WorldTimer::getMSTime()", end)
        self.assertIn("ai::FollowShutDoorEndRun(bot)", read(RUN))

    def test_a_raise_stop_has_a_separate_refusal_marker(self):
        policy = read(POLICY)
        raise_walk = function_body(policy, r"inline bool RaisedWalkTick\(")
        self.assertIn("w.order.clear()", raise_walk)
        self.assertNotIn('order = w.order = "stay"', raise_walk)

    def test_shut_gate_blocks_pull_before_accounting(self):
        policy = read(POLICY)
        pull = function_body(policy, r"inline void PullUnit\(")
        self.assertIn("GateBlocksPull(", pull[:pull.index("++tries")])
        fight = function_body(policy, r"inline void FightStep\(")
        self.assertIn("GateBlocksPull(", fight[:fight.index("++r.fruitlessPulls")])

    def test_disabled_keys_still_clear_existing_waits(self):
        net = function_body(read(REACH), r"void ai::FollowShutDoorWaitNet\(")
        self.assertIn("disabled ? FollowDoorWait::Why::Disabled", net)
        self.assertIn("FollowDoorWait::StandDown(", net)

    def test_lead_veto_expiry_is_quiet(self):
        wait = function_body(read(REACH), r"void NoteRunWalkWait\([^;]+?\)\s*\{")
        self.assertIn("bot->GetGUID() != TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot)", wait)
        self.assertIn("ended, yd, reportExpiry", wait)

    def test_formation_goal_reaches_the_wait_policy(self):
        before = function_body(read(REACH), r"bool ai::FollowShutDoorWaitBeforeFollow\(")
        self.assertIn("world, ended, goal", before)
        self.assertIn("e.goal ? world.PathTo(*e.goal) : world.WayToLead()", read(PURE))

    def test_key_zero_skips_new_waits_and_lead_never_asks(self):
        reach = read(REACH)
        before = function_body(reach, r"bool ai::FollowShutDoorWaitBeforeFollow\(PlayerbotAI\* ai, Player\* bot, float x, float y, float z\)\s*\{")
        net = function_body(reach, r"void ai::FollowShutDoorWaitNet\(PlayerbotAI\* ai, Player\* bot\)\s*\{")
        wait_of = function_body(reach, r"bool ai::FollowShutDoorWaitOf\(Player\* bot, TortoiseBots::DoorWatch::NearDoor\* spot\)\s*\{")
        gate = function_body(reach, r"FollowDoorWait::Gate FollowDoorGateOf\(Player\* bot, std::int32_t sec\)\s*\{")
        out_of = function_body(reach, r"bool ai::FollowShutDoorShutOutOf\(Player\* bot, "
                                      r"TortoiseBots::DoorWatch::NearDoor\* spot\)\s*\{")
        for body in (before, wait_of, out_of):
            key = body.index("FollowShutDoorWaitSec()")
            state = body.index("FollowDoorMemoryOf")
            self.assertLess(key, state)
            self.assertIn("return", body[key:state])
        self.assertIn("FollowDoorWait::BeforeFollow(", before)
        self.assertIn("FollowDoorWait::Net(", net)
        self.assertIn("!FollowDoorWait::RoundPending(", wait_of)
        self.assertNotIn("GetPathTo", before + net)
        # A gate that shuts under a walk: the follow reads the list of every door and asks each door itself.
        world = reach[reach.index("struct FollowDoorWorld"):reach.index("void FollowDoorStop(")]
        self.assertIn("BotCommands::RunNearGates(bot)", world)
        self.assertNotIn("RunNearShutDoors", world)
        watch = read("forever/src/host/run/TbRunDoorWatch.cpp")
        gates = function_body(watch, r"void CollectMapGates\(Map\* map, std::vector<DoorWatch::NearDoor>& out\)\s*\{")
        self.assertNotIn("ShutWithModel", gates)
        self.assertIn("if (tuning::FollowShutDoorWaitSec() > 0 ||", watch)
        self.assertIn("movespline->_Spline()", reach)
        self.assertIn("RunRoleOf(bot) != ai::OwnerRunRole::BotLed", gate)
        self.assertIn("BotLedRunLeadOfParty(bot)", gate)
        self.assertIn("lead == bot->GetGUID()", gate)
        self.assertIn("IsDungeon()", gate)
        self.assertIn("IsRaid()", gate)
        self.assertIn("isRaidGroup()", gate)

    def test_hooks(self):
        follow = read(FOLLOW)
        moves = read(MOVES)
        self.assertIn("ai::FollowShutDoorWaitBeforeFollow(ai, bot, destX, destY, destZ)", follow)
        self.assertIn("ai::FollowShutDoorWaitBeforeFollow(ai, bot, destX, destY, destZ)", moves)
        self.assertIn("ai::FollowShutDoorWalkScope const doorWalk(ai, bot);", moves)
        station = function_body(follow, r"bool FormationStationAction::Execute\(Event& event\)\s*\{")
        ask = station.index("ai::FollowShutDoorWaitBeforeFollow(ai, bot, memory.slotX, memory.slotY, memory.slotZ)")
        self.assertLess(ask, station.index("MoveTo(memory.slotMap"))
        self.assertIn('std::strcmp(castCancelSite, "move_follow") == 0', moves)
        self.assertIn("followShutDoor.pointSplineId = bot->movespline->GetId()", moves)
        orders = read(ORDERS)
        self.assertLess(orders.index("ai::SideRoomNet(ai, bot)"), orders.index("ai::FollowShutDoorWaitNet(ai, bot)"))

    def test_the_runs_own_walks_back_ask_before_they_move(self):
        """TortoiseBots.Run.OwnStepsShutDoors: the fight tether and the stand-pull leash, not through a shut door."""
        self.assertIn("return tbhost::livekeys::Get().ownStepsShutDoors;",
                      function_body(read(TUNING), r"bool OwnStepsShutDoorsOn\(\)"))
        self.assertIn('k.ownStepsShutDoors = flag("TortoiseBots.Run.OwnStepsShutDoors", true);',
                      read("forever/src/host/TbLiveKeys.cpp"))
        orders = read(ORDERS)
        for signature, walks in ((r"bool SuperviseStandLeash\(", 2), (r"void SuperviseFightTether\(", 1)):
            body = function_body(orders, signature)
            self.assertEqual(body.count("RunDoorPoint("), walks)
            self.assertNotIn("MovePointCompat(", body)
        tether = function_body(orders, r"void SuperviseFightTether\(")
        self.assertIn("ai::FightTetherWalkHeld(bot);", tether)
        live = function_body(read(REACH), r"void ai::RunWalkDoorNet\(")
        self.assertIn("Running(true)", live)
        self.assertIn("ai::FightTetherWalkHeld(bot);", live)

    def test_the_own_step_veto_has_the_waits_end(self):
        """TortoiseBots.Run.OwnStepsShutDoors: the refusal runs on the wait's clock; the net keeps it for the lead bot."""
        reach = read(REACH)
        veto = function_body(reach, r"static bool RunRouteDoorVetoed\(")
        wait = function_body(reach, r"void NoteRunWalkWait\([^;]+?\)\s*\{")
        self.assertLess(wait.index("FollowDoorWait::WalkRoundAt("), wait.index("FollowDoorWait::VetoHolds("))
        self.assertIn("FollowDoorNotes(bot, ended)", wait)
        self.assertIn("FollowDoorWait::DistanceToDoor(", wait)
        own_step = function_body(reach, r"bool ai::OwnStepShutDoorVetoed\(")
        self.assertIn("return RunRouteDoorVetoed(ai, bot, route, action, recover);", own_step)
        self.assertRegex(veto, r"NoteRunRouteDoorVeto\(ai, bot, \*spot, action, recover\);\s*return true;")
        note = function_body(reach, r"void NoteRunRouteDoorVeto\(")
        self.assertRegex(note, r"if \(recover\)\s*NoteRunWalkWait\(ai, bot, spot, action, nowMs\);")
        net = function_body(reach, r"void ai::FollowShutDoorWaitNet\(PlayerbotAI\* ai, Player\* bot\)\s*\{")
        self.assertIn("disabled && door.state.entries.empty()", net)
        self.assertIn("FollowDoorWait::StandDown(", net)
        self.assertNotIn("FollowDoorWait::EndAll(", net)

    def test_the_follow_scan_uses_the_door_box_for_the_free_zone(self):
        policy = read(PURE)
        doors = function_body(policy, r"std::vector<DoorWatch::NearDoor> DoorsWithin\(")
        self.assertIn("Asked(it->second, nowMs, DistanceToDoor(self, door))", doors)

    def test_the_station_walk_asks_the_wait_before_the_veto(self):
        """A vetoed station walk must not skip the wait: the member would stand at the shut gate with no clock and no event."""
        body = function_body(read("ai/playerbot/strategy/actions/FollowActions.cpp"),
                             r"bool FormationStationAction::Execute\(Event& event\)\s*\{")
        self.assertLess(body.index("ai::FollowShutDoorWaitBeforeFollow("), body.index("ai::OwnStepShutDoorPathVetoed("))

    def test_a_player_leading_the_party_keeps_the_gate_wait(self):
        """A bound player may lead the party of a bot-led run: the gate wait finds that run; a player-led run stays out."""
        gate = function_body(read(REACH), r"FollowDoorWait::Gate FollowDoorGateOf\(Player\* bot, std::int32_t sec\)\s*\{")
        self.assertIn("BotCommands::BotLedRunLeadOfParty(bot)", gate)
        self.assertIn("return run::BotLedRunLeadOfParty(bot);", read("forever/src/host/TbHostOwnership.cpp"))
        body = function_body(read("forever/src/host/run/TbRun.cpp"), r"ObjectGuid BotLedRunLeadOfParty\(Player\* bot\)\s*\{")
        self.assertIn("RunOfGroupLeader(group->GetLeaderGUID())", body)
        self.assertIn("!Ended(*rec) && !IsPlayerLed(*rec)", body)

    def test_the_walk_round_on_the_leads_track(self):
        """The track is the run's own gate trail; the walk on it asks no path, and the lead bot has none for himself."""
        reach = read(REACH)
        world = reach[reach.index("struct FollowDoorWorld"):reach.index("void FollowDoorStop(")]
        track = world[world.index("LeadTrack() const"):world.index("bool Walkable(")]
        self.assertIn("BotCommands::RunLeadTrail(bot)", track)
        self.assertIn("lead == bot ||", track)
        walk = function_body(reach,
                             r"void FollowDoorWalkRound\(PlayerbotAI\* ai, Player\* bot, FollowDoorWait::Memory& door,")
        spline = function_body(reach,
                               r"void FollowDoorLaunchRound\(PlayerbotAI\* ai, Player\* bot, FollowDoorWait::Memory& door,")
        self.assertIn("init.MovebyPath(points);", spline)
        self.assertIn("init.Launch();", spline)
        # No path through it stops a motion and launches in one call: the stop's idle init would end the walk.
        self.assertNotIn("FollowDoorLaunchRound(", walk)
        self.assertIn("door.roundStopMs = GameTime::GetGameTimeMS();", walk)
        walking = world[world.index("bool Walkable("):world.index("std::vector<FollowDoorWait::Point> Running(")]
        for body in (track, walk, spline, walking):
            self.assertNotIn("GetPathTo", body)
            self.assertNotIn("MOVE_PATHFINDING", body)
        box = world[world.index("float BoxYd("):world.index("std::size_t SafePoints(")]
        self.assertIn("go->m_model->getBounds()", box)
        self.assertIn("cache.find(key)", box)
        safe = world[world.index("std::size_t SafePoints("):world.index("std::vector<FollowDoorWait::Point> Running(")]
        for needle in ("ai::ClearOfIdleStepsOn(bot)", "ai::CollisionIdlePacksRead(botAi, bot, packs)",
                       "ai::HunterStepOutPackAllowed(", "ai::FormationPackSeen(",
                       "ai::SideRoomRouteRefused(botAi, bot, path)"):
            self.assertIn(needle, safe)
        run = read(RUN)
        self.assertIn("NoteLeadTrail(rec);", run)
        self.assertIn("DungeonRun::GateTrailNote(rec.run,", run)
        self.assertIn("ai::FollowShutDoorLeadBack(bot, spot, DungeonRun::kGateWaitBackYd,", read(FACTS))

    def test_an_interrupted_round_retries_after_ordinary_orders(self):
        brain = read("forever/src/host/TbEngineBrain.cpp")
        tick = function_body(brain, r"void Tick\(Brain\* brain, uint32 diff\)\s*\{")
        self.assertIn("ai::FollowShutDoorRetryRound(", tick)
        self.assertLess(tick.index("brain->ai->UpdateAI(diff, false);"), tick.index("ai::FollowShutDoorRetryRound("))
        retry = function_body(read(REACH), r"void ai::FollowShutDoorRetryRound\(PlayerbotAI\* ai, Player\* bot\)")
        for needle in ("IDLE_MOTION_TYPE", "bot->IsStopped()", "movespline->Finalized()", "FollowDoorUpdateRound(",
                       "FollowDoorInFight(bot)", "GetTransitionGeneration()", "GetMapId()", "GetInstanceId()",
                       "ai->CanMove()", "IsNonMeleeSpellCast(", "FollowDoorWait::DecideRoundRetry(",
                       "UNIT_STATE_ROOT", "UNIT_STATE_STUNNED", "UNIT_STATE_FLEEING", "UNIT_STATE_CONFUSED"):
            self.assertIn(needle, retry)
        self.assertNotIn("FollowDoorWalkRound(", retry)
        self.assertIn("facts.sameTeleport = ai->GetTransitionGeneration() == door.roundTeleportGeneration;", retry)
        update = function_body(read(REACH), r"void FollowDoorUpdateRound\(")
        self.assertIn("FollowDoorWait::TrackRound(", update)
        running = function_body(read(REACH), r"bool FollowDoorRoundRunning\(")
        self.assertIn("bot->movespline->GetId() == door.roundSplineId", running)
        self.assertLess(retry.index("FollowDoorWait::RoundStillNeeded("), retry.index("FollowDoorWait::RejoinRound("))
        self.assertLess(retry.index("FollowDoorWait::RejoinRound("), retry.index("FollowDoorLaunchRound("))
        rejoin = function_body(read(PURE), r"bool RejoinRound\(")
        self.assertIn("WayRound(", rejoin)
        self.assertIn("RoundStartSafe(", rejoin)
        self.assertIn("FollowDoorWait::ForgetRound(door,", retry)

    def test_launch_starts_the_running_route_check_clock(self):
        launch = function_body(read(REACH), r"void FollowDoorLaunchRound\(")
        self.assertIn("FollowDoorWait::RoundLaunched(door, bot->movespline->GetId(), nowMs);", launch)
        recorded = function_body(read(PURE), r"void RoundLaunched\(")
        self.assertIn("memory.routeMs = nowMs ? nowMs : 1;", recorded)

    def test_a_round_chosen_before_combat_can_retry_for_a_target_behind_its_door(self):
        reach = read(REACH)
        retry = function_body(reach, r"void ai::FollowShutDoorRetryRound\(")
        self.assertFalse("roundInFight" in read(PURE) + retry)
        fight = function_body(reach, r"bool FollowDoorFightAllowsRound\(")
        self.assertIn("OwnStepDoorCrossed(", fight)
        self.assertIn('GetValue<Unit*>("current target")->Get()', fight)
        self.assertIn("behindDoor(target ? target : victim)", fight)
        self.assertIn('behindDoor(context->GetValue<Unit*>("party member to heal")->Get())', fight)
        self.assertIn("FollowDoorFightAllowsRound(ai, bot, door.roundSpot)", retry)

    def test_a_near_side_enemy_has_priority_over_a_round(self):
        reach = read(REACH)
        retry = function_body(reach, r"void ai::FollowShutDoorRetryRound\(")
        self.assertRegex(retry, r"if \(\(stop \|\| retry == FollowDoorWait::RoundRetry::Launch\) && fighting &&\s+"
                                r"!FollowDoorFightAllowsRound\(ai, bot, door\.roundSpot\)\)\s+return;")
        gate = retry.index("FollowDoorFightAllowsRound(")
        self.assertLess(gate, retry.index("FollowDoorStop("))
        self.assertLess(gate, retry.index("FollowDoorLaunchRound("))
        fight = function_body(reach, r"bool FollowDoorFightAllowsRound\(")
        self.assertIn("bot->IsWithinMeleeRange(unit) && !behindDoor(unit)", fight)
        self.assertRegex(fight, r"if \(enemyInReach\(target\) \|\| enemyInReach\(victim\)\)\s+return false;")
        self.assertRegex(fight, r"GetPvECombatRefs\(\)\)\s+if \(ref && enemyInReach\(ref->GetOther\(bot\)\)\)\s+return false;")
        self.assertRegex(fight, r"for \(Unit\* attacker : bot->getAttackers\(\)\)\s+"
                                r"if \(present\(attacker\) && !behindDoor\(attacker\)\)\s+return false;")

    def test_a_round_clock_restarts_on_arrival_or_follower_progress(self):
        walk = function_body(read(PURE), r"bool WalkRoundAt\([^;{]+\)\s*\{")
        self.assertIn("bool const progress = arrived ||", walk)
        self.assertIn("Yd(e.markSelf, self) >= kRoundProgressYd", walk)
        self.assertRegex(walk, r"if \(way.size\(\) < 2 && !arrived\)\s+return false;")
        self.assertLess(walk.index("if (progress)"), walk.index("e.startMs = e.pausedMs.value_or(nowMs);"))
        self.assertIn("e.markSelf = self;", walk)

    def test_an_unending_fight_has_a_shared_pause_budget(self):
        policy = read(PURE)
        clock = function_body(policy, r"inline void PauseRoundClock\(")
        self.assertIn("waitMs", clock)
        self.assertIn("e.fightPauseMs", clock)
        reconcile = function_body(policy, r"bool Reconcile\(")
        self.assertIn("PauseRoundClock(e, nowMs, gate.waitMs", reconcile)
        self.assertIn("Why::TimeUp", reconcile)

    def test_patrol_on_the_running_round_queues_a_safe_retry(self):
        net = function_body(read(PURE), r"Action Net\(")
        self.assertIn("RunningRoundUnsafe(memory, world)", net)
        action = function_body(read(REACH), r"void ai::FollowShutDoorWaitNet\(")
        self.assertIn("Action::StopRound", action)
        self.assertIn('"unsafe way"', action)
        self.assertIn("roundLaunch = true", action)

    def test_shadowfang_pending_retry_holds_follow_during_combat(self):
        before = function_body(read(PURE), r"Action BeforeFollow\(")
        self.assertRegex(before, r"if \(\(RoundPending\(memory\) \|\| memory\.roundSplineId\)[^{}]*?\n\s*return Action::WalkRound;")
        note = function_body(read(REACH), r"std::string FollowDoorRoundNote\(")
        for field in ("roundSplineId", "roundStart", "roundStartedMs", "replacedBy"):
            self.assertIn(field, note)
        self.assertIn('"gate-wait"', function_body(read(RUN), r"void DrainDoorWaitNotes\(\)"))

    def test_a_shut_out_member_is_read_beside_the_waiting_one(self):
        facts = read(FACTS)
        member = facts[facts.index("ai::FollowShutDoorWaitOf(bot, &spot)"):facts.index("m.yd = bot == lead")]
        self.assertIn("else if (ai::FollowShutDoorShutOutOf(bot, &spot) && spot.entry)", member)
        for needle in ("m.shutOut = true", "m.shutOutDoor = spot.entry", "m.shutOutX = spot.x"):
            self.assertIn(needle, member)
        self.assertEqual(member.count("ai::FollowShutDoorLeadBack(bot, spot"), 2)
        gate = function_body(facts, r"void ReadGateWaitFacts\([^)]*\)\s*\{")
        self.assertIn("ai::FollowShutDoorReadsOpen(lead, hold.door, hold.x, hold.y, hold.z)", gate)
        self.assertIn("f.gatesSeenOpen.push_back(hold.door)", gate)
        self.assertIn("m.doorWait || m.shutOut", gate)
        out_of = function_body(read(REACH), r"bool ai::FollowShutDoorShutOutOf\([^)]*\)\s*\{")
        self.assertIn("FollowDoorWait::ShutOutOfGate(", out_of)
        self.assertIn("tuning::OwnStepsShutDoorsOn()", out_of)
        self.assertIn("FollowDoorGateOf(bot, sec)", out_of)

    def test_run_facts_and_event(self):
        facts = read(FACTS)
        self.assertIn("!bot->IsInCombat() && bot->getAttackers().empty()", facts)
        self.assertIn("ai::FollowShutDoorWaitOf(bot, &spot)", facts)
        for needle in ("m.doorWait = true", "m.doorWaitDoor = spot.entry", "f.gateWaitOn = true",
                       "f.gateReachRead = true"):
            self.assertIn(needle, facts)
        run = read(RUN)
        self.assertIn("ReadGateWaitFacts(rec, lead, facts, nowMs)", run)
        self.assertIn('Note(*rec, nowMs, "gate-wait", int32(rec->run.step), note.text)', run)
        self.assertIn("DrainDoorWaitNotes()", run)
        self.assertIn("FollowShutDoorEndRun(bot)", run)
        self.assertNotIn('"door-wait"', run)
        policy = function_body(read(POLICY), r"TB_RUN_FN std::string Tick\(")
        self.assertIn("r.doorWaitStatus = DoorWaitStatusText(raw)", policy)
        self.assertIn("bool const doorHeld = BossDoorClosedHold(r, f, dt, order) || GateHoldTick(r, f, order, dt);",
                      policy)
        self.assertRegex(policy, r"if \(doorHeld\)\s*\{[^}]*held = true;")


if __name__ == "__main__":
    unittest.main()
