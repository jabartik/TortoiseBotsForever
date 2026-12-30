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
BOT_AI = (ACTIONS.parents[1] / "PlayerbotAI.cpp").read_text()
FLOOR = (ACTIONS.parents[1] / "policy/move/FloorLevelPolicy.h").read_text()
STATION = (ACTIONS.parent / "triggers/RangeTriggers.h").read_text()
COLLISION = (ACTIONS.parent / "values/CollisionValue.cpp").read_text()
AI = (ACTIONS.parents[1] / "PlayerbotAI.cpp").read_text()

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


def follow_stalled(samples):
    watch = (ACTIONS.parents[1] / "DungeonFollowStallPolicy.h").read_text()
    timeout = int(re.search(r"kPlayerFollowHoldMs = (\d+)", watch)[1])
    progress = float(re.search(r"kGroundFollowProgressYd = ([.\d]+)f", watch)[1])
    since, best = samples[0][:2]
    for now, gap, casting in samples:
        if casting or best - gap >= progress:
            since, best = now, gap
        if now - since >= timeout:
            return now
    return None


class ScholomanceFollowReplay(unittest.TestCase):
    MAGE = (196.8, 123.2, 134.9)
    TANK = (196.9, 122.5, 134.9)
    MAGE_GAP = (197.1, 120.5, 134.2)
    TANK_GAP = (197.1, 120.3, 134.1)
    PLAYER = (202.0, 125.0, 110.0)
    FAR_PLAYER = (259.0, 101.0, 110.0)
    STAIRS = (((197.3, 118.4, 133.4), 57.54, 135.42), ((197.5, 116.9, 132.6), 57.87, 134.30),
              ((197.7, 115.3, 131.7), 58.20, 133.17), ((197.9, 112.8, 130.3), 59.09, 131.36),
              ((198.3, 109.6, 129.4), 70.78, 129.45), ((198.6, 106.4, 128.4), 82.46, 128.47))

    def stair_walk(self, samples, *, complete=True):
        check = body(GROUND, "int32 GroundWalkBlockedAt(")
        strict = float(re.search(r"mesh\(p, ([\d.]+)f\)", check)[1])
        departure = float(re.search(r"kGroundDepartureYd = ([\d.]+)f", POLICY)[1])
        # The live traces give the bot's feet and the refused sample, but no spline vertices or polygon reads.
        # Use the nearby client path to estimate polygon heights and the floor probes for the stair samples.
        widened = None
        if "CompleteGroundPathFloor(" in check:
            complete_floor = body(GROUND, "std::optional<float> CompleteGroundPathFloor(")
            widened = re.search(r"mesh\(p, ([\d.]+)f, 0\.01f\)", complete_floor)
            depth = float(re.search(r"p.z - height\(p, p.z\) <= ([\d.]+)f", complete_floor)[1])
            self.assertIn(f"start->z - height(*start, start->z) <= {depth}f", complete_floor)
            self.assertIn("above && *above >= p.z", complete_floor)
            blind_start = samples[0][0][2] - samples[0][1] > depth
        previous = None
        for point, floor, polygon in samples:
            if polygon is None:
                return False
            offset = polygon - point[2]
            wide = widened and blind_start and point[2] - floor > depth and 0 <= offset <= float(widened[1])
            if not complete or (abs(offset) > strict and not wide) or departure <= polygon - floor <= 30:
                return False
            if previous is not None and abs(previous - polygon) > departure:
                return False
            previous = polygon
        return True

    def stair_launch(self, start, gap, floor, polygon, player, first_try):
        self.assertLess(math.dist(start, gap), 3)
        samples = ((start, 56.27, start[2]), (gap, floor, polygon), *self.STAIRS)
        # Replay the blind portion. The complete route continues to the player on the lower floor.
        self.assertEqual(player[2], 110)
        retry_ms = int(re.search(r"kFollowRefusalRetryMs = (\d+)", POLICY)[1])
        launched = next((ms for ms in range(first_try, 10000, retry_ms) if self.stair_walk(samples)), None)
        self.assertIsNotNone(launched)

    def test_entrance_mage_walk_launches_within_ten_seconds(self):
        for player, first_try in ((self.PLAYER, 1304), (self.FAR_PLAYER, 3353)):
            with self.subTest(player=player):
                self.stair_launch(self.MAGE, self.MAGE_GAP, 56.76, 135.73, player, first_try)

    def test_entrance_tank_walk_launches_within_ten_seconds(self):
        for player, first_try in ((self.PLAYER, 393), (self.FAR_PLAYER, 3345)):
            with self.subTest(player=player):
                self.stair_launch(self.TANK, self.TANK_GAP, 56.84, 135.77, player, first_try)

    def test_entrance_priest_keeps_prefix_then_follow(self):
        start, prefix = (193.5, 124.9, 135.8), (197.0, 121.5, 134.5)
        route = ((start, 135.8, 135.8), (prefix, 56.42, 135.51), (self.MAGE_GAP, 56.76, 135.73))
        self.assertFalse(self.stair_walk(route))
        self.assertTrue(self.stair_walk(route[:-1]))
        self.assertGreater(math.dist(start, prefix), 3)
        self.assertAlmostEqual(math.dist(prefix, self.MAGE_GAP), 1, delta=0.1)
        # Follow is replanned from the prefix endpoint. The exact sample on the second route is unrecorded.
        self.assertTrue(self.stair_walk((route[1], ((197.1, 120.5, 134.4), 56.76, 135.73))))
        follow = body(MOVE, "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        self.assertIn('NoteFollowPlace(bot, target, spotX, spotY, spotZ, "follow")', follow)

    def test_blind_floor_does_not_prove_a_mesh_gap_or_partial_path(self):
        start = (self.MAGE, 56.27, 135.14)
        self.assertFalse(self.stair_walk((start, (self.MAGE_GAP, 56.76, None), *self.STAIRS)))
        self.assertFalse(self.stair_walk((start, (self.MAGE_GAP, 56.76, 135.73), *self.STAIRS), complete=False))
        self.assertFalse(self.stair_walk((start, (self.MAGE_GAP, 130, 135.73), *self.STAIRS)))

    def test_a_measured_stairs_use_mesh_only_on_a_complete_path(self):
        ground = body(GROUND, "int32 GroundWalkBlockedAt(")
        self.assertIn("GroundPathFloor(", ground)
        self.assertIn("mesh(p, 1.5f)", ground)
        self.assertNotIn("probe.z = *support;", body(POLICY, "int32_t FirstGroundDeparture("))
        for signature in ("bool MovementAction::LaunchLandWalk(", "bool MovementAction::DispatchMovement("):
            with self.subTest(dispatch=signature):
                walk = body(MOVE, signature)
                self.assertIn("== PATHFIND_NORMAL", walk)
                self.assertIn("GroundPathProof::Complete", walk)
                self.assertIn("GroundPathProof::Partial", walk)
                self.assertLess(walk.index("groundProof", walk.index("WalkStartLeft(")), walk.index("init.Launch()"))
        brake = body(MOVE, "bool ai::BrakePlayerGroundWalk(")
        self.assertIn("move.groundMeshSpline == id", brake)

    def test_c_raise_hold_includes_the_follow_watch_declaration(self):
        self.assertIn('#include "strategy/values/Formations.h"', AI)

    def test_a_footing_check_uses_the_same_floor_proof_on_the_launched_stairs(self):
        footing = body(MOVE, "static bool GroundFloorMissing(")
        self.assertIn("move.groundMeshSpline == id", footing)
        self.assertIn("GroundPathFloor(feet,", footing)

    def test_a_two_yard_hole_on_flat_ground_still_refuses_a_join(self):
        crossing = body(GROUND, "bool GroundCrossingLineClear(")
        self.assertIn('return blocked("join floor", p);', crossing)
        self.assertIn("std::ceil((to - from).length())", crossing)
        span = 8
        floor = [0.0 if not 3.5 <= x < 5.5 else None for x in range(span + 1)]
        self.assertFalse(all(height is not None for height in floor))

    def test_b_return_pack_check_uses_only_the_walked_route(self):
        way = body(REACH, "bool ai::PartyWayWakes(")
        entrance = (190.8, 126.3, 137.2)
        end_of_partial = (193.3, 125.0, 135.9)
        player = (259.0, 101.0, 110.0)
        sleeper = tuple((a + b) / 2 for a, b in zip(end_of_partial, player))
        route = [entrance, end_of_partial]
        pack_check = way.find("return !RaiseRoutePacks(")
        if pack_check == -1 or way.index("route.push_back(spot)") < pack_check:
            route.append(player)
        samples = (tuple(a + (b - a) * i / 20 for a, b in zip(start, end))
                   for start, end in zip(route, route[1:]) for i in range(21))
        self.assertFalse(any(math.dist(sleeper, sample) < 8 for sample in samples))
        self.assertIn("RaiseRoutePacks", way)

    def test_b_failed_entrance_retry_records_a_reason_and_allows_other_checked_routes(self):
        retry = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        retry = retry[retry.index("if (retryHeld && ai::GroundFollowCatchUpNeeded"):retry.index("bool const refusedWalk")]
        self.assertIn('"follow-retry-refused"', retry)
        self.assertNotIn("return RescueStalledDungeonFollow", retry)

    def test_b_entrance_and_player_on_different_floors_use_guarded_follow_beyond_sight(self):
        entrance, player = (193.3, 125.0, 135.9), (259.0, 101.0, 110.0)
        self.assertGreater(math.dist(entrance[:2], player[:2]), 60)
        follow = body(MOVE, "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        far = follow[follow.index("if (tDist > sPlayerbotAIConfig.sightDistance"):follow.index("// Handle water transition")]
        self.assertIn("PlayerDungeonGroundLeader(ai, bot) == target", far)
        self.assertNotIn("gapBlocked == target->GetGUID()", far)
        self.assertIn("return GuardedFollow(target, 0.0f, angle);", far)

    def test_c_stalled_raise_yields_to_follow_and_buff_cannot_send_the_bot_back(self):
        hold = body(AI, "bool PlayerbotAI::PartyRaiseShouldSuppressFollow(")
        buff = body(REACH, "bool ai::BuffWalkRefused(")
        leader, healer, ally = (259, 101, 110), (259.2, 74.5, 110), (236, 44, 116)
        self.assertGreater(math.dist(leader, ally), math.dist(leader, healer))
        self.assertIn("GroundFollowCatchUpNeeded(this, bot, followTarget)", hold)
        self.assertIn("EndPartyRaiseFollowHold();", hold)
        self.assertIn("ClearPartyRaiseWalkGoal();", hold)
        party_hold = body(AI, "bool PlayerbotAI::PartyHoldFollow(")
        self.assertLess(party_hold.index("PartyRaiseShouldSuppressFollow()"),
                        party_hold.index("!partyRaiseWalkGoal_.IsEmpty()"))
        self.assertIn("leader->GetExactDist(target) > leader->GetExactDist(bot)", buff)
        self.assertIn('"follow-return-pack"', body(AI, "bool PlayerbotAI::PartyReturnHoldsMovement("))

    def test_raise_walk_keeps_going_toward_a_body_away_from_the_leader(self):
        hold = body(AI, "bool PlayerbotAI::PartyRaiseShouldSuppressFollow(")
        goal = 40 if "raiseWalkProgress_.Stalled(now, bot->GetExactDist(body), raising)" in hold else -10
        samples = [(x * 500, abs(goal - x), False) for x in range(0, 41, 2)]
        self.assertIsNone(follow_stalled(samples))

    def test_raise_walk_at_a_wall_ends_after_ten_seconds_and_waits_before_retry(self):
        hold = body(AI, "bool PlayerbotAI::PartyRaiseShouldSuppressFollow(")
        self.assertIn("partyRaiseWalkGoal_ == target->GetGUID() ? PartyRaiseBody(target)", hold)
        self.assertIn("raiseWalkProgress_.Stalled(now, bot->GetExactDist(body), raising)", hold)
        self.assertIn("cast->m_targets.GetUnitTargetGUID() == target->GetGUID()", hold)
        self.assertIn('GetValue<uint32>("spell id", PartyRaiseSpellFor(bot))', hold)
        self.assertIn("ClearPartyRaiseWalkGoal();", hold)
        self.assertIn("EndPartyRaiseFollowHold();", hold)
        policy = (ACTIONS.parents[1] / "policy/death/PartyRaisePolicy.h").read_text()
        self.assertRegex(policy, r"kFollowAgainMs = 60000")
        self.assertEqual(follow_stalled([(ms, 40, False) for ms in (0, 9999, 10000)]), 10000)
        self.assertIsNone(follow_stalled([(0, 40, False), (9999, 40, True), (10000, 40, True)]))


class ReleasedFollowerReplay(unittest.TestCase):
    @staticmethod
    def leg_length():
        policy = (ACTIONS.parents[1] / "policy/death/PartyRaisePolicy.h").read_text()
        wake, minimum = (float(re.search(rf"{key} = ([\d.]+)f", policy)[1])
                         for key in ("kMaxWakeYd", "kMinLegYd"))
        return max(minimum, 60.0 - wake)

    def test_700_yard_return_walks_partial_paths_even_after_a_follow_refusal(self):
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        owner = body(FOLLOW, "bool FollowAction::FollowOwnerLegs(")
        planner = body(REACH, "ai::RaiseWalkLeg ai::RaiseWalkLegFor(")
        early_legs = "if (returning && FollowOwnerLegs(followTarget, moved))" in execute.split("if (retryHeld &&")[0]
        accepts_partial = "!returning && ownerYd <= ai::kMaxTravelPathSearchYd" in owner
        uses_partial_prefix = "bool partial = returning || !route.empty();" in planner
        searches = []
        x = 0.0
        while x < 700.0 - 30.0:
            # Replay a mesh that can return only 160 yards per query. The old follow refusal is still pending.
            end = min(x + 160.0, 700.0)
            if not early_legs or (700.0 - x <= 300.0 and end < 700.0 and not accepts_partial):
                break
            if end < 700.0 and not uses_partial_prefix:
                break
            searches.append(x)
            x = min(x + self.leg_length(), end)
        self.assertGreaterEqual(x, 670.0)
        self.assertTrue(any(400.0 <= start < 540.0 for start in searches))
        self.assertIn("move.directFollowerSplineId = bot->movespline->GetId();", owner)
        self.assertIn("WalkPartyRaiseLeg(leg.route, packRead, false)", owner)

    def test_return_checks_the_next_leg_and_resumes_when_the_pack_is_gone(self):
        way = body(REACH, "bool ai::PartyWayWakes(")
        # Behind another member (queue formation) the whole way is asked, not only the next leg.
        self.assertIn('GetValue<Unit*>("follow target")->Get() == goal', way.split("bool anyIdle", 1)[0])
        planner = body(REACH, "ai::RaiseWalkLeg ai::RaiseWalkLegFor(")
        packs = body(REACH, "static std::vector<ObjectGuid> RaiseRoutePacks(PlayerbotAI* ai, Player* bot, "
                           "std::vector<WorldPosition> const& route,\n"
                           "    std::vector<ObjectGuid> const* known, bool wholeDrop, bool healerReturn, "
                           "HealerPackCheck check)\n{")
        radius = body(REACH, "static float StandPullIdlePackRadius(")
        self.assertIn("IsAlive(unit)", radius)
        self.assertIn("IsHostileTo(unit, bot)", radius)
        self.assertIn("StandPullIdlePackFloorYd(bot, unit, true)", packs)
        self.assertIn("isInLineOfSight", packs)
        next_leg = "TrimRaisePath(route," in way.split("return !RaiseRoutePacks(")[0]
        length = self.leg_length()

        def wakes(start, enemy, *, live=True, same_floor=True, visible=True):
            end = min(200.0, start + length) if next_leg else 200.0
            x, y = enemy
            nearest = min(end, max(start, x))
            return live and same_floor and visible and math.hypot(x - nearest, y) < 12.0

        self.assertFalse(wakes(0.0, (length, 57.0)))
        self.assertTrue(wakes(0.0, (length, 10.0)))
        self.assertFalse(wakes(0.0, (4 * length, 10.0)))
        self.assertTrue(wakes(3 * length, (4 * length, 10.0)))
        self.assertIn("TrimRaisePath(route,", planner.split("RaiseRoutePacks(ai, bot, prefix")[0])
        for field in ("same_floor", "visible"):
            self.assertFalse(wakes(0.0, (length, 10.0), **{field: False}))

        trigger = body(STATION, "class UpdateFollowTrigger")
        checks_every = int(re.search(r'"update follow", (\d+)\)', trigger)[1])
        self.assertIn("PartyReturnWaitMarked()", trigger)
        self.assertLessEqual(checks_every, 10)
        hold = body(AI, "bool PlayerbotAI::PartyReturnHoldsMovement(")
        self.assertLess(hold.index("PartyReturnWayWakes(master)"), hold.index("MessageDue("))
        vanished_at = 17
        resumed_at = next(t for t in range(0, 30, checks_every)
                          if not wakes(3 * length, (4 * length, 10.0), live=t < vanished_at))
        self.assertLessEqual(resumed_at - vanished_at, 10)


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
        self.assertIn("pack.x, pack.y, pack.z) < gap", guard)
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


class RefusedFollowWalkReplay(unittest.TestCase):
    def long_walk_failure(self, start, hole, *, note=True, step_hole=None):
        ground = body(GROUND, "int32 GroundWalkBlockedAt(")
        sampler = body(POLICY, "int32_t FirstGroundDeparture(")
        self.assertIn("if (checkEveryStep || to.z < from.z)", sampler)
        spacing = 1 / float(re.search(r"dz \* dz\) \* ([.\d]+)f", sampler)[1])
        waypoints = (20, 80) if start < 20 else (80,)
        samples = []
        previous = start
        for index, end in enumerate(waypoints, 1):
            count = math.ceil((end - previous) / spacing)
            samples.extend((index, previous + (end - previous) * i / count) for i in range(1, count + 1))
            previous = end

        floor = next(((i, x, "gap") for i, x in samples if 2 <= x < 2.5 or hole <= x < hole + 2), None)
        if note and "return meshBlocked;" in ground:
            self.assertIn("failure ? &meshFailure : nullptr", ground)
            self.assertIn("failure ? &stepFailure : nullptr", ground)
            self.assertIn("stepFailure.walked > meshFailure.walked", ground)
            self.assertIn("meshFailure.walked > failure->walked", ground)
            furthest = max(hole, step_hole if step_hole is not None else 2)
            mesh = next(((i, x, "mesh gap") for i, x in samples if furthest <= x < furthest + 2), None)
            if floor and mesh and mesh[1] > floor[1]:
                return mesh
        return floor

    def test_blind_stair_walks_to_the_later_mesh_gap_and_stays_there(self):
        self.assertEqual(self.long_walk_failure(0, 60, note=False), (1, 2, "gap"))
        failure = self.long_walk_failure(0, 60)
        self.assertEqual(failure, (2, 60, "mesh gap"))
        cut = body(POLICY, "Route RefusedFollowPrefix(")
        minimum, margin = (float(value) for value in re.findall(r"(\d+\.\d+)f", cut)[:2])
        self.assertLess(2, minimum)
        prefix = body(MOVE, "static bool TryRefusedFollowPrefix(")
        self.assertIn("GroundCrossingLineClear(bot, from, p, hazard, false, meshSupported)", prefix)
        self.assertIn("FollowRouteClear(ai, bot, prefix, nullptr, {}, meshSupported)", prefix)
        self.assertIn("refusal.prefixEnd", prefix)
        for signature in ("bool MovementAction::LaunchLandWalk(", "bool MovementAction::DispatchMovement("):
            walk = body(MOVE, signature)
            self.assertRegex(walk, r"if \(groundLeader && (?:!followRim && )?!refusedPrefix &&")
        positions = [0]
        for _ in range(4):
            feet = positions[-1]
            _, blocked, _ = self.long_walk_failure(feet, 60)
            positions.append(blocked - margin if blocked - feet >= minimum else feet)
        self.assertEqual(positions, [0, 59, 59, 59, 59])

    def test_step_check_can_prove_more_of_the_route(self):
        self.assertEqual(self.long_walk_failure(0, 40, step_hole=60), (2, 60, "mesh gap"))

    def test_real_gap_near_the_start_still_has_no_prefix(self):
        self.assertEqual(self.long_walk_failure(0, 2), (1, 2, "gap"))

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


class StationReturnReplay(unittest.TestCase):
    PLAYER = (794.7, 23.1, -87.3)
    BANK = (792.5, 22.3, -84.4)
    STEPS = ((784.7, 33.1, -87.3), (789.3, 29.1, -87.3), (793.3, 24.6, -87.3))
    GAP = (792.2, 22.4, -84.0)

    def test_ag26_walkable_bank_still_needs_a_player_step_at_its_height(self):
        rise = body(MOVE, "bool ai::FormationSpotRiseAllowed(")
        self.assertNotIn("GroundMeshLine(", rise)
        self.assertIn("FollowStepNearHeight(FollowWalkTrail(ai, bot, leader)", rise)
        for player, spot in (
            ((787.5, 30.9, -87.3), (786.2, 29.2, -83.7)),
            ((777.3, 36.3, -87.3), (772.9, 35.9, -84.5)),
            ((779.5, 35.3, -87.3), (775.0, 35.3, -84.0)),
            ((779.5, 35.3, -87.3), (772.9, 36.2, -84.1)),
        ):
            with self.subTest(spot=spot):
                self.assertFalse(self.reaches_track(spot, player, (player,)))

    def setUp(self):
        start = STATION.index("class FormationStationTrigger")
        self.station = STATION[start:STATION.index("class ExitFollowTrigger", start)]
        self.checked = "FormationSpotRiseAllowed(" in self.station
        self.tries_back_spot = "FormationStationBackSpot(" in self.station

    def reaches_track(self, slot, player, steps, jumps=()):
        return slot[2] - player[2] <= 1.0 or any(
            step not in jumps and abs(slot[2] - step[2]) <= 1.0 and math.dist(slot[:2], step[:2]) <= 5
            for step in steps)

    def place(self, slot, player, steps, *, back=None, mesh_return=True, liquid="dry"):
        if not mesh_return:
            return None
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        scope = body(REACH, "Player* ai::DungeonFormationLeader(")
        checks_wading = "DungeonFormationLeader(ai, bot, leader, true)" in station and "FollowLedgeWading(" in scope
        on_foot = liquid == "dry" or liquid == "wading" and checks_wading
        if on_foot and self.checked and not self.reaches_track(slot, player, steps):
            if self.tries_back_spot and back and self.reaches_track(back, player, steps):
                return back
            return None
        return slot

    def test_maraudon_bank_uses_the_players_floor(self):
        back = self.STEPS[-1]
        self.assertEqual(self.place(self.BANK, self.PLAYER, self.STEPS, back=back), back)
        self.assertRegex(self.station, r"(?s)auto const onFloor = .*?FormationSpotRiseAllowed")
        self.assertIn("!onFloor(fx, fy, fz)", self.station)

    def test_maraudon_wading_refuses_the_recorded_bank_but_swimming_keeps_its_path(self):
        player, bank = (782.8, 33.9, -87.3), (778.9, 33.8, -84.4)
        self.assertIsNone(self.place(bank, player, (player,), liquid="wading"))
        self.assertEqual(self.place(bank, player, (player,), liquid="swimming"), bank)
        action = body(FOLLOW, "bool FormationStationAction::Execute(")
        self.assertLess(action.index("GetPlayerSwimTrail("), action.index("checkFloor(points.back())"))

    def test_two_steps_above_the_player_keep_the_stair_place(self):
        player, slot, step = (0, 0, 0), (2, 0, 2), (2, 5, 3)
        self.assertEqual(self.place(slot, player, (step,)), slot)
        self.assertFalse(self.reaches_track(slot, player, (step,), jumps=(step,)))
        self.assertIsNone(self.place(slot, player, ((2, 5.1, 3),)))
        self.assertIsNone(self.place(slot, player, ((2, 5, 3.1),)))
        self.assertIsNone(self.place(slot, player, ()))

    def test_a_separate_floor_still_refuses_the_place(self):
        player = (0, 0, 0)
        slot = (1, 0, 12)
        self.assertIsNone(self.place(slot, player, (player,), mesh_return=False))

    def test_the_adjusted_station_and_follow_landings_are_checked(self):
        player, slot, landing = (0, 0, 0), (2, 0, 0), (2, 0, 2)
        self.assertEqual(self.place(slot, player, (player,)), slot)
        self.assertIsNone(self.place(landing, player, (player,)))
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        self.assertRegex(station, r"atFeet \|\| ai::FormationSpotRiseAllowed\([^;]+end.z\)")
        self.assertIn("checkFloor(points.back())", station)
        follow = body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFormationSpot(")
        self.assertNotIn("atLanding ||", follow)
        self.assertIn("!FormationSpotRiseAllowed(ai, bot, leader, goal.x, goal.y, goal.z)", follow)
        spacing = body(MOVE, "bool MoveOutOfCollisionAction::Execute(")
        self.assertRegex(spacing, r"(?s)launchGuard = .*?points.back\(\).*?FormationSpotRiseAllowed\(")

    def test_the_rise_is_rechecked_outside_the_floor_cache(self):
        route = body(MOVE, "bool ai::FormationSpotRiseAllowed(")
        self.assertIn("z - leader->GetPositionZ() <= 1.0f", route)
        step = body(MOVE, "static bool FollowStepNearHeight(")
        for check in ("!step.jump", "z - step.z <= 1.0f", "step.z - z <= 1.0f", "float reachYd = 5.0f"):
            self.assertIn(check, step)
        follow = body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFormationSpot(")
        self.assertLess(follow.index("FormationSpotRiseAllowed("), follow.index("read.Reaches("))
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        self.assertLess(station.index("FormationSpotRiseAllowed("), station.index("floorChecks.Reaches("))

    def test_refused_back_spot_leaves_the_bot_to_follow(self):
        back = (792.4, 24.0, -84.8)
        self.assertIsNone(self.place(self.BANK, self.PLAYER, self.STEPS, back=back))
        self.assertIn("noTrackSpot = memory.trackRefused && memory.slotRead == FormationSlotRead::NoSpot", self.station)
        self.assertIn("trackRefused", body(FOLLOW, "bool PlayerLedFormationStop("))
        self.assertIn("trackRefused", body(REACH, "bool ai::HoldRefusedDungeonFormation("))


class SmallFollowStepReplay(unittest.TestCase):
    START = (-708.4, -22.8, -31.1)
    GAP = (-708.5, -23.4, -31.8)
    PLAYER = (-719.1, -15.5, -36.9)

    def walk(self, floor, mesh, *, complete=True, connected=True):
        check = body(GROUND, "int32 GroundWalkBlockedAt(")
        departure = float(re.search(r"kGroundDepartureYd = ([\d.]+)f", POLICY)[1])
        mesh_reach = float(re.search(r"kGroundMeshVerticalYd = ([\d.]+)f", POLICY)[1])
        stairs_reach = float(re.search(r"mesh\(p, ([\d.]+)f\)", check)[1])

        # The recording gives the refused sample and the player's position. The floor and
        # the rest of the sampled route are fixtures because the trace does not log either.
        heights = (self.START[2], self.GAP[2], -34.0, -35.4, self.PLAYER[2])
        floors = (self.START[2], floor, -34.0, -35.4, self.PLAYER[2])
        polygons = (self.START[2], mesh, -34.0, -35.4, self.PLAYER[2])

        def mesh_near(z, polygon, reach):
            return polygon if polygon is not None and abs(z - polygon) <= reach else None

        def supported(samples, drop):
            return all(a is not None and b is not None and -departure <= a - b <= drop
                       for a, b in zip(samples, samples[1:]))

        def stairs(z, surface, polygon):
            near = mesh_near(z, polygon, stairs_reach)
            if near is None or (surface is not None and departure <= near - surface <= 30):
                return None
            return near

        if complete and supported([stairs(*s) for s in zip(heights, floors, polygons)], departure):
            return self.PLAYER

        step_check = re.search(r"stepDownYd = ([\d.]+)f", check)
        if complete and step_check and connected:
            self.assertIn("GroundMeshLine(mesh, *previous, atFloor, 1)", check)
            self.assertRegex(check, r"stepFloor, [^,]+, true, stepDownYd")
            reach = float(step_check[1])
            close = float(re.search(r"std::fabs\(\*onMesh - floor\) > ([\d.]+)f", check)[1])
            samples = []
            for z, surface, polygon in zip(heights, floors, polygons):
                near = mesh_near(z, polygon, reach)
                samples.append(surface if near is not None and surface is not None and
                               -0.1 <= z - surface <= reach and abs(near - surface) <= close else None)
            if supported(samples, reach):
                return self.PLAYER

        samples = [surface if surface is not None and -0.1 <= z - surface <= departure else
                   mesh_near(z, polygon, mesh_reach) for z, surface, polygon in zip(heights, floors, polygons)]
        return self.PLAYER if supported(samples, departure) else self.START

    def test_ag11_stand_walks_down_when_the_complete_route_has_floor(self):
        self.assertEqual(self.walk(-34.0, -34.0), self.PLAYER)
        self.assertEqual(self.walk(-34.0, -34.0, complete=False), self.START)
        self.assertEqual(self.walk(-34.0, -34.0, connected=False), self.START)

    def test_hole_at_the_same_sample_still_refuses(self):
        self.assertEqual(self.walk(None, None), self.START)
        self.assertEqual(self.walk(-34.0, self.GAP[2]), self.START)

    def test_three_and_a_half_yard_drop_still_refuses(self):
        lower = self.START[2] - 3.5
        self.assertEqual(self.walk(lower, lower), self.START)


class ThornBridgeReplay(unittest.TestCase):
    def test_last_level_place_rescues_both_thorn_followers_and_the_ag26_bank(self):
        for safe, middle, raised, player in (
            ((2049.1, 1542.9, 80.0), (2051.0, 1542.2, 80.4), (2052.8, 1541.1, 80.7), (2058.0, 1544.0, 78.9)),
            ((2052.5, 1543.0, 78.9), (2052.7, 1542.0, 81.3), (2052.4, 1540.6, 83.6), (2058.0, 1544.0, 79.6)),
            ((773.4, 34.2, -86.8), (773.5, 35.2, -85.3), (772.9, 36.2, -84.1), (779.5, 35.3, -87.3)),
        ):
            with self.subTest(raised=raised):
                place = self.own_walk((safe, middle, raised), player)
                self.assertIsNone(self.return_to_level(raised, player, place, ms=9999))
                self.assertEqual(self.return_to_level(raised, player, place), (raised, middle, safe))
                self.assertIsNone(self.return_to_level(raised, player, place))

    def test_last_level_place_refuses_door_hazard_pack_distance_drop_and_context_changes(self):
        feet, player, safe = (0, 0, 4), (4, 0, 0), (3, 0, 0)
        for options in ({"door": True}, {"hazard": True}, {"pack": True}, {"combat": True}, {"walking": True},
                        {"key": (48, 1, 1)}, {"key": (47, 2, 1)}, {"key": (47, 1, 2)}):
            with self.subTest(options=options):
                self.assertIsNone(self.return_to_level(feet, player, self.remember_level(safe, player), **options))
        for far in ((10, 0, 3), (0, 0, -5)):
            with self.subTest(safe=far):
                self.assertIsNone(self.return_to_level(feet, player, self.remember_level(far, far)))
        for key in ((47, 2, 1), (47, 1, 2)):
            place = self.remember_level(safe, player)
            self.assertIsNone(self.remember_level(feet, player, place=place, key=key)["spot"])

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
        self.walked_join = self.join_support and "GroundTrailLineSupports(" in self.crossing
        self.solid_sight = "VMAP::ModelIgnoreFlags::M2" in self.crossing
        join = re.search(r"GroundTrailJoinNear\([\s\S]*?<= ([\d.]+)f &&[^\n]*<= ([\d.]+)f", GROUND)
        self.short_join = tuple(map(float, join.groups())) if join else (0, 0)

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

    @staticmethod
    def on_walked_line(point, start, end):
        dx, dy = end[0] - start[0], end[1] - start[1]
        squared = dx * dx + dy * dy
        dot = (point[0] - start[0]) * dx + (point[1] - start[1]) * dy
        nearest = ThornBridgeReplay.between(start, end, max(0, min(1, dot / squared)) if squared else 0)
        low, high = sorted((start[2], end[2]))
        z = nearest[2] if squared else max(low, min(high, point[2]))
        return math.dist(point[:2], nearest[:2]) <= 1.000001 and abs(point[2] - z) <= 1.5

    def cross(self, start, end, steps, *, recorded=False, wall=False, thorns=False,
              start_floor=False, mesh=False, water=None, floor=None, mesh_floor=None, short_join=True, max_drop=None):
        height, flat = self.short_join
        limit = height if max_drop is None else max_drop
        near_join = math.dist(start[:2], end[:2]) <= flat and abs(start[2] - end[2]) <= limit
        nearby = near_join and end in steps
        if wall and (not recorded or self.solid_sight):
            return "sight" if recorded else "join sight"
        if thorns and not recorded and not nearby:
            return "foot sight"
        if water and not (water == "surface" and recorded and "dryRecordedFloor" in self.crossing):
            return "liquid"
        count = max(1, math.ceil(math.dist(start, end)))
        drop = start[2] - end[2]
        old_hop = 1.5 < drop <= 3.1 and math.dist(start[:2], end[:2]) <= 3
        if not recorded and nearby and ((short_join and drop > (0 if max_drop is not None else 1.5)) or old_hop):
            if "mesh.Height(p.x, p.y, ceiling, ceiling - lowest)" not in self.crossing:
                return None
            for index in range(count + 1):
                x, y, z = self.between(start, end, index / count)
                height = floor(x, y) if floor else end[2]
                polygon = mesh_floor(x, y) if mesh_floor else None
                if not any(h is not None and end[2] - 1 <= h <= z + 0.1 for h in (height, polygon)):
                    return "join floor"
            return None
        unsupported = 0
        for index in range(count + 1):
            x, y, z = self.between(start, end, index / count)
            surface = floor(x, y) if floor else None
            ground = (recorded or (index == 0 and start_floor) or
                      (surface is not None and abs(surface - z) <= 1) or
                      (mesh and "GroundFootFloor(mesh" in self.crossing))
            if self.walked_join:
                supported = (ground or (near_join and math.hypot(x - start[0], y - start[1]) <= 1.000001) or
                             any(self.on_walked_line((x, y, z), a, b) for a, b in zip(steps, steps[1:])))
                unsupported = 0 if supported else unsupported + 1
                if unsupported > 1:
                    return "join floor"
                continue
            supported = any(math.hypot(x - sx, y - sy) <= 3.000001 and abs(z - sz) <= 1.5
                            for sx, sy, sz in steps)
            if not (ground or (supported and self.join_support)):
                return "join floor"
        return None

    def test_both_joins_refuse_the_bank_gap_and_accept_real_ground(self):
        start, landing = (0, 0, 2), (4.8, 0, 0)
        steps = ((4.8, -3, 0), landing, (4.8, 3, 0))

        def bank(x, _):
            return 2 - x / 2.4

        def gap(x, y):
            return None if 1.85 < x < 4.30 else bank(x, y)

        self.assertIn("clear(feet, step, false, false, true)", self.walk)
        self.assertIn("clear, append", self.walk)
        for short in (True, False):
            for floor, expected in ((gap, "join floor"), (bank, None)):
                with self.subTest(short=short, floor=floor.__name__):
                    self.assertEqual(self.cross(start, landing, steps, floor=floor, short_join=short), expected)

    def test_unmapped_deck_join_reaches_the_line_from_three_or_four_yards(self):
        steps = ((-1.5, 0, 0), (1.5, 0, 0))
        for offset, expected in ((3, None), (4, None), (5, "join floor")):
            with self.subTest(offset=offset):
                self.assertEqual(self.cross((0, -offset, 0), (0, 0, 0), steps, short_join=False), expected)

    def test_short_join_checks_for_a_deck_below_every_sample(self):
        start, step = (0, 0, 4), (4.8, 0, 0)
        deck = lambda *_: 0
        for feet, landing, short in ((start, step, True), ((0, 0, 3.1), (3, 0, 0), False)):
            def gap(x, _):
                return 0 if x in (0, landing[0]) else None

            for floor, polygon, result in ((gap, None, "join floor"), (deck, None, None), (gap, deck, None),
                                           (lambda *_: -1.01, None, "join floor"),
                                           (lambda *_: 4, None, "join floor")):
                with self.subTest(feet=feet, floor=floor, polygon=polygon):
                    self.assertEqual(self.cross(feet, landing, (landing,), floor=floor, mesh_floor=polygon,
                                                short_join=short), result)
        self.assertEqual(self.cross(step, start, (start,), floor=deck), "join floor")

    def test_short_join_accepts_both_recorded_bridge_positions(self):
        step = (2058, 1544, 80.4)
        steps = ((2056, 1543, 78.2), step, (2059, 1545, 80.4), (2063, 1555, 81.3))
        for start in ((2054.1, 1542.6, 84.4), (2057.1, 1541.6, 83.4)):
            with self.subTest(start=start):
                self.assertIsNone(self.cross(start, step, steps, thorns=True, floor=lambda *_: step[2]))

    def remember_level(self, feet, player, steps=(), *, place=None, key=(47, 1, 1), player_jumps=False,
                       bot_jumps=False, liquid="dry", player_liquid="dry", combat=False):
        update = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        self.assertIn("followLevelPlace", update)
        self.assertIn("place->Matches(bot->GetMapId(), bot->GetInstanceId(),", update)
        self.assertRegex(update, r"FollowStepNearHeight\(FollowWalkTrail\(ai, bot, \w+Leader\)")
        if not place or place["key"] != key:
            place = {"key": key, "spot": None, "steps": [], "last": None}
        if place["spot"] and "place->steps" in update:
            self.assertIn("ai->IsJumping()", update)
            self.assertIn("!ledgeFoot", update)
            distance = math.dist(feet, place["last"])
            if bot_jumps or distance > float(re.search(r"point - place->last\)\.length\(\) > ([\d.]+)f", update)[1]):
                place.update(spot=None, steps=[], last=None)
            elif "place->count = known + 1" in update and any(math.dist(feet, step) < 1 for step in place["steps"][:-1]):
                known = next(i for i, step in enumerate(place["steps"]) if math.dist(feet, step) < 1)
                place["steps"] = place["steps"][:known + 1]
                if math.dist(feet, place["steps"][-1]) > 0.1:
                    place["steps"].append(feet)
            elif math.dist(feet, place["steps"][-1]) >= 1:
                place["steps"].append(feet)
                if len(place["steps"]) == 16:
                    place.update(spot=None, steps=[], last=None)
            if place["spot"]:
                place["last"] = feet
        near = float(re.search(r"feet\.x, feet\.y, feet\.z, false, ([\d.]+)f\)", update)[1])
        record = update[update.index("if (ledgeFoot &&"):update.index("if (feet.z - ledgeLeader")]
        if player_jumps or bot_jumps or "swimming" in (liquid, player_liquid) or (
                "wading" in (liquid, player_liquid) and "FollowLedgeWading(ledgeLeader)" not in record):
            return place
        if combat and ("!bot->IsInCombat() &&" in record or
                       (liquid == "wading" and "(!wading || allowWading)" in record) or
                       (player_liquid == "wading" and "allowWading && FollowLedgeWading(ledgeLeader)" in record)):
            return place
        if feet[2] - player[2] <= 1 or any(
                math.dist(feet[:2], step[:2]) <= near and feet[2] - step[2] <= 1 for step in steps):
            place.update(spot=feet, steps=[feet], last=feet)
        return place

    def own_walk(self, points, player, **kwargs):
        place = self.remember_level(points[0], points[0], **kwargs)
        for feet in points[1:]:
            place = self.remember_level(feet, player, place=place, **kwargs)
        return place

    def test_a_sidestep_on_the_ledge_is_no_part_of_the_way_back(self):
        # Stratholme: up 2.3 yd, 2.5 yd aside, back again. With the loop the way was 9 yd, over the limit of 8.
        level, up, ledge = (3534.2, -3059.4, 135.3), (3534.2, -3060.8, 136.4), (3534.2, -3062.2, 137.3)
        place = self.own_walk((level, up, ledge, (3536.7, -3062.2, 137.3), ledge), (3530, -3059, 135.3))
        self.assertEqual(place["steps"], [level, up, ledge])
        self.assertEqual(place["spot"], level)

    def test_a_loop_on_the_ledge_keeps_the_bend_at_a_corner(self):
        walk = ((-0.6, -1.5, 0), (-0.6, -0.45, 1.3), (-0.6, 1.55, 1.3), (-0.6, 0.45, 1.3), (1, 0.45, 1.3))
        place = self.own_walk(walk, (8, 0, 0))
        self.assertEqual(place["steps"], [walk[0], walk[1], walk[3], walk[4]])
        update = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        self.assertIn("!bot->IsWithinLOS(place->steps[known].x", update)

    def test_rescue_reverses_the_walk_around_a_partition_or_gap(self):
        own_steps = ((0, 0, 0), (0, 2, 1.2), (1, 2, 2), (2, 2, 3), (2, 0, 3))
        player = (8, 0, 0)
        for obstacle in ("partition", "gap"):
            with self.subTest(obstacle=obstacle):
                def blocked(a, b):
                    samples = (tuple(x + (y - x) * i / 20 for x, y in zip(a, b)) for i in range(21))
                    return any(0.4 < x < 1.6 and 0 <= y < (2 if obstacle == "partition" else 1) for x, y, _ in samples)

                place = self.own_walk(own_steps, player)
                self.assertEqual(self.return_to_level(own_steps[-1], player, place, blocked=blocked), own_steps[::-1])
                self.assertIsNone(self.return_to_level(own_steps[-1], player, place, blocked=blocked))

    def test_rescue_discards_summoned_jumping_and_full_tracks(self):
        player, level, high = (8, 0, 0), (0, 0, 0), (2, 0, 3)
        for points in ((level, high), (level, (0, 0, 2), *((1 + i, 0, 3) for i in range(14)))):
            with self.subTest(points=points):
                self.assertIsNone(self.own_walk(points, player)["spot"])
        place = self.own_walk((level, (0, 1.5, 1.5)), player)
        self.assertIsNone(self.remember_level(high, player, place=place, bot_jumps=True)["spot"])

    def test_rescue_refuses_an_overlong_return_or_an_unsafe_middle_piece(self):
        player = (8, 0, 0)
        long_walk = ((0, 0, 0), (0, 2, 1.2), (0, 4, 2), (2, 4, 3), (2, 2, 3), (2, 0, 3))
        self.assertIsNone(self.return_to_level(long_walk[-1], player, self.own_walk(long_walk, player)))
        walk = ((0, 0, 0), (0, 2, 1.2), (1, 2, 2), (2, 2, 3), (2, 0, 3))
        blocked = lambda a, b: (a, b) == (walk[2], walk[1])
        self.assertIsNone(self.return_to_level(walk[-1], player, self.own_walk(walk, player), blocked=blocked))

    def test_stratholme_rogue_returns_to_the_last_level_step_after_combat(self):
        key = (329, 1, 1)
        level = (3534.2, -3059.4, 135.3)
        rise, step = (3534.2, -3060.7, 136.85), (3534.2, -3062.2, 137.3)
        feet, close = (3534.35, -3061.99, 137.69), (3534.35, -3061.29, 135.5)
        far = (close[0] + 36, close[1], close[2])
        self.assertAlmostEqual(math.dist(feet, close), 2.3, places=1)
        for leader, trail in ((close, ()), ((close[0], close[1], 134.0), (level,))):
            with self.subTest(leader=leader):
                place = self.remember_level(level, close, key=key)
                for second in range(1, 21):
                    feet_on_floor = (level[0] + 1.25 * (second % 2), level[1], level[2])
                    place = self.remember_level(feet_on_floor, leader, trail, place=place, key=key, combat=True)
                for sample in (rise, step, feet):
                    place = self.remember_level(sample, leader, trail, place=place, key=key, combat=True)
                self.assertIsNone(self.return_to_level(feet, far, place, key=key, combat=True))
                place = self.remember_level(feet, close, place=place, key=key)
                self.assertIsNone(self.return_to_level(feet, far, place, key=key, ms=9999))
                self.assertEqual(self.return_to_level(feet, far, place, key=key), (feet, step, rise, level))

    def test_combat_on_stairs_keeps_the_normal_walk(self):
        player = (0, -1, 0)
        stairs = tuple((1.5 * step, 0, 0.75 * step) for step in range(5))
        place = self.remember_level(stairs[0], player)
        for feet in stairs[1:]:
            place = self.remember_level(feet, player, place=place, combat=True)
        self.assertGreater(stairs[-1][2] - player[2], 1)
        self.assertIsNone(self.return_to_level(stairs[-1], player, place, combat=True))
        route = tuple((point, point[2], point[2]) for point in (*reversed(stairs), player))
        self.assertTrue(ScholomanceFollowReplay().stair_walk(route))
        self.assertIsNone(self.return_to_level(stairs[-1], player, place, walking=True))

    def test_wading_does_not_renew_the_level_place_in_combat(self):
        level, next_step = (0, 0, 0), (1.5, 0, 0)
        for wet in ({"liquid": "wading"}, {"player_liquid": "wading"}):
            with self.subTest(wet=wet):
                place = self.remember_level(level, level, **wet)
                self.assertEqual(self.remember_level(next_step, level, place=place, combat=True, **wet)["spot"], level)
                self.assertEqual(self.remember_level(next_step, level, place=place, **wet)["spot"], next_step)

    def test_maraudon_bot_above_a_wading_player_returns_after_ten_seconds(self):
        player, bank = (782.8, 33.9, -87.3), (778.9, 33.8, -84.4)
        walk = ((781.2, 33.9, -87.3), (780.4, 33.9, -86.1), (779.6, 33.8, -85.2), bank)
        for liquid in ("wading", "swimming"):
            with self.subTest(liquid=liquid):
                place = self.own_walk(walk, player, key=(349, 1, 1), liquid=liquid)
                args = dict(key=(349, 1, 1), liquid=liquid)
                self.assertLess(math.dist(player, bank), 5)
                self.assertIsNone(self.return_to_level(bank, player, place, ms=9999, **args))
                expected = walk[::-1] if liquid == "wading" else None
                self.assertEqual(self.return_to_level(bank, player, place, **args), expected)

    def test_a_perch_beside_the_track_does_not_replace_the_level_place(self):
        # Thorn bridge, build ag20: the outbound step lies 4.25 yd beside the thorn and only 0.6 yd lower.
        level, perch = (2049.1, 1542.9, 80.0), (2052.8, 1541.1, 80.7)
        steps, player = ((2049, 1543, 80.1),), (2058, 1544, 78.9)
        place = self.remember_level(level, (2049, 1543, 79.6), steps)
        middle = (2051.0, 1542.2, 80.4)
        self.remember_level(middle, player, steps, place=place, player_jumps=True)
        self.assertEqual(self.remember_level(perch, player, steps, place=place)["spot"], level)
        self.assertEqual(self.remember_level(perch, player, steps, place=place, player_jumps=True)["spot"], level)
        self.assertEqual(self.return_to_level(perch, player, place), (perch, middle, level))

    def test_a_refused_prefix_does_not_retrace_to_the_saved_floor(self):
        walk = ((54, 0, 0), (56, 0, 1.5), (58, 0, 2), (59, 0, 2))
        feet, player = walk[-1], (80, 0, 0)
        self.assertEqual(self.return_to_level(feet, player, self.own_walk(walk, player)), walk[::-1])
        place = self.own_walk(walk, player)
        self.assertIsNone(self.return_to_level(feet, player, place, prefix_end=feet))
        # Stopped on the way, before the end of the proved part: the way back down stays open.
        self.assertIsNotNone(self.return_to_level(feet, player, place, prefix_end=(feet[0] + 8, feet[1], feet[2])))

    def return_to_level(self, feet, player, place, *, key=(47, 1, 1), ms=10000, walking=False, prefix_end=None,
                        combat=False, door=False, hazard=False, pack=False, blocked=lambda a, b: False, liquid="dry"):
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertRegex(follow, r"if \(retryHeld && ai::GroundFollowCatchUpNeeded[^{}]+\)\)\s*\{[^{}]*"
                         r"if \(\(RescueStalledDungeonFollow.*? moved\) \|\| TryFollowRescueDrop\(")
        drop = body(MOVE, "bool MovementAction::TryFollowRescueDrop(")
        self.assertIn("move.refusedFollowWalk.prefixEnd && SameRefusedFollow(bot, move, leader) &&", drop)
        self.assertIn("move.refusedFollowWalk.prefixEnd->z) <= 1.0f)", drop)
        if prefix_end and math.dist(feet, prefix_end) <= 1:
            return None
        for check in ("RefusedFollowWalkApplies(", "FindClosedDoorOnSegment(", "WalkCloudLandingRefused(",
                      "ai::DropWakesPack(", "kGroundDropMaxHeightYd",
                      "followLevelPlace.reset()"):
            self.assertLess(drop.index(check), drop.index("return true;"))
        self.assertNotRegex(drop, r"GroundCrossingLineClear|GroundMesh|isInLineOfSight|trail->steps")
        limit = float(re.search(r"kGroundDropMaxHeightYd = ([\d.]+)f", POLICY)[1])
        timeout = int(re.search(r"kPlayerFollowHoldMs = (\d+)",
                                (ACTIONS.parents[1] / "DungeonFollowStallPolicy.h").read_text())[1])
        safe = place["spot"]
        catch_up = body(MOVE, "bool ai::GroundFollowCatchUpNeeded(")
        applies = body(MOVE, "static bool RefusedFollowWalkApplies(")
        if liquid != "dry" and (liquid != "wading" or "FollowLedgeWading(" not in catch_up or
                               "RefusedFollowWalkApplies(ai, bot, leader, true)" not in drop or "ledge" not in applies):
            return None
        if liquid == "wading" and math.dist(feet, player) <= 5:
            self.assertRegex(catch_up, r"dz > 1\.0f && movement\.followLevelPlace && FollowLedgeWading\(")
        if (ms < timeout or walking or combat or feet[2] - player[2] <= 1 or not safe or key != place["key"] or
                not 0 < feet[2] - safe[2] <= limit or door or hazard or pack):
            return None
        route = tuple(reversed(place["steps"])) if "init.MovebyPath(path)" in drop else (feet, safe)
        if route[0] != feet:
            route = (feet,) + route
        pieces = tuple(zip(route, route[1:]))
        if sum(math.dist(a, b) for a, b in pieces) > 8 or any(blocked(a, b) for a, b in pieces):
            return None
        place["spot"] = None
        return route

    def test_ag20_spacing_refuses_the_thorn_raised_endpoint(self):
        player = (2049, 1543, 79.6)
        raised = (2049.4, 1542.5, 82.3)
        self.assertFalse(StationReturnReplay().reaches_track(raised, player, (player,)))
        spacing = body(MOVE, "bool MoveOutOfCollisionAction::Execute(")
        self.assertLess(spacing.index("FormationSpotRiseAllowed("), spacing.index("MoveTo(bot->GetMapId()"))

    def test_maraudon_station_banks_are_refused(self):
        for player, slot in (((738.6, 46.5, -87.3), (744.8, 40.9, -85.5)),
                             ((787.5, 30.9, -87.3), (783.8, 30.6, -83.5))):
            self.assertFalse(StationReturnReplay().reaches_track(slot, player, (player,)))

    def test_winding_stairs_and_switchback_keep_the_normal_walk(self):
        feet, below = (0, 0, 3), (2.55, 3.75, 1.3)
        upper = (0, 3.98, 3)
        place = self.remember_level(feet, below, (upper,))
        self.assertIsNone(place["spot"])  # four yards beside the track is no place to come back to
        self.assertEqual(self.remember_level(feet, below, ((0, 1.5, 3),))["spot"], feet)
        self.assertIsNone(self.return_to_level(feet, upper, place))
        self.assertIsNone(self.return_to_level(feet, below, place))
        self.assertIsNone(self.return_to_level(feet, below, place, walking=True))
        self.assertNotIn("perchDrop", self.walk)

    def test_a_gap_or_wall_cannot_make_a_recorded_step_a_saved_place(self):
        feet, step = (2049.2, 1540.2, 82.9), (2049.1, 1543, 79.6)
        floor = lambda *_: step[2]
        gap = lambda _, y: None if 1540.5 < y < 1542.8 else step[2]
        self.assertEqual(self.cross(feet, step, (step,), floor=gap, short_join=True), "join floor")
        self.assertEqual(self.cross(feet, step, (step,), floor=floor, short_join=True, wall=True), "join sight")
        self.assertIsNone(self.return_to_level(feet, step, self.remember_level(feet, step, (step,))))

    def join(self, bot, timed_steps, reached):
        walk = body(TRAIL, "bool FollowGroundTrailWalk(")
        if "trail.ground.reached" not in walk:
            reached = None
        return min((step for step in reversed(timed_steps) if reached is None or step[0] >= reached),
                   key=lambda step: math.dist(bot, step[1]))

    def test_replay_a_keeps_progress_after_a_refused_walk(self):
        back = (2034.9, 1533.3, 80.9)
        front = (2039.2, 1538.2, 78.6)
        ahead = (2042.9, 1541.1, 78.6)
        timed_steps = ((11865, back), (12874, front), (13300, ahead))
        bot = (2036.8, 1535.4, 80.3)
        self.assertEqual(self.join(bot, timed_steps, 12874), (12874, front))
        self.assertIn("trail->ground.end", self.walk)
        anchor = body(MOVE, "static ai::GroundStopAnchor<ai::TrailStep>* PlayerGroundStopAnchor(")
        self.assertIn("trail->ground.reached", anchor)

    def test_replay_b_joins_the_recorded_deck_below_the_bot(self):
        bot = (2057.1, 1541.6, 83.4)
        deck = ((2058.0, 1544.0, 80.5), (2056.0, 1542.5, 80.4), (2052.0, 1542.5, 80.0))
        self.assertIsNone(self.cross(bot, deck[1], deck))
        self.assertEqual(self.cross(bot, deck[1], deck, wall=True), "join sight")
        self.assertEqual(self.cross((bot[0], bot[1], 85.5), deck[1], deck), "join floor")

    def test_ag9_tank_steps_down_after_the_upper_walk_hits_a_gap(self):
        tank = (2054.1, 1542.6, 84.4)
        gap = (2059.4, 1543.9, 84.0)
        deck = ((2052.5, 1543, 78.9), (2056, 1543, 78.2), (2058, 1544, 80.4), (2060.1, 1546.8, 80.4))
        self.assertEqual(self.cross(tank, gap, deck), "join floor")
        landings = [step for step in deck if self.cross(tank, step, deck, thorns=True) is None]
        self.assertEqual(landings, [deck[2]])
        self.assertIn("shortLanding->ms", self.walk)

    def test_ag9_mage_keeps_its_approved_walk_or_steps_down_to_the_deck(self):
        start = (2057.1, 1541.6, 83.4)
        frames = ((330000, (2078.2, 1548.9, 82.1)), (335500, (2077.7, 1548.1, 82.1)),
                  (341000, (2079.0, 1548.5, 82.0)), (346500, (2078.9, 1550.2, 82.0)))
        self.assertIsNone(self.cross(start, (2058, 1544, 80.4), self.OUT, thorns=True))
        footing = body(MOVE, "static bool GroundFloorMissing(")
        brake = body(MOVE, "bool ai::BrakePlayerGroundWalk(")
        for signature in ("bool MovementAction::LaunchLandWalk(", "bool MovementAction::DispatchMovement("):
            launch = body(MOVE, signature)
            self.assertIn("groundCheckedSpline = ", launch[launch.index("init.Launch()"):])
        self.assertIn("move.groundCheckedSpline == id", brake)
        self.assertIn("move.groundCheckedSpline == id", footing)
        on_spline = float(re.search(r"ComputePosition\(0\).z\) <= ([\d.]+)f", footing)[1])
        for ms, point in frames:
            with self.subTest(ms=ms):
                expected_z = point[2] + 0.1
                stayed = point if abs(point[2] - expected_z) <= on_spline else start
                self.assertGreater(math.dist(start, stayed), 18)
        self.assertLess(on_spline, 1.6)

    def test_missing_floor_tries_the_step_then_caps_returns_in_a_rolling_window(self):
        update = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        self.assertLess(update.index("TryFollowGroundTrail("), update.index("NearTeleportTo("))
        window = int(re.search(r"now - \*footing.olderReturn >= (\d+)", update)[1])
        self.assertIn("footing.olderReturn = footing.lastReturn", update)
        self.assertIn("footing.lastReturn = now", update)
        returns = []
        for ms in (0, 5000, 10000, 15000, 29999, 30000, 31000, 35000):
            if len(returns) < 2 or ms - returns[-2] >= window:
                returns.append(ms)
        self.assertEqual(returns, [0, 5000, 30000, 35000])

    def test_short_join_cannot_cross_a_stone_floor_or_balcony_wall(self):
        deck = ((0, 0, 0), (4, 0, 0))
        for bot, step in (((0, 0, 5), deck[0]), ((4, 3, 3), deck[1])):
            with self.subTest(bot=bot):
                self.assertEqual(self.cross(bot, step, deck, wall=True, thorns=True), "join sight")
        self.assertIn("!sees(0.05f, ignore)", self.crossing)

    def test_replay_c_joins_the_floor_and_walks_above_the_surface(self):
        join = (-708.3, -24.7, -31.0)
        deck = (join, (-708.5, -21.2, -31.1), (-708.7, -18.8, -31.2))
        for bot in ((-706.1, -27.1, -29.6), (-712.4, -25.9, -29.6)):
            with self.subTest(bot=bot):
                self.assertIsNone(self.cross(bot, join, deck, mesh=True))
        self.assertIsNone(self.cross(deck[1], deck[2], deck, recorded=True, water="surface"))
        self.assertEqual(self.cross(deck[1], deck[2], deck, recorded=True, water="deep"), "liquid")
        self.assertEqual(self.cross(deck[1], deck[2], deck, recorded=True, water="magma"), "liquid")

    def test_crossing_and_walk_back_keep_time_order(self):
        crossing = (0, 0, 0)
        steps = ((1, crossing), (2, (3, 1, 0)), (3, crossing), (4, (-3, 0, 0)), (5, (3, 0, 0)))
        self.assertEqual(self.join(crossing, steps, None)[0], 3)
        self.assertEqual(self.join((3, 1, 0), steps, 3)[0], 5)

    def test_ten_second_retry_and_teleport_drop_progress(self):
        rescue = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        ack = body(BOT_AI, "void PlayerbotAI::NoteTeleportAcked()")
        steps = ((1, (0, 0, 0)), (2, (3, 0, 0)))
        for elapsed in (9999, 10000):
            reached = None if elapsed >= 10000 and "retryTrail->ground = {}" in rescue else 2
            self.assertEqual(self.join(steps[0][1], steps, reached)[0], 2 if elapsed < 10000 else 1)
        self.assertIn("ownerSteps.trail.ground = {}", ack)

    def test_inside_corner_rejoins_only_from_a_clear_side(self):
        a, b, c = (0, 0, 0), (2, 2, 0), (2, 5, 0)
        self.assertEqual(self.cross(a, b, (a, b, c), recorded=True, wall=True), "sight")
        self.assertEqual(self.cross(a, b, (a, b, c), wall=True), "join sight")
        self.assertIsNone(self.cross(a, c, (a, b, c), start_floor=True))
        self.assertIn("piece.nextJoin", self.walk)
        policy = body(TRAIL, "bool FollowGroundTrailWalk(")
        self.assertIn("distance(trail.steps.back(), leader) > kTrailStepYd", policy)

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
        self.assertIsNone(self.cross(steps[0], steps[1], steps, recorded=True, thorns=True))

    def test_thorns_allow_recorded_walks_and_only_nearby_joins(self):
        start, end = self.OUT[4:6]
        self.assertIsNone(self.cross(start, end, self.OUT, recorded=True, thorns=True))
        self.assertIsNone(self.cross(start, end, self.OUT, thorns=True))
        self.assertEqual(self.cross((end[0], end[1] - 5.1, end[2]), end, self.OUT, thorns=True), "foot sight")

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
        strict = "firstJump" in walk and "clearLeg(point, resume, afterJump)" in walk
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
