#!/usr/bin/env python3
"""No running core follow and no walk of a bot's own leads out of the instance past its master (#1265).

Run: python3 -m unittest forever/tools/test_1265_exit_follow_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text()


def function(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


STRATEGY = read("ai/playerbot/strategy/generic/FollowMasterStrategy.cpp")
TRIGGERS = read("ai/playerbot/strategy/triggers/RangeTriggers.h")
CONTEXT = read("ai/playerbot/strategy/triggers/TriggerContext.h")
SLICE = read("forever/src/slice/SliceAiObjectContext.cpp")  # the registry the module builds from
MOVES = read("ai/playerbot/strategy/actions/MovementActions.cpp")
FORMATIONS = read("ai/playerbot/strategy/values/Formations.cpp")


class ExitFollowWiring(unittest.TestCase):
    def test_a_running_follow_is_stopped_by_a_reaction_checked_every_tick(self):
        start = STRATEGY.index("void FollowMasterStrategy::InitReactionTriggers(")
        reactions = STRATEGY[start:STRATEGY.index("\n}\n", start)]
        self.assertIn('"exit follow",\n        NextAction::array(0, new NextAction("stop follow"', reactions)
        self.assertIn('creators["exit follow"] = [](PlayerbotAI* ai) { return new ExitFollowTrigger(ai); };', CONTEXT)
        self.assertIn('creators["exit follow"] = [](PlayerbotAI* ai) { return new ExitFollowTrigger(ai); };', SLICE)
        start = TRIGGERS.index("class ExitFollowTrigger")
        trigger = TRIGGERS[start:TRIGGERS.index("class StopFollowTrigger", start)]
        self.assertIn('Trigger(ai, "exit follow", 1)', trigger)
        self.assertIn("FOLLOW_MOTION_TYPE", trigger)
        self.assertIn("ai::FollowNearExit(bot, target, bot->GetCombatReach() + target->GetCombatReach())", trigger)
        # the hold skips a bot on a transport, so a stopped follow there would only start again
        self.assertIn("bot->GetTransport() ||", trigger)

    def test_the_running_follow_is_not_judged_by_the_formations_moved_slot(self):
        # Near formation, follow started mid-room, leader stops with his back 3 yd from the exit: the formation's slot is
        # already moved clear of it, the core follow keeps its own angle and walks into it.
        start = TRIGGERS.index("class ExitFollowTrigger")
        trigger = TRIGGERS[start:TRIGGERS.index("class StopFollowTrigger", start)]
        for slot in ("\"formation\"", "getOffset", "GetAngle", "GetLocation"):
            self.assertNotIn(slot, trigger)
        self.assertNotIn("FollowTouchesExit", FORMATIONS)

    def test_both_launches_judge_the_final_path_before_the_bot_moves(self):
        for name, path in (("DispatchMovement", "pointPath"), ("LaunchLandWalk", "points")):
            move = function(MOVES, f"bool MovementAction::{name}(")
            call = f"ai::PathCrossesExit(bot, {path})"
            spline = move.index(f"init.MovebyPath({path});")
            final_line = move.index("= std::move(*replacement);")
            if path == "pointPath":
                final_line = move.index("pointPath.swap(doorPrefix);", final_line)
            generator = move.index("new DispatchedPathPointGenerator(", final_line)
            self.assertRegex(move[final_line:generator], re.escape(call) + r"[^{};]*\s*\{?\s*"
                             r"(?:[^{}]*?\s+)?return false;")
            self.assertLess(generator, spline)
            self.assertLess(spline, move.index("init.Launch()"))

    def test_a_door_approach_is_judged_on_the_prefix_it_walks(self):
        dispatch = function(MOVES, "bool MovementAction::DispatchMovement(")
        prefix = dispatch.index("pointPath.swap(doorPrefix);")
        door = "ai::RunWalkDoorVetoed(ai, bot, pointPath,"
        self.assertIn(door, dispatch[:prefix])
        for guard in ("ai::StandLeashFallbackLandingAllowed", "ai::StandLeashRouteVetoed",
                      "ai::LedgeHoldRouteRefused(ai, bot, pointPath)", "ai::LedgeHoldStepOutRefused(ai, bot, pointPath",
                      "ai::SideRoomRouteRefused(ai, bot, pointPath)", "CloudWalkVerdict(clouds, pointPath.back().x",
                      "!launchGuard(pointPath)", "ai::PathCrossesExit(bot, pointPath)"):
            self.assertIn(guard, dispatch[prefix:dispatch.index("init.MovebyPath(pointPath);")])

    def test_both_kinds_of_follow_replacement_pass_the_exit_rule(self):
        helper = function(MOVES, "static std::optional<Movement::PointsArray> FollowDetourReplacement(")
        route = function(MOVES, "static bool FollowRouteClear(")
        self.assertRegex(route, r"return !ai::PathCrossesExit\(bot, line\) &&")
        self.assertIn("FollowRouteClear(ai, bot, line, nullptr, {}, !checkFloor) &&", helper)
        self.assertRegex(helper, r"if \(routeClear\(line\)\)\s*return line;")
        self.assertIn("return routeClear(line, checkFloor);", helper)
        timed = function(MOVES, "static bool SwapFollowDetour(")
        self.assertLess(timed.index("FollowDetourReplacement("), timed.index("init.MovebyPath(*replacement)"))
        self.assertIn('!ai::RunWalkDoorVetoed(ai, bot, line, "follow", false)', route)
        off_mesh = function(MOVES, "bool MovementAction::TryFollowFromOffMesh(")
        self.assertIn("if (ai::PathCrossesExit(bot, line) || ai::PlayerDungeonFollowRouteBlocked(ai, bot, line, spot))\n"
                      "            return false;", off_mesh)
        self.assertRegex(off_mesh, r"MoveTo2\(end,[^;]+&leg,")
        self.assertIn(") && safeRoute(line);", off_mesh[off_mesh.index("return ai::FollowIslandRimClear("):])

    def test_a_detour_after_a_ground_brake_waits_for_a_new_path(self):
        for name, owner, start in (("static bool SwapFollowDetour(", "ai", "start"),
                                   ("bool MovementAction::LaunchLandWalk(", "botAi", "botPos.getVector3()")):
            move = function(MOVES, name)
            self.assertNotIn("BrakePlayerGroundWalk(", move)
            self.assertNotRegex(move, r"StopMoving\([^)]+\)")
            stopped = move.rindex(f"{owner}->StopMoving();")
            launch = move.index("init.MovebyPath(", stopped)
            self.assertRegex(move[stopped:launch],
                             re.escape(f"WalkStartLeft(bot, {start}))")
                             + r"\s*return false;")

    def test_a_master_who_left_is_followed(self):
        start = FORMATIONS.index("bool ai::PathCrossesExit(")
        body = FORMATIONS[start:FORMATIONS.index("\n}\n", start)]
        self.assertIn("master->GetMap() == bot->GetMap()", body)
        self.assertIn("!botAi->PortalFollowActive()", body)
        self.assertIn("ai::ExitPathCrosses(", body)


if __name__ == "__main__":
    unittest.main()
