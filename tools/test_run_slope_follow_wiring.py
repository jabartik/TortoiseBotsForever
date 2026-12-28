"""Bot-led follow regressions from the Shaper's Terrace entrance."""
import hashlib
import math
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
MOVE = (ACTIONS / "MovementActions.cpp").read_text()
FOLLOW = (ACTIONS / "FollowActions.cpp").read_text()
HOST = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
FLOOR = (ROOT / "ai/playerbot/policy/move/FloorLevelPolicy.h").read_text()
STALL = (ROOT / "ai/playerbot/DungeonFollowStallPolicy.h").read_text()


def body(source, signature):
    start = source.find(signature)
    if start < 0:
        raise AssertionError(f"Missing {signature}")
    return source[start:source.index("\n}\n", start)]


class RunSlopeFollowTest(unittest.TestCase):
    def test_grounded_slot_keeps_the_leads_level(self):
        samples = ((-5909.2, -988.2, 12.0, 48.8), (-5908.6, -989.2, 12.0, 47.1),
                   (-5905.4, -985.4, 14.85, 49.30), (-5909.09, -982.07, 26.19, 57.25))
        limit = re.search(r"kGroundedFollowMaxDropYd = ([0-9.]+)f", FLOOR)
        self.assertIsNotNone(limit)
        self.assertEqual(float(limit[1]), 3.0)
        for _, _, floor, feet in samples:
            self.assertGreater(feet - floor, float(limit[1]))
        feet = samples[0][3]
        self.assertFalse(feet - (feet - 3.0) > float(limit[1]))
        self.assertTrue(feet - (feet - 3.1) > float(limit[1]))
        protect = body(MOVE, "bool MovementAction::CorrectRunFollowGoal(")
        self.assertIn("PreserveGroundedFollowHeight(", protect)
        self.assertIn("ai::GroundFollowOnFoot(", protect)
        self.assertIn("target->IsFalling()", protect)
        self.assertIn("z = target->GetPositionZ();", protect)

    def test_working_follows_stay_on_the_release_path(self):
        follow = body(MOVE, "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertFalse("WalkGroundedRunFollow(" in MOVE + FOLLOW)
        self.assertFalse("IsGroundedRunFollowTarget(" in MOVE + FOLLOW)
        self.assertIn("return GuardedFollow(target, distance, angle);", follow)
        self.assertNotIn("else if (checkedStation ||", execute)

    def test_follow_source_matches_release_outside_the_two_repairs(self):
        # Pin the bodies from f1d0968389 so the comparison also works in a shallow checkout.
        follow = body(MOVE, "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        follow = re.sub(r"^    bool sunkRunGoal = false;\n", "", follow, flags=re.M)
        follow = re.sub(r"^( +)if \(sunkRunGoal\)\n\1    return walkToLeadFeet\(\);\n", "", follow, flags=re.M)
        follow = re.sub(r"^    auto const walkToLeadFeet = \[&\]\n    \{\n"
                        r'        ai::NoteFollowPlace\(bot, target, tarPos\.x, tarPos\.y, tarPos\.z, "follow-run-feet"\);\n'
                        r"        return MoveTo2\(tarPos,[^\n]*\n"
                        r"    \};\n", "", follow, flags=re.M)
        follow = re.sub(r"^( {16}float) (dest[XYZ] = slotSameFloor)", r"\1 const \2", follow, flags=re.M)
        rescue = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        rescue = re.sub(r"^    if \(!ground && !inWater && watch\.WalkDue\(nowMs\) && "
                        r"nowMs - watch\.anchorMs >= kDungeonFollowStallMs\)\n    \{\n"
                        r"        if \(auto const track = WalkStalledRunFollow\(followTarget\)\)\n"
                        r"        \{\n            moved = \*track;\n            watch\.Walked\(nowMs, moved\);\n"
                        r"            return true;\n        \}\n    \}\n", "", rescue, flags=re.M)
        move_to = body(MOVE, "bool MovementAction::MoveTo2(")
        move_to = move_to.replace(", bool recordedRunFollow", "")
        move_to = move_to.replace("(groundFollow || recordedRunFollow) && followWalk && exactRoute &&\n       ",
                                  "groundFollow && followWalk && exactRoute &&")
        move_to = move_to.replace("bool leadTrackPath = recordedRunFollow && exactPath;", "bool leadTrackPath = false;")
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        dispatch = dispatch.replace("    // The recorded walk already checked support at these heights.\n"
                                    "    bool const recordedRunFollow = exactRoute && leadTrackPath;\n", "")
        cases = (
            (follow, "a6fb12a8043d1cb20e4137375da1519b05f61402fc924332eaf1bfe8381dd07a"),
            (body(MOVE, "bool MovementAction::GuardedFollow("),
             "2eff8971accba25b8a14d2def120c807571d8a4a886852cdb3e263e822fe8956"),
            (body(MOVE, "bool MovementAction::FollowOutsideCloud("),
             "82cd84b040b90363472251fab1098355125db30ae01064135d12e709da2bc5b0"),
            (move_to, "3b62749615b3e873f873078f615e8f3203caa49aede02b91abab264ef6fec17e"),
            (dispatch, "89b0ea62a95e1e6c91ef56682beb3cb653bc5e566a36d619ceb9baf9ae0c43fd"),
            (body(FOLLOW, "bool FollowAction::ExecuteFollow("),
             "2f88c0e729ee3a833b4b6c32405fadb37cdb176ed674fd4b764695327b80d38b"),
            (rescue, "1a5a7e86793f9a4bbfc9f4936d85638830641d35e7c02bf0f158dcfddc7cab42"),
            (body(FOLLOW, "bool FollowAction::isUseful()"),
             "3b25555cd980a24cb5ea5e603c8f3c2beedff5d98c63ec9b517de4bc505a3e0d"),
        )
        for current, expected in cases:
            with self.subTest(function=current.splitlines()[0]):
                unchanged = re.sub(r"^ +(?:sunkRunGoal = )?CorrectRunFollowGoal\([^\n]*;\n", "", current, flags=re.M)
                unchanged = unchanged.replace(" && !recordedRunFollow", "")
                self.assertEqual(hashlib.sha256(unchanged.encode()).hexdigest(), expected)

    def test_stalled_run_attempts_the_recorded_descent(self):
        start = (-5912.0, -980.0, 60.0)
        stuck = (-5909.09, -982.07, 57.25)
        end = (-5891.0, -1007.0, 11.0)
        self.assertLess(math.dist(start, stuck), 6.0)
        self.assertGreater(stuck[2] - end[2], 14.5)
        rescue = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        self.assertIn("nowMs - watch.anchorMs >= kDungeonFollowStallMs", rescue)
        self.assertIn("constexpr uint32_t kDungeonFollowStallMs = 2000", STALL)
        self.assertLess(rescue.index("if (!stalled)"), rescue.index("WalkStalledRunFollow("))
        self.assertLess(rescue.index("WalkStalledRunFollow("), rescue.index("StepDownOffLedge("))
        walk = body(MOVE, "std::optional<bool> MovementAction::WalkStalledRunFollow(")
        for guard in ("RunLeadTrail(bot, true)", "PATHFIND_INCOMPLETE", "6.0f", "IsWithinLOSInMap(",
                      "kDirectMaxDropYd", "SegmentIsShaft("):
            self.assertIn(guard, walk)
        self.assertLess(walk.index("if (reaches(lead))"), walk.index("std::sort("))
        self.assertIn("std::sort(", walk)
        self.assertIn("MoveTo2(", walk)
        self.assertNotIn("Teleport", walk)

    def test_door_readers_keep_their_original_trail(self):
        record = body(HOST, "static void NoteLeadTrail(")
        self.assertIn("FollowShutDoorWaitSec()", record)
        self.assertIn("GateTrailNote(rec.run,", record)
        self.assertIn("GateTrailNote(rec.stalledFollowTrail,", record)
        read = body(HOST, "std::vector<ai::ApproachPoint> const* BotRunLeadTrail(")
        self.assertIn("forStalledFollow &&", read)
        self.assertRegex(read, r"rec->stalledFollowTrail : rec->run\.gateTrail;")


if __name__ == "__main__":
    unittest.main()
