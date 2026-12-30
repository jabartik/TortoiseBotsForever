"""Wiring checks: the jump shortcut search asks the server turn's time budget before every path search.

One failed try of one bot made 700-800 navmesh path searches in one server turn and froze the world. The rules are in
ai/playerbot/JumpSearchPolicy.h (tested by tools/test_jump_search_policy.cpp); this pins that JumpAction asks them.

Run: python3 -m unittest forever/tools/test_jump_search_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
MOVEMENT = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()


def body(signature):
    at = MOVEMENT.index(signature)
    return MOVEMENT[at:MOVEMENT.index("\n}\n", at)]


EXECUTE = body("bool JumpAction::Execute(")
CAN_JUMP = body("bool JumpAction::CanJumpTo(")
ALONG_PATH = body("WorldPosition JumpAction::GetPossibleJumpStartFor(")
IN_RANGE = body("WorldPosition JumpAction::GetPossibleJumpStartForInRange(")


class JumpSearchBudgetWiringTest(unittest.TestCase):
    def assert_order(self, text, *parts):
        at = 0
        for part in parts:
            found = text.find(part, at)
            self.assertGreaterEqual(found, 0, part)
            at = found + len(part)

    def test_the_try_runs_on_the_worlds_budget_after_the_bots_wait(self):
        self.assert_order(EXECUTE, "bool const automatic = !owner;", "automatic && retryPause.Waits(",
                          "ai::JumpSearchMeter meter(ai::WorldJumpSearchBudget(), GameTime::GetGameTimeMS(), &WorldTimer::getMSTime, !automatic);",
                          "GetPossibleJumpStartForInRange(meter,", "GetPossibleJumpStartFor(meter,",
                          "retryPause.Clear();", "automatic && wasTry", "retryPause.Failed(")

    def test_each_direction_asks_before_its_search(self):
        self.assert_order(CAN_JUMP, "if (!meter.TimeLeft())", "CalculateJumpParameters(", "ai::JumpLandingCanWalk(",
                          "!meter.MaySearchOwnSpot() : !meter.MaySearch()", "CanWalkTo(jumpLanding,")

    def test_the_path_points_ask_and_stop(self):
        self.assert_order(ALONG_PATH, "if (!meter.MaySearch())", "dest.GetPathStepFrom(src,",
                          "if (meter.Cut() ||", "CanJumpTo(meter, p,")

    def test_the_random_points_ask_and_keep_what_was_found(self):
        self.assert_order(IN_RANGE, "meter.TimeLeft()", "ai::JumpCanRiseTo(", "if (!meter.MaySearch())",
                          "CanWalkTo(src, p,", "CanJumpTo(meter, p,", "jumpLandings.push_back(possibleLanding);",
                          "possibleLanding = jumpLandings[i];")
        self.assertNotIn("CanJumpTo(closest", MOVEMENT)

    def test_the_random_loop_ends_on_an_empty_pot_without_any_search(self):
        self.assert_order(IN_RANGE, "if (!meter.TimeLeft())", "CanJumpFromHere(",
                          "for (; tries < 500 && meter.TimeLeft(); ++tries)")

    def test_the_random_points_come_before_the_other_own_spot_directions(self):
        self.assert_order(IN_RANGE, "distanceFrom, 0, 1)", "GetReachableRandomPointOnGround(",
                          "distanceFrom, 1, ai::kJumpDirections - 1)")
        self.assert_order(ALONG_PATH, "distanceFrom, 0, 1)", "dest.GetPathStepFrom(src,",
                          "distanceFrom, 1, ai::kJumpDirections - 1)")
        self.assertNotRegex(IN_RANGE + ALONG_PATH, r"CanJumpTo\(meter, src,")
        self.assertIn("maxDistance, i, 1, true)", body("bool JumpAction::CanJumpFromHere("))

    def test_a_try_that_only_probed_the_pot_empty_waits_too(self):
        self.assert_order(EXECUTE, "wasTry = meter.Tried();", "automatic && wasTry", "retryPause.Failed(")

    def test_a_stopped_try_goes_on_at_its_direction(self):
        self.assert_order(EXECUTE, "directionResume.Start(", "GetPossibleJumpStartForInRange(meter,")
        self.assertIn("ai::JumpDirectionsFrom(meter, firstDirection > 0 ? directionResume : straight,",
                      body("bool JumpAction::CanJumpFromHere("))
        for search, before in ((IN_RANGE, "GetReachableRandomPointOnGround("), (ALONG_PATH, "dest.GetPathStepFrom(src,")):
            self.assert_order(search, "distanceFrom, 0, 1)", "directionResume.stopped &&", before)

    def test_every_new_order_drops_the_kept_one(self):
        self.assert_order(EXECUTE, 'ai->HearJumpOrder(owner != nullptr, event.getSource() == "jump order");',
                          "jumpInPlace = true;", "GetPossibleJumpStartForInRange(meter,")

    def test_an_order_without_time_is_kept_and_tried_again(self):
        self.assert_order(EXECUTE, "noTime = meter.Short();", "if (!automatic)",
                          "ai->NoteJumpOrder(!jumpPoint && noTime, asked, event.GetOwnerGuid(),",
                          'event.getSource() == "jump order",')
        ai = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        self.assert_order(ai, "keptJumpOrder.armed && !IsJumping()", "keptJumpOrder.Due(", "FindPlayer(keptJumpOwner)",
                          'DoSpecificAction("jump", ai::Event("jump order", keptJumpAsked, owner), true);')

    def test_a_players_newer_order_or_a_fight_drops_the_kept_one(self):
        ai = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        self.assert_order(ai, "keptJumpOrder.armed && !IsJumping()", "keptJumpOrder.Due(WorldTimer::getMSTime(), bot->IsInCombat())")
        self.assert_order(ai, "NoteHumanChatOrder(bot, fromPlayer,", "HearJumpOrder(true, false);",
                          "PLAYERBOT_SECURITY_ALLOW_ALL")
        self.assert_order(EXECUTE, "ai->NoteJumpOrder(", "WorldTimer::getMSTime(), bot->IsInCombat());")

    def test_no_other_search_of_the_jump_start_goes_round_the_budget(self):
        self.assertEqual(len(re.findall(r"\bCanWalkTo\(", CAN_JUMP + ALONG_PATH + IN_RANGE)), 2)
        self.assertEqual(len(re.findall(r"GetPathStepFrom\(", CAN_JUMP + ALONG_PATH + IN_RANGE)), 1)
        for call in re.findall(r"CanJumpTo\([^;]*?possibleLanding", ALONG_PATH + IN_RANGE):
            self.assertTrue(call.startswith("CanJumpTo(meter,"), call)


if __name__ == "__main__":
    unittest.main()
