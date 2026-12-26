#!/usr/bin/env python3
"""Wiring pins for TortoiseBots.Run.OwnStepsShutDoors (default on): only a fixed list of own steps asks.

Pure rules: tools/test_own_step_door_veto_policy.cpp; the door watch rules: tools/test_run_door_watch_policy.cpp.
These pins prove the cached key is used in bot-led runs only, the question asks each near shut DOOR's own collision
model (never a whole-tree line of sight and never a BUTTON), the destination memory is read before any path query, only
the named own-step places ask, every common walk (DispatchMovement, MoveTo, chase/follow, follow, come, heal, run rows)
is not asked, a refusal returns false, and a cloud/hazard exit tries its next candidate point.
"""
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
        role = "TortoiseBots::run::RunRoleOf(bot) != ai::OwnerRunRole::BotLed"
        for asker in ("bool ai::OwnStepShutDoorVetoed(", "bool ai::OwnStepShutDoorPathVetoed("):
            body = function_body(reach, re.escape(asker))
            self.assertLess(body.index("!bot->IsAlive()"), body.index(role))
            self.assertLess(body.index(role), body.index("tuning::OwnStepsShutDoorsOn()"))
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
        section = changelog[changelog.index("### Dungeons"):changelog.index("### Playing with bots")]
        line = next((l for l in section.splitlines() if KEY in l), None)
        self.assertIsNotNone(line)
        self.assertLessEqual(len(line), 250)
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
        self.assertEqual(reach.count("OwnStepDoorGate(true, bot->GetMap()->IsRaid())"), 2)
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
        self.assertIn("memory->ownStepDoorAsk = {};", end)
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
        body = function_body(reach, r"bool ai::OwnStepShutDoorVetoed\(PlayerbotAI\* ai, Player\* bot, std::vector<WorldPosition> const& route,\s*char const\* action\)\s*\{")
        path = function_body(reach, r"bool ai::OwnStepShutDoorPathVetoed\(PlayerbotAI\* ai, Player\* bot, float x, float y, float z, char const\* action\)\s*\{")
        self.assertIn("RunNearShutDoors(bot)", body)
        self.assertIn("DoorWatch::kNearYd", body)
        self.assertIn("SightCrossesShutDoor", reach[reach.index("bool OwnStepDoorHitAt"):])
        self.assertIn("IntersectRay(ray, dist, true, phaseShift, VMAP::ModelIgnoreFlags::Nothing)", reach)
        self.assertIn("DoorWatch::kLowHeightYd", reach)
        self.assertIn("DoorWatch::kHighHeightYd", reach)
        self.assertNotIn("isInLineOfSight", body)
        self.assertNotIn("LINEOFSIGHT", body)
        # Only DOOR counts for the reader and the veto; BUTTON is out.
        self.assertIn("DoorWatch::DoorTypeCounts", body)
        self.assertNotIn("GAMEOBJECT_TYPE_BUTTON", body)
        self.assertNotIn("GAMEOBJECT_TYPE_BUTTON", path)
        self.assertIn("NoteOwnStepDoorVeto(bot, movement, hit.entry, actionName, hit.yd, nowMs)", body)
        note = function_body(reach, r"void NoteOwnStepDoorVeto\(")
        self.assertIn("NoteDoorVeto(bot, door, action)", note)
        self.assertIn("bot->GetName().c_str(), action.c_str(), door, yd", note)
        self.assertIn("LogDue(movement.ownStepDoorLog, door, nowMs)", note)
        self.assertIn("NoteRefused(movement.ownStepDoorAsk", body)
        # B4: the destination memory is read before any path query.
        self.assertIn("RefusedBefore(movement.ownStepDoorAsk, botMap", body)
        self.assertIn("RefusedBefore(ask, mapId, x, y, z, actionName, nowMs)", path)
        self.assertLess(path.index("RefusedBefore"), path.index("GetPathTo"))

    def test_host_cache_event_and_only_door(self):
        self.assertIn("DoorWatch::NearDoor", read("runtime/CommandedGroupQuery.h"))
        self.assertIn("RunNearShutDoors(Player* bot)", read("runtime/CommandedGroupQuery.h"))
        self.assertIn("NoteDoorVeto(Player* member, std::uint32_t door, std::string const& action)", read("runtime/CommandedGroupQuery.h"))
        hooks = read("forever/src/host/run/TbRunHooks.h")
        self.assertIn("BotRunNearShutDoors(Player* bot)", hooks)
        self.assertIn("BotRunNoteDoorVeto(Player* member, std::uint32_t door, std::string const& action)", hooks)
        owner = read("forever/src/host/TbHostOwnership.cpp")
        self.assertIn("run::BotRunNearShutDoors(bot)", owner)
        self.assertIn("run::BotRunNoteDoorVeto(member, door, action)", owner)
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


class CommonPathsAreFree(unittest.TestCase):
    def setUp(self):
        self.moves = read(MOVES)
        self.reach = read(REACH)
        self.reach_h = read(REACH_H)

    def test_no_ask_in_dispatch_move_or_common_walks(self):
        for name, source, sig in (
            ("DispatchMovement", self.moves, r"bool MovementAction::DispatchMovement\("),
            ("Follow", self.moves, r"bool MovementAction::Follow\(Unit\* target, float distance, float angle\)\s*\{"),
            ("ChaseTo", self.moves, r"bool MovementAction::ChaseTo\("),
            ("StepDownOffLedge", self.moves, r"bool MovementAction::StepDownOffLedge\("),
            ("SwimHandoffSupportWalkVetoed", self.moves, r"static bool SwimHandoffSupportWalkVetoed\("),
            ("StandLeashRouteVetoed", self.reach, r"bool ai::StandLeashRouteVetoed\("),
            ("StandLeashRouteSupervise", self.reach, r"void ai::StandLeashRouteSupervise\("),
            ("StandLeashWalkBackRemember", self.reach, r"bool ai::StandLeashWalkBackRemember\("),
        ):
            body = function_body(source, sig)
            self.assertNotIn("OwnStepShutDoor", body, name)
        self.assertNotIn("OwnStepShutDoorVetoed(ai, bot, walkedRoute", self.moves)
        self.assertNotIn("OwnStepShutDoorVetoed(ai, bot, singleRoute", self.moves)
        self.assertNotIn("OwnStepShutDoorVetoed(ai, bot, liveRoute", self.reach)
        self.assertNotIn("OwnStepShutDoorVetoed(ai, bot, route, \"point walk\"", self.reach)
        self.assertNotIn("OwnStepShutDoorPathVetoed(ai, bot, doorSlotX", self.moves)
        self.assertNotIn("OwnStepShutDoorPathVetoed(ai, bot, targetPosition.getX()", self.moves)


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
        flee = function_body(self.moves, r"bool MovementAction::Flee\(Unit \*target\)")
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, fleeTarget->GetPositionX()', flee)
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, rx, ry, rz, "flee")', flee)
        self.assertIn('"flee"))\n            return fleeStop();', flee)
        trail = function_body(self.moves, r"bool MovementAction::FleeAlongLeadTrail\(")
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, point.x, point.y, point.z, "flee")', trail)
        self.assertIn('"flee"))\n            continue;', trail)
        step = function_body(self.moves, r"bool MovementAction::FleeStepAway\(")
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, cand.getX(), cand.getY(), cand.getZ(), "flee")', step)
        blink = function_body(read(MAGE), r"bool CastBlinkAction::isUseful\(\)")
        self.assertIn("OwnStepShutDoorVetoed(ai, bot, route, getName().c_str())", blink)
        self.assertIn('getName().c_str()))\n            return false;', blink)

    def test_cloud_and_hazard_exits_try_next_candidate(self):
        strafe = function_body(self.moves, r"bool AvoidAoeAction::StrafeToSafety\(")
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, x, y, z, "avoid aoe")', strafe)
        self.assertIn('"avoid aoe"', strafe)
        self.assertIn('if (doorVetoed(out.x, out.y, out.z))\n                {\n                    spots[static_cast<std::size_t>(pick)].free = false;\n                    continue;\n                }', strafe)
        self.assertIn('if (doorVetoed(out.getX(), out.getY(), out.getZ()))\n                continue;', strafe)
        self.assertIn('if (doorVetoed(out.x, out.y, out.z))\n                return ai::AoeDispatch::NotLaunched;', strafe)
        self.assertIn('if (doorVetoed(x, y, z))\n                    return false;', strafe)
        magma = function_body(self.moves, r"bool LeaveMagmaAction::Execute\(Event& event\)")
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, x, y, z, "leave magma")', magma)
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, exitX, exitY, exitZ, "leave magma")', magma)
        self.assertIn('"leave magma"))\n    {\n        leaveRejects.Add(exitX, exitY);', magma)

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
            ("no shut door in a run", path, r"if \(!nearDoors \|\| nearDoors->empty\(\)\)\s*return false;"),
            ("outside a bot-led run", path,
             r"if \(TortoiseBots::run::RunRoleOf\(bot\) != ai::OwnerRunRole::BotLed\)\s*return false;"),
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

    def test_straight_follow_rescue_stays_watching_when_refused(self):
        follow = read(FOLLOW)
        rescue = function_body(follow, r"bool FollowAction::RescueStalledOpenFollow\(")
        self.assertIn("WorldPosition(bot), WorldPosition(bot->GetMapId(), step.x, step.y, stepGroundZ)", rescue)
        veto = 'if (ai::OwnStepShutDoorVetoed(ai, bot, route, "follow rescue"))\n        return true;'
        self.assertIn(veto, rescue)
        self.assertLess(rescue.index("if (!groundAt(botX"), rescue.index(veto))
        self.assertLess(rescue.index(veto), rescue.index("->MovePoint("))
        self.assertLess(rescue.index(veto), rescue.index("openFollowStallWatch.Walked("))
        execute = function_body(follow, r"bool FollowAction::Execute\(")
        self.assertLess(execute.index("FollowShutDoorWaitBeforeFollow("), execute.index("RescueStalledOpenFollow("))

    def test_follow_stand_edge_is_checked_before_either_walk(self):
        execute = function_body(read(FOLLOW), r"bool FollowAction::Execute\(")
        edge = function_body(execute, r"if \(leashVerdict.move == StandLeashMove::ToEdge\)")
        self.assertIn('leashVerdict.z, "follow stand edge"))\n                return false;', edge)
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
        execute = function_body(raise_action, r"bool Execute\(")
        self.assertIn('target->GetPositionZ(), "raise walk"))\n                return false;', execute)
        self.assertLess(execute.index("OwnStepShutDoorPathVetoed("), execute.index("ReachTargetAction::Execute(event)"))


if __name__ == "__main__":
    unittest.main()
