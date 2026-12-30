"""Wiring checks for a player's own walks and shut doors (#1319): the raise walk and the walks to an enemy.

The behaviour is played by forever/tools/test_player_door_walk_play.py (the door rules) and
forever/tools/test_raise_action_play.py (the raise walk). These pins keep the calls in place.
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


REACH = read("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
ACTIONS = read("ai/playerbot/strategy/actions/ReachTargetActions.h")
MOVEMENT = read("ai/playerbot/strategy/actions/MovementActions.cpp")
POSSIBLE = read("ai/playerbot/strategy/values/PossibleAttackTargetsValue.cpp")
AI = read("ai/playerbot/PlayerbotAI.cpp")
GROUND = read("forever/src/host/TbGroundFollowWalk.h")
CHOOSE = read("ai/playerbot/strategy/actions/ChooseTargetActions.cpp")


def body(text, start, end="\n}\n"):
    i = text.find(start)
    if i < 0:
        raise AssertionError("not found: " + start)
    j = text.find(end, i + len(start))
    if j < 0:
        raise AssertionError("no end for: " + start)
    return text[i:j]


class PlayerDoorWalkWiringTest(unittest.TestCase):
    def test_blackrock_depths_return_uses_the_same_door_rule_at_each_check(self):
        leg = body(REACH, "ai::RaiseWalkLeg ai::RaiseWalkLegFor(")
        self.assertLess(leg.index("PlayerDungeonShutDoorOnWay(ai, bot, prefix)"), leg.index("out.hasLeg = true"))
        for signature in ("bool HasNearbyShutDoor(Player* bot,", "DoorWatch::NearDoor const* FirstShutDoorOnRoute(",
                          "std::vector<DoorWatch::NearDoor> const* PlayerDungeonGates(",
                          "bool ai::FollowFindClosedDoorOnSegment("):
            with self.subTest(signature=signature):
                self.assertIn("IgnoreBrdFakeDoor(", body(REACH, signature))
        for source, signature in ((GROUND, "inline bool GroundDropLine("),
                                  (GROUND, "bool GroundCrossingLineClear("),
                                  (MOVEMENT, "static bool FollowGroundLineClear("),
                                  (MOVEMENT, "bool MovementAction::TryFollowRescueDrop(")):
            with self.subTest(signature=signature):
                self.assertIn("FollowFindClosedDoorOnSegment(", body(source, signature))

    def test_no_shut_door_near_means_no_search(self):
        way = body(REACH, "bool ai::PlayerDungeonShutDoorOnWay(")
        self.assertLess(way.index("PlayerDungeonHasShutDoor("), way.index("FirstShutDoorOnRoute("))
        enemy = body(REACH, "bool ai::PlayerDungeonEnemyBehindDoor(")
        self.assertLess(enemy.index("PlayerDungeonHasShutDoor("), enemy.index("GetPathTo("))

    def test_every_reach_to_an_enemy_asks_before_it_moves(self):
        execute = body(ACTIONS, "virtual bool ExecuteReach(Event& event)", "\n        // How a reach action closes")
        ask = execute.index("if (!isFriend && ai::PlayerDungeonEnemyBehindDoor(ai, bot, target, false, range))")
        for move in ("StepDownOffLedge(", "MoveIntoRange(", "MoveNear("):
            self.assertLess(ask, execute.index(move))
        # Before the give-up clock: a shut door does not put the enemy's kind on the "unreachable" list.
        self.assertLess(ask, execute.index('"unreachable entries"'))

    def test_an_enemy_behind_a_shut_door_is_no_pick(self):
        valid = body(POSSIBLE, "bool PossibleAttackTargetsValue::IsValid(")
        self.assertIn("ai::PlayerDungeonEnemyBehindDoor(viewerAi, player, target, true)", valid)

    def test_a_running_chase_is_stopped_at_a_shut_door(self):
        net = body(REACH, "void PlayerDungeonFollowDoorNet(")
        self.assertIn("CHASE_MOTION_TYPE", net)
        self.assertLess(net.index("HasNearbyShutDoor("), net.index("world.Running("))
        self.assertLess(net.index("FirstShutDoorOnRoute("), net.index("FollowDoorStop("))

    def test_the_raise_walk_checks_each_part_and_each_stand(self):
        leg = body(REACH, "ai::RaiseWalkLeg ai::RaiseWalkLegFor", "bool ai::StandLeashRouteVetoed")
        self.assertGreaterEqual(leg.count("ai::PlayerDungeonShutDoorOnWay("), 4)
        stand = body(REACH, "std::pair<TortoiseBots::partyraise::StandAnswer")
        self.assertIn("ai::PlayerDungeonShutDoorOnWay(ai, bot, path)", stand)
        walk = body(MOVEMENT, "bool MovementAction::MoveTo2(")
        self.assertRegex(walk, re.compile(r'followWalk = .*?"move_raise".*?;', re.S))

    def test_the_door_line_has_its_own_words(self):
        self.assertIn("PartyRaiseSayNoWayOnce(target, false, true)", body(AI, "bool PlayerbotAI::PartyRaiseBlocked("))
        said = body(AI, "void PlayerbotAI::PartyRaiseSayNoWayOnce(")
        for word in ("kRaiseShutDoorSaid", "RaiseShutDoorLine("):
            self.assertIn(word, said)
        action = body(ACTIONS, "class ReachPartyMemberToResurrectAction", "class ReachPartyMemberForTotemAction")
        self.assertIn("ai->PartyRaiseSayNoWayOnce(target, false, true)", action)

    def test_the_tanks_rescue_walk_is_checked_too(self):
        walk = body(MOVEMENT, "bool MovementAction::MoveTo2(")
        self.assertRegex(walk, re.compile(r'enemyWalk = [^;]*?"tank assist"[^;]*?;', re.S))
        assist = body(CHOOSE, "bool TankAssistAction::Execute(")
        ask = assist.index("ai::PlayerDungeonEnemyBehindDoor(ai, bot, target)")
        self.assertLess(ask, assist.index("TryWarriorRescueGapCloser("))
        self.assertLess(ask, assist.index('"tank assist");'))

    def test_the_tank_rescue_asks_the_same_player_as_the_doors(self):
        tank = read("ai/playerbot/strategy/values/TankTargetValue.cpp")
        pick = body(tank, "Unit* TankTargetValue::Calculate()")
        self.assertIn("Player* const leader = ai::PlayerDungeonRealPlayer(ai, bot);", pick)
        self.assertNotIn("GetLeaderGUID()", pick[:pick.index("PickPlayerRescue(")])

    def test_no_leap_crosses_a_shut_door(self):
        leap = body(REACH, "bool ai::PlayerDungeonLeapShut(")
        self.assertIn("PlayerDungeonShutDoorOnWay(ai, bot, {WorldPosition(bot), WorldPosition(target)})", leap)
        spell = body(ACTIONS, "class CastReachTargetSpellAction", "class ReachMeleeAction")
        self.assertIn("ai::PlayerDungeonLeapShut(ai, bot, target)", spell)
        closer = read("ai/playerbot/strategy/warrior/WarriorGapCloser.cpp")
        self.assertIn("PlayerDungeonLeapShut(ai, bot, landing)", closer)
        self.assertIn("PlayerDungeonLeapShut(ai, bot, unit)", closer)
        actions = read("ai/playerbot/strategy/warrior/WarriorActions.h")
        self.assertEqual(actions.count("PlayerDungeonLeapShut(ai, bot, GetTarget())"), 3)
        intervene = body(actions, "class CastInterveneAction : public CastProtectSpellAction", "\n    };\n")
        self.assertIn("!PlayerDungeonLeapShut(ai, bot, GetTarget())", intervene)

    def test_a_walk_up_to_an_enemy_is_checked_at_its_start_and_while_it_runs(self):
        walk = body(MOVEMENT, "bool MovementAction::MoveTo2(")
        self.assertRegex(walk, re.compile(r'enemyWalk = [^;]*?"move_reach"[^;]*?StandLeashSource::SupportWalk;', re.S))
        self.assertIn("checkedWalk = followWalk || enemyWalk;", walk)
        self.assertIn("if (checkedWalk && bot->movespline)", walk)
        self.assertRegex(walk, r"playerDungeonDoor = checkedWalk && ")

    def test_the_company_walk_is_a_follow_walk(self):
        """The others who go with the healer are checked at launch by the follow rule."""
        walk = body(MOVEMENT, "bool MovementAction::MoveTo2(")
        self.assertIn('getName() == "follow"', walk)
        self.assertIn("PlayerDungeonFollowRouteBlocked(", walk)


if __name__ == "__main__":
    unittest.main()
