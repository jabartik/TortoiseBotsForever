"""Wiring checks for the crowd-sidestep wake guard (MoveOutOfCollisionAction).

The rules are pure in ai/playerbot/policy/combat/MoveOutCollisionPolicy.h and tested in C++ by
tools/test_move_out_collision_policy.cpp. This file pins what the policy cannot see: in dungeons and raids (bot-led or
player-led) the idle pack list is read once per Execute, both ways through Execute (the 9 random tries and the old style
one) refuse a step that wakes a pack, a failed search throttles the next scan to once per 2 s, and the open world path is
unchanged (no read, no throttle, no new config key).

Run: python3 -m unittest tools/test_move_out_collision_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
MOVEMENT_CPP = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
MOVEMENT_H = (ROOT / "ai/playerbot/strategy/actions/MovementActions.h").read_text()
REACH_CPP = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
POLICY = (ROOT / "ai/playerbot/policy/combat/MoveOutCollisionPolicy.h").read_text()

EXECUTE_SIG = "bool MoveOutOfCollisionAction::Execute(Event& event)"


def braces(text, sig):
    start = text.index(sig)
    open_at = text.index("{", start)
    depth = 0
    for i in range(open_at, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[start:i + 1]
    raise AssertionError("unbalanced body of " + sig)


class PolicyWiring(unittest.TestCase):
    def setUp(self):
        self.execute = braces(MOVEMENT_CPP, EXECUTE_SIG)

    def test_policy_is_included_and_built_on_the_existing_pack_check(self):
        self.assertIn('#include "playerbot/policy/combat/MoveOutCollisionPolicy.h"', MOVEMENT_CPP)
        self.assertIn("StandPullSupportWalkPassesIdlePack(", POLICY)
        self.assertIn("StandPullIdlePack", POLICY)
        self.assertIn("kMoveOutCollisionWakeMarginYd = 2.0f", POLICY)
        self.assertIn("kMoveOutCollisionRetryMs = 2000", POLICY)

    def test_idle_packs_are_read_once_per_execute_not_per_point(self):
        self.assertEqual(self.execute.count("CollisionIdlePacksRead("), 1)
        self.assertIn("std::vector<ai::StandPullIdlePack> idlePacks;", self.execute)
        read = self.execute.index("CollisionIdlePacksRead(")
        loop = self.execute.index("GetReachableRandomPointOnGround(")
        self.assertLess(read, loop)

    def test_reader_is_the_existing_leash_read(self):
        self.assertIn("void CollisionIdlePacksRead(PlayerbotAI* ai, Player* bot, std::vector<StandPullIdlePack>& out);",
                      MOVEMENT_H)
        reader = braces(REACH_CPP, "void ai::CollisionIdlePacksRead(")
        self.assertIn("StandLeashIdlePacksOf(ai, bot, out)", reader)
        self.assertNotIn("possible targets no los", reader)

    def test_scope_is_dungeon_or_raid_only(self):
        self.assertIn("IsDungeon()", self.execute)
        self.assertIn("IsRaid()", self.execute)
        guard = self.execute.index("wakeGuard")
        self.assertIn("if (!wakeGuard || idlePacks.empty())", self.execute)
        self.assertLess(guard, self.execute.index("WalkWakesIdlePack("))

    def test_retry_is_throttled_to_two_seconds_after_a_failed_search(self):
        due = self.execute.index("MoveOutCollisionSearchDue(")
        read = self.execute.index("CollisionIdlePacksRead(")
        self.assertLess(due, read)
        self.assertIn("wakeRetryMs = nowMs;", self.execute)
        self.assertIn("wakeRetrySet = true;", self.execute)
        self.assertIn("wakeRetrySet = false;", self.execute)

    def test_both_ways_through_execute_check_the_idle_packs(self):
        # The 9 random tries (first moveAside) and the old-style one (second moveAside) both ask wakesPack first.
        self.assertEqual(self.execute.count("if (moveAside("), 2)
        self.assertEqual(self.execute.count("MoveTo(bot->GetMapId("), 1)
        self.assertEqual(self.execute.count("wakesPack("), 2)
        first_move = self.execute.index("if (moveAside(")
        second_move = self.execute.index("if (moveAside(", first_move + 1)
        first_check = self.execute.index("wakesPack(")
        second_check = self.execute.index("wakesPack(", first_check + 1)
        self.assertLess(first_check, first_move)
        self.assertLess(second_check, second_move)
        self.assertIn("GetReachableRandomPointOnGround(", self.execute[:first_move])

    def test_iteration_also_asks_the_existing_force_keepout_and_exit_triggers(self):
        for guard in ("EndPointInCreatureAuraKeepout(", "SpotInExitTrigger("):
            self.assertGreaterEqual(self.execute.count(guard), 2)

    def test_both_sidestep_paths_refuse_a_shut_door_before_moving(self):
        random_tries, old_style = self.execute.split("// old style", 1)
        for branch, point, refusal in (
            (random_tries, "randomPoint.getX(), randomPoint.getY(), randomPoint.getZ()", "continue;"),
            (old_style, "oldX, oldY, oldZ", "return noMove();"),
        ):
            with self.subTest(point=point):
                guard = f"if (behindDoor({point}))"
                before_move, _ = branch.split(f"if (moveAside({point}))", 1)
                self.assertIn(guard, before_move)
                self.assertEqual(before_move.split(guard, 1)[1].strip(), refusal)

    def test_a_side_step_checks_the_place_it_really_ends_at(self):
        aside = self.execute[self.execute.index("auto const moveAside"):]
        self.assertLess(aside.index("FormationSpotRiseAllowed("), aside.index("MoveTo(bot->GetMapId(), x, y, z)"))
        self.assertLess(aside.index("MoveTo(bot->GetMapId(), x, y, z)"), aside.index("launchGuard = {};"))

    def test_follow_hold_reports_the_shut_door_without_a_move_attempt(self):
        follow = braces(MOVEMENT_CPP, "bool MovementAction::GuardedFollow(")
        refusal = braces(follow, "if (read == ai::FormationSlotRead::NoSpot || read == ai::FormationSlotRead::Waiting)")
        self.assertIn("heldReason = MOVE_FAIL_HELD_SHUT_DOOR;", refusal)
        self.assertIn("return false;", refusal)

    def test_no_new_config_key(self):
        self.assertNotIn("GetBoolDefault", self.execute)
        self.assertNotIn("sConfigMgr", self.execute)
        self.assertNotIn("GetBoolDefault", POLICY)


if __name__ == "__main__":
    unittest.main()
