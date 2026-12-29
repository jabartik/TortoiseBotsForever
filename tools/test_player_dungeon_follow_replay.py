"""Replay sampled Stratholme destinations with the player held at the stop."""

import math
import pathlib
import re
import unittest

ACTIONS = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/actions"
FOLLOW = (ACTIONS / "FollowActions.cpp").read_text()
MOVE = (ACTIONS / "MovementActions.cpp").read_text()
REACH = (ACTIONS / "ReachTargetActions.cpp").read_text()
ROOT = ACTIONS.parents[3]
GROUND = (ROOT / "forever/src/host/TbGroundFollowWalk.h").read_text()
POLICY = (ACTIONS.parents[1] / "RouteReplayPolicy.h").read_text()
TRACE = (ROOT / "runtime/RunTrace.cpp").read_text()
TRAIL = (ACTIONS.parents[1] / "policy/move/OwnerTrailPolicy.h").read_text()
STATION = (ACTIONS.parent / "triggers/RangeTriggers.h").read_text()
COLLISION = (ACTIONS.parent / "values/CollisionValue.cpp").read_text()

PLAYER = (3521.1, -3409.1, 134.9)
PACK = ((3535.8, -3416.2, 134.7), (3540.3, -3413.6, 134.4), (3548.0, -3427.4, 135.7))
BOTS = ((3515.6, -3406.8, 134.2), (3514.1, -3406.0, 135.1),
        (3520.7, -3409.9, 134.7), (3516.6, -3406.9, 134.2))
PAST_PLAYER = (3530.1, -3412.3, 134.7)
ATTEMPTS = (
    (20, 1, (3512.1, -3402.3, 134.3)),
    (1418, 2, (3510.1, -3404.3, 134.7)),
    (2324, 2, (3519.3, -3408.2, 134.2)),
    (3068, 0, (3524.5, -3415.5, 135.0)),
    (4226, 0, (3518.9, -3410.7, 134.5)),
    (5242, 0, (3518.9, -3410.7, 134.5)),
    (6854, 1, (3513.2, -3405.5, 134.3)),
    (7060, 0, (3522.2, -3412.7, 135.1)),
    (8118, 0, (3516.6, -3404.3, 134.1)),
    (9123, 0, (3515.9, -3405.0, 134.1)),
    (10862, 3, (3514.3, -3405.8, 134.2)),
    (11225, 2, PLAYER),
    (11375, 2, PAST_PLAYER),
    (12628, 2, (3523.9, -3409.5, 134.5)),
    (13022, 3, (3515.8, -3410.6, 134.5)),
)


def body(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}", start)]


class PlayerDungeonFollowReplay(unittest.TestCase):
    def setUp(self):
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        self.hold = "HoldRefusedDungeonFormation(" in execute and "HoldRefusedDungeonFormation(" in station
        self.guard = "DungeonFollowPointRefused(" in body(FOLLOW, "bool FollowAction::FollowHoldingBeforePacks(")

    def destination(self, bot, player, goal, *, stood=True, refused=True, bot_led=False, same_floor=True):
        if bot_led or not same_floor:
            return goal
        if self.hold and refused and stood and math.dist(bot, player) <= 10:
            return bot
        if self.guard and (stood and math.dist(goal, player) > 5 or any(
            math.dist(player, enemy) <= 30 and math.dist(goal, enemy) < math.dist(player, enemy) for enemy in PACK
        )):
            return player
        return goal

    def test_four_bots_wait_through_fourteen_seconds_of_refused_places(self):
        positions = list(BOTS)
        for elapsed_ms, member, goal in ATTEMPTS:
            with self.subTest(elapsed_ms=elapsed_ms, member=member):
                end = self.destination(positions[member], PLAYER, goal)
                self.assertLessEqual(math.dist(positions[member], end), 2)
                for enemy in (enemy for enemy in PACK if math.dist(PLAYER, enemy) <= 30):
                    self.assertGreaterEqual(math.dist(end, enemy), math.dist(PLAYER, enemy))
                positions[member] = end

    def test_moving_player_releases_the_bots_on_the_next_check(self):
        player = (3517.1, -3409.1, 134.9)
        goal = (3517.1, -3406.1, 134.9)
        for bot in BOTS:
            self.assertEqual(self.destination(bot, player, goal, stood=False), goal)
            self.assertEqual(self.destination(bot, player, PAST_PLAYER, stood=False), player)

    def test_a_bot_twelve_yards_away_catches_up_to_the_player(self):
        bot = (3509.1, -3409.1, 134.9)
        self.assertEqual(self.destination(bot, PLAYER, PAST_PLAYER), PLAYER)

    def test_low_rubble_requires_the_same_ground_support_to_return_as_stairs(self):
        spot = body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFormationSpot(")
        route = body(MOVE, "bool ai::DungeonFollowFloorReaches(")
        hold = body(FOLLOW, "bool FollowAction::FollowHoldingBeforePacks(")
        leader = (3482.4, -3396.7, 138.2)
        slot = (3481.2, -3398.6, 139.4)
        for return_supported in (False, True):
            with self.subTest(return_supported=return_supported):
                checked = "GroundWalkBlockedAt(" in route and "if (!nearbyHeight" not in spot
                chosen = leader if checked and not return_supported else slot
                self.assertEqual(chosen, slot if return_supported else leader)
        self.assertIn("read == FormationSlotRead::Replaced", hold)

    def test_disconnected_follow_has_no_unchecked_native_retry(self):
        follow = body(MOVE, "bool MovementAction::GuardedFollow(")
        checked = follow[follow.index("ai::DungeonFormationLeader("):follow.index("if (target && target->GetMap()")]
        self.assertIn("movement.gapBlocked == leader->GetGUID()", checked)
        self.assertIn("return moved;", checked)

    def test_incomplete_retry_does_not_climb_farther_from_the_players_floor(self):
        start = (3481.2, -3398.6, 139.4)
        end = (3481.3, -3400.3, 140.5)
        player = (3515.2, -3406.4, 135.0)
        self.assertLess(math.dist(end, player), math.dist(start, player))
        self.assertGreater(abs(end[2] - player[2]), abs(start[2] - player[2]))
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        retry = dispatch[dispatch.index("bool refusedPrefix = false;"):]
        guard = retry[retry.index("if (following && !drop && (dispatchMove.movePathType & PATHFIND_INCOMPLETE)"):
                      retry.index("if (CloudWalkVerdict(")]
        self.assertIn("dispatchMove.gapBlocked == following->GetGUID()", guard)
        self.assertIn("pointPath.back().z - following->GetPositionZ()", guard)
        self.assertIn("return false;", guard)

    def test_standing_party_uses_one_place_and_follows_on_the_next_check(self):
        station = STATION[STATION.index("class FormationStationTrigger"):STATION.index("class ExitFollowTrigger")]
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        rest = "formationStand.placed" in station and "lastMove.formationStand.placed" in follow
        update = STATION[STATION.index("class UpdateFollowTrigger"):STATION.index("class FormationStationTrigger")]
        for candidates in ([(5, 0, 0), (-5, 0, 0)] * 30, [None] * 60):
            with self.subTest(first=candidates[0]):
                bots = [(0, 1 + i, 0) for i in range(4)]
                walks = [0] * len(bots)
                for second, candidate in enumerate(candidates):
                    for i, start in enumerate(bots):
                        end = start if candidate is None or (rest and second > 0) else candidate
                        walks[i] += start != end
                        bots[i] = end
                self.assertTrue(all(count == int(candidates[0] is not None) for count in walks))
                for distance, follows in ((1.5, False), (1.6, True)):
                    player = (distance, 0, 0)
                    woke = "PlayerMovedOn()" in update and distance > 1.5
                    for bot in bots:
                        end = self.destination(bot, player, player, stood=False) if woke else bot
                        self.assertEqual(end, player if follows else bot)

    def test_stacked_pair_steps_aside_once(self):
        side = body(MOVE, "bool MoveOutOfCollisionAction::Execute(")
        once = "stand.steppedAside" in side
        one_bot = "other->GetGUID() < bot->GetGUID()" in COLLISION
        moves = [0, 0]
        for _ in range(60):
            for i in range(2):
                if (not one_bot or i == 1) and (not once or not moves[i]):
                    moves[i] += 1
        self.assertEqual(moves, [0, 1])

    def test_clipped_legs_follow_a_u_shaped_corridor_to_a_standing_player(self):
        hold = body(FOLLOW, "bool FollowAction::FollowHoldingBeforePacks(")
        guard = hold[hold.index("launchGuard ="):hold.index('"follow-hold"')]
        self.assertIn("standing && startGap <= 10.0f", guard)
        self.assertIn("WalkWakesPlayerDungeonIdlePack(", guard)
        start, player = (0, 0), (30, 0)
        legs = ((0, 20), (0, 45), (30, 45), (30, 20), (30, 8), player)
        self.assertEqual(math.dist(start, player), 30)
        self.assertEqual(sum(math.dist(a, b) for a, b in zip((start,) + legs, legs)), 120)
        self.assertLess(math.dist(start, player), math.dist(legs[0], player))
        self.assertLess(math.dist(legs[0], player), math.dist(legs[1], player))

        for pack, expected in ((None, player), ((2, 32), legs[0])):
            with self.subTest(pack=pack):
                bot = start
                for end in legs:
                    start_gap, end_gap = math.dist(bot, player), math.dist(end, player)
                    if start_gap <= 10 and end_gap > 5:
                        break
                    if "endGap >= startGap" in guard and start_gap > 10 and end_gap >= start_gap:
                        break
                    if pack and start_gap > 10:
                        nearest = tuple(min(max(p, min(a, b)), max(a, b)) for p, a, b in zip(pack, bot, end))
                        if math.dist(nearest, pack) <= 5:
                            break
                    bot = end
                self.assertEqual(bot, expected)

    def test_bot_led_and_other_floor_follow_keep_their_destinations(self):
        for scope in ({"bot_led": True}, {"same_floor": False}):
            self.assertEqual(self.destination(BOTS[2], PLAYER, PAST_PLAYER, **scope), PAST_PLAYER)

    def test_follow_and_sidestep_ask_the_same_pack_question(self):
        self.assertTrue(self.guard)
        guard = body(REACH, "bool ai::DungeonFollowPointRefused(")
        self.assertIn("leader->GetExactDist(point.x, point.y, point.z) > 5.0f", guard)
        self.assertIn("gap <= 30.0f", guard)
        self.assertIn("distance < gap", guard)
        self.assertIn("DungeonFollowPointRefused(", body(REACH, "bool ai::FormationWalkRefused("))
        sidestep = body(MOVE, "bool MoveOutOfCollisionAction::Execute(")
        self.assertIn("DungeonFollowPointRefused(", sidestep)
        self.assertIn('std::min(ai->GetRange("follow"), 2.0f)', sidestep)

    def deck_walk_refused(self, height, sees, wake_range=12):
        start, end = (-98, -789.7, 17.1), (-77.8, -782.7, 17.4)
        enemy = (-79.5, -782.7, end[2] + height)
        self.assertGreater(math.dist(start, enemy), wake_range)
        guard = body(REACH, "bool ai::DungeonFollowPointRefused(")
        walk = body(REACH, "bool ai::HealSightWalkWakes(")
        point_uses_sight = "IdlePackLegWakes(" in guard
        walk_uses_sight = "WalkWakesPlayerDungeonIdlePack(" in walk
        if point_uses_sight and walk_uses_sight:
            self.assertIn("followWalk && TortoiseBots::aoe::PlayerLedDungeon(bot)", walk)
            station = body(FOLLOW, "bool FormationStationAction::Execute(")
            self.assertIn("HealSightWalkWakes(ai, bot, slot, &points, true)", station)
            recovery = body(MOVE, "static bool FollowRouteClear(")
            self.assertIn("HealSightWalkWakes(ai, bot, spot, &line, true)", recovery)
            self.assertIn("StandPullSupportWalkPassesIdlePack(",
                          body(REACH, "bool ai::WalkWakesPlayerDungeonIdlePack("))
            wake = body(REACH, "static bool IdlePackLegWakes(")
            self.assertIn("PackSafeSegmentClosest(", wake)
            self.assertIn("distance > pack.radius", wake)
            self.assertIn("FormationPackSeen(", wake)
        leader = (-71.9, -780.6, 17.9)
        near_enemy = math.dist(end, enemy) < math.dist(leader, enemy) <= 30
        in_range = math.dist(end, enemy) <= wake_range
        point_refused = near_enemy and (not point_uses_sight or (in_range and sees))
        route_refused = in_range and (not walk_uses_sight or sees)
        return point_refused, route_refused

    def test_closed_deck_allows_follow_and_formation_walks(self):
        self.assertEqual(self.deck_walk_refused(9, False), (False, False))

    def test_open_gallery_refuses_follow_and_formation_walks(self):
        self.assertEqual(self.deck_walk_refused(9, True), (True, True))

    def test_same_floor_pack_refuses_follow_and_formation_walks(self):
        self.assertEqual(self.deck_walk_refused(0, True), (True, True))

    def test_visible_but_out_of_wake_range_allows_the_walks(self):
        self.assertEqual(self.deck_walk_refused(9, True, wake_range=8), (False, False))

    def test_refusal_stops_follow_before_recovery_on_connected_floor(self):
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertLess(execute.index("HoldRefusedDungeonFormation("), execute.index("RescueStalledDungeonFollow("))
        recover = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        self.assertLess(recover.index("HoldRefusedDungeonFormation("), recover.index("TryFollowGroundTrail("))
        hold = body(REACH, "bool ai::HoldRefusedDungeonFormation(")
        for check in ("bot->GetExactDist(leader) > 10.0f", "IsWithinLOSInMap(", "DungeonFollowFloorReaches("):
            self.assertIn(check, hold)


class StandingStationReplay(unittest.TestCase):
    # The recordings supply the station and landing points. The nearby pack and free places are fixtures.
    pack = PACK[0]
    back_spot = (3522.6, -3413.1, PLAYER[2])
    after_refusal = (3521.7, -3412.9, PLAYER[2])
    moving_slot = (3519.8, -3415.5, PLAYER[2])
    after_walking = (3521.9, -3413.3, PLAYER[2])
    near_place = (3520.1, -3410.1, PLAYER[2])
    far_place = (3520.1, -3407.1, PLAYER[2])

    def replay(self, feet, candidate, free, pack, *, replaced=False):
        station = STATION[STATION.index("class FormationStationTrigger"):STATION.index("class ExitFollowTrigger")]
        guard = body(REACH, "bool ai::DungeonFollowPointRefused(")
        relative = "standing &&" in guard and "0.5f < gap" in guard
        floor = "kFormationPackFloorYd" in guard
        shared = "DungeonFollowPointRefused(standLeader," in station
        searches = all(check in station for check in ("return pointAllowed(px, py, pz)",
                       "sees, allowedSpot)", "allowedSpot(fx, fy, fz)"))
        checks_feet = "correcting = !pointAllowed(botX, botY, botZ)" in station
        fallback = "WorldPosition(correcting ? standLeader : bot)" in station
        action = body(FOLLOW, "bool FormationStationAction::Execute(")
        once = "formationStand.placed = true" in action and "formationStand.placed)" in station

        def allowed(point):
            if not (shared and relative and pack) or floor and abs(pack[2] - PLAYER[2]) > 5:
                return True
            return math.dist(pack, PLAYER) > 30 or math.dist(pack, point) + 0.5 >= math.dist(pack, PLAYER)

        walks = []
        for elapsed_ms in range(1500, 5501, 1000):
            if (walks and once) or (not replaced and not (checks_feet and not allowed(feet))):
                continue
            end = candidate
            if (searches and not allowed(end)) or (checks_feet and not replaced and not allowed(feet)):
                end = next((point for point in free if allowed(point)), None)
                if end is None:
                    end = (feet if allowed(feet) else PLAYER) if fallback else feet
            if end != feet:
                walks.append((elapsed_ms, end))
                feet = end
        return feet, walks

    def test_try_five_replaces_only_with_a_place_far_enough_away(self):
        self.assertAlmostEqual(math.dist(self.after_refusal, self.pack), math.dist(PLAYER, self.pack) - 1.8, places=1)
        end, walks = self.replay(self.after_refusal, self.back_spot, (self.near_place, self.far_place), self.pack,
                                 replaced=True)
        self.assertEqual((end, walks), (self.near_place, [(1500, self.near_place)]))

    def test_try_three_rechecks_the_landing_kept_after_walking(self):
        self.assertAlmostEqual(math.dist(self.after_walking, self.pack), math.dist(PLAYER, self.pack) - 2.1, places=1)
        end, walks = self.replay(self.after_walking, self.moving_slot, (self.near_place, self.far_place), self.pack)
        self.assertEqual((end, walks), (self.near_place, [(1500, self.near_place)]))

    def test_no_pack_nearby_and_pack_on_another_floor_leave_the_place_alone(self):
        for pack in (None, (self.pack[0] + 30, *self.pack[1:]), (*self.pack[:2], PLAYER[2] + 9)):
            with self.subTest(pack=pack):
                self.assertEqual(self.replay(self.after_walking, self.moving_slot, (), pack), (self.after_walking, []))

    def test_no_free_place_keeps_safe_feet_or_goes_beside_the_player_once(self):
        for feet, expected in ((self.near_place, self.near_place), (self.after_refusal, PLAYER)):
            with self.subTest(feet=feet):
                end, walks = self.replay(feet, self.back_spot, (), self.pack, replaced=True)
                self.assertEqual((end, walks), (expected, [(1500, expected)] if feet != expected else []))

    def test_station_yields_beyond_ten_yards_and_checks_the_final_landing(self):
        station = STATION[STATION.index("class FormationStationTrigger"):STATION.index("class ExitFollowTrigger")]
        far = station[station.index("bot->GetExactDist(standLeader) > 10.0f"):
                      station.index("if (standLeader && lastMove.formationStand.placed)")]
        self.assertIn("memory.walking = memory.settled = false", far)
        self.assertIn("return false;", far)
        self.assertIn("pointAllowed(spot.x, spot.y, spot.z)", station)
        self.assertIn("pointAllowed(end.x, end.y, end.z)", station)
        action = body(FOLLOW, "bool FormationStationAction::Execute(")
        self.assertIn("!ai::FormationWalkRefused(ai, bot, points.back().x", action)


class RefusedFollowWalkReplay(unittest.TestCase):
    def replay(self, bad, steps=(), *, pack=False, bot_led=False, complete=True, distance=40, visible=True):
        # Synthetic floor samples. The live traces only identify the requested destination.
        prefix = all("TryRefusedFollowPrefix(" in body(MOVE, signature) for signature in
                     ("bool MovementAction::LaunchLandWalk(", "bool MovementAction::DispatchMovement("))
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        fallback = "RefusedFollowWalkPending(" in execute
        events, pos, stopped = [], 0, 0
        clipped = False
        for now in range(0, 16001, 2000):
            if bot_led:
                events.append((now, "ordinary", pos))
                continue
            if prefix and complete and bad - pos >= 3 and not clipped and not pack:
                pos = bad - 1
                events.append((now, "short", pos))
                clipped = True
                stopped = now + 2000
                continue
            reachable = [step for step, supported, same_floor in steps if supported and same_floor]
            if fallback and reachable and not pack:
                events.append((now, "trail", min(reachable, key=lambda step: abs(step - pos))))
                break
            if fallback and now - stopped >= 10000 and (distance > 5 or not visible):
                events.append((now, "rescue", pos))
                stopped = now
        return events

    def test_middle_gap_walks_once_then_joins_the_nearest_supported_step(self):
        steps = ((8, True, False), (8.5, False, True), (7, True, True), (2, True, True))
        self.assertEqual(self.replay(9, steps), [(0, "short", 8), (2000, "trail", 7)])

    def test_start_gap_skips_prefix(self):
        self.assertEqual(self.replay(0, ((2, True, True),)), [(0, "trail", 2)])

    def test_no_steps_rescues_once_after_ten_seconds_at_the_same_place(self):
        self.assertEqual(self.replay(9), [(0, "short", 8), (12000, "rescue", 8)])
        self.assertEqual(self.replay(0, distance=18), [(10000, "rescue", 0)])
        self.assertEqual(self.replay(0, distance=5), [])
        self.assertEqual(self.replay(0, distance=5, visible=False), [(10000, "rescue", 0)])

    def test_pack_and_partial_path_prevent_the_short_walk(self):
        self.assertEqual(self.replay(9, pack=True), [(10000, "rescue", 0)])
        self.assertEqual(self.replay(9, complete=False), [(10000, "rescue", 0)])

    def test_bot_led_follow_keeps_running_ordinary_follow(self):
        self.assertEqual(self.replay(9, bot_led=True), [(t, "ordinary", 0) for t in range(0, 16001, 2000)])
        self.assertIn("PlayerDungeonGroundLeader(", body(MOVE, "static bool RefusedFollowWalkApplies("))

    def test_live_refusal_keeps_sample_and_checks_the_entire_prefix(self):
        probe = body(GROUND, "int32 GroundWalkBlockedAt(")
        self.assertIn("GroundWalkFailure", probe)
        prefix = body(MOVE, "static bool TryRefusedFollowPrefix(")
        for check in ("RefusedFollowPrefix(", "GroundCrossingLineClear(", "FollowRouteClear(", "WalkWakesIdlePack("):
            self.assertIn(check, prefix)
        cut = body(POLICY, "Route RefusedFollowPrefix(")
        self.assertIn("3.0f", cut)
        self.assertIn("1.0f", cut)
        self.assertIn('rfind("follow-unsupported-walk:", 0)', TRACE)

    def test_shared_retry_precedes_the_pack_hold_and_keeps_the_route_guards(self):
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        retry = execute.index("RescueStalledDungeonFollow(followTarget, moved, true)")
        self.assertLess(retry, execute.index("RefusedFollowWalkPending("))
        self.assertLess(retry, execute.index("FollowHoldingBeforePacks("))
        recover = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        for check in ("FollowWalkWakesIdlePack(", "RefusedFollowLineClear(", "FollowRouteClear("):
            self.assertIn(check, recover)
        self.assertNotIn("RescueDue(", body(POLICY, "struct RefusedFollowWalk"))


class ThornBridgeReplay(unittest.TestCase):
    OUT = (
        (2049, 1543, 80.1), (2056, 1543, 78.2), (2058, 1544, 80.4), (2061, 1548, 80.4),
        (2063, 1555, 81.3), (2065.5, 1558.5, 80.9), (2070.4, 1565.6, 80.2), (2074.1, 1565.9, 81.3),
        (2076.8, 1563.8, 82.3), (2085.1, 1557.5, 81.9), (2092, 1552.2, 81.5),
    )
    BACK = (
        OUT[-1], (2090.7, 1557.3, 81.6), (2084.5, 1560.5, 82), (2078.2, 1563.8, 82.3),
        (2074.1, 1565.9, 81.3), (2070.9, 1566.1, 80.8), (2067.9, 1562.1, 80.7),
        (2065.5, 1558.5, 81), (2063, 1555, 81.3), (2061, 1548, 80.4),
        (2058, 1544, 80.4), (2056, 1543, 78.2), (2052.6, 1543, 78.9), (2049, 1543, 79.6),
    )

    def setUp(self):
        self.walk = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
        self.crossing = body(GROUND, "bool GroundCrossingLineClear(")
        self.join_support = bool(re.search(r"false, recorded, (?:afterJump \? nullptr : )?trail\w*\b", self.walk))
        self.sight_on_recorded = "(!recorded || !trail) && (!sees(0.5f) || !sees(bot->GetCollisionHeight()))" not in self.crossing

    @staticmethod
    def steps(route, spacing):
        legs = list(zip(route, route[1:]))
        total = sum(math.dist(a, b) for a, b in legs)
        steps, walked = [route[0]], 0
        for start, end in legs:
            length = math.dist(start, end)
            while len(steps) * spacing < walked + length:
                steps.append(ThornBridgeReplay.between(start, end, (len(steps) * spacing - walked) / length))
            walked += length
        return steps + [route[-1]], total

    @staticmethod
    def between(start, end, fraction):
        return tuple(a + (b - a) * fraction for a, b in zip(start, end))

    def cross(self, start, end, steps, *, recorded=False, wall=False, thorns=False, start_floor=False):
        if wall and (not recorded or self.sight_on_recorded):
            return "join sight"
        if thorns and (not recorded or self.sight_on_recorded):
            return "foot sight"
        count = max(1, math.ceil(math.dist(start, end)))
        for index in range(count + 1):
            x, y, z = self.between(start, end, index / count)
            supported = any(math.hypot(x - sx, y - sy) <= 3.000001 and abs(z - sz) <= 1.5
                            for sx, sy, sz in steps)
            if not (recorded or (index == 0 and start_floor) or (supported and self.join_support)):
                return "join floor"
        return None

    def test_whole_bridge_with_no_floor_and_thorns_on_walk_segments(self):
        piece = float(re.search(r"kFollowGroundTrailPieceYd = ([\d.]+)f", TRAIL)[1])
        for route in (self.OUT, self.BACK):
            for spacing in range(1, 8):
                steps, length = self.steps(route, spacing)
                self.assertGreater(length, 50)
                for offset in range(1, 4):
                    with self.subTest(start=route[0], spacing=spacing, offset=offset):
                        x, y, z = steps[0]
                        bot = (x, y - offset, z)
                        self.assertIsNone(self.cross(bot, steps[0], steps))
                        remaining = piece - math.dist(bot, steps[0])
                        for start, end in zip(steps, steps[1:]):
                            if math.dist(start, end) > remaining:
                                stop = self.between(start, end, remaining / math.dist(start, end))
                                if remaining > 0.001:
                                    self.assertIsNone(self.cross(start, stop, steps, recorded=True, thorns=True))
                                start, remaining = stop, piece
                            self.assertIsNone(self.cross(start, end, steps, recorded=True, thorns=True))
                            remaining -= math.dist(start, end)
                            bot = end
                        self.assertEqual(bot, route[-1])

    def test_join_refuses_a_real_hole_and_a_wall(self):
        steps, _ = self.steps(self.OUT, 7)
        x, y, z = steps[0]
        self.assertEqual(self.cross((x, y - 8, z), steps[0], steps, start_floor=True), "join floor")
        self.assertEqual(self.cross((x, y - 2, z), steps[0], steps, wall=True), "join sight")
        # Thorns at head height between two steps the player walked (live, 29 December): the way stays open.
        self.assertIsNone(self.cross(steps[0], steps[1], steps, recorded=True, wall=True))

    def test_thorns_allow_recorded_walks_and_still_block_a_join(self):
        start, end = self.OUT[4:6]
        self.assertIsNone(self.cross(start, end, self.OUT, recorded=True, thorns=True))
        self.assertEqual(self.cross(start, end, self.OUT, thorns=True), "foot sight")

    def test_refused_gap_uses_recorded_support_and_keeps_other_gap_checks(self):
        line = body(MOVE, "static bool RefusedFollowLineClear(")
        self.assertIn("GroundTrailSupports(trail, p)", line)
        self.assertIn(".squaredLength() >= 0.25f", line)

    def test_first_supported_attempt_precedes_hold_and_reports_the_failed_sample(self):
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertLess(follow.index("GroundFollowTrailDue("), follow.index("FollowHoldingBeforePacks("))
        self.assertIn("GroundTrailSupports(", body(MOVE, "bool ai::GroundFollowTrailDue("))
        for check in ("join floor", "join sight", "door", "cloud", "liquid", "hazard"):
            self.assertIn(f'"{check}"', self.walk + self.crossing)
        self.assertIn("&failure.point", self.walk)
        self.assertIn('key = "follow-ground-trail-end"', TRACE)

    def test_walk_stops_before_a_recorded_jump(self):
        walk = body(TRAIL, "bool FollowGroundTrailWalk(")
        self.assertRegex(walk, r"if \(i != first && step\(i\).jump\)\s+break;")
        owner_steps = body(FOLLOW, "bool FollowAction::FollowOwnerSteps(")
        self.assertIn("action == ai::TrailAction::Jump", owner_steps)
        self.assertIn("MoveJump(", owner_steps)

    def test_a_walk_join_keeps_ten_yards_unless_the_bot_is_past_a_takeoff(self):
        # Past a takeoff the landing may be up to 15 yards on, every yard of it checked (test_follow_island_policy.cpp).
        walk = body(TRAIL, "bool FollowGroundTrailWalk(")
        self.assertIn("if (gap >= nearest || gap > kOwnerGapHopYd)", walk)
        self.assertIn("if (!nearestIsJump && nearest > kFollowTrailJoinYd)\n        return false;", walk)



class JointReviewReplay(unittest.TestCase):
    def test_join_after_jump_needs_its_own_floor(self):
        takeoff, landing, step, bot = (0, 0), (4, 0), (4, 3), (2.5, 1)
        walk = body(TRAIL, "bool FollowGroundTrailWalk(")
        strict = "firstJump" in walk and "clearJoin(" in walk
        for floor, crosses_jump, expected in ((False, True, False), (True, True, True), (False, False, True)):
            for _ in range(3):
                samples = [ThornBridgeReplay.between(bot, step, i / 3) for i in range(4)]
                self.assertTrue(all(math.dist(p, step) <= 3 for p in samples))
                self.assertLess(math.dist(bot, step), math.dist(bot, takeoff))
                self.assertEqual(math.dist(takeoff, landing), 4)
                self.assertEqual(floor or not (strict and crosses_jump), expected)

    def test_pinned_six_yard_swim_can_take_the_next_leg(self):
        follow = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        retry = follow[follow.index("if (retryHeld)"):follow.index("trail.FailureReady(now)")]
        rejoin = "trail.ResetProgress()" in retry and "trail.Waypoint(" in follow
        pos, blocked, leg, visits = (0, 0), (6, 0), (5, 5), []
        for now in (0, 5000, 9999, 10000, 15000):
            if now == 0:
                pos = (5, 0)
            elif now == 10000 and rejoin:
                pos = min((point for point in (blocked, leg) if point != blocked and math.dist(pos, point) <= 5),
                          key=lambda point: math.dist(pos, point))
            visits.append(pos)
        self.assertEqual(visits, [(5, 0)] * 3 + [leg] * 2)

    def test_eighteen_yard_refusal_gets_the_ordinary_two_yard_sidestep(self):
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        recover = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        retry = "retryHeld" in execute and "TryFollowStartAside(" in recover
        pos = (0, 0)
        for now in (0, 2000, 5000, 9999, 10000):
            route_failure, leader = 2, (18, 0)
            self.assertLess(route_failure, 3)
            if retry and now == 10000 and math.dist(pos, leader) > 5:
                pos = (0, 2)
        self.assertEqual(pos, (0, 2))

    def test_cast_ends_nine_yards_away_around_the_corner(self):
        stand = body(FOLLOW, "bool FollowAction::FollowHoldingBeforePacks(")
        checks_rest = bool(re.search(r"if \(!lastMove.gapFloorBlocked && standing && "
                                     r"ai::HoldRefusedDungeonFormation\(", stand))
        walks = []
        for now, cast in ((0, True), (1000, False), (2000, False)):
            visible = bool(walks)
            if not cast and (not visible and checks_rest):
                walks.append((now, 13))
        self.assertEqual(walks, [(1000, 13)])
        self.assertLessEqual(9, 10)

    def test_finished_bridge_landing_survives_refusal_and_expired_steps(self):
        remember = body(MOVE, "static ai::GroundStopAnchor<ai::TrailStep>* PlayerGroundStopAnchor(")
        expire = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        self.assertIn("GroundWalkDistance(*footing.anchor.last, GroundFollowPoint(bot)) > 1.0f", expire)
        self.assertIn("footing.instanceId != bot->GetInstanceId()", expire)
        for nearby in (0.5, 3.5):
            old, end = (0, 0, 10), (7, 0, 8)
            anchor, returns = old, []
            for spline, steps in ((True, True), (False, True), (False, False)):
                if spline and "GroundTrailWalkArrived(bot, move)" in remember:
                    anchor = end
                elif steps and nearby <= 0.1:
                    anchor = end
                if not spline and anchor[2] - end[2] > 1.5 and (not steps or nearby > 3):
                    returns.append(anchor)
            self.assertEqual(returns, [])
            self.assertEqual(anchor, end)

    def test_ninety_yard_walk_is_kept_when_rubble_has_no_way_back(self):
        detour = body(MOVE, "static std::optional<Movement::PointsArray> FollowDetourReplacement(")
        checks_return = bool(re.search(r"DungeonFollowFloorReaches\([^;]*leader, true, true\)", detour))
        self.assertLess(detour.index("DungeonFollowFloorReaches("), detour.index("return routeClear(line, checkFloor)"))
        owner_legs = body(FOLLOW, "bool FollowAction::FollowOwnerLegs(")
        self.assertLess(owner_legs.index("TryFollowDetour("), owner_legs.index("WalkPartyRaiseLeg("))
        attempts = []
        for now in (0, 2000, 4000):
            gap, route, side, return_path = 30, 90, 2, False
            self.assertGreater(route, 2 * gap)
            attempts.append(route if checks_return and not return_path else math.hypot(gap, side))
        self.assertEqual(attempts, [90, 90, 90])

    def test_every_hold_gets_one_retry_per_ten_seconds_without_progress(self):
        watch = (ACTIONS.parents[1] / "DungeonFollowStallPolicy.h").read_text()
        timeout = re.search(r"kPlayerFollowHoldMs = (\d+)", watch)
        progress = re.search(r"kGroundFollowProgressYd = ([.\d]+)f", watch)
        self.assertIsNotNone(timeout)
        self.assertIsNotNone(progress)
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        catch_up = body(MOVE, "bool ai::GroundFollowCatchUpNeeded(")
        self.assertIn("groundFollowStall", catch_up)
        self.assertIn("if (ready && takeRetry)", catch_up)
        self.assertIn("watch.ObserveGround(now, distance, dz, true, advanced, true)", catch_up)
        for reset in ("target->GetGUID()", "GetTransitionGeneration()", "movement.playerOrderMs", "IsInCombat()",
                      'HasStrategy("stay"', 'HasStrategy("guard"'):
            self.assertIn(reset, catch_up)
        wet_retry = body(FOLLOW, "bool FollowAction::FollowPlayerSwim(")
        ground_retry = execute.index("RescueStalledDungeonFollow(followTarget, moved, true)")
        holds = {
            "pinned swim point": (wet_retry.index("if (retryHeld)") < wet_retry.index("trail.ResetProgress();",
                                  wet_retry.index("if (retryHeld)")) < wet_retry.index("trail.FailureReady(now)")),
            "refused walk": ground_retry < execute.index("RefusedFollowWalkPending("),
            "resting beside the player": ground_retry < execute.index("FollowHoldingBeforePacks("),
            "refused formation": ("if (!retryHeld && formation" in execute and
                                  "!retryHeld && PlayerLedFormationStop(" in execute),
        }
        for hold, release_is_wired in holds.items():
            with self.subTest(hold=hold):
                self.assertTrue(release_is_wired)
                anchor, last_gap, attempts = 0, 18, []
                for now, gap, reset in ((0, 18, False), (5000, 16, False), (10000, 16, False),
                                        (14999, 16, False), (15000, 16, False), (15000, 16, False),
                                        (24999, 16, False), (25000, 16, False), (26000, 16, True),
                                        (35000, 16, False), (36000, 16, False)):
                    if reset or last_gap - gap >= float(progress[1]):
                        anchor, last_gap = now, gap
                    if now - anchor >= int(timeout[1]):
                        attempts.append(now)
                        anchor = now
                self.assertEqual(attempts, [15000, 25000, 36000])


if __name__ == "__main__":
    unittest.main()
