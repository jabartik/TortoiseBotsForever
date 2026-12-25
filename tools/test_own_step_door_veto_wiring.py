#!/usr/bin/env python3
"""Wiring pins for TortoiseBots.Run.OwnStepsShutDoors (default off): no bot takes its own step through a shut door.

Pure rules: tools/test_own_step_door_veto_policy.cpp. These pins prove the key is read on use in bot-led runs only, the
question asks each near shut door's own collision model (never the whole dynamic tree), every route launch place asks it,
chase/follow are judged before they start and each second while they run, and the refusal logs and writes `door-veto`.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.OwnStepsShutDoors"
REACH = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
MOVES = "ai/playerbot/strategy/actions/MovementActions.cpp"
MOVES_H = "ai/playerbot/strategy/actions/MovementActions.h"
RUN = "forever/src/host/run/TbRun.cpp"
DOOR = "forever/src/host/run/TbRunDoorWatch.cpp"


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
    def test_key_on_use_botled_only_and_docs(self):
        reach = read(REACH)
        self.assertIn(f'sConfigMgr->GetBoolDefault("{KEY}", false)', reach)
        self.assertIn("TortoiseBots::run::RunRoleOf(bot) != ai::OwnerRunRole::BotLed", reach)
        conf = read("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 0$")
        self.assertIn(f"#    {KEY}", conf)
        docs = read("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `0` |", docs)
        defaults = read("forever/tools/test_shipped_defaults.py")
        self.assertIn(f"'{KEY}': '0'", defaults)
        self.assertIn(f"'{KEY}'", defaults[defaults.index("UNPROVEN = ("):])
        changelog = read("CHANGELOG.md")
        section = changelog[changelog.index("### Dungeons"):changelog.index("### Playing with bots")]
        line = next((l for l in section.splitlines() if KEY in l), None)
        self.assertIsNotNone(line)
        self.assertLessEqual(len(line), 250)

    def test_pure_header_and_table(self):
        policy = read("runtime/OwnStepDoorVetoPolicy.h")
        for needle in ("kReaskMs = 1000", "kLogMs = 10000", "kBetweenYd = 3.0f", "RouteVetoed",
                       "BackToPartyFromFarSide", "RefusedBefore", "NoteRefused", "LogDue",
                       "VetoEventDue", "VetoEventText"):
            self.assertIn(needle, policy)
        test = read("tools/test_own_step_door_veto_policy.cpp")
        self.assertIn('#include "../runtime/OwnStepDoorVetoPolicy.h"', test)
        for name in ("route through a shut door", "open door", "wall only", "two doors",
                     "run's own ordered move", "far side", "key 0"):
            self.assertIn(name, test.lower())
        self.assertIn("RESULT: PASS", test)


class QuestionAndHost(unittest.TestCase):
    def test_one_function_next_to_the_stand_leash_rule_asks_models_only(self):
        reach = read(REACH)
        self.assertLess(reach.index("bool ai::StandLeashRouteVetoed("), reach.index("bool ai::OwnStepShutDoorVetoed("))
        body = function_body(reach, r"bool ai::OwnStepShutDoorVetoed\(PlayerbotAI\* ai, Player\* bot, std::vector<WorldPosition> const& route,\s*char const\* action, ObjectGuid const& target, bool runOwnOrder\)\s*\{")
        self.assertIn("RunNearShutDoors(bot)", body)
        self.assertIn("DoorWatch::kNearYd", body)
        self.assertIn("SightCrossesShutDoor", reach[reach.index("bool OwnStepDoorHitAt"):])
        self.assertIn("IntersectRay(ray, dist, true, phaseShift, VMAP::ModelIgnoreFlags::Nothing)", reach)
        self.assertIn("DoorWatch::kLowHeightYd", reach)
        self.assertIn("DoorWatch::kHighHeightYd", reach)
        self.assertNotIn("isInLineOfSight", body)
        self.assertNotIn("LINEOFSIGHT", body)
        self.assertIn("GAMEOBJECT_TYPE_DOOR", body)
        self.assertIn("GAMEOBJECT_TYPE_BUTTON", body)
        self.assertIn("BackToPartyFromFarSide", body)
        self.assertIn("NoteDoorVeto(bot, hit.entry, actionName)", body)
        self.assertIn("bot->GetName().c_str(), actionName.c_str(), hit.entry, hit.yd", body)
        self.assertIn("LogDue(lastLog", body)
        self.assertIn("RefusedBefore(refusedAsk[botKey]", body)

    def test_host_cache_event_and_commands_are_wired(self):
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
        self.assertIn("GAMEOBJECT_TYPE_BUTTON", door[door.index("void CollectNearDoors"):])
        self.assertIn("1000u", refresh)


class EveryLaunchPlaceAsks(unittest.TestCase):
    def setUp(self):
        self.moves = read(MOVES)
        self.reach = read(REACH)

    def test_dispatch_swim_and_ledge_sites(self):
        dispatch = function_body(self.moves, r"bool MovementAction::DispatchMovement\(")
        self.assertGreaterEqual(dispatch.count("OwnStepShutDoorVetoed(ai, bot, walkedRoute"), 1)
        self.assertIn("OwnStepShutDoorVetoed(ai, bot, singleRoute", dispatch)
        self.assertIn('OwnStepShutDoorVetoed(ai, bot, walkedRoute, getName().c_str(), leashOrderedTarget)', dispatch)
        swim = function_body(self.moves, r"static bool SwimHandoffSupportWalkVetoed\(")
        self.assertIn('OwnStepShutDoorVetoed(ai, bot, walkedRoute, "swim handoff", ObjectGuid())', swim)
        self.assertLess(swim.index("OwnStepShutDoorVetoed"), swim.index("if (!supportWalkRouteGuard)"))
        self.assertIn('core\'s own re-path hand-off (0x81/0x11 MovePoint) has no route list', self.moves)
        ledge = function_body(self.moves, r"bool MovementAction::StepDownOffLedge\(")
        self.assertIn('OwnStepShutDoorVetoed(ai, bot, route, "step down", leashOrderedTarget)', ledge)

    def test_reach_route_helpers_and_supervision_sites(self):
        helper = function_body(self.reach, r"static bool StandLeashLaunchedSplineHeld\(")
        self.assertIn("OwnStepShutDoorVetoed(ai, bot, route, action, target)", helper)
        self.assertIn("StandLeashRouteVetoed(ai, bot, source, route)", helper)
        sup = function_body(self.reach, r"void ai::StandLeashRouteSupervise\(")
        self.assertIn('OwnStepShutDoorVetoed(ai, bot, liveRoute, "point walk", ObjectGuid())', sup)
        self.assertIn('OwnStepShutDoorVetoed(ai, bot, route, "point walk", ObjectGuid())', sup)
        self.assertIn("OwnStepShutDoorPathVetoed(ai, bot, chased->GetPositionX()", sup)
        self.assertIn("nowMs - last->second >= 1000", sup)
        self.assertIn("OwnStepShutDoorVetoed(ai, bot, route, action, chased->GetGUID())", sup)

    def test_chase_and_follow_judged_before_start(self):
        follow = function_body(self.moves, r"bool MovementAction::Follow\(Unit\* target, float distance, float angle\)\s*\{")
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, doorSlotX, doorSlotY, doorSlotZ, "follow", target->GetGUID())', follow)
        self.assertIn("alreadyFollowing", follow)
        chase = function_body(self.moves, r"bool MovementAction::ChaseTo\(")
        self.assertIn('OwnStepShutDoorPathVetoed(ai, bot, targetPosition.getX(), targetPosition.getY(), targetPosition.getZ(), "chase",', chase)
        self.assertIn("alreadyChasing", chase)
        path = function_body(self.reach, r"bool ai::OwnStepShutDoorPathVetoed\(")
        self.assertIn("RunNearShutDoors(bot)", path)
        self.assertIn("DoorWatch::kNearYd", path)
        self.assertIn("from.GetPathTo(to, bot)", path)

    def test_declaration_and_route_guards_kept(self):
        header = read(MOVES_H)
        self.assertIn("OwnStepShutDoorVetoed(PlayerbotAI* ai, Player* bot, std::vector<WorldPosition> const& route,", header)
        self.assertIn("OwnStepShutDoorPathVetoed(PlayerbotAI* ai, Player* bot, float x, float y, float z, char const* action,", header)


if __name__ == "__main__":
    unittest.main()
