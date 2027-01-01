#!/usr/bin/env python3
"""Wiring of the follow step onto transports (#577; runtime/policy/movement/TransportFollowPolicy.h).

The pure decision has its own standalone test (tools/test_transport_follow_policy.cpp). These checks pin the core-side
choices that test cannot see: platform types, the dry walk to a stopped ship, the relocations at the transport boundary,
and catch-up, summon and hire handling.
"""
import pathlib
import re
import unittest
from math import dist

ROOT = pathlib.Path(__file__).resolve().parents[2]
GLUE = (ROOT / "forever/src/host/TbEngineGlue.h").read_text()
MOVE = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
FOLLOW = (ROOT / "ai/playerbot/strategy/actions/FollowActions.cpp").read_text()
POLICY = (ROOT / "runtime/policy/movement/TransportFollowPolicy.h").read_text()
SEAM = (ROOT / "forever/src/host/TbHostTransport.cpp").read_text()
SEAM_HEADER = (ROOT / "forever/src/host/TbHostTransport.h").read_text()
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
GROUND = (ROOT / "forever/src/host/TbGroundFollowWalk.h").read_text()


def function(text, signature):
    start = text.index(signature)
    end = text.index("\n}\n", start)
    return text[start:end]


def follow_body():
    return function(MOVE, "bool MovementAction::FollowOnTransport(Unit* target)")


class TransportFollowWiring(unittest.TestCase):
    def test_platform_is_any_transport_base_but_a_vehicle(self):
        body = function(GLUE, "inline TransportBase* PlatformOfCompat(WorldObject const* object)")
        self.assertIn("object->GetTransport()", body)
        self.assertIn("!dynamic_cast<Vehicle*>(base)", body)
        self.assertNotIn("dynamic_cast<Transport*>", body)
        self.assertIn('#include "Vehicle.h"', GLUE)

    def test_follow_step_reads_platforms(self):
        body = follow_body()
        self.assertIn("TransportBase* const botPlatform = PlatformOfCompat(bot);", body)
        self.assertIn("TransportBase* const masterPlatform = PlatformOfCompat(target);", body)
        reseat = "if (botPlatformObject && !botShip)"
        self.assertIn(reseat + "\n        tbhost::ride::ResetPassengerOnDeck(bot, botPlatformObject);", body)
        self.assertIn("auto const* botShip = TransportOfCompat(bot);", body)
        self.assertIn("if (followTarget && PlatformOfCompat(followTarget) != PlatformOfCompat(bot))", FOLLOW)

    def test_board_relocates_onto_the_masters_deck(self):
        # The master's own transport offset is the one trusted deck spot: relocate the bot there and add the passenger.
        # No walk, no sampled deck point, no navmesh or static-height query.
        body = follow_body()
        board = body[body.index("TransportFollowStep::Board:"):body.index("TransportFollowStep::Leave:")]
        self.assertIn("masterPlatform->GetPositionOffsetTo(target->GetPosition())", board)
        self.assertIn("masterPlatform->GetPositionWithOffset(offset)", board)
        self.assertLess(board.index("GetPositionOffsetTo("), board.index("PlayerRelocation("))
        self.assertIn("map->PlayerRelocation(bot, deckSpot.GetPositionX(), deckSpot.GetPositionY(), "
                      "deckSpot.GetPositionZ(),", board)
        self.assertLess(board.index("PlayerRelocation("), board.index("masterPlatform->AddPassenger(bot, offset);"))
        self.assertIn("init.SetTransportEnter();", board)
        self.assertIn("init.DisableTransportPathTransformations();", board)
        for gone in ("MovePoint", "MovebyPath", "PathGenerator", "CalculatePath", "StandsOnDeck",
                     "FindDeckEdgePoint", "GetStaticHeight"):
            with self.subTest(gone=gone):
                self.assertNotIn(gone, board)
        self.assertNotIn("HoldTransportFollow();", board)

    def test_leave_relocates_to_the_master(self):
        body = follow_body()
        leave = body[body.index("TransportFollowStep::Leave:"):]
        self.assertLess(leave.index("botPlatform->RemovePassenger(bot);"), leave.index("bot->TeleportTo("))
        self.assertIn("bot->TeleportTo(bot->GetMapId(), target->GetPositionX(), target->GetPositionY(), "
                      "target->GetPositionZ(),", leave)
        for gone in ("MovebyPath", "SetTransportExit", "FindDeckEdgePoint", "GetStaticHeight", "PathGenerator",
                     "TakeTransportExit", "StandsOnStaticGround"):
            with self.subTest(gone=gone):
                self.assertNotIn(gone, leave)

    def test_lifts_and_trams_do_not_probe_static_ground(self):
        # Live rounds 4 and 5: the static height around a lift station answers the mesa or the pit, and the tram's
        # platform is not static terrain either. The follow does not probe static height at the boundary.
        body = follow_body()
        for gone in ("StaticGroundUnder", "StandsOnStaticGround", "StandsOnDeck", "FindDeckEdgePoint",
                     "GetStaticHeight", "LeaveHere", "ApproachStepFits", "BotStopOnGround", "masterGrounded"):
            with self.subTest(gone=gone):
                self.assertNotIn(gone, body)
        for gone in ("bool StaticGroundUnder(", "bool StandsOnStaticGround(", "bool StandsOnDeck(",
                     "bool BoardingWindow(", "float MaxBoardReachYd("):
            with self.subTest(gone=gone):
                self.assertNotIn(gone, SEAM)
        for gone in ("StaticGroundUnder", "StandsOnStaticGround", "StandsOnDeck", "BoardingWindow",
                     "MaxBoardReachYd"):
            with self.subTest(gone=gone):
                self.assertNotIn(gone, SEAM_HEADER)

    def test_the_stop_gates_board_and_leave(self):
        # A moving deck is never boarded or left; the ride's own stop state is the gate, read through the seam.
        stopped = function(SEAM, "bool PlatformStopped(WorldObject const* platform)")
        self.assertIn("FindByGuid(platform->GetMap(), platform->GetGUID())", stopped)
        self.assertIn("return found.base && found.stopped;", stopped)
        self.assertIn("bool PlatformStopped(WorldObject const* platform);", SEAM_HEADER)
        body = follow_body()
        self.assertIn("in.platformStopped = tbhost::ride::PlatformStopped(masterPlatformObject);", body)
        self.assertIn("in.botPlatformStopped = botPlatformObject && "
                      "tbhost::ride::PlatformStopped(botPlatformObject);", body)
        self.assertLess(body.index("PlatformStopped(masterPlatformObject)"), body.index("DecideTransportFollow(in)"))
        decide = function(POLICY, "inline TransportFollowStep DecideTransportFollow(TransportFollowInput const& in)")
        self.assertIn("if (!in.platformStopped)\n                return TransportFollowStep::Wait;", decide)
        self.assertIn("if (!in.botPlatformStopped)\n            return TransportFollowStep::Wait;", decide)
        self.assertIn("constexpr float kBoardReachYd = 20.0f;", POLICY)
        self.assertIn("constexpr float kBoardLevelYd = 12.0f;", POLICY)
        self.assertIn("constexpr float kLeaveReachYd = 30.0f;", POLICY)
        self.assertIn("constexpr float kLeaveLevelYd = 15.0f;", POLICY)

    def test_the_master_settle_watch_gates_lift_and_tram_exit(self):
        # The master's own position is the landing, so it must have stopped moving: not falling, not a teleport in
        # flight, and held for a second. The watch resets while he rides so his step-off starts the clock.
        settle = function(POLICY, "inline bool MasterSettled(MasterSettledWatch& watch, bool falling, bool teleporting, "
                                  "float x, float y, float z,")
        self.assertIn("if (falling || teleporting)", settle)
        self.assertIn("ResetMasterSettled(watch);\n            return false;", settle)
        self.assertIn("watch.sinceMs = nowMs;", settle)
        self.assertIn("return nowMs - watch.sinceMs >= kMasterSettleMs;", settle)
        self.assertIn("kMasterSettleMoveYd = 1.0f", POLICY)
        self.assertIn("kMasterSettleMs = 1000", POLICY)
        body = follow_body()
        self.assertIn("target->HasUnitMovementFlag(MOVEMENTFLAG_FALLING)", MOVE)
        self.assertIn("Player* const master = target->ToPlayer();", MOVE)
        self.assertIn("bool const teleporting = master && master->IsBeingTeleported();", MOVE)
        self.assertIn("in.masterSettled = MasterSettledFor(bot, target, in.masterAboard);", body)
        self.assertLess(body.index("MasterSettledFor("), body.index("DecideTransportFollow(in)"))
        self.assertIn("ai::TransportFollowPolicy::ResetMasterSettled(watch);", MOVE)
        decide = function(POLICY, "inline TransportFollowStep DecideTransportFollow(TransportFollowInput const& in)")
        settle_gate = decide.index("if (!in.masterSettled)")
        self.assertLess(decide.index("if (in.botRouteTransport)"), settle_gate)
        self.assertLess(settle_gate, decide.index("TransportFollowStep::Leave", settle_gate))

    def test_an_off_deck_passenger_is_reseated_before_the_decision(self):
        # #577: a passenger attached +4.4 / -3.39 yd off the deck (a catch-up teleport that landed
        # while the lift moved) can neither board nor leave. The seam puts it back on the deck, or detaches it when the
        # hull has no deck surface there, before the follow decision reads the platform.
        body = follow_body()
        self.assertIn("tbhost::ride::ResetPassengerOnDeck(bot, botPlatformObject);", body)
        self.assertLess(body.index("ResetPassengerOnDeck("), body.index("DecideTransportFollow(in)"))
        reset = function(SEAM, "bool ResetPassengerOnDeck(Player* bot, WorldObject const* platform)")
        self.assertIn("bot->GetTransGUID() != platform->GetGUID()", reset)
        self.assertIn("ai::TransportFollowPolicy::PassengerOffDeck(bot->GetTransOffsetZ(), deckLocalZ, "
                      "kMaxDeckZDiffYd)", reset)
        self.assertLess(reset.index("PassengerOffDeck("), reset.index("base->AddPassenger(bot, offset);"))
        self.assertIn("base->AddPassenger(bot, offset);", reset)
        self.assertIn("map->PlayerRelocation(bot, bot->GetPositionX(), bot->GetPositionY(), deckZ, "
                      "bot->GetOrientation());", reset)
        # No deck surface under it: detach (the follow/catch-up recovers), never keep the offset.
        self.assertIn("ride-reseat-detached", reset)
        # The sample searches from above the deck, so an attach yards below it still finds the surface it belongs on.
        self.assertIn("SampleDeckZUnderBot(bot, platform, 0.5f, deckZ)", reset)

    def test_the_hire_lands_on_an_aboard_masters_deck(self):
        # #577 item 3: a hirer on a deck gets the hire as a passenger where it stands, not a plain teleport onto a deck
        # the navmesh does not know; a vehicle seat waits instead (Vehicle::AddPassenger aborts).
        hire = (ROOT / "forever/src/host/hire/TbHireProvision.cpp").read_text()
        body = function(hire, "bool PlaceBesideHirer(Player* bot, Player* master, Pending const& pending)")
        self.assertIn("if (TransportBase* const deck = master->GetTransport())", body)
        self.assertIn("tbhost::ride::AttachPassengerOnDeck(bot, platform)", body)
        self.assertIn("bot->GetTransport() == deck", body)
        self.assertIn("(no deck)", body)
        attach = function(SEAM, "bool AttachPassengerOnDeck(Player* bot, WorldObject const* platform)")
        self.assertIn("found.base->AddPassenger(bot, found.base->GetPositionOffsetTo(onDeckPoint));", attach)
        self.assertIn("kMaxAttachReseatYd", attach)

    def test_beside_is_not_swallowed_by_a_z_gap(self):
        # #577 item 4: 30 yd on the same map is not "beside" when the bot stands yards below (a lift landing under the
        # deck); the placement happens again.
        hire = (ROOT / "forever/src/host/hire/TbHireProvision.cpp").read_text()
        body = function(hire, "bool PlaceBesideHirer(Player* bot, Player* master, Pending const& pending)")
        self.assertIn("ai::TransportFollowPolicy::BesideHirer(bot->GetMap() == master->GetMap(),", body)
        self.assertIn("bot->GetPositionZ() - master->GetPositionZ()", body)
        self.assertNotIn("bot->IsWithinDist(master, 30.0f)", body)

    def test_a_hire_landing_off_the_masters_level_is_not_used(self):
        # #577 item 3 (live: hires frozen at z 79.85/80.51 under a hirer at 85.4): a close point over a lift shaft resolves
        # to the floor below, so a landing more than the deck band off the hirer's level falls back to the hirer's own spot.
        hire = (ROOT / "forever/src/host/hire/TbHireProvision.cpp").read_text()
        body = function(hire, "bool PlaceBesideHirer(Player* bot, Player* master, Pending const& pending)")
        self.assertIn("kHireLandingLevelBandYd", body)
        self.assertIn("if (std::fabs(z - master->GetPositionZ()) > kHireLandingLevelBandYd)", body)
        self.assertLess(body.index("kHireLandingLevelBandYd"), body.index("WorldLocation const landing"))
        self.assertIn("x = master->GetPositionX();", body)
        self.assertIn("z = master->GetPositionZ();", body)

    def test_a_summon_does_not_land_on_a_moving_platform(self):
        # #577 item 3: `.bot summon` and the summon service plan a landing from the master's position; a master on a
        # moving deck has no walkable landing beside it, so the teleport is refused, not made onto the deck or the shaft.
        h4 = (ROOT / "forever/src/host/TbH4.cpp").read_text()
        tele = function(h4, "TeleportResult TeleportBotNextTo(Player* source, Player* dest, bool revive, Rec& rec,")
        self.assertIn("if (dest->GetTransport())", tele)
        self.assertIn('"dest-aboard"', tele)
        self.assertLess(tele.index('"dest-aboard"'), tele.index("source->TeleportTo("))
        summon = (ROOT / "forever/src/host/TbHostSummon.cpp").read_text()
        prepare = function(summon, "PlayerConvenience::PrepareRequest(")
        self.assertIn("if (origin->GetTransport())", prepare)
        self.assertIn('"master-aboard"', prepare)
        self.assertLess(summon.index('"master-aboard"'), summon.index("TeleportBotNextTo("))

    def test_the_host_catch_up_stands_down_for_an_aboard_master(self):
        # #577 item 3: the engine catch-up already stands down while the owner rides (PlayerbotAI.cpp `carried`); the
        # host catch-up's teleport would land on the deck (or in the shaft), so it brakes too.
        mgr = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        guard = 'else if (master->GetTransport())\n            reason = '
        self.assertIn(guard, mgr)
        self.assertIn('"master aboard";', mgr)
        self.assertLess(mgr.index(guard), mgr.index("me->TeleportTo(landing)"))

    def test_a_lost_ship_seat_can_catch_up_after_the_player_steps_off(self):
        reach, level = (float(re.search(rf"{name} = ([\d.]+)f", POLICY)[1]) for name in
                        ("kBoardReachYd", "kBoardLevelYd"))
        self.assertLessEqual(16.0, reach)
        self.assertLessEqual(6.0, level)
        detached = (-1971.5, -4929.0, 6.0)
        ashore = (-989.5, -3813.0, 5.6)
        self.assertGreater(dist(detached, ashore), 100.0)
        self.assertLess(abs(detached[2] - ashore[2]), 30.0)
        mgr = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        self.assertIn("tbhost::ride::LostSharedShipSeat(me, master, sameMap && !far, bot.sharedShipMaster)", mgr)
        self.assertIn('reason = lostShipSeat ? "left behind by ship" : "master aboard";', mgr)
        self.assertIn("far && bot.outOfSightMs < 10000 && !reclaimHeld && !lostShipSeat", mgr)
        self.assertLess(mgr.index('reason = lostShipSeat ? "left behind by ship"'), mgr.index("&& !lostShipSeat"))
        self.assertRegex(mgr, r"if \(me->TeleportTo\(landing\)\)\s*\{\s*bot\.sharedShipMaster\.Clear\(\);")
        seat = function(SEAM, "bool LostSharedShipSeat(")
        self.assertIn("dynamic_cast<Transport const*>(master->GetTransport())", seat)
        self.assertIn("if (masterShip && ride == masterShip)", seat)
        self.assertIn("sharedMaster != master->GetGUID() || (!masterShip && nearby && ai::DryShipLanding(master))", seat)
        self.assertIn("return !ride && !sharedMaster.IsEmpty();", seat)

    def test_engine_off_has_no_lost_seat_service_call(self):
        mgr = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        think = function(mgr, "void BotMgr::Think(Bot& bot, Player* me)")
        self.assertRegex(think, r"#if defined\(TORTOISEBOTS_SLICE1\) && TORTOISEBOTS_SLICE1\s+"
                                r"bool const lostShipSeat = tbhost::ride::LostSharedShipSeat\(")
        self.assertIn("#else\n    bool const lostShipSeat = false;", think)

    def test_lost_seat_recovery_waits_and_requires_a_checked_dry_floor(self):
        seat = function(SEAM, "bool LostSharedShipSeat(")
        self.assertIn("!masterShip && nearby && ai::DryShipLanding(master)", seat)
        dry = function(GROUND, "inline bool DryShipLanding(")
        self.assertIn("GroundStopOnFoot(player) && DryPierPoint(player, player->GetPosition(), true)", dry)
        mgr = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        think = function(mgr, "void BotMgr::Think(Bot& bot, Player* me)")
        self.assertIn("(shipPassenger || missedShipLanding || lostShipSeat) && !ai::DryShipLanding(master)", think)
        self.assertIn("lostShipSeat && !ai::DryPierPoint(master, Position(x, y, groundZ), true)", think)
        self.assertRegex(think, r'if \(!foundLanding && lostShipSeat\)\s+reason = "[^"]+";\s+else\s*\{')

    def test_ship_landing_finishes_if_already_there_and_paces_failed_searches(self):
        follow = follow_body()
        self.assertRegex(follow, r"if \(!landing.second && bot->GetExactDist\(target\) <= 1.0f &&\s+"
                                 r"ai::DryShipLanding\(bot\) && ai::RouteLeaveOnFoot\(bot, target->ToPlayer\(\)\)\)"
                                 r"\s+ai->ClearFollowShipLanding\(\);")
        self.assertLess(follow.index("departure.lastTryMs = now"), follow.index("ai::WalkToDock("))

    def test_no_post_exit_recovery_teleport(self):
        # The board and the leave are relocations themselves, so the round-4 stuck watch has no work left: a bot is
        # never teleported by the follow step, only by the two boundary relocations onto the master's own spot.
        self.assertNotIn("RecoverStuckAfterTransport", MOVE)
        self.assertNotIn("ExitRecovery", MOVE)
        self.assertNotIn("ExitRecovery", POLICY)
        body = follow_body()
        self.assertEqual(body.count("TeleportTo("), 1)
        follow = MOVE[MOVE.index("bool MovementAction::Follow(Unit* target, float distance, float angle)"):]
        self.assertNotIn("RecoverStuckAfterTransport", follow)
        self.assertLess(follow.index("if (FollowOnTransport(target))"), follow.index("WorldPosition botPos(bot);"))

    def test_the_follow_ride_decision_is_logged_on_change(self):
        # #577 item 4: one INFO line per bot and decision change, never per tick, so the next live run reads Board,
        # Leave and the holds without Detail logging.
        body = follow_body()
        self.assertIn('sLog.outString("[W5] follow-ride bot=%s master=%s decision=%s dist2d=%.1f dz=%.1f",',
                      MOVE)
        logger = function(MOVE, "void LogFollowRide(Player* bot, Unit* target, int state, float distance2d, "
                                "float levelGap)")
        self.assertIn("static thread_local std::unordered_map<std::uint64_t, int> lastState;", logger)
        self.assertIn("int& last = lastState[bot->GetGUID().GetCounter()];", logger)
        self.assertIn("if (last == state)\n            return;", logger)
        self.assertLess(logger.index("if (last == state)"), logger.index("sLog.outString("))
        self.assertIn("if (state == FollowRideNone)\n            return;", logger)
        for state in ("FollowRideBoard", "FollowRideLeave", "FollowRideHold", "FollowRideDetach"):
            with self.subTest(state=state):
                self.assertIn(state + ", in.distance2d, in.levelGap);", body)
        # Back to no decision: silent, and the next ride logs again.
        self.assertIn("LogFollowRide(bot, target, FollowRideNone, in.distance2d, in.levelGap);", body)

    def test_the_deck_sample_is_reused_while_nothing_moved(self):
        # Review of 87349867f (low): ~530 ray casts per sample, asked every follow tick while a bot waits.
        find = function(SEAM, "bool FindBoardingPoint(Player const* bot, WorldObject const* transportObj, "
                              "ai::DeckPoint& out)")
        self.assertIn("ai::TransportFollowPolicy::DeckSampleReusable(", find)
        self.assertIn("memo.stopped == stopped", find)
        self.assertLess(find.index("DeckSampleReusable("),
                        find.index("SampleBoardingPoint(bot, transportObj, memo.point)"))

    def test_waits_hold_and_consume_the_follow_step(self):
        # A wait (a moving platform, an unreadable deck, a master not settled) holds the follow generator so the core
        # follow cannot walk a bot toward a moving deck or carry a passenger on. Board and Leave move the bot
        # themselves and never hold.
        body = follow_body()
        wait = body[body.index("TransportFollowStep::Wait:"):body.index("TransportFollowStep::Board:")]
        self.assertRegex(wait, r"HoldTransportFollow\(\);\s+return true;")
        board = body[body.index("TransportFollowStep::Board:"):body.index("TransportFollowStep::Leave:")]
        leave = body[body.index("TransportFollowStep::Leave:"):]
        self.assertNotIn("HoldTransportFollow();", board)
        self.assertNotIn("HoldTransportFollow();", leave)
        hold = function(MOVE, "void MovementAction::HoldTransportFollow()")
        self.assertIn("FOLLOW_MOTION_TYPE", hold)
        self.assertIn("ai->StopMoving(false);", hold)
        follow = MOVE[MOVE.index("if (FollowOnTransport(target))"):][:60]
        self.assertIn("return true;", follow)

    def test_a_docked_ship_boards_from_the_pier_when_its_deck_is_in_reach(self):
        decide = function(POLICY, "inline TransportFollowStep DecideTransportFollow(TransportFollowInput const& in)")
        dock = ("if (in.routeTransport)\n"
                "                return in.dockDeckInReach ? TransportFollowStep::Board : TransportFollowStep::Wait;")
        self.assertIn(dock, decide)
        self.assertLess(decide.index("if (in.distance2d <= kBoardReachYd"), decide.index(dock))
        self.assertLess(decide.index("if (!in.platformStopped)"), decide.index(dock))
        self.assertLess(decide.index(dock), decide.index("return TransportFollowStep::None;", decide.index(dock)))
        body = follow_body()
        self.assertIn("in.routeTransport = dynamic_cast<Transport*>(masterPlatform) != nullptr;", body)
        self.assertIn("if (in.routeTransport && in.platformStopped && !in.botAboard &&", body)
        self.assertIn("in.dockDeckInReach = tbhost::ride::DockDeckInReach(bot, masterPlatformObject);", body)
        reach = function(SEAM, "bool DockDeckInReach(Player const* bot, WorldObject const* platform)")
        self.assertIn("bot->IsInWater() || bot->IsUnderWater()", reach)
        self.assertIn("FindBoardingPoint(bot, platform, deck)", reach)
        self.assertIn("Dist2D(bot->GetPositionX(), bot->GetPositionY(), deck.x, deck.y) <= kDirectStepYd", reach)

    def test_a_follower_forty_yards_back_walks_to_the_players_last_dry_place(self):
        trail = function(AI, "void PlayerbotAI::UpdateLeadTrail()")
        self.assertIn("GroundStopOnFoot(guide->ToPlayer())", trail)
        self.assertLess(trail.index("followGround ="), trail.index("map->IsDungeon()"))
        wait = follow_body().split("TransportFollowStep::Wait:", 1)[1].split("TransportFollowStep::Board:", 1)[0]
        self.assertIn("in.routeTransport && in.platformStopped && !in.botAboard", wait)
        self.assertIn("WalkToDock(", wait)
        self.assertIn("GetFollowGround(", wait)
        self.assertLess(wait.index("WalkToDock("), wait.index("HoldTransportFollow()"))
        walk = function(GROUND, "inline bool WalkToDock(")
        self.assertIn("owner == guide->GetGUID() && map == guide->FindMap()", walk)
        self.assertIn("knownPier ? pier : guide->GetPosition()", walk)

    def test_a_path_with_no_dry_progress_holds_the_follower(self):
        self.assertTrue("inline bool WalkToDock(" in GROUND, "Missing the dry dock approach")
        walk = function(GROUND, "inline bool WalkToDock(")
        self.assertIn("PATHFIND_NORMAL", walk)
        self.assertIn("PATHFIND_INCOMPLETE", walk)
        self.assertIn("SegmentRefused(", walk)
        self.assertIn("blocked == points.end() ? blocked : std::next(blocked)", walk)
        self.assertIn("std::min_element(points.begin(), end", walk)
        self.assertIn("points.erase(std::next(land), points.end());", walk)
        self.assertLess(walk.index("SegmentRefused("), walk.index("MovebyPath("))
        self.assertLess(walk.index("return false;", walk.index("SegmentRefused(")), walk.index("MovebyPath("))

    def test_a_saved_pier_does_not_send_the_bot_around_the_bay(self):
        # Try 2, from the lip through the first retreat to the end of the dry path.
        pier = (-14280.2, 569.4, 7.1)
        start = (-14281.6, 567.7, 6.8)
        retreat = (-14285.8, 557.9, 8.9)
        shore = (-14394.7, 426.7, 7.6)
        self.assertLess(dist(start, pier), 3)
        self.assertGreater(dist(retreat, pier), dist(start, pier))
        self.assertGreater(dist(shore, start), 180)
        self.assertLess(abs(shore[2] - pier[2]), 2.5)
        walk = function(GROUND, "inline bool WalkToDock(")
        self.assertIn("3.0f * (points.front() - destination).length() + 15.0f", walk)
        self.assertGreater(dist(start, retreat) + dist(retreat, shore), 3 * dist(start, pier) + 15)
        # A corner or the stairs of a tower may first lead away from the goal.
        self.assertNotIn("startDistanceSq", walk)
        self.assertIn("auto const land = std::min_element(points.begin(), end", walk)

    def test_a_bot_on_top_of_the_tower_does_not_walk_down_to_the_ship(self):
        # Live: both stood beside the docked zeppelin and walked down to these heights instead of boarding.
        deck, top, walked = 54.0, 53.0, (30.7, 40.0)
        walk = function(GROUND, "inline bool WalkToDock(")
        band = float(re.search(r"kDeckLevelBandYd = ([\d.]+)f", walk)[1])
        self.assertLessEqual(abs(top - deck), band)
        for height in walked:
            self.assertLess(height, min(top, deck) - band)
        self.assertLess(walk.index("kDeckLevelBandYd"), walk.index("points.erase("))

    def test_the_recorded_pier_edge_can_board_after_the_dry_walk_runs_out(self):
        ratchet_pier = (-996.2, -3827.5, 5.5)
        ratchet_player = (-1003.0, -3838.0, 6.0)
        bay_pier = (-14281.0, 566.0, 7.3)
        bay_player = (-14275.9, 587.0, 6.0)
        bay_short = (-14287.3, 555.0, 8.9)
        bay_behind = (-14291.9, 529.2, 8.9)
        gap = function(GROUND, "inline char const* PierGapRefusal(")
        reach, level, edge = (float(re.search(rf"{name} = ([\d.]+)f", gap)[1]) for name in
                              ("kPierBoardReachYd", "kPierBoardLevelYd", "kPierEdgeRadiusYd"))
        self.assertLess(dist(ratchet_pier[:2], ratchet_player[:2]), 20)
        self.assertLess(20, dist(bay_pier[:2], bay_player[:2]))
        self.assertLess(20, dist(bay_short[:2], bay_player[:2]))
        self.assertLessEqual(dist(bay_short[:2], bay_player[:2]), reach)
        self.assertLess(2.5, abs(bay_short[2] - bay_player[2]))
        self.assertLessEqual(abs(bay_short[2] - bay_player[2]), level)
        self.assertGreater(dist(bay_behind, bay_short), edge)
        # Review 7: the lip lies 14 yd past the sampled point, nearer to the ship, and must board too.
        lip = (-14281.6, 567.7, 6.8)
        self.assertGreater(dist(lip, bay_short), edge)
        bay_ship = (-14277.7, 582.9)  # its stop point: the line stays put while the player walks on deck
        self.assertIn("ship->GetPositionX() - pier.GetPositionX()", gap)
        def off_line(spot):
            dx, dy = bay_ship[0] - bay_short[0], bay_ship[1] - bay_short[1]
            t = ((spot[0] - bay_short[0]) * dx + (spot[1] - bay_short[1]) * dy) / (dx * dx + dy * dy)
            t = min(max(t, 0), 1)
            return dist(spot[:2], (bay_short[0] + t * dx, bay_short[1] + t * dy))
        self.assertLess(off_line(lip), edge)
        self.assertGreater(off_line(bay_behind), edge)
        self.assertLessEqual(abs(lip[2] - bay_short[2]), level)
        self.assertIn("pier.GetPositionX() + along * dx, pier.GetPositionY() + along * dy) <= kPierEdgeRadiusYd", gap)
        self.assertIn("std::fabs(bot->GetPositionZ() - pier.GetPositionZ()) <= kPierBoardLevelYd", gap)
        self.assertIn("!guide->IsPlayer() || bot->IsInCombat() || guide->IsInCombat()", gap)
        self.assertIn("!GroundStopOnFoot(bot)", gap)
        self.assertNotIn("IsWithinLOSInMap", gap)  # hull and railing hide the player on deck
        self.assertIn("DryPierPoint(bot, bot->GetPosition())", gap)
        wait = follow_body().split("TransportFollowStep::Wait:", 1)[1].split("TransportFollowStep::Board:", 1)[0]
        self.assertLess(wait.index("PierGapRefusal("), wait.index("WalkToDock("))
        self.assertIn("Position const* const pier = ai::BoatPierAtStop(masterPlatformObject);", wait)
        self.assertIn("if (retry && pier)", wait)
        self.assertIn("tries > 0 || closestPier <= 1.0f", wait)
        self.assertIn("[[fallthrough]];", wait)

    def test_the_recorded_pier_hold_reports_the_first_refused_check(self):
        pier = (-14287.3, 555.0, 8.9)
        ship = (-14277.7, 582.9)
        for x, y, reach in ((-14289.1, 551.4, 37.9), (-14288.3, 553.0, 36.2)):
            with self.subTest(reach=reach):
                # Both stand beyond the pier end of the line segment.
                self.assertLess(sum((v - p) * (s - p) for v, p, s in zip((x, y), pier, ship)), 0)
                self.assertLess(1.0, dist((x, y), pier[:2]))
                self.assertLessEqual(dist((x, y), pier[:2]), 6.0)
                self.assertLessEqual(reach, 50.0)
                self.assertLessEqual(abs(pier[2] - 6.0), 3.5)
        wait = follow_body().split("TransportFollowStep::Wait:", 1)[1].split("TransportFollowStep::Board:", 1)[0]
        self.assertIn("pier-board-check refusal=%s tries=%u closest=%.1f dist2d=%.1f dz=%.1f", wait)
        self.assertIn('ai::PierGapRefusal(bot, target, masterPlatformObject, *pier) : "approach"', wait)
        gap = function(GROUND, "inline char const* PierGapRefusal(")
        checks = ('"guide-or-combat"', '"footing"', '"geometry"', '"dry-floor"')
        self.assertEqual([gap.index(check) for check in checks], sorted(gap.index(check) for check in checks))

    def test_three_zeppelin_passengers_can_leave_before_catch_up(self):
        passengers = [(1371, -4626, 54)] * 3
        # Use a walking position outside the old 30-yard reach, near the reported deck position.
        walking_player = (1407, -4626, 54)
        for passenger in passengers:
            self.assertLess(30, dist(passenger, walking_player))
            self.assertLessEqual(dist(passenger, walking_player), 100)
        decide = function(POLICY, "inline TransportFollowStep DecideTransportFollow(TransportFollowInput const& in)")
        self.assertIn("constexpr float kRouteLeaveReachYd = 100.0f;", POLICY)
        route = decide[decide.index("if (in.botRouteTransport)"):decide.index("if (!in.masterSettled)")]
        self.assertIn("in.masterOnDryGround", route)
        self.assertIn("std::hypot(in.distance2d, in.levelGap) <= kRouteLeaveReachYd", route)
        self.assertIn("TransportFollowStep::Leave : TransportFollowStep::Wait", route)
        self.assertLess(decide.index("if (!in.botPlatformStopped)"), decide.index(route))
        body = follow_body()
        self.assertIn("in.botRouteTransport = dynamic_cast<Transport*>(botPlatform) != nullptr;", body)
        self.assertNotIn("leaveAtPier", body)

    def test_route_leave_checks_the_players_actual_footing(self):
        body = follow_body()
        self.assertRegex(body, r"in.masterOnDryGround = in.botRouteTransport && in.botPlatformStopped && "
                               r"!in.masterAboard &&\s*in.distance2d <= ai::TransportFollowPolicy::kRouteLeaveReachYd && "
                               r"ai::RouteLeaveOnFoot\(bot, target->ToPlayer\(\)\);")
        self.assertLess(body.index("in.masterOnDryGround ="), body.index("DecideTransportFollow(in)"))
        landing = function(GROUND, "inline bool RouteLeaveOnFoot(")
        self.assertIn("player->FindMap() == bot->FindMap() && DryShipLanding(player)", landing)
        self.assertIn("GroundStopOnFoot(player) && DryPierPoint(player, player->GetPosition(), true)", GROUND)
        foot = function(GROUND, "inline bool GroundStopOnFoot(")
        self.assertIn("GroundFollowOnFoot(bot, allowShallowWater) && !bot->IsFalling()", foot)
        dry = function(GROUND, "inline bool DryPierPoint(")
        self.assertIn("!TortoiseBots::run::liquid::PointRefusedOnMap", dry)
        self.assertIn("GroundStopFloor(mesh, x, y, z)", dry)

    def test_recorded_booty_bay_followers_approach_the_stopped_ships_pier(self):
        pier = (-14287.3, 555.0, 8.9)
        deck = (-14275.9, 587.0, 6.0)
        self.assertLess(dist(pier, deck), 40)
        followers = {
            "warrior before boarding": (-14294.9, 529.3, 8.8),
            "warrior at boarding": (-14305.9, 512.1, 8.6),
            "mage": (-14294.2, 527.0, 8.9),
            "priest": (-14288.3, 553.0, 8.9),
        }
        stop = function(GROUND, "inline Position const* BoatPierAtStop(")
        self.assertIn("bay(-14287.3f, 555.0f, 8.9f)", stop)
        wait = follow_body().split("TransportFollowStep::Wait:", 1)[1].split("TransportFollowStep::Board:", 1)[0]
        walk = function(GROUND, "inline bool WalkToDock(")
        for role, feet in followers.items():
            with self.subTest(role=role):
                self.assertGreater(dist(feet[:2], deck[:2]), 36)
                self.assertGreater(dist(feet, pier), 1)
                self.assertLess(dist(feet, pier), 60)
                self.assertRegex(wait, r"WalkToDock\(bot, target, ai->GetFollowGround\(\), !pier && tries == 0,\s+"
                                       r"closestPier > 1\.0f \? pier : nullptr\)")
                self.assertIn("approachPier ? *approachPier", walk)
        self.assertIn("kPierWalkLimitYd = 60.0f", walk)
        self.assertIn("walked > (approachPier ? kPierWalkLimitYd", walk)
        self.assertIn("bot->FindMap() != guide->FindMap()", walk)
        self.assertLess(walk.index("SegmentRefused("), walk.index("MovebyPath("))

    def test_a_known_pier_retries_after_three_seconds_and_refreshes_on_progress(self):
        body = follow_body()
        wait = body.split("TransportFollowStep::Wait:", 1)[1].split("TransportFollowStep::Board:", 1)[0]
        self.assertIn("DockWalkDue(bot, pier, now - progress.second, tries, closestPier)", wait)
        due = function(GROUND, "inline bool DockWalkDue(")
        self.assertIn("return !tries || elapsed >= 3000;", due)
        self.assertRegex(due, r"pierDistance \+ 1\.0f <= closestPier.*?\n\s*\{\s*"
                              r"closestPier = pierDistance;\s*tries = 0;")
        self.assertIn("progress.second = now;", wait)

    def test_an_unknown_stop_uses_the_saved_pier_once_before_trying_nearer_the_deck(self):
        body = follow_body()
        wait = body.split("TransportFollowStep::Wait:", 1)[1].split("TransportFollowStep::Board:", 1)[0]
        self.assertIn("WalkToDock(bot, target, ai->GetFollowGround(), !pier && tries == 0", wait)
        due = function(GROUND, "inline bool DockWalkDue(")
        self.assertIn("if (!pier)\n        return tries < 4;", due)
        self.assertIn("if (!in.routeTransport || !in.platformStopped)\n        dock.Clear();", body)
        self.assertIn("else if (dock != masterPlatformObject->GetGUID() ||", body)
        walk = function(GROUND, "inline bool WalkToDock(")
        self.assertIn("knownPier = firstTry &&", walk)
        self.assertIn("bot->GetExactDistSq(pier.GetPositionX(), pier.GetPositionY(), pier.GetPositionZ()) > 1.0f", walk)
        decide = function(POLICY, "inline TransportFollowStep DecideTransportFollow(TransportFollowInput const& in)")
        self.assertLess(decide.index("if (in.routeTransport && !in.platformStopped)"),
                        decide.index("if (in.distance2d <= kBoardReachYd"))

    def test_stepping_off_resets_dock_tries_even_without_a_follow_action(self):
        update = function(AI, "void PlayerbotAI::UpdateAI(uint32 elapsed, bool minimal)")
        self.assertIn("UpdateLeadTrail();", update)
        trail = function(AI, "void PlayerbotAI::UpdateLeadTrail()")
        reset = trail.split("if (followingDock &&", 1)[1].split("if (guide &&", 1)[0]
        self.assertIn("!guide->GetTransport()", reset)
        self.assertIn("std::get<2>(followDock) == bot->movespline->GetId()", reset)
        self.assertLess(reset.index("StopMoving(false);"), reset.index("followDock = {};"))
        self.assertIn("followGround = {};", reset)

    def test_boat_follow_ends_deck_motion_before_ground_follow(self):
        # The destination in the follow trace stayed near the player while the bot took the long way into the water.
        deck = (-14276.4, 587.1, 6.0)
        player = (-14296.0, 551.0, 8.9)
        follow_goal = (-14294.0, 546.6, 8.8)
        self.assertLess(dist(player, follow_goal), 5)
        for point in ((-14398, 487, 0.0), (-14432, 462, 0.0), (-14435, 455, 0.0), (-14365, 516, 0.0)):
            with self.subTest(point=point):
                self.assertGreater(dist(deck, point), 100)
                self.assertGreater(dist(player, point), 70)
        body = follow_body()
        same_ship = body.split("TransportFollowStep::None:", 1)[1].split("TransportFollowStep::DetachStale:", 1)[0]
        self.assertIn("if (in.routeTransport)", same_ship)
        self.assertIn("HoldTransportFollow();", same_ship)
        leave = body.split("TransportFollowStep::Leave:", 1)[1]
        self.assertLess(leave.index("StopMoving(false);"), leave.index("RemovePassenger(bot)"))
        self.assertIn("ai->ForgetFollowGround();", leave)
        self.assertIn("ai->GetFollowDock() = {};", leave)
        self.assertIn("ai->ForgetStoredRoute();", leave)

    def test_ship_passengers_skip_ground_formation_paths(self):
        useful = function(FOLLOW, "bool FollowAction::isUseful()")
        self.assertLess(useful.index("TransportOfCompat(bot) || TransportOfCompat(followTarget)"),
                        useful.index("FormationStationOwns("))
        station = function(FOLLOW, "bool FormationStationAction::isUseful()")
        self.assertIn("TransportOfCompat(bot)", station)
        execute = function(FOLLOW, "bool FollowAction::ExecuteFollow(Unit* followTarget)")
        self.assertLess(execute.index("FollowOnTransport(followTarget)"), execute.index("GetPlayerSwimTrail("))
        walk = function(GROUND, "inline bool WalkToDock(")
        self.assertLess(walk.index("!bot->GetTransGUID().IsEmpty()"), walk.index("path.CalculatePath("))

    def test_bay_passengers_wait_for_leave_instead_of_starting_a_formation_walk(self):
        deck = (-14276.4, 587.1, 6.0)
        first_drops = ((-14276.0, 587.3, 4.9), (-14275.7, 587.1, 4.8))
        priest_landing = (-14280.9, 566.6, 7.3)
        for drop in first_drops:
            self.assertLess(dist(deck, drop), 1.5)
            self.assertGreater(dist(drop, priest_landing), 20)
        body = follow_body()
        self.assertIn("if (botPlatformObject && !botShip)", body)
        self.assertLess(body.index("!botShip)"), body.index("ResetPassengerOnDeck("))
        point = function(MOVE, "bool MovementAction::MoveTo2(")
        self.assertLess(point.index("followWalk && (TransportOfCompat(bot)"), point.index("ResolveMovePath("))
        native = function(MOVE, "bool MovementAction::GuardedFollow(")
        self.assertLess(native.index("FollowOnTransport(target)"), native.index("->MoveFollow("))

    def test_a_passenger_who_follows_another_member_is_not_left_aboard_for_ever(self):
        # He waits only without a follow target (stay, hold, passive) or while that member is on the same ship.
        mgr = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        think = function(mgr, "void BotMgr::Think(Bot& bot, Player* me)")
        self.assertRegex(think, r"shipWaits = shipPassenger && \(!followTarget \|\|\s*"
                                r"\(followTarget != master && followTarget->GetTransport\(\) == me->GetTransport\(\)\)\);")
        self.assertRegex(think, r"else if \(shipWaits\)\s*reason = \"riding\";")
        self.assertNotIn("shipPassenger && followTarget != master", think)

    def test_a_party_flight_ends_the_help_after_a_landing(self):
        ai = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        flight = ai[ai.index("tbhost::taxi::RememberCompanionFlight(bot);"):]
        self.assertIn("ClearFollowShipLanding();", flight[:flight.index("return;")])

    def test_the_formation_walk_waits_while_a_ship_landing_is_open(self):
        # Booty Bay, recorded twice: follow was refused, the formation walk left the deck and the bot was in the water 1 s later.
        station = function(FOLLOW, "bool FormationStationAction::isUseful()")
        self.assertIn("ai->GetFollowShipLanding().first", station)
        self.assertLess(station.index("ai->GetFollowShipLanding().first"), station.index("memory.wantWalk"))

    def test_bay_landing_requires_shore_support_before_releasing_the_passenger(self):
        deck = (-14276.4, 587.1, 6.0)
        first_drop = (-14276.0, 583.0, 3.7)
        player_on_pier = (-14296.0, 551.0, 8.9)
        after_twenty_seconds = ((-14394.7, 490.7, 0.0), (-14387.0, 481.8, 0.0))
        self.assertLess(dist(deck, first_drop), 5)
        for water, gap in zip(after_twenty_seconds, (110.6, 109.5)):
            self.assertLessEqual(gap, dist(water, player_on_pier))
            self.assertLess(dist(water, player_on_pier) - gap, 6)

        dry = function(GROUND, "inline bool DryShipLanding(")
        self.assertTrue("DryPierPoint(player, player->GetPosition(), true)" in dry, "Landing must exclude the hull")
        self.assertRegex(GROUND, r"staticOnly_\s*\?\s*bot_->GetMap\(\)->GetStaticHeight\(")
        leave = follow_body().split("TransportFollowStep::Leave:", 1)[1]
        self.assertRegex(leave, r"if \(!in.botRouteTransport\)\s+botPlatform->RemovePassenger\(bot\);")

    def test_catch_up_rechecks_a_passengers_destination_after_the_player_swims_ashore(self):
        deck = (-1248.5, -4653.5, 6.0)
        swimming_player = (-1058.6, -4079.7, 0.0)
        ashore = (-994.2, -3812.8, 5.3)
        self.assertAlmostEqual(dist(deck, swimming_player), 604.5, delta=0.5)
        self.assertGreater(dist(deck, ashore), 100)

        mgr = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        think = function(mgr, "void BotMgr::Think(Bot& bot, Player* me)")
        self.assertTrue("shipPassenger = dynamic_cast<Transport const*>(me->GetTransport()) != nullptr;" in think,
                        "Catch-up must recognize attached passengers as well as lost seats")
        dry_gate = think.index("(shipPassenger || missedShipLanding || lostShipSeat) && !ai::DryShipLanding(master)")
        self.assertLess(dry_gate, think.index("me->TeleportTo(landing)"))
        self.assertIn("for (int i = 0; !shipPassenger &&", think)
        self.assertIn("if (sameMap && !far && !shipRecovery)", think)
        self.assertIn("!reclaimHeld && !lostShipSeat && !shipRecovery", think)
        self.assertTrue("rideHoldsMove = shipPassenger || tbhost::ride::HoldsMovement(me);" in think,
                        "The ship can change maps before the swimmer reaches shore")

    def test_first_walk_from_the_recorded_pier_requires_a_complete_dry_path(self):
        landing = (-14280.9, 566.6, 7.3)
        goal = (-14296.0, 551.0, 8.9)
        offshore = (-14381.4, 486.4, 0.0)
        self.assertLess(dist(landing, goal), 23)
        self.assertGreater(dist(goal, offshore), 100)
        leave = follow_body().split("TransportFollowStep::Leave:", 1)[1]
        self.assertLess(leave.index("bot->TeleportTo("), leave.index("landing = {bot->FindMap(), 0};"))
        body = follow_body()
        self.assertIn("ai::WalkToDock(bot, target, {}, false, nullptr, true)", body)
        self.assertLess(body.index("landing.second == bot->movespline->GetId()"), body.index("DecideTransportFollow(in)"))
        walk = function(GROUND, "inline bool WalkToDock(")
        self.assertIn("GroundMeshProbe mesh(bot, requireFullPath);", walk)
        dry = walk[walk.index("if (requireFullPath"):walk.index("points.erase(")]
        for check in ("type != PATHFIND_NORMAL", "blocked != points.end()", "(*land - destination).squaredLength()"):
            self.assertIn(check, dry)

    def test_stranded_booty_bay_passengers_retry_a_dry_walk_when_catch_up_is_blocked(self):
        before_leave = (-14276.4, 587.1, 6.0)
        after_leave = (-14275.9, 587.0, 6.0)
        mage_landing = (-14280.9, 566.5, 7.3)
        self.assertLess(dist(before_leave, after_leave), 1)
        self.assertGreater(dist(after_leave, mage_landing), 20)
        mgr = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        think = function(mgr, "void BotMgr::Think(Bot& bot, Player* me)")
        follow = follow_body()
        pacing = re.search(r"departure\.CatchUpDue\(bot\) \? (\d+) : (\d+)", follow)
        self.assertIsNotNone(pacing, "Walks need a retry interval even after catch-up is due")
        due = function(SEAM, "bool FollowShipDeparture::CatchUpDue(")
        deadline = int(re.search(r"getMSTime\(\) - leftMs >= (\d+)", due)[1])
        self.assertIn("|| !FindByGuid(bot->FindMap(), ship).stopped", due)
        for elapsed, ship_stopped, expected in ((4999, True, 1000), (5000, True, 3000), (1000, False, 3000)):
            with self.subTest(elapsed=elapsed, ship_stopped=ship_stopped):
                self.assertEqual(int(pacing[1 if elapsed >= deadline or not ship_stopped else 2]), expected)
        combat = think.index('reason = "in combat";')
        teleport = think.index("me->TeleportTo(landing)")
        self.assertNotIn("ClearFollowShipLanding()", think[combat:teleport])
        self.assertIn("if (wanted && reason.empty())", think[combat:teleport])
        self.assertRegex(follow, r"now - departure.lastTryMs >= retryMs\) &&\s+"
                                  r"ai->CanMove\(\) && !ai::ExitLatchBlocks\(ai, bot\)\)")
        self.assertIn("ai::RouteLeaveOnFoot(bot, target->ToPlayer()) && "
                      "ai::WalkToDock(bot, target, {}, false, nullptr, true)", follow)
        triggers = (ROOT / "ai/playerbot/strategy/triggers/RangeTriggers.h").read_text()
        update_follow = triggers.split("class UpdateFollowTrigger", 1)[1].split("\n    };", 1)[0]
        self.assertIn("NotNearMasterTrigger::needCheck() || ai->GetFollowShipLanding().first", update_follow)
        self.assertIn("if (ai->GetFollowShipLanding().first && ai->IsSafe(followTarget))", update_follow)
        useful = function(FOLLOW, "bool FollowAction::isUseful()")
        self.assertIn("TransportOfCompat(followTarget) || ai->GetFollowShipLanding().first", useful)
        leave = follow.split("TransportFollowStep::Leave:", 1)[1]
        self.assertLess(leave.index("bot->TeleportTo("),
                        leave.index("{botPlatformObject->GetGUID(), WorldTimer::getMSTime()}"))

    def test_new_movement_or_a_hold_permanently_cancels_landing_recovery(self):
        mgr = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        think = function(mgr, "void BotMgr::Think(Bot& bot, Player* me)")
        guards = think[:think.index("bool const missedShipLanding")]
        self.assertIn("!engine::FollowsNow(me) || place::IsPlaced(me->GetGUID())", guards)
        for check in ('HasStrategy("passive",', "RunHoldActive()", "SightHoldActive()", "HasPinnedTravelTarget(me)"):
            self.assertIn(check, guards)
        self.assertIn("catchUpAI->ClearFollowShipLanding();", guards)
        brain = (ROOT / "forever/src/host/TbEngineBrain.cpp").read_text()
        follows = function(brain, "bool FollowsNow(Player* bot)")
        for mode in ("stay", "guard"):
            self.assertIn(f'!pai->HasStrategy("{mode}"', follows)
        strategy = function(AI, "void PlayerbotAI::ChangeStrategy(")
        self.assertRegex(strategy, r"if \(namesMovementMode\)\s*\{\s*ClearFollowShipLanding\(\);")
        chat = function(AI, "void PlayerbotAI::HandleCommand(")
        self.assertIn("if (fromRealPlayer && TortoiseBots::IsMovementChatOrder(filtered)) ClearFollowShipLanding();", chat)
        orders = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
        enqueue = function(orders, "bool Enqueue(Player* bot,")
        for order in ('IsMovementChatOrder(order.verb)', 'order.verb == "come"', 'order.verb == "move-direct"',
                      'order.verb == "hold"'):
            self.assertLess(enqueue.index(order), enqueue.index("ai->ClearFollowShipLanding();"))
        self.assertLess(enqueue.index("ai->ClearFollowShipLanding();"), enqueue.index("rec.queue.push_back("))
        header = (ROOT / "ai/playerbot/PlayerbotAI.h").read_text()
        self.assertIn("void ClearFollowShipLanding() { followShipLanding = {}; followShipDeparture = {}; }", header)

    def test_only_following_the_bound_player_bypasses_the_normal_catch_up_distance(self):
        mgr = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        think = function(mgr, "void BotMgr::Think(Bot& bot, Player* me)")
        self.assertIn('GetValue<Unit*>("follow target")->Get()', think)
        self.assertRegex(think, r"bool const missedShipLanding = .*followTarget == master &&")
        self.assertIn("bool const far = sameMap && !me->IsWithinDist(master, 100.0f);", think)
        self.assertIn("shipRecovery = missedShipLanding || (shipPassenger && !shipWaits && !master->GetTransport()", think)
        self.assertIn("if (sameMap && !far && !shipRecovery)", think)
        self.assertIn("far && bot.outOfSightMs < 10000 && !reclaimHeld && !lostShipSeat && !shipRecovery", think)

    def test_pending_landing_releases_a_follower_of_another_member_when_due(self):
        mgr = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        think = function(mgr, "void BotMgr::Think(Bot& bot, Player* me)")
        guards = think[think.index('GetValue<Unit*>("follow target")->Get()'):think.index("// The downtime window")]
        for case, refused_check in (
            ("member is swimming", "ai::RouteLeaveOnFoot(bot, target->ToPlayer())"),
            ("member has no dry path", "ai::WalkToDock(bot, target, {}, false, nullptr, true)"),
        ):
            with self.subTest(case=case):
                self.assertIn(refused_check, follow_body())
                self.assertTrue(re.search(
                    r"\(followTarget != master && catchUpAI->GetFollowShipDeparture\(\).CatchUpDue\(me\)\)\)\)"
                    r"\s+catchUpAI->ClearFollowShipLanding\(\);", guards),
                    "The pending landing must expire so ordinary follow can resume")
                self.assertNotIn("TeleportTo(", guards)

    def test_a_successful_far_catch_up_also_clears_the_landing(self):
        mgr = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        think = function(mgr, "void BotMgr::Think(Bot& bot, Player* me)")
        outcome = think[think.index("if (me->TeleportTo(landing))"):]
        success, failure = outcome.split('reason = "Player::TeleportTo refused the teleport";', 1)
        self.assertTrue(re.search(r"if \(catchUpAI\)\s*catchUpAI->ClearFollowShipLanding\(\);", success),
                        "A regular catch-up must clear the landing even when missedShipLanding is false")
        self.assertNotIn("ClearFollowShipLanding()", failure)

    def test_a_new_master_clears_the_old_landing(self):
        mgr = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        bind = function(mgr, "void BotMgr::BindMaster(")
        changed = bind[bind.index("if (bot.master != master)"):].split("\n    }", 1)[0]
        self.assertIn("ai->ClearFollowShipLanding();", changed)

    def test_fly_clears_the_pending_landing_before_queueing(self):
        orders = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
        enqueue = function(orders, "bool Enqueue(Player* bot,")
        movement = enqueue[enqueue.index("if (IsMovementChatOrder(order.verb)"):enqueue.index("rec.queue.push_back(")]
        self.assertTrue(re.search(r'order.verb == "fly".*ai->ClearFollowShipLanding\(\);', movement, re.S),
                        "The fly order must discard the pending ship landing")

    def test_chat_taxi_clears_the_landing_when_a_flight_starts(self):
        taxi = (ROOT / "ai/playerbot/strategy/actions/TaxiAction.cpp").read_text()
        execute = function(taxi, "bool TaxiAction::Execute(")
        for route in ('{ entry->FromTaxiNode, entry->ToTaxiNode }', 'movement.taxiNodes'):
            with self.subTest(route=route):
                self.assertTrue(re.search(r"ai->ClearFollowShipLanding\(\);\s*"
                                          r"ai::BotInstantFlightFinish\(bot, " + re.escape(route) + r"\);", execute),
                                "A started taxi flight must discard the pending ship landing")

    def test_stranded_booty_bay_passengers_can_catch_up_to_dry_ground_within_100_yards(self):
        deck = (-14275.9, 587.0, 6.0)
        player_on_pier = (-14283.5, 563.5, 7.6)
        self.assertLess(20, dist(deck, player_on_pier))
        for gap in (dist(deck, player_on_pier), 41):
            self.assertLess(gap, 100)
        mgr = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        think = function(mgr, "void BotMgr::Think(Bot& bot, Player* me)")
        self.assertIn("if (sameMap && !far && !shipRecovery)", think)
        self.assertIn("far && bot.outOfSightMs < 10000 && !reclaimHeld && !lostShipSeat && !shipRecovery", think)
        self.assertLess(think.index("(shipPassenger || missedShipLanding || lostShipSeat) && !ai::DryShipLanding(master)"),
                        think.index("me->TeleportTo(landing)"))
        self.assertIn("WorldLocation landing = master->GetWorldLocation();", think)
        self.assertIn("for (int i = 0; !shipPassenger && (!missedShipLanding || lostShipSeat) && masterMapPtr", think)

    def test_dock_tries_require_movement_and_the_bot_stands_and_runs(self):
        wait = follow_body().split("TransportFollowStep::Wait:", 1)[1].split("TransportFollowStep::Board:", 1)[0]
        self.assertIn("&& ai->CanMove())", wait[:wait.index("tries +=")])
        walk = function(GROUND, "inline bool WalkToDock(")
        before_launch = walk[:walk.index("init.Launch()")]
        self.assertIn("bot->SetStandState(UNIT_STAND_STATE_STAND);", before_launch)
        self.assertIn("init.SetWalk(false);", before_launch)

    def test_dock_landing_height_applies_only_with_a_saved_pier(self):
        walk = function(GROUND, "inline bool WalkToDock(")
        self.assertIn("hasPier = owner == guide->GetGUID() && map == guide->FindMap()", walk)
        landing = walk[walk.index("auto const land"):walk.index("points.erase(")]
        self.assertIn("dockLevelYd = 2.5f", walk)
        # Without a saved pier (a bot summoned while the player is on deck), dry supported ground beside the ship is
        # enough; only a known pier requires the landing to fit the deck or pier height.
        self.assertRegex(landing, r"if \(hasPier && std::fabs\(land->z - guide->GetPositionZ\(\)\) > dockLevelYd &&\s+"
                                  r"std::fabs\(land->z - pier\.GetPositionZ\(\)\) > dockLevelYd\)\s+return false;")

    def test_a_blocked_dock_walk_forgets_its_spline_before_counting_a_try(self):
        # CanMove false for a moment (stun, root) holds the dock walk; the spline id is forgotten there so the next
        # tick does not count the interruption as a failed try.
        wait = follow_body().split("TransportFollowStep::Wait:", 1)[1].split("TransportFollowStep::Board:", 1)[0]
        self.assertRegex(wait, r"if \(in\.routeTransport && in\.platformStopped && !in\.botAboard && !ai->CanMove\(\)\)\s+"
                               r"spline\.reset\(\);")
        self.assertLess(wait.index("&& !ai->CanMove())"), wait.index("tries +="))

    def test_a_running_dock_spline_keeps_its_try_until_it_stalls_or_ends(self):
        wait = follow_body().split("TransportFollowStep::Wait:", 1)[1].split("TransportFollowStep::Board:", 1)[0]
        self.assertNotIn("IsStopped()", wait)
        self.assertIn("spline == bot->movespline->GetId() && !bot->movespline->Finalized()", wait)
        active, retry = wait.split("if (!boardAtEdge && retry", 1)
        self.assertRegex(active, r"GroundWalkDistance\(lastProgress, ai::GroundFollowPoint\(bot\)\) >= 0\.1f\)\s+"
                                 r"progress = \{ai::GroundFollowPoint\(bot\), now\};")
        self.assertRegex(active, r"if \(now - progressMs < 3000\)\s+return true;")
        self.assertLess(active.index("return true;"), active.index("tries += spline.has_value();"))
        self.assertRegex(retry, r"spline = bot->movespline->GetId\(\);\s+"
                                r"progress = \{ai::GroundFollowPoint\(bot\), now\};\s+return true;")
        self.assertRegex(retry, r"spline\.reset\(\);\s+if \(retry\)\s+\{\s+tries \+= tries < 4;")

    def test_combined_path_flags_still_require_a_supported_dry_prefix(self):
        walk = function(GROUND, "inline bool WalkToDock(")
        self.assertNotIn("path.GetPathType() != PATHFIND_NORMAL", walk)
        self.assertRegex(walk, r"usable = PATHFIND_NORMAL \| PATHFIND_INCOMPLETE;")
        self.assertRegex(walk, r"!\(type & usable\) \|\| \(type & ~\(usable \| PATHFIND_FARFROMPOLY_END\)\)")
        self.assertNotRegex(walk, r"type\s*==\s*PATHFIND_\w+")
        self.assertIn("!GroundStopOnFoot(bot)", walk)
        self.assertRegex(walk, re.compile(r"PointRefusedOnMap.*!GroundStopFloor.*SegmentRefused\(.*unsafe.*MovebyPath",
                                          re.S))

    def test_a_ship_passenger_is_followed_before_ground_formation_movement(self):
        execute = function(FOLLOW, "bool FollowAction::ExecuteFollow(Unit* followTarget)")
        self.assertIn("FollowOnTransport(followTarget)", execute)
        self.assertLess(execute.index("FollowOnTransport(followTarget)"), execute.index("Formation* formation"))
        useful = function(FOLLOW, "bool FollowAction::isUseful()")
        self.assertLess(useful.index("TransportOfCompat(followTarget)"), useful.index("FormationStationOwns("))
        station = function(FOLLOW, "bool FormationStationAction::isUseful()")
        self.assertIn("TransportOfCompat(bot) || (leader && TransportOfCompat(leader))", station)



class CatchUpOtherFloor(unittest.TestCase):
    def test_a_floor_apart_counts_as_out_of_sight(self):
        # #577 live round 6: the open lift shaft gives line of sight, so a bot left at the bottom station was never
        # pulled to its master at the top; a vertical gap over 30 yd now counts as out of sight.
        mgr = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        self.assertIn("bool const otherFloor = std::fabs(me->GetPositionZ() - master->GetPositionZ()) > 30.0f;", mgr)
        self.assertIn("(me->IsWithinLOSInMap(master) && !otherFloor) ? 0 : bot.outOfSightMs + ThinkIntervalMs", mgr)

if __name__ == "__main__":
    unittest.main()
