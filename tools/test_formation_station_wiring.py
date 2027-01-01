"""Wiring checks for the player-led formation place rule (#1265).

The pure rule is tools/test_formation_station_policy.cpp. These pins keep the glue honest: the player-led scope
(real player, five-man instance, outside a run and a fight), the station read after the turn, the follow stop
(NoSpot beside a standing player inside station reach only), and the back spot (finalized point, ground z, exit
and the leash's walk-wakes check).
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
POLICY = (ROOT / "ai/playerbot/FormationStationPolicy.h").read_text()
REACH = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
TRIGGERS = (ROOT / "ai/playerbot/strategy/triggers/RangeTriggers.h").read_text()
FOLLOW = (ROOT / "ai/playerbot/strategy/actions/FollowActions.cpp").read_text()
MOVEMENT = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()


def body(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class FormationStationWiringTest(unittest.TestCase):
    def test_floor_proofs_carry_the_current_transition(self):
        guide = body(TRIGGERS, "FormationStationLeader const floorGuide", "if (floorLeader")
        floor = body(FOLLOW, "memory.floorChecks.Refresh({", "auto const checkFloor")
        for source in (guide, floor):
            self.assertIn("doorRevision, {}, ai->GetTransitionGeneration()", " ".join(source.split()))

    def test_direct_follower_spline_clears_this_ticks_station_verdict(self):
        station = body(TRIGGERS, "class FormationStationTrigger", "if (ai->IsStateActive(BotState::BOT_STATE_COMBAT))")
        self.assertEqual(station.count("== lastMove.directFollowerSplineId"), 1)
        self.assertLess(station.index("memory.wantWalk = false"), station.index("if (lastMove.directFollowerSplineId"))

    def test_player_station_checks_the_final_slot_has_a_complete_return(self):
        station = body(TRIGGERS, "FormationStationTick(memory, formation->GetSerial()", "memory.doorRevision")
        self.assertLess(station.index("readSlot("), station.index("memory.floorSlot = {x, y, z}"))
        self.assertLess(station.index("PlayerDungeonFollowSpot(ai, bot, spot, true)"),
                        station.index("memory.floorChecks.Refused("))
        self.assertIn("z = spot.z;", station)
        action = body(FOLLOW, "bool FormationStationAction::Execute(", "\n}\n")
        self.assertIn("checkFloor(points.back())", action)
        self.assertIn("FormationSlotRead::NoSpot", action)

    def test_return_uses_the_slot_as_its_start_and_caches_the_answer(self):
        spot = body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFormationSpot(", "\n}\n")
        scope = body(REACH, "Player* ai::DungeonFormationLeader(", "\n}\n")
        self.assertIn("GroundFollowLeader(ai, bot, followed, ledge)", scope)
        self.assertIn("IsNonRaidDungeon()", scope)
        self.assertIn("movement.followReturn", spot)
        self.assertLess(spot.index("goal.distance(player) <= 0.1f"), spot.index("read.Reaches("))
        self.assertIn("DungeonFollowFloorReaches(ai, bot, goal.getVector3(), leader, true)", spot)
        self.assertNotIn("read.checks.clear()", spot)
        path = body(MOVEMENT, "bool ai::DungeonFollowFloorReaches(", "\n}\n")
        self.assertIn("path.CalculatePath(from.x, from.y, from.z, goal.x, goal.y, goal.z, false)", path)
        self.assertIn("path.GetPathType() != PATHFIND_NORMAL", path)
        self.assertIn("FormationStationReturnShort(", path)
        self.assertIn("GroundWalkBlockedAt(bot, nullptr, 1, count, point, &startFeet)", path)
        self.assertIn("goal = player;", spot)

    def test_player_dungeon_formation_looks_from_the_slot_toward_the_player(self):
        station = TRIGGERS[TRIGGERS.index("class FormationStationTrigger"):]
        self.assertIn("PlayerDungeonFollowSpot(ai, bot, spot, true)", station)
        spots = body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFollowSpot(", "\n}\n")
        self.assertLess(spots.index("clear(goal)"), spots.index("interpolate"))
        self.assertLess(spots.index("interpolate"), spots.index("clear(playerSpot)"))
        self.assertIn("{playerSpot}, &point", spots)

    def test_player_across_a_shut_door_waits_once_and_can_take_a_route_around(self):
        spots = body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFollowSpot(", "\n}\n")
        self.assertLess(spots.index("RoundPathTo("), spots.index("FirstShutDoorOnRoute(bot, gates, route"))
        self.assertIn("if (doors.announced != guid)", spots)
        self.assertIn("I am waiting for the door to open.", spots)
        follow = body(MOVEMENT, "bool MovementAction::GuardedFollow(", "\n}\n")
        self.assertLess(follow.index("PlayerDungeonFollowSpot("), follow.index("->MoveFollow("))
        walk = body(MOVEMENT, "bool MovementAction::MoveTo2(", "\n}\n")
        self.assertLess(walk.index("PlayerDungeonFollowRouteBlocked("), walk.index("DispatchMovement("))

    def test_open_door_restores_ordinary_formation_and_follow(self):
        station = TRIGGERS[TRIGGERS.index("class FormationStationTrigger"):]
        self.assertIn("memory.doorRevision != doorRevision", station)
        spots = body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFollowSpot(", "\n}\n")
        self.assertIn("if (!HasNearbyShutDoor(bot, gates))", spots)
        self.assertLess(spots.index("return FormationSlotRead::Clear;"), spots.index("RoundPathTo("))
        self.assertIn("kPlayerDungeonDoorRetryMs = 1000", REACH)

    def test_no_nearby_door_means_no_route_search_or_spline_check(self):
        scope = body(REACH, "Player* PlayerDungeonFollowLeader(", "\n}\n")
        for check in ("IsNonRaidDungeon()", "ai::PlayerDungeonRealPlayer(ai, bot)", "OwnerRunRole::BotLed"):
            self.assertIn(check, scope)
        # The master here first (a bot with the crown does not switch the door rules off), else a real leader here.
        player = body(REACH, "Player* ai::PlayerDungeonRealPlayer(", "\n}\n")
        for check in ("isRaidGroup()", "IsRealPlayer(player)", "player->GetMap() == bot->GetMap()"):
            self.assertIn(check, player)
        self.assertLess(player.index("GetLiveMaster()"), player.index("GetLeaderGUID()"))
        net = body(REACH, "void PlayerDungeonFollowDoorNet(", "\n}\n")
        self.assertLess(net.index("HasNearbyShutDoor("), net.index("world.Running("))
        spots = body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFollowSpot(", "\n}\n")
        self.assertLess(spots.index("kPlayerDungeonDoorRetryMs"), spots.index("RoundPathTo("))

    def test_moving_spot_uses_live_door_rays_until_the_route_read_expires(self):
        spots = body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFollowSpot(", "\n}\n")
        cache = spots[spots.index("bool const moved"):spots.index("WorldPosition const asked")]
        self.assertIn("PlayerDungeonCachedDoorRead(", cache)
        self.assertIn("FirstShutDoorOnRoute(bot, gates, {playerSpot}, &point)", cache)
        # The player's line and the bot's own line are two questions, in that order.
        self.assertIn("}, [&] { return FirstShutDoorOnRoute(bot, gates, {self}, &goal) != nullptr; });", cache)
        self.assertEqual(cache.count("{self}"), 1)
        self.assertLess(cache.index("{playerSpot}"), cache.index("{self}"))
        kept = body(POLICY, "PlayerDungeonCachedDoorRead(std::uint32_t ageMs", "\n    }\n")
        self.assertIn("if (moved && ownLineCrosses())", kept)
        self.assertLess(kept.index("ageMs >= retryMs"), kept.index("playerLineCrosses())"))
        self.assertLess(kept.index("playerLineCrosses())"), kept.index("ownLineCrosses())"))
        self.assertIn("kPlayerDungeonDoorEarlyReadMs = 500", POLICY)

    def test_other_floor_checks_the_players_spot_without_using_the_formation_read(self):
        station = body(TRIGGERS, "if (leaderStillSinceSettle && FormationStationWalksToLeader(", "memory.slotX")
        self.assertIn("PlayerDungeonFollowSpot(ai, bot, spot, false)", station)

    def test_shut_door_checks_the_swim_line_instead_of_refusing_all_core_shortcuts(self):
        swim = body(MOVEMENT, "MovementAction::SwimHandoffResult MovementAction::SwimHandoff(", "\n}\n")
        self.assertIn("bool const splineCoreLine = kind == ai::SwimHandoff::CoreLine &&\n"
                      "        (f.coreType == ai::kPathTypeNormal || playerDungeonDoor);", swim)
        self.assertLess(swim.index("toPointsArray(linePoints), fallbackEnd"), swim.index("if (splineCoreLine)"))

    def test_door_dispatch_does_not_disable_the_place_unstick_check(self):
        walk = body(MOVEMENT, "bool MovementAction::MoveTo2(", "\n}\n")
        self.assertNotIn("fixedSpline = true;", walk)
        dispatch = walk[walk.index("if (!DispatchMovement("):]
        self.assertRegex(dispatch, r"fixedSpline \|\| playerDungeonDoor, swimLeg,\s*"
                                   r"readDetour \? followLeader : nullptr, followTarget, "
                                   r"allowShortDetour, floorGoal\)\)")
        self.assertIn("if (!fixedSpline && !(followWalk && ai::GroundFollowLeader(ai, bot, followTarget)))\n"
                      "            TryPlaceUnstick(lastMove);", dispatch)

    def test_a_sight_wait_does_not_become_a_checked_place(self):
        current = body(POLICY, "inline bool FormationStationCheckCurrent(", "\n    }\n")
        self.assertNotIn("check->read == FormationSlotRead::Waiting", current)
        checked = body(POLICY, "inline FormationSlotRead FormationStationCheckedSlot(", "\n    }\n")
        waiting = checked.index("return FormationSlotRead::Waiting;")
        self.assertLess(waiting, checked.index("check = FormationStationCheck{"))
        self.assertIn("kFormationStationSightWaitMs = 1000", POLICY)

    def test_station_checks_the_walk_before_taking_a_spot(self):
        route = body(REACH, "bool ai::RunFormationStationRouteClear(", "\n}\n")
        self.assertLess(route.index("FormationStationSameFloor("), route.index("RoundPathTo("))
        self.assertLess(route.index("--searchesLeft;"), route.index("RoundPathTo("))
        self.assertIn("FormationStationRouteShort(", route)
        self.assertIn("RouteCrossesShutDoor(", route)
        station = TRIGGERS[TRIGGERS.index("class FormationStationTrigger"):]
        self.assertIn("FormationStationCheckedSlot(", station)
        self.assertIn("RunFormationStationShutDoors(bot)", station)
        self.assertIn("RunFormationStationRouteClear(", station)
        self.assertIn("FormationStationSafeSlot(", station)
        action = body(FOLLOW, "bool FormationStationAction::Execute(", "\n}\n")
        self.assertLess(action.index("launchGuard = [&]"), action.index("MoveTo("))
        self.assertIn("RouteCrossesShutDoor(", action)

    def test_scope_is_player_led_party_outside_run_and_fight(self):
        scope = body(POLICY, "inline bool FormationStationPlayerLedApplies(", "\n    }\n")
        for key in ("realPlayerMaster", "masterInGroup", "inDungeon", "inRaid", "!inBattleground", "!inBotLedRun",
                    "!stealthed", "!botFighting", "!playerFighting"):
            self.assertIn(key, scope)
        glue = body(REACH, "static bool FormationPlayerLedScope(PlayerbotAI* ai, Player* bot)", "\n}\n")
        for key in ("ai->HasRealPlayerMaster()", "bot->GetGroup()", "master->GetGroup() == group",
                    "map->IsRaid()", "group->isRaidGroup()", "bot->InBattleground()",
                    "TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed", "bot->HasStealthAura()",
                    "ai->IsStateActive(BotState::BOT_STATE_COMBAT)", "master->IsInCombat()",
                    "FormationStationPlayerLedApplies(", "RunRoleOf(bot) == ai::OwnerRunRole::BotLed"):
            self.assertIn(key, glue)

    def test_the_station_read_runs_for_a_player_led_party_and_keeps_the_bot_led_read(self):
        read = body(REACH, "void ai::FormationIdlePacksRead(", "\n}\n")
        self.assertIn("TortoiseBots::run::RunRoleOf(bot) != ai::OwnerRunRole::BotLed", read)
        self.assertIn("FormationPlayerLedScope(ai, bot)", read)
        self.assertIn("StandLeashIdlePacksOf(ai, bot, out)", read)

    def test_follow_stops_only_for_nospot_beside_a_standing_player_in_reach(self):
        stop = body(POLICY, "inline bool FormationStationStopsPlayerLedFollow(", "\n    }\n")
        self.assertIn("read == FormationSlotRead::NoSpot", stop)
        self.assertIn("leaderStands", stop)
        self.assertIn("FormationStationInReach(botLeaderYd, slotLeaderYd)", stop)
        helper = body(FOLLOW, "bool PlayerLedFormationStop(", "\n    }\n")
        for key in ("station.slotRead", "station.formation", "station.leaderStands",
                    "ai::FormationPlayerLedApplies(ai, bot)", "ai::FormationStationDistance(loc.x, loc.y",
                    "sServerFacade.GetDistance2d(bot, followTarget)", "ai::FormationStationStopsPlayerLedFollow("):
            self.assertIn(key, helper)
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(Unit* followTarget)", "\n}\n")
        at = execute.index("if (stationStop)")
        block = execute[at:at + 300]
        self.assertIn("FOLLOW_MOTION_TYPE", block)
        self.assertIn("ai->StopMoving();", block)
        self.assertIn("moved = true;", block)
        self.assertIn('moved = Follow(followTarget, ai->GetRange("follow"), static_cast<float>(M_PI));', execute)
        self.assertIn("memory.leaderStands = leaderStands;", POLICY)

    def test_the_follow_stop_yields_to_meals_and_ends_a_running_follow_once(self):
        holds = body(POLICY, "inline bool FormationStationStopHoldsFollow(", "\n    }\n")
        self.assertIn("stopApplies && !followMotionRunning", holds)
        stands = body(POLICY, "inline bool FormationStationStandsForFollow(", "\n    }\n")
        self.assertIn("!stopApplies", stands)
        useful = body(FOLLOW, "bool FollowAction::isUseful()", "\n}\n")
        at = useful.index("FormationStationKeepsRefusedSpot(")
        block = useful[at:at + 900]
        self.assertIn("FormationStationStopHoldsFollow(", block)
        self.assertIn("PlayerLedFormationStop(ai, bot, followTarget, formation)", block)
        self.assertIn("FOLLOW_MOTION_TYPE", block)
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(Unit* followTarget)", "\n}\n")
        self.assertIn("bool const retryHeld = ai::GroundFollowCatchUpNeeded(ai, bot, followTarget);", execute)
        self.assertIn("stationStop = !retryHeld && PlayerLedFormationStop(ai, bot, followTarget, formation);", execute)
        self.assertLess(execute.index("bool const retryHeld ="), execute.index("stationStop ="))
        self.assertLess(execute.index("FormationStationStandsForFollow("),
                        execute.index("SetStandState(UNIT_STAND_STATE_STAND)"))
        self.assertIn("if (ai::FormationStationStandsForFollow(stationStop,", execute)

    def test_back_spot_walks_to_the_finalized_ground_z_route_checked_point(self):
        self.assertIn("kFormationStationBackMoveYd = 1.0f", POLICY)
        back = body(POLICY, "inline bool FormationStationBackSpot(", "\n    }\n")
        self.assertIn("pathClear(x, y, z)", back)
        self.assertIn("FormationStationDistance(rawX, rawY, x, y) > kFormationStationBackMoveYd", back)
        self.assertIn("FormationStationPointClear(x, y, z, &packs[p], 1)", back)
        self.assertIn("sees(packs[p], x, y, z)", back)
        self.assertIn("outZ = z;", back)
        station = TRIGGERS[TRIGGERS.index("class FormationStationTrigger"):]
        self.assertIn("FinalizeFollowSpot(bot, bot->GetMap(), leaderX, leaderY, leaderZ, fx, fy, fz)", station)
        self.assertIn("ExitRefusesSpot(bot, bot->GetMap(), fx, fy, fz)", station)
        self.assertIn("HealSightWalkWakes(ai, bot, WorldPosition(bot->GetMapId(), fx, fy, fz), nullptr, true)", station)
        self.assertIn("FormationStationBackSpot(leaderX, leaderY, leaderZ, memory.stableLeaderFacing", station)
        self.assertIn("FormationStationSafeSlot(x, y, z, leaderX, leaderY, leaderZ", station)
        self.assertIn("if (!memory.trackRefused && (!leaderStands || read != FormationSlotRead::NoSpot || "
                      "!playerLed))", station)

    def test_the_removed_round_one_files_stay_gone(self):
        self.assertFalse((ROOT / "ai/playerbot/FormationSlotClearPolicy.h").exists())
        self.assertFalse((ROOT / "ai/playerbot/FormationSlotClearGlue.h").exists())
        self.assertFalse((ROOT / "tools/test_formation_slot_clear_policy.cpp").exists())
        self.assertFalse((ROOT / "tools/test_formation_slot_clear_wiring.py").exists())


if __name__ == "__main__":
    unittest.main()
