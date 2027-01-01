"""The measured Shadowfang Keep hole policy and its movement entry points."""
import csv
import math
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
MOVEMENT = (ACTIONS / "MovementActions.cpp").read_text()
REACH = (ACTIONS / "ReachTargetActions.h").read_text()
TRACE = (ROOT / "runtime/RunTrace.cpp").read_text()
POLICY = (ROOT / "runtime/MeshHolePolicy.h").read_text()
PULL = (ACTIONS.parent / "triggers/PullTriggers.cpp").read_text()
PULL_ACTION = (ACTIONS / "PullActions.cpp").read_text()
PREPARE = "std::optional<bool> PrepareMeshHoleWalk("


def body(source, signature):
    first = source.index(signature)
    return source[first:source.index("\n}", first)]


def box(number):
    low, high, *exits = re.findall(r"\{([-\d.f]+, [-\d.f]+, [-\d.f]+)\}",
                                  POLICY.split(f"    {{{number}, ", 1)[1].split("},\n    {", 1)[0])
    return [tuple(float(coord.rstrip("f")) for coord in point.split(", ")) for point in (low, high, *exits)]


def inside(point, number):
    low, high, *_ = box(number)
    return all(lo <= value <= hi for lo, value, hi in zip(low, point, high))


class MeshHoleWiringTest(unittest.TestCase):
    def test_measured_policy_exists(self):
        policy = ROOT / "runtime/MeshHolePolicy.h"
        self.assertTrue(policy.is_file())
        self.assertIn("kShadowfangKeep", policy.read_text())

    def test_point_launches_ask_once(self):
        for signature in ("bool MovementAction::MoveTo2(", "bool MovementAction::LaunchLandWalk(",
                          "bool ai::RunDoorPoint("):
            with self.subTest(signature=signature):
                self.assertEqual(body(MOVEMENT, signature).count("PrepareMeshHoleWalk("), 1)
        self.assertNotIn("PrepareMeshHoleWalk(", body(MOVEMENT, "bool MovementAction::DispatchMovement("))
        point = body(MOVEMENT, "bool ai::RunDoorPoint(")
        self.assertRegex(point, r"if \(\*result && bot->movespline->GetId\(\) != before\)\s+ResumeMeshHolePoint\(")
        resume = body(MOVEMENT, "static void ResumeMeshHolePoint(")
        self.assertIn("owner->MovementEpoch() == epoch", resume)
        self.assertIn("bot->movespline->GetId() != spline", resume)
        self.assertIn("ai::RunDoorPoint(owner, bot", resume)
        self.assertIn("return MoveTo2(", body(MOVEMENT, "bool MovementAction::MoveTo(uint32 mapId"))
        self.assertIn("if (MoveTo(", body(MOVEMENT, "bool TankFaceAwayAction::Execute("))

    def test_targeted_launches_ask_once(self):
        for signature in ("bool MovementAction::GuardedChase(", "bool MovementAction::GuardedFollow("):
            with self.subTest(signature=signature):
                self.assertEqual(body(MOVEMENT, signature).count("MeshHoleUnitWalk("), 1)
        self.assertEqual(body(MOVEMENT, "bool MovementAction::ChaseNearTarget(").count("MeshHoleUnitWalk("), 1)
        self.assertEqual(REACH.count("MeshHoleUnitWalk("), 1)
        self.assertEqual(body(MOVEMENT, "std::optional<bool> MovementAction::MeshHoleUnitWalk(")
                         .count("PrepareMeshHoleWalk("), 1)

    def test_plan_rows_bypass_the_repair(self):
        prepare = body(MOVEMENT, "std::optional<bool> PrepareMeshHoleWalk(")
        self.assertLess(prepare.index("MeshHolePlanPoint("), prepare.index("MeshHoleEscape("))

    def test_escape_is_bounded_and_traced(self):
        escape = body(MOVEMENT, "std::optional<bool> MeshHoleEscape(")
        for check in ("distance > 16.0f", "tests >= 6", "from.Distance(memo.from) >= 1.0f",
                      "from.z + 1.2f", "end.z + 1.2f", "floor(p) < p.z - 1.0f",
                      "init.MovebyPath(points)", '"mesh-hole no exit"'):
            self.assertIn(check, escape)
        self.assertNotIn("PathGenerator", escape)
        note = body(TRACE, "void RunTraceSession::NoteBotEvent(")
        self.assertIn('bool const meshHole = eventName == "mesh-hole";', note)
        condition = 'if (pullRefused || targetReselect || meshHole || eventName == "rogue_strike_refused")'
        branch = note[note.index(condition):]
        self.assertIn("e.ev = eventName;", branch[:branch.index("else if")])

    def test_escape_checks_the_door_and_the_callers_guard_before_launching(self):
        escape = body(MOVEMENT, "std::optional<bool> MeshHoleEscape(")
        launch = escape.index("init.Launch()")
        for guard in ("(*launchGuard)(points)", "ai::RunWalkDoorVetoed(ai, bot, points, action)"):
            self.assertLess(escape.index(guard), launch)

    def test_the_edge_probe_is_followed_by_an_exit_check(self):
        escape = body(MOVEMENT, "std::optional<bool> MeshHoleEscape(")
        self.assertLess(escape.index("memo.hole == &hole && memo.edge"), escape.index("memo = {"))
        self.assertLess(escape.index("ExitForBot(hole, from, goal, clear)"), escape.index("else if (!triedEdge)"))
        prepare = body(MOVEMENT, PREPARE)
        self.assertRegex(prepare, r"if \(memo\.edge && memo\.hole && from\.Distance\(memo\.end\) < 0\.1f\)\s+"
                                  r"source = memo\.hole;")

    def test_box_five_fixed_point_prefers_the_nearer_free_exit(self):
        goal = (-186.8, 2223.6, 79.8)
        _, _, _, west, east = box(5)
        self.assertTrue(inside(goal, 5))
        self.assertAlmostEqual(math.dist(east, goal), 11.24, places=2)
        self.assertAlmostEqual(math.dist(west, goal), 3.32, places=2)

        prepare = body(MOVEMENT, PREPARE)
        self.assertIn("fixedPoint ? mesh::ExitForBot(*goalHole, goal, goal, free)", prepare)
        self.assertIn("end.isPathTo(path)", prepare)
        self.assertIn("!ai::RouteCrossesShutDoor(bot, path, end)", prepare)
        self.assertIn("nearest ? *nearest : mesh::ExitForGoal(*goalHole, enemy ? goal : from, goal)", prepare)

    def test_box_five_pull_returns_at_the_selected_exit(self):
        goal = (-186.8, 2223.6, 79.8)
        _, _, _, west, east = box(5)
        self.assertLess(math.dist(west, goal), 5)
        self.assertGreater(math.dist(east, goal), 5)
        move = body(MOVEMENT, "bool MovementAction::MoveTo2(")
        pull = body(PULL, "bool PullEndTrigger::IsActive(")
        self.assertIn("meshHolePullExit", move[move.index("if (redirected)"):])
        self.assertIn("meshHolePullExit.reset()", body(PULL_ACTION, "bool PullRequestAction::Execute("))
        self.assertIn("bot->GetDistance(pullPosition.x, pullPosition.y, pullPosition.z) <= followRange", pull)
        self.assertIn("bot->GetDistance(exit->x, exit->y, exit->z) <= followRange", pull)

    def test_leg_one_step_nine_ranged_approach_depends_on_where_caster_stands(self):
        fixture = ROOT / "forever/tools/testdata/shadowfang_keep-1225-units.tsv"
        with fixture.open() as source:
            row = next(row for row in csv.DictReader(source, delimiter="\t")
                       if (row["key"], row["entry"], row["idx"]) == ("1:9", "3853", "1"))
        target = tuple(float(row[axis]) for axis in "xyz")
        outside, within = (-175.0, 2229.0, 80.1), (-180.0, 2223.0, 80.1)
        spell_range, stop_distance = 10.0, 7.0
        self.assertTrue(inside(target, 7))
        self.assertAlmostEqual(min(math.dist(target, exit) for exit in box(7)[2:]), 1.93, places=2)
        self.assertFalse(any(inside(outside, number) for number in range(1, 11)))
        self.assertTrue(inside(within, 5))
        self.assertGreater(math.dist(outside, target), spell_range)
        self.assertGreater(math.dist(within, target), spell_range)

        prepare = body(MOVEMENT, PREPARE)
        ranged = re.search(r"if \(enemy && (\w+) >= ([\d.]+)f && !source\)\s+return std::nullopt;", prepare)
        self.assertIsNotNone(ranged)
        metric, threshold = ranged.groups()
        self.assertEqual(float(threshold), 8.0)
        distances = {"range": stop_distance, "spellRange": spell_range}
        self.assertGreaterEqual(distances[metric], float(threshold), "Use the ordinary walk from outside the gaps")
        self.assertIn("source = mesh::FindHole(map, from);", prepare)
        self.assertLess(ranged.start(), prepare.index("MeshHoleEscape("))

    def test_hostile_spell_walks_pass_the_spell_range_and_keep_the_stop_distance(self):
        reach = "MeshHoleUnitWalk(target, chaseDist, MeshHoleSpellRange(), false,"
        self.assertIn(reach, REACH)
        self.assertLess(REACH.index(reach), REACH.index("MoveIntoRange(target, chaseDist)"))
        self.assertIn("float MeshHoleSpellRange() const override { return range; }", REACH)
        for signature, target in (("bool MovementAction::GuardedChase(", "target"),
                                  ("bool MovementAction::ChaseNearTarget(", "chased")):
            with self.subTest(signature=signature):
                self.assertIn(f"MeshHoleUnitWalk({target}, distance, std::max(distance, MeshHoleSpellRange()))", body(MOVEMENT, signature))
        unit = body(MOVEMENT, "std::optional<bool> MovementAction::MeshHoleUnitWalk(")
        self.assertRegex(unit, r"PrepareMeshHoleWalk\([\s\S]*?stopDistance, spellRange, pull \?")
        prepare = body(MOVEMENT, PREPARE)
        self.assertIn("bool const ranged = spellRange > ATTACK_DISTANCE;", prepare)
        self.assertIn("inReach ? inReach() : bot->GetDistance(enemy) <= stopDistance", prepare)

    def test_melee_reach_and_pulls_keep_their_range_rules(self):
        _, _, near_exit, _ = box(7)
        target = (-175.9, 2213.1, 80.1)
        self.assertTrue(inside(target, 7))
        self.assertFalse(any(inside(near_exit, number) for number in range(1, 11)))
        self.assertLess(math.dist(near_exit, target), 5.0)
        prepare = body(MOVEMENT, PREPARE)
        self.assertRegex(prepare, r": bot->IsWithinMeleeRange\(enemy\)\) &&\s*bot->IsWithinLOSInMap\(enemy,")
        self.assertIn("exit.Distance(goal) >= bot->GetMeleeRange(enemy)", prepare)
        unit = body(MOVEMENT, "std::optional<bool> MovementAction::MeshHoleUnitWalk(")
        self.assertIn('bool const body = pull && pull->GetPullActionName() == "reach pull";', unit)
        self.assertRegex(unit, r"if \(pull\)\s+spellRange = stopDistance = body \? 0\.0f : pull->GetRange\(\);")
        self.assertRegex(unit, r'if \(getName\(\) == "reach melee"\)\s+spellRange = stopDistance = 0\.0f;')

    def test_healer_flee_refuses_the_box_before_walking(self):
        healer, landing, attacker = (-175.0, 2226.0, 80.1), (-186.8, 2223.6, 79.8), (-172.0, 2220.5, 79.76)
        self.assertTrue(inside(landing, 5))
        self.assertFalse(any(inside(healer, number) for number in range(1, 11)))
        self.assertAlmostEqual(math.dist(attacker, box(5)[4]), 4.0)

        flee = body(MOVEMENT, "bool MovementAction::Flee(")
        self.assertRegex(flee, r"if \(mesh::FindHole\(bot->GetMapId\(\), .*\) &&\s+MeshHoleRun\(bot\)\)\s+return false;")
        self.assertIn("if (fleeMeshHoleRefused)\n            return false;", flee)
        for name in ("FleeAlongLeadTrail", "FleeStepAway"):
            walk = body(MOVEMENT, f"bool MovementAction::{name}(")
            self.assertLess(walk.index("if (fleeMeshHoleRefused)"), walk.index("NoteFleeDispatch("))
        move = body(MOVEMENT, "bool MovementAction::MoveTo(uint32 mapId")
        self.assertLess(move.index("fleeMeshHoleRefused = true;"), move.index("return MoveTo2("))

    def test_inside_escape_keeps_its_original_exit_selection(self):
        prepare = body(MOVEMENT, PREPARE)
        escape = body(MOVEMENT, "std::optional<bool> MeshHoleEscape(")
        self.assertLess(prepare.index("MeshHoleEscape("), prepare.index("fixedPoint ? mesh::ExitForBot("))
        self.assertIn("ExitForBot(hole, from, goal, clear)", escape)


if __name__ == "__main__":
    unittest.main()
