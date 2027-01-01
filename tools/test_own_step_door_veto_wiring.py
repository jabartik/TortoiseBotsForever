#!/usr/bin/env python3
"""Wiring for the shared shut-door veto and the actions that screen candidate spots."""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.OwnStepsShutDoors"
RAID_KEY = KEY + "Raid"
REACH = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
REACH_H = "ai/playerbot/strategy/actions/ReachTargetActions.h"
MOVES = "ai/playerbot/strategy/actions/MovementActions.cpp"
MOVES_H = "ai/playerbot/strategy/actions/MovementActions.h"
FOLLOW = "ai/playerbot/strategy/actions/FollowActions.cpp"
HUNTER = "ai/playerbot/strategy/hunter/HunterActions.cpp"
MAGE = "ai/playerbot/strategy/mage/MageActions.cpp"
ROGUE = "ai/playerbot/strategy/rogue/RogueActions.cpp"
ROGUE_H = "ai/playerbot/strategy/rogue/RogueActions.h"
RAID = "forever/src/host/TbRaidReactions.cpp"
RUN = "forever/src/host/run/TbRun.cpp"
DOOR = "forever/src/host/run/TbRunDoorWatch.cpp"
POLICY = "runtime/OwnStepDoorVetoPolicy.h"
WATCH_POLICY = "runtime/RunDoorWatchPolicy.h"


class ClickedGateRecovery(unittest.TestCase):
    def test_fight_reopen_event_requires_an_open_gate(self):
        reopen = function_body(read(DOOR), r"void ReopenFightGate\(")
        self.assertRegex(reopen, r"if \(door->GetGoState\(\) != GO_STATE_READY && "
                                 r"!door->m_model->IsCollisionEnabled\(\)\)\s+NoteTaskEvent\(")

    def test_fight_gate_walk_search_ends_after_a_walk_starts(self):
        reopen = function_body(read(DOOR), r"void ReopenFightGate\(")
        self.assertRegex(reopen, r"if \(tasks::WalkHeldGate\([^\n]+\)\)\s*\{\s+gate\.fightWalk = [^\n]+;\s+return;")

    def test_veto_is_shared_by_bot_and_player_led_parties(self):
        reach = read(REACH)
        for signature in (r"void NoteRunRouteDoorVeto\(", r"void PlayerDungeonFollowDoorNet\(",
                          r"ai::PlayerDungeonFollowSpot\("):
            self.assertIn("NoteClickGateVeto(", function_body(reach, signature))

    def test_open_action_proves_the_run_clicked_and_is_reused(self):
        tasks = read("forever/src/host/run/TbRunTasks.cpp")
        act = function_body(tasks, r"ActResult BeginObjectAct\(")
        self.assertLess(act.index("HandleGameObjectUseOpcode"), act.index("NoteRunGateOpened"))
        self.assertIn("BeginObjectAct(", function_body(tasks, r"bool ClickHeldGate\("))

    def test_run_holds_before_advancing(self):
        policy = read("runtime/DungeonRunPolicy.h")
        tick = function_body(policy, r"TB_RUN_FN std::string Tick\(Run&")
        self.assertLess(tick.index("ClickGateHoldTick("), tick.index("TickBodyGuarded("))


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


class KeyAndTable(unittest.TestCase):
    def test_key_from_the_live_keys_botled_only_and_docs(self):
        reach = read(REACH)
        # Read once at config load: never by name per step, and the role is asked before the key.
        self.assertNotIn(f'"{KEY}"', reach)
        tuning = read("forever/src/host/run/TbRunTuning.cpp")
        self.assertIn("return tbhost::livekeys::Get().ownStepsShutDoors;",
                      function_body(tuning, r"bool OwnStepsShutDoorsOn\(\)"))
        self.assertIn(f'k.ownStepsShutDoors = flag("{KEY}", true);', read("forever/src/host/TbLiveKeys.cpp"))
        gate = function_body(reach, r"bool ai::RunWalkDoorGate\(")
        self.assertIn("bot->IsAlive()", gate)
        self.assertIn("TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed", gate)
        self.assertIn("tuning::OwnStepsShutDoorsOn()", gate)
        self.assertNotIn("runOwnOrder", reach)
        self.assertNotIn("runOwnOrder", read(MOVES_H))
        conf = read("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 1$")
        self.assertIn(f"#    {KEY}", conf)
        docs = read("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `1` |", docs)
        defaults = read("forever/tools/test_shipped_defaults.py")
        self.assertIn(f"'{KEY}': '1'", defaults)
        self.assertNotIn(f"'{KEY}'", defaults[defaults.index("UNPROVEN = ("):defaults.index("NEEDED_OFF = {")])
        changelog = read("CHANGELOG.md")
        for text in (conf, docs, changelog):
            self.assertNotIn("DOOR or BUTTON", text)
            self.assertNotIn("shut door or button", text)
            self.assertNotIn("far side of a shut door", text)

    def test_raid_key_is_opt_in_and_used_by_both_askers(self):
        tuning = read("forever/src/host/run/TbRunTuning.cpp")
        self.assertIn(f'k.ownStepsShutDoorsRaid = flag("{RAID_KEY}", false);',
                      read("forever/src/host/TbLiveKeys.cpp"))
        self.assertIn("tuning.ownStepsShutDoorsRaid = tbhost::livekeys::Get().ownStepsShutDoorsRaid;",
                      function_body(tuning, r"void LoadConfig\(\)"))
        self.assertIn("return DungeonRun::Tuning().ownStepsShutDoorsRaid;",
                      function_body(tuning, r"bool OwnStepsShutDoorsRaidOn\(\)"))
        self.assertRegex(read("forever/conf/tortoisebots.conf.dist"), rf"(?m)^{re.escape(RAID_KEY)} = 0$")
        self.assertIn(f"| `{RAID_KEY}` | `0` |", read("docs/server/configuration.md"))
        self.assertIn("| `OwnStepsShutDoorsRaid` | `0` |", read("docs/play/dungeon-run-leader.md"))
        reach = read(REACH)
        gate = function_body(reach, r"bool OwnStepDoorGate\(")
        self.assertIn("DoorVeto::GateOpen", gate)
        self.assertIn("OwnStepsShutDoorsRaidOn()", gate)
        self.assertIn("OwnStepDoorGate(TortoiseBots::run::tuning::OwnStepsShutDoorsOn()", reach)
        self.assertIn(r'\"ownStepsShutDoorsRaid\"', read("runtime/DecisionCaptureCodec.h"))
        self.assertIn('"ownStepsShutDoorsRaid"', read("tools/DecisionReplay.h"))

    def test_raid_keeps_veto_clocks_without_a_follow_wait(self):
        reach = read(REACH)
        net = function_body(reach, r"void ai::FollowShutDoorWaitNet\(")
        gate = function_body(reach, r"FollowDoorWait::Gate FollowDoorGateOf\(")
        self.assertIn("bot->GetMap()->IsRaid()", gate)
        self.assertIn("OwnStepDoorGate(steps, bot->GetMap()->IsRaid())", net)
        self.assertIn("bot->IsAlive(), keep, nowMs, world, ended", net)
        end = function_body(reach, r"std::vector<std::string> ai::FollowShutDoorEndRun\(")
        self.assertIn('memory->runDoorAction = "move";', end)
        self.assertIn("FollowDoorWait::EndAll(", end)
        finish = function_body(read(RUN), r"uint32 Finish\(RunRec& rec,[^\n]+\n?\{")
        self.assertIn("endDoorWait(rec.leader);", finish)
        self.assertIn("FindConnectedPlayer(guid)", finish)
        self.assertIn("rec.doorVetoEvents.clear();", finish)
        self.assertIn("discard(PendingDoorVetoNotes());", finish)

    def test_pure_header_and_table(self):
        policy = read(POLICY)
        for needle in ("kReaskMs = 2000", "kLogMs = 10000", "kSameDestinationYd = 2.0f", "RouteVetoed",
                       "RefusedBefore", "NoteRefused", "LogDue", "VetoEventDue", "VetoEventText"):
            self.assertIn(needle, policy)
        self.assertNotIn("runOwnOrder", policy)
        self.assertNotIn("BackToPartyFromFarSide", policy)
        self.assertNotIn("farSideBack", policy)
        test = read("tools/test_own_step_door_veto_policy.cpp")
        self.assertIn('#include "../runtime/OwnStepDoorVetoPolicy.h"', test)
        for name in ("route through a shut door", "open door", "wall only", "two doors", "key 0",
                     "another destination", "another action", "second cloud exit"):
            self.assertIn(name, test.lower())
        self.assertIn("RESULT: PASS", test)


class QuestionAndHost(unittest.TestCase):
    def test_cached_refusal_checks_the_same_door_live(self):
        path = function_body(read(REACH), r"bool ai::OwnStepShutDoorPathVetoed\(")
        self.assertRegex(path, r"RefusedBefore\([^\n]+\)\s*&&\s*"
                               r"FollowDoorShut\(FollowDoorObject\(bot, ask\.door\)\)\)\s*return true;")

    def test_escape_candidate_rejections_do_not_queue_recovery(self):
        reach = read(REACH)
        path = function_body(reach, r"bool ai::OwnStepShutDoorPathVetoed\(")
        self.assertIn("RunRouteDoorVetoed(ai, bot, route, actionName.c_str(), recover,", path)
        note = function_body(reach, r"void NoteRunRouteDoorVeto\(")
        recovery = function_body(note, r"if \(recover\)")
        self.assertIn("NoteRunWalkWait(", recovery)
        self.assertIn("NoteClickGateVeto(", recovery)
        blink = function_body(reach, r"bool ai::BlinkLandingPickHeading\(")
        self.assertIn("OwnStepShutDoorVetoed(ai, bot, way, action, false)", blink)
        movement = read("ai/playerbot/strategy/actions/MovementActions.cpp")
        for action in ("flee", "avoid aoe", "leave magma"):
            with self.subTest(action=action):
                self.assertNotRegex(movement, rf'OwnStepShutDoorPathVetoed\([^;]+?, "{action}"\)')
                self.assertRegex(movement, rf'OwnStepShutDoorPathVetoed\([^;]+?, "{action}", false\)')

    def test_door_watch_keeps_the_entry_side_only_during_plane_contact(self):
        policy = read("runtime/RunDoorWatchPolicy.h")
        crossing = function_body(policy, r"inline bool PlaneCrossed\(")
        self.assertIn("if (after == 0.0f)", crossing)
        self.assertIn("sideBeforeContact", crossing)
        watch = read(DOOR)
        self.assertIn("previousTouches.swap(track.planeTouches)", watch)
        self.assertIn("track.planeTouches.emplace(key, touchSide)", watch)

    def test_raid_door_read_is_shared_by_instance(self):
        door = read(DOOR)
        refresh = function_body(door, r"void RefreshNearDoors\(")
        self.assertIn("tuning::OwnStepsShutDoorsRaidOn()", refresh)
        self.assertIn("for (auto const& [map, members] : raidMembers)", refresh)
        self.assertIn("RaidShutDoors(", refresh)
        self.assertIn("state.nearDoors = std::move(doors);", refresh)
        raid = function_body(door, r"RaidShutDoors\(Map\*")
        self.assertIn("map->GetInstanceId()", raid)
        self.assertLess(raid.index("1000u"), raid.index("FindContainer<GameObject>()"))
        self.assertIn("ShutWithModel(go)", raid)

    def test_one_function_next_to_the_stand_leash_rule_asks_models_only(self):
        reach = read(REACH)
        self.assertLess(reach.index("bool ai::StandLeashRouteVetoed("), reach.index("bool ai::OwnStepShutDoorVetoed("))
        body = function_body(reach, r"static bool RunRouteDoorVetoed\(")
        path = function_body(reach, r"bool ai::OwnStepShutDoorPathVetoed\(")
        self.assertIn("FirstShutDoorOnRoute(bot, gates, route, nullptr, except, openWalk)", body)
        collision = function_body(reach, r"DoorWatch::NearDoor const\* FirstShutDoorOnRoute\(Player\* bot, "
                                         r"std::vector<DoorWatch::NearDoor> const\* gates,")
        self.assertIn("for (DoorWatch::NearDoor const& spot : *gates)", collision)
        self.assertIn("WalkCrossesShutDoor(door, bot->GetPhaseShift(), route, to)", collision)
        # A run's walk asks the run's own list of doors.
        run_gates = function_body(reach, r"DoorWatch::NearDoor const\* FirstShutDoorOnRoute\(Player\* bot, "
                                         r"std::vector<WorldPosition> const& route\)")
        self.assertIn("return FirstShutDoorOnRoute(bot, TortoiseBots::BotCommands::RunNearGates(bot), route);", run_gates)
        self.assertIn("SightCrossesShutDoor", reach[reach.index("bool OwnStepDoorHitAt"):])
        self.assertIn("IntersectRay(ray, dist, true, phaseShift, VMAP::ModelIgnoreFlags::Nothing)", reach)
        self.assertIn("DoorWatch::kLowHeightYd", reach)
        self.assertIn("DoorWatch::kHighHeightYd", reach)
        self.assertNotIn("isInLineOfSight", body)
        self.assertNotIn("LINEOFSIGHT", body)
        self.assertIn("DoorWatch::DoorTypeCounts", function_body(reach, r"bool FollowDoorShut\([^;]+?\)\s*\{"))
        self.assertNotIn("GAMEOBJECT_TYPE_BUTTON", path)
        note_route = function_body(reach, r"void NoteRunRouteDoorVeto\(")
        self.assertIn("NoteOwnStepDoorVeto(bot, movement, spot.entry, action, yd, nowMs)", note_route)
        note = function_body(reach, r"void NoteOwnStepDoorVeto\(")
        self.assertIn("NoteDoorVeto(bot, door, action, yd)", note)
        self.assertIn("bot->GetName().c_str(), action.c_str(), door, yd", note)
        self.assertIn("LogDue(movement.ownStepDoorLog, door, nowMs)", note)
        self.assertLess(path.index("HasNearbyShutDoor("), path.index("GetPathTo"))
        self.assertIn("RunRouteDoorVetoed(ai, bot, route, actionName.c_str(), recover,", path)

    def test_host_cache_event_and_only_door(self):
        self.assertIn("DoorWatch::NearDoor", read("runtime/CommandedGroupQuery.h"))
        self.assertIn("RunNearShutDoors(Player* bot)", read("runtime/CommandedGroupQuery.h"))
        self.assertIn("NoteDoorVeto(Player* member, std::uint32_t door, std::string const& action, float yd)",
                      read("runtime/CommandedGroupQuery.h"))
        hooks = read("forever/src/host/run/TbRunHooks.h")
        self.assertIn("BotRunNearShutDoors(Player* bot)", hooks)
        self.assertIn("BotRunNoteDoorVeto(Player* member, std::uint32_t door, std::string const& action, float yd)", hooks)
        owner = read("forever/src/host/TbHostOwnership.cpp")
        self.assertIn("run::BotRunNearShutDoors(bot)", owner)
        self.assertIn("run::BotRunNoteDoorVeto(member, door, action, yd)", owner)
        run = read(RUN)
        self.assertIn("PendingDoorVetoNote", run)
        self.assertIn("DrainDoorVetoNotes()", run)
        self.assertIn('Note(*rec, nowMs, "door-veto", int32(rec->run.step), text)', run)
        self.assertIn("VetoEventDue(rec->doorVetoEvents", run)
        self.assertIn("rec->doorWatch.nearDoors", run)
        self.assertIn("doorVetoEvents", read("forever/src/host/run/TbRun.h"))
        door = read(DOOR)
        refresh = function_body(door, r"void RefreshNearDoors\(RunRec& rec, std::uint32_t nowMs\)\s*\{")
        self.assertIn("kNearYd", door[door.index("void CollectNearDoors"):])
        self.assertIn("GAMEOBJECT_TYPE_DOOR", door[door.index("void CollectNearDoors"):])
        self.assertNotIn("GAMEOBJECT_TYPE_BUTTON", door)
        self.assertIn("1000u", refresh)
        # A1: a kept spot older than the door's shut-since time is not judged; the spot is taken anew.
        self.assertIn("lastTakenMs", read(WATCH_POLICY))
        self.assertIn("SpotTakenSinceShut", read(WATCH_POLICY))
        self.assertIn("SpotTakenSinceShut(steps.keptTakenMs, shutSinceMs)", read(WATCH_POLICY))
        self.assertIn("DoorWatch::CrossedShutDoor(", door)
        self.assertIn("candidate.shutSinceMs", door)
        self.assertIn("DoorTypeCounts", read(WATCH_POLICY))
        test = read("tools/test_run_door_watch_policy.cpp")
        self.assertIn("kept spot taken before the door shut", test)
        self.assertIn("BUTTON (1) is out", test)


class OwnStepsAsk(unittest.TestCase):
    def setUp(self):
        self.moves = read(MOVES)
        self.reach = read(REACH)
        self.reach_h = read(REACH_H)

    def test_behind_and_side_steps(self):
        behind = function_body(self.moves, r"bool SetBehindTargetAction::Execute\(")
        self.assertGreaterEqual(behind.count('OwnStepShutDoorPathVetoed(ai, bot, x, y, z, "set behind")'), 2)
        self.assertIn('"set behind"))\n            return false;', behind)
        flank = function_body(self.moves, r"bool RearFlankAction::Execute\(")
        self.assertIn('ai::OwnStepShutDoorPathVetoed(ai, bot, destX, destY, destZ, "rear flank")', flank)
        self.assertIn('"rear flank"))\n        return false;', flank)
        collision = function_body(self.moves, r"bool MoveOutOfCollisionAction::Execute\(")
        self.assertIn('"move out of collision"', collision)
        self.assertIn('if (ai::OwnStepShutDoorPathVetoed(ai, bot, oldX, oldY, oldZ, "move out of collision"))\n        return noMove();', collision)
        tank = function_body(self.moves, r"bool TankFaceAwayAction::Execute\(")
        self.assertIn('ai::OwnStepShutDoorPathVetoed(ai, bot, x, y, z, "tank face away")', tank)
        self.assertIn('"tank face away"))\n            continue;', tank)
        contact = function_body(self.moves, r"bool MoveOutOfEnemyContactAction::Execute\(")
        self.assertIn('"move out of enemy contact"', contact)
        m = re.search(r"class RaidSpreadAction(.*?)class ActionContext", read(RAID), re.S)
        assert m, "RaidSpreadAction not found"
        spread = m.group(1)
        self.assertIn('ai::OwnStepShutDoorPathVetoed(ai, bot, out.getX(), out.getY(), out.getZ(), "raid spread")', spread)
        self.assertIn('"raid spread"))\n                continue;', spread)

    def test_flee_and_blink_back(self):
        flee = function_body(self.moves, r"bool MovementAction::Flee\(Unit\s*\* ?target, bool ordered, bool spellSpacing\)")
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, fleeTarget->GetPositionX()', flee)
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, rx, ry, rz, "flee", false)', flee)
        self.assertIn('"flee", false))\n            return fleeStop();', flee)
        trail = function_body(self.moves, r"bool MovementAction::FleeAlongLeadTrail\(")
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, point.x, point.y, point.z, "flee", false)', trail)
        self.assertIn('"flee", false))\n            continue;', trail)
        step = function_body(self.moves, r"bool MovementAction::FleeStepAway\(")
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, cand.getX(), cand.getY(), cand.getZ(), "flee", false)', step)
        blink = function_body(read(MAGE), r"bool CastBlinkAction::isUseful\(\)")
        self.assertIn("OwnStepShutDoorVetoed(ai, bot, route, getName().c_str())", blink)
        self.assertIn('getName().c_str()))\n            return false;', blink)

    def test_cloud_and_hazard_exits_try_next_candidate(self):
        strafe = function_body(self.moves, r"bool AvoidAoeAction::StrafeToSafety\(")
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, x, y, z, "avoid aoe", false)', strafe)
        self.assertIn('"avoid aoe"', strafe)
        self.assertIn('if (doorVetoed(out.x, out.y, out.z))\n                {\n                    spots[static_cast<std::size_t>(pick)].free = false;\n                    continue;\n                }', strafe)
        self.assertIn('if (doorVetoed(out.getX(), out.getY(), out.getZ()))\n                continue;', strafe)
        self.assertIn('if (doorVetoed(out.x, out.y, out.z))\n                return ai::AoeDispatch::NotLaunched;', strafe)
        self.assertIn('if (doorVetoed(x, y, z))\n                    return false;', strafe)
        magma = function_body(self.moves, r"bool LeaveMagmaAction::Execute\(Event& event\)")
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, x, y, z, "leave magma", false)', magma)
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, exitX, exitY, exitZ, "leave magma", false)', magma)
        self.assertIn('"leave magma", false))\n    {\n        leaveRejects.Add(exitX, exitY);', magma)

    def test_hunter_step_out_keeps_the_legacy_limit_and_can_exhaust_the_fan(self):
        step = function_body(read(HUNTER), r"bool HunterStepOutAction::Execute\(")
        self.assertIn("realRange ? candidates.size() : std::min<std::size_t>(candidates.size(), 3)", step)
        loop = function_body(step, r"for \(std::size_t i = 0; i < checks; \+\+i\)")
        self.assertIn("std::size_t const pick = ChooseShootingSpot(candidates);", loop)
        self.assertIn("WorldPosition const& chosen = positions[pick];", loop)
        self.assertRegex(loop, r'OwnStepShutDoorPathVetoed\(ai, bot, chosen.getX\(\), chosen.getY\(\), '
                               r'chosen.getZ\(\), "step out"\)\)\s*\{\s*\+\+refused.door;'
                               r'\s*candidates\[pick\].refused = true;\s*continue;\s*\}')
        self.assertIn("if (moved || !realRange)", loop)
        self.assertLess(step.index("moved = MoveTo("), step.index("NoteHunterStepOutResult(*state, moved"))

    def test_hunter_trap_step_checks_the_move_near_destination(self):
        trap = function_body(read(HUNTER), r"bool HunterFreezeTrapStepAction::Execute\(")
        self.assertIn('MoveNear(target, sPlayerbotAIConfig.contactDistance, nullptr, false, "trap step")', trap)
        near = function_body(self.moves, r"bool MovementAction::MoveNear\(WorldObject\* target")
        self.assertEqual(near.count("OwnStepShutDoorPathVetoed("), 1)
        self.assertIn("char const* ownStep = nullptr", read(MOVES_H))

    def test_hunter_trap_step_ring_stops_after_three_door_refusals(self):
        near = function_body(self.moves, r"bool MovementAction::MoveNear\(WorldObject\* target")
        loop = function_body(near, r"for \(float angle = followAngle;")
        path = function_body(read(REACH), r"bool ai::OwnStepShutDoorPathVetoed\(")
        full_ring = r"for \(float angle = followAngle; angle <= followAngle \+ 2 \* M_PI; angle \+= M_PI_F / 4.0f\)"
        for case, source, rule in (
            ("three shut-door refusals stop the search", loop,
             r"if \(ownStep && ai::OwnStepShutDoorPathVetoed\(ai, bot, x, y, z, ownStep\)\)\s*\{"
             r"\s*if \(\+\+doorRefusals >= 3\)\s*return false;\s*continue;\s*\}\s*bool moved = MoveTo\([^;]+;"
             r"\s*if \(moved\)\s*return true;"),
            ("no nearby shut door in a run", path, r"\|\| !HasNearbyShutDoor\(bot\)\)\s*return false;"),
            ("outside a bot-led run", path,
             r"if \(!RunWalkDoorGate\(ai, bot, action\) \|\|"),
        ):
            with self.subTest(case=case):
                self.assertRegex(source, rule)
                self.assertRegex(near, full_ring)
        self.assertIn("unsigned doorRefusals = 0;", near)
        self.assertEqual(near.count("doorRefusals"), 2)

    def test_sap_door_refusals_use_the_no_approach_skip(self):
        rogue = read(ROGUE)
        pack = function_body(rogue, r"bool ReachSapAction::ApproachAroundPack\(")
        self.assertIn("SapPoint const dest = plan.viaWaypoint ? plan.waypoint : plan.stand;", pack)
        self.assertRegex(pack, r'OwnStepShutDoorPathVetoed\(ai, bot, dest.x, dest.y, z, "sap"\)\)'
                               r'\s*return SkipApproach\(target, now\);\s*return MoveTo\(')
        stand = function_body(read(ROGUE_H), r"bool MoveIntoRange\(")
        self.assertRegex(stand, r'OwnStepShutDoorPathVetoed\(ai, bot, '
                                r'stand.getX\(\), stand.getY\(\), stand.getZ\(\), "sap"\)\)'
                                r'\s*return SkipApproach\(target, WorldTimer::getMSTime\(\)\);\s*return MoveTo\(')
        skip = function_body(rogue, r"bool ReachSapAction::SkipApproach\(")
        self.assertIn("kSapSkipTargetKey", skip)
        self.assertIn("kSapSkipUntilKey", skip)
        self.assertIn("now + kSapSkipMs", skip)
        self.assertIn("return false;", skip)

    def test_reaches_charge_formation_loot_buff(self):
        melee = self.reach_h[self.reach_h.index("class ReachMeleeAction"):self.reach_h.index("class ReachSpellAction")]
        self.assertIn('"reach melee"))\n                    return false;', melee)
        spell = self.reach_h[self.reach_h.index("class ReachSpellAction"):self.reach_h.index("class RangedSightWalkAction")]
        self.assertIn('!IsBuffWalkTarget()', spell)
        self.assertIn('"reach spell"))\n                        return false;', spell)
        charge = self.reach_h[self.reach_h.index("class CastReachTargetSpellAction"):self.reach_h.index("class ReachMeleeAction")]
        self.assertIn("OwnStepShutDoorPathVetoed(ai, bot, target->GetPositionX(), target->GetPositionY(),", charge)
        self.assertIn('GetSpellName().c_str()))\n                return false;', charge)
        base = self.reach_h[self.reach_h.index("class ReachTargetAction"):self.reach_h.index("class CastReachTargetSpellAction")]
        self.assertIn('"buff walk"))\n                    return false;', base)
        self.assertIn("IsBuffWalkTarget()", base)
        formation = function_body(read(FOLLOW), r"bool FormationStationAction::Execute\(")
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, memory.slotX, memory.slotY, memory.slotZ, "formation station")', formation)
        self.assertIn('"formation station"))\n        return false;', formation)
        loot = function_body(self.moves, r"bool MoveToLootAction::Execute\(")
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, wo->GetPositionX(), wo->GetPositionY(),', loot)
        self.assertIn('"loot walk"))\n        return false;', loot)

    def test_shore_swim_launch_checks_player_dungeon_doors(self):
        swim = function_body(read(FOLLOW), r"bool FollowAction::FollowPlayerSwim\(")
        self.assertIn('TrySwimLeg(end, "move_follow", false, true, fromShore, recorded, joining)', swim)
        leg = function_body(self.moves, r"std::optional<bool> MovementAction::TrySwimLeg\(")
        self.assertIn("MoveTo2(end, false, false, true, false, nullptr, site, &leg,", leg)
        move = function_body(self.moves, r"bool MovementAction::MoveTo2\(const WorldPosition&")
        self.assertIn('std::strcmp(castCancelSite, "move_follow") == 0', move)
        self.assertIn("ai::PlayerDungeonHasShutDoor(ai, bot)", move)
        self.assertIn("launchGuard = [&]", move)
        self.assertIn("ai::PlayerDungeonFollowRouteBlocked(ai, bot, points, endPosRequested)", move)
        dispatch = function_body(self.moves, r"bool MovementAction::DispatchMovement\(")
        self.assertLess(dispatch.index("launchGuard && !launchGuard(pointPath)"), dispatch.index("init.Launch()"))

    def test_straight_follow_rescue_stays_watching_when_refused(self):
        follow = read(FOLLOW)
        rescue = function_body(follow, r"bool FollowAction::RescueStalledOpenFollow\(")
        veto = 'ai::RunDoorPoint(ai, bot, bot->GetMapId(), step.x, step.y, stepGroundZ, false, "follow rescue",'
        self.assertLess(rescue.index("if (!groundAt(botX"), rescue.index(veto))
        self.assertLess(rescue.index(veto), rescue.index("openFollowStallWatch.Walked("))
        self.assertRegex(rescue, r"ForceRun\)\)\s+return true;")
        execute = function_body(follow, r"bool FollowAction::ExecuteFollow\(")
        self.assertLess(execute.index("FollowShutDoorWaitBeforeFollow("), execute.index("RescueStalledOpenFollow("))

    def test_follow_stand_edge_is_checked_before_either_walk(self):
        execute = function_body(read(FOLLOW), r"bool FollowAction::ExecuteFollow\(")
        edge = function_body(execute, r"if \(leashVerdict.move == StandLeashMove::ToEdge\)")
        self.assertIn('leashVerdict.z, "follow stand edge"))\n                return held(MOVE_FAIL_HELD_SHUT_DOOR);', edge)
        self.assertEqual(edge.count("return MoveTo("), 2)
        self.assertLess(edge.index("OwnStepShutDoorPathVetoed("), edge.index("return MoveTo("))
        self.assertLess(execute.index("FollowShutDoorWaitBeforeFollow("), execute.index(edge))

    def test_both_revive_escapes_select_a_door_clear_candidate(self):
        revive = read("ai/playerbot/strategy/actions/ReviveFromCorpseAction.cpp")
        finder = function_body(revive, r"bool FindReviveEscapePoint\(")
        self.assertIn("!bot->IsAlive()", finder)
        self.assertIn("CalculateDestination(&x, &y, &z, nullptr, 0,", finder)
        self.assertIn('return ai::OwnStepShutDoorPathVetoed(ai, bot, px, py, pz, "revive escape");', finder)
        self.assertEqual(revive.count("if (FindReviveEscapePoint(ai, bot, escapeX, escapeY, escapeZ))"), 2)
        self.assertEqual(revive.count('"move_revive_escape"'), 2)

        flee = read("ai/playerbot/FleeManager.cpp")
        pick = function_body(flee, r"FleePoint\* FleeManager::selectOptimalDestination\(")
        calculate = function_body(flee, r"bool FleeManager::CalculateDestination\(")
        self.assertNotIn("veto(", pick)
        self.assertEqual(calculate.count("veto(point->x, point->y, point->z)"), 1)
        self.assertLess(calculate.index("veto(point->x, point->y, point->z)"), calculate.index("*rx = point->x;"))
        skip = "if (skip && skip(point->x, point->y, point->z))\n            continue;"
        self.assertIn(skip, pick)
        self.assertLess(pick.index(skip), pick.index("fallback = point;"))
        self.assertLess(pick.index(skip), pick.index("best = point;"))

    def test_raise_walk_refusal_precedes_all_reach_movement(self):
        raise_action = function_body(self.reach_h, r"class ReachPartyMemberToResurrectAction : public ReachTargetAction")
        execute = function_body(raise_action, r"bool ExecuteReach\(")
        self.assertIn("WorldObject* const body = ai->PartyRaiseBody(target);", execute)
        veto = re.search(r"if \(body && !target->IsAlive\(\) && ai::OwnStepShutDoorPathVetoed\(ai, bot,\s*"
                         r'body->GetPositionX\(\), body->GetPositionY\(\), body->GetPositionZ\(\), "raise walk"\)\)'
                         r"\s*\{\s*ai->PartyRaiseNoteWalkRefused\(target\);\s*return false;\s*\}", execute)
        self.assertIsNotNone(veto)
        for movement in ("MoveIntoRange(target, range)", "ReachTargetAction::ExecuteReach(event)"):
            self.assertLess(veto.end(), execute.index(movement))


class OpenGateVeto(unittest.TestCase):
    def test_the_openers_own_gate_is_not_vetoed_for_him_only(self):
        reach = read(REACH)
        first = function_body(reach, r"DoorWatch::NearDoor const\* FirstShutDoorOnRoute\(Player\* bot,")
        self.assertIn("openWalk", first)
        self.assertIn("TortoiseBots::run::BotRunOpenGateTarget(bot)", first)
        self.assertIn("DoorVeto::OpenGateExempt(", first)
        self.assertLess(first.index("OpenGateExempt("), first.index("FollowDoorObject("))
        self.assertIn("OpenGateWayOnBotSide(", first)
        self.assertIn("except.IsEmpty() || door->GetGUID() != except", first)
        world = function_body(reach, r"struct FollowDoorWorld")
        cross = function_body(world, r"bool Crosses\(")
        self.assertNotIn("BotRunOpenGateTarget", cross)
        self.assertNotIn("OpenGateExempt", cross)
        walk = function_body(reach, r"bool ai::RunWalkDoorVetoed\(")
        self.assertIn('std::string_view(action) == "return to stay position"', walk)
        self.assertIn("openWalk", walk)
        net = function_body(reach, r"void ai::RunWalkDoorNet\(")
        self.assertNotIn("openWalk", net)
        policy = read(POLICY)
        self.assertRegex(policy, r"inline bool OpenGateExempt\(")
        self.assertRegex(policy, r"inline bool OpenGateWayOnBotSide\(")
        test = read("tools/test_own_step_door_veto_policy.cpp")
        self.assertIn("TestOpenGateExemptTable", test)
        self.assertIn("TestOpenGateWayTable", test)
        tasks = read("forever/src/host/run/TbRunTasks.cpp")
        fn = function_body(tasks, r"ObjectGuid OpenGateTarget\(Player\* bot\)")
        self.assertIn("Verb::Open", fn)
        self.assertIn("entry.first == self", fn)
        self.assertIn("entry.second.target", fn)
        self.assertIn("OpenGateTarget(Player* bot);", read("forever/src/host/run/TbRunTasks.h"))
        self.assertIn("BotRunOpenGateTarget(Player* bot);", read("forever/src/host/run/TbRunHooks.h"))
        run = read(RUN)
        self.assertIn("tasks::OpenGateTarget(bot)",
                      function_body(run, r"ObjectGuid BotRunOpenGateTarget\(Player\* bot\)"))


if __name__ == "__main__":
    unittest.main()
