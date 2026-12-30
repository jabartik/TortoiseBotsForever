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
        self.assertIn("WalkPartyRaiseLeg(leg.route, nullptr, false)", owner)

    def test_return_checks_the_next_leg_and_resumes_when_the_pack_is_gone(self):
        way = body(REACH, "bool ai::PartyWayWakes(")
        planner = body(REACH, "ai::RaiseWalkLeg ai::RaiseWalkLegFor(")
        packs = body(REACH, "static std::vector<ObjectGuid> RaiseRoutePacks(PlayerbotAI* ai, Player* bot, "
                           "std::vector<WorldPosition> const& route,\n"
                           "    std::vector<ObjectGuid> const* known = nullptr")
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

    def setUp(self):
        start = STATION.index("class FormationStationTrigger")
        self.station = STATION[start:STATION.index("class ExitFollowTrigger", start)]
        self.checked = "FormationStationTrackReaches(" in self.station
        self.tries_back_spot = "FormationStationBackSpot(" in self.station
        self.checks = {}
        self.probes = []

    def reaches_track(self, slot, player, ground_clear):
        if slot[2] - player[2] <= 1.0:
            return True
        if slot not in self.checks:
            self.probes.append((player, slot))
            self.checks[slot] = ground_clear(player, slot)
        return self.checks[slot]

    def place(self, slot, player, ground_clear, *, back=None, mesh_return=True):
        if not mesh_return:
            return None
        if self.checked and not self.reaches_track(slot, player, ground_clear):
            if self.tries_back_spot and back and self.reaches_track(back, player, ground_clear):
                return back
            return None
        return slot

    def test_maraudon_bank_uses_the_players_floor(self):
        back = self.STEPS[-1]
        for _ in range(80):
            place = self.place(self.BANK, self.PLAYER, lambda _, end: end != self.BANK, back=back)
            stuck = self.GAP if place == self.BANK else place
            self.assertEqual(stuck[2], -87.3)
        self.assertEqual(self.probes, [(self.PLAYER, self.BANK)])
        route = body(MOVE, "bool ai::FormationStationTrackReaches(")
        self.assertIn("FormationSpotRiseAllowed(", route)
        self.assertIn("cache.trackChecks", route)
        self.assertRegex(self.station, r"(?s)auto const onFloor = .*?reachesTrack")
        self.assertIn("!onFloor(fx, fy, fz)", self.station)

    def test_two_steps_above_the_player_keep_the_stair_place(self):
        player = (0, 0, 0)
        slot = (2, 0, 2)
        self.assertEqual(self.place(slot, player, lambda start, end: end[0] - start[0] == end[2] - start[2]), slot)
        self.assertEqual(self.probes, [(player, slot)])

    def test_a_separate_floor_still_refuses_the_place(self):
        player = (0, 0, 0)
        slot = (1, 0, 12)
        self.assertIsNone(self.place(slot, player, lambda *_: False, mesh_return=False))

    def test_the_adjusted_station_and_follow_landings_are_checked(self):
        player, slot, landing = (0, 0, 0), (2, 0, 0), (2, 0, 2)
        self.assertEqual(self.place(slot, player, lambda *_: False), slot)
        self.assertIsNone(self.place(landing, player, lambda *_: False))
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        self.assertRegex(station, r"!atFeet && !ai::FormationStationTrackReaches\([^;]+point\)")
        self.assertIn("checkFloor(points.back())", station)
        follow = body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFormationSpot(")
        self.assertNotIn("atLanding ||", follow)
        self.assertIn("!FormationStationTrackReaches(ai, bot, leader, read, point, point)", follow)

    def test_the_rise_is_rechecked_outside_the_floor_cache(self):
        route = body(MOVE, "bool ai::FormationStationTrackReaches(")
        self.assertIn("end.z - player.z > 1.0f", route)
        self.assertIn("LeaderFloorStraightYd(check.from, player) > 0.5f", route)
        self.assertRegex(route, r"!needsMesh && LeaderFloorStraightYd\(check.end, end\)")
        follow = body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFormationSpot(")
        self.assertLess(follow.index("FormationStationTrackReaches("), follow.index("read.Reaches("))
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        self.assertLess(station.index("FormationStationTrackReaches("), station.index("floorChecks.Reaches("))

    def test_refused_back_spot_leaves_the_bot_to_follow(self):
        back = (792.4, 24.0, -84.8)
        for _ in range(80):
            self.assertIsNone(self.place(self.BANK, self.PLAYER, lambda *_: False, back=back))
        self.assertEqual([slot for _, slot in self.probes], [self.BANK, back])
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
            self.assertIn("stepFloor, noNote, true, stepDownYd", check)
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

    def rescue_drop(self, feet, player, steps, *, floor, ms=10000, walking=False, combat=False,
                    wall=False, door=False, jumps=(), reached=None, idle=()):
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        if "TryFollowRescueDrop(" not in follow:
            return None
        self.assertRegex(follow, r"if \(retryHeld && ai::GroundFollowCatchUpNeeded[^{}]+\)\)\s*\{[^{}]*"
                         r"if \(\(RescueStalledDungeonFollow.*? moved\) \|\| TryFollowRescueDrop\(")
        drop = body(MOVE, "bool MovementAction::TryFollowRescueDrop(")
        for check in ("RefusedFollowWalkApplies(", "step.jump", "GroundDropAllowed(", "GroundCrossingLineClear("):
            self.assertIn(check, drop)
        self.assertIn("FindClosedDoorOnSegment(", self.crossing)
        limit = float(re.search(r"kGroundDropMaxHeightYd = ([\d.]+)f", POLICY)[1])
        timeout = int(re.search(r"kPlayerFollowHoldMs = (\d+)",
                                (ACTIONS.parents[1] / "DungeonFollowStallPolicy.h").read_text())[1])
        if ms < timeout or walking or combat or feet[2] - player[2] <= 1.0:
            return None
        for step in sorted(steps, key=lambda step: math.dist(feet, step)):
            if step in jumps or not 0 < feet[2] - step[2] <= limit or math.dist(feet[:2], step[:2]) > 5:
                continue
            if "step.z < leader->GetPositionZ() - 1.0f" in drop and step[2] < player[2] - 1:
                continue
            if "reached.value_or(step.ms)" in drop and reached is not None and steps.index(step) < reached:
                continue
            if "std::any_of(packs.begin(), packs.end()" in drop and any(
                    math.dist(step, enemy) <= radius for enemy, radius in idle):
                continue
            if not door and self.cross(feet, step, steps, wall=wall, thorns=True, floor=floor,
                                       max_drop=limit) is None:
                return step
        return None

    def rise_allowed(self, player, point, *, connected=False):
        if "FormationSpotRiseAllowed(" not in MOVE:
            return True
        check = body(MOVE, "bool ai::FormationSpotRiseAllowed(")
        self.assertEqual(check.count("GroundMeshLine("), 1)
        self.assertIn("0.5f", check)
        rise = float(re.search(r"z - leader->GetPositionZ\(\) <= ([\d.]+)f", check)[1])
        return point[2] - player[2] <= rise or connected

    def test_ag20_spacing_refuses_the_thorn_raised_endpoint(self):
        player = (2049, 1543, 79.6)
        raised = (2049.4, 1542.5, 82.3)
        self.assertFalse(self.rise_allowed(player, raised))
        spacing = body(MOVE, "bool MoveOutOfCollisionAction::Execute(")
        self.assertLess(spacing.index("FormationSpotRiseAllowed("), spacing.index("if (MoveTo("))
        for launch in ("LaunchLandWalk", "WalkChecked", "DispatchMovement"):
            self.assertNotIn("FollowWalkStaysOnTrack(", body(MOVE, f"bool MovementAction::{launch}("))

    def test_ag20_thorn_warrior_steps_down_only_after_the_rescue_fails(self):
        deck = ((2049.1, 1543, 79.6), (2051.5, 1543, 79.1), (2052.4, 1543, 78.9), (2056, 1543, 78.2))
        for feet, landing in (((2049.2, 1540.2, 82.9), deck[0]), ((2052.4, 1540.6, 83.6), deck[1])):
            with self.subTest(feet=feet):
                self.assertEqual(self.rescue_drop(feet, deck[-1], deck, floor=lambda *_: 78.9), landing)
                self.assertIsNone(self.rescue_drop(feet, deck[-1], deck, floor=lambda *_: 78.9, ms=9999))
                self.assertIsNone(self.rescue_drop(feet, deck[-1], deck, floor=lambda *_: 78.9, combat=True))

    def test_maraudon_station_banks_are_refused_and_bots_step_down(self):
        for slot, feet, deck in (
            ((744.8, 40.9, -85.5), (744.8, 40.9, -85.5),
             ((744.5, 45.4, -87.3), (738.6, 46.5, -87.3))),
            ((783.8, 30.6, -83.5), (784.5, 30.7, -83.3),
             ((785.9, 32.5, -87.3), (787.5, 30.9, -87.3))),
        ):
            with self.subTest(slot=slot):
                self.assertFalse(self.rise_allowed(deck[-1], slot))
                self.assertEqual(self.rescue_drop(feet, deck[-1], deck, floor=lambda *_: -87.3), deck[0])

    def test_winding_stairs_and_switchback_keep_the_normal_walk(self):
        feet = (0, 0, 3)
        upper = (0, 3.98, 3)
        player = (2.55, 3.75, 1.3)
        steps = ((1.5, 0, 0), (4.5, 0, 0), upper, player)
        self.assertIsNone(self.rescue_drop(feet, upper, steps[:-1], floor=lambda *_: 0))
        self.assertIsNone(self.rescue_drop(feet, player, steps, floor=lambda *_: 0, walking=True))
        self.assertTrue(self.rise_allowed((0, 0, 0), (2, 0, 2), connected=True))
        self.assertNotIn("perchDrop", self.walk)

    def test_rescue_landing_must_be_outside_every_waking_range(self):
        feet, landing = (0, 0, 4), (2, 0, 0)
        idle = (((30, 0, 0), 1), ((-1, 0, 3.5), 5))
        enemy, radius = idle[-1]
        self.assertLess(math.dist(feet, enemy), math.dist(landing, enemy))
        self.assertLessEqual(math.dist(landing, enemy), radius)
        self.assertIsNone(self.rescue_drop(feet, landing, (landing,), floor=lambda *_: 0, idle=idle))

    def test_rescue_skips_lower_and_older_switchback_steps(self):
        feet, player = (0, 0, 4), (4, 0, 1.5)
        old, low, landing = (1, 0, 1), (2, 0, 0), (3, 0, 0.5)
        self.assertEqual(self.rescue_drop(feet, player, (old, low, landing), floor=lambda *_: 0, reached=1), landing)
        retry = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        self.assertLess(retry.index("reached = retryTrail ? retryTrail->ground.reached"),
                        retry.index("retryTrail->ground = {}"))
        self.assertIn("retryTrail->ground.reached = reached", retry)

    def test_rescue_drop_refuses_gap_wall_shut_door_and_harmful_height(self):
        feet, landing = (2049.2, 1540.2, 82.9), (2049.1, 1543, 79.6)
        floor = lambda *_: landing[2]
        gap = lambda _, y: None if 1540.5 < y < 1542.8 else landing[2]
        self.assertEqual(self.rescue_drop(feet, landing, (landing,), floor=floor), landing)
        self.assertIsNone(self.rescue_drop(feet, landing, (landing,), floor=gap))
        self.assertIsNone(self.rescue_drop(feet, landing, (landing,), floor=floor, wall=True))
        self.assertIsNone(self.rescue_drop(feet, landing, (landing,), floor=floor, door=True))
        self.assertIsNone(self.rescue_drop(feet, landing, (landing,), floor=floor, jumps=(landing,)))
        high = (*feet[:2], landing[2] + 8.1)
        self.assertIsNone(self.rescue_drop(high, landing, (landing,), floor=floor))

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
