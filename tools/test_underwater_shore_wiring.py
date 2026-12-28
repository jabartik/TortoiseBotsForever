"""A follower under water in a dungeon climbs out to the dry side when the path round by the floor is far longer.

The pure thresholds, the bounded search, the climb hold and the recorded Blackfathom Deeps positions are in
tools/test_underwater_shore_policy.cpp; this test pins the one shared entry, the follow/formation-station/flee-to-master
wiring, the existing line and door checks, the guards against combat and bot-led runs, the bounded search and retry
timing, the climb hold against other orders and loot, and runs the pure test when a working C++ compiler is available.

On the build server, build the pinned core with BUILD_TORTOISEBOTS=1 and TORTOISEBOTS_SLICE1 both ON and OFF.
Run test_pure_policy_test_runs_with_a_working_compiler in this file. In Blackfathom Deeps, trace four bots with the water
track switch off. Check that the ``follow tracked shore`` event replaces any running floor route within one second of
the player reaching dry ground. Check that all four bots swim out without teleporting and reach 20 yards of the player
in under 20 seconds. Repeat while the player stays wet, in a bot-led run, during a fight, behind a shut door and where
the route to the recorded exit is blocked. Check that those moves use the existing rules.

At A2, enter from (-741, -103, -29), swim to (-753, -112, -36), and lead the bots back out. Repeat three times.
Start with four bots within six yards. Check that they go only toward the dry edge, including from off to its side,
and all four are beside the player under water within 10 seconds. Check that a fish holding combat alone does not
interrupt the dive. Repeat with a real fight, a stay order, a shut door, and a blocked entry.
Change maps while a follower is already in the air and check that it reaches the water. Repeat while it is still on
land and check that it stops the dive.

Order a bot to follow a dry party member before you dive. In separate attempts, give the order while the bot walks to
the edge and after it passes the edge. Check that it follows the named member each time and still dives when following you.

Let a defeated enemy's ground effect cover a dry follower while the player enters nearby deep water. Block the walk to
the dive edge and check that the follower completes its escape before trying to follow again. For shore probes, have
the player stand on a flooded floor that does not count as swimming after leaving deep water. After three seconds,
check that the ground and liquid probes run at most four times per second in a dungeon and stop outdoors or in a raid.
"""
import math
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
FOLLOW = (ROOT / "ai/playerbot/strategy/actions/FollowActions.cpp").read_text()
FOLLOW_H = (ROOT / "ai/playerbot/strategy/actions/FollowActions.h").read_text()
MOVES_CPP = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
MOVES_H = (ROOT / "ai/playerbot/strategy/actions/MovementActions.h").read_text()
CHAT = (ROOT / "ai/playerbot/strategy/actions/ChatShortcutActions.cpp").read_text()
LOOT = (ROOT / "ai/playerbot/strategy/actions/LootAction.cpp").read_text()
REACH = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
LAST = (ROOT / "ai/playerbot/strategy/values/LastMovementValue.h").read_text()
POSITION = (ROOT / "ai/playerbot/strategy/actions/PositionAction.cpp").read_text()
POLICY = ROOT / "ai/playerbot/policy/move/UnderwaterShorePolicy.h"
MANUAL = (ROOT / "docs/play/dungeons-and-raids.md").read_text()
COMMANDS = (ROOT / "docs/play/commands/README.md").read_text()
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
REACH_H = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.h").read_text()
ADD_LOOT = (ROOT / "ai/playerbot/strategy/actions/AddLootAction.cpp").read_text()


def body(source, signature):
    start = source.index("{", source.index(signature))
    depth = 0
    for i in range(start, len(source)):
        depth += (source[i] == "{") - (source[i] == "}")
        if depth == 0:
            return source[start:i + 1]
    raise AssertionError(signature)


class UnderwaterShoreWiring(unittest.TestCase):
    def test_tracked_shore_requires_follow_stay_or_guard(self):
        keep = body(AI, "bool PlayerbotAI::KeepTrackedShore(")
        track = keep[:keep.index("trackedShore.Record(")]
        for mode in ("follow", "stay", "guard", "wander", "runaway"):
            self.assertIn(f'HasStrategy("{mode}", BOT_STATE_NON_COMBAT)', track)
        self.assertIn('bool const stopTracking = (!anchor && !HasStrategy("follow", BOT_STATE_NON_COMBAT)) ||', track)

    def test_follow_order_is_replayed_once_after_the_climb(self):
        shortcut = body(CHAT, "bool FollowChatShortcutAction::Execute(")
        self.assertRegex(shortcut, r"if \(ai::UnderwaterClimbHolds\(ai, bot\)\)\s*\{\s*ai->DeferFollow\(event\);")
        tick = body(AI, "void PlayerbotAI::UpdateAI(")
        self.assertIn("!ai::UnderwaterClimbHolds(this, bot)", tick)
        replay = tick.index('DoSpecificAction("follow chat shortcut", event, true)')
        self.assertLess(tick.index("KeepTrackedShore()"), replay)
        self.assertLess(tick.index("deferredFollow.reset()"), replay)
        self.assertLess(replay, tick.index("if(aiInternalUpdateDelay > elapsed)"))
        for signature in ("void PlayerbotAI::Reset(", "void PlayerbotAI::ChangeStrategy(",
                          "size_t PlayerbotAI::DropQueuedMovementOrders("):
            self.assertIn("deferredFollow.reset()", body(AI, signature))

    def test_tracked_entry_takes_over_the_blackfathom_detour(self):
        edge = (-741.4, -103.5, -29.8)
        first_wet = (-745.9, -107.1, -31.6)
        goal = (-753.0, -112.0, -36.0)
        tank = (-742.2, -104.6, -29.3)
        detour = (tank, (-722.0, -81.0, -36.0), (-710.0, -27.0, -36.0), (-698.0, -21.0, -36.0))
        self.assertGreater(sum(map(math.dist, detour, detour[1:])), 1.5 * math.dist(tank, goal))
        self.assertLess(math.dist(edge, first_wet) + math.dist(first_wet, goal), 20.0)
        keep = body(AI, "bool PlayerbotAI::KeepTrackedShore(")
        self.assertIn("trackedDive.Record(lead, guideInLiquid, now)", keep)
        launch = keep.index("LaunchTrackedDive(")
        for gate in ("trackedDive.Try(", "InSwimmableWater(bot)", 'HasStrategy("stay"', "BreathWatchDue(",
                     "OwnerFollowRoleAllowed(", "IsInCombat()"):
            with self.subTest(gate=gate):
                self.assertLess(keep.index(gate), launch)

    def test_tracked_entry_checks_the_route_before_dispatch(self):
        self.assertIn("bool MovementAction::LaunchTrackedDive(", MOVES_CPP)
        launch = body(MOVES_CPP, "bool MovementAction::LaunchTrackedDive(")
        dispatch = launch.index("MoveTo2(")
        for check in ("kPlayerFollowSwimPathRatio", "isPathTo(", "GetAreaId()", "SafeDrop(", "IsDeep(",
                      "RunSwimWaterOfData(", "PlayerDungeonShutDoorOnWay(", "TrackedShoreLineClear(",
                      "ShoreSwimLine(", "SwimLegClear(surface, goal", "RouteEntersLiquidHazard("):
            with self.subTest(check=check):
                self.assertLess(launch.index(check), dispatch)
        self.assertLess(launch.index("route.push_back(edge)"), launch.index("route.push_back(surface)"))
        self.assertLess(launch.index("route.push_back(surface)"), launch.index("route.push_back(goal)"))
        sight = body(MOVES_CPP, "static bool TrackedShoreLineClear(")
        for check in ("sees(0.5f)", "sees(bot->GetCollisionHeight())", "LINEOFSIGHT_ALL_CHECKS"):
            self.assertIn(check, sight)
        self.assertIn('"dive refused: ', launch)
        self.assertNotIn("Teleport", launch)
        # The guard that runs during a walk must leave this checked drop into deep water alone.
        self.assertLess(dispatch, launch.index("gapDropSpline = bot->movespline->GetId()"))
        self.assertIn("move.gapDropSpline == id", body(MOVES_CPP, "bool ai::UpdatePlayerFollowWalk("))

    def test_dive_yields_to_a_different_follow_target(self):
        keep = body(AI, "bool PlayerbotAI::KeepTrackedShore(")
        follow = body(FOLLOW, "bool FollowAction::Execute(Event&)")
        self.assertIn('AI_VALUE(Unit*, "follow target")', follow)
        self.assertIn('aiObjectContext->GetValue<Unit*>("follow target")->Get()', keep)
        self.assertIn("bool const followingOther = followTarget && followTarget != guide;", keep)
        other = body(keep, "if (followingOther)")
        self.assertRegex(other, r"trackedDive = \{\};\s*if \(trackedShoreDiving\)\s*return TrackedDiveFinishing\(\) \|\| release\(\);")
        self.assertLess(keep.index("if (followingOther)"), keep.rindex("if (TrackedDiveFinishing())"))
        self.assertRegex(keep, r"if \(dungeon && !followingOther && \(guideInLiquid \|\| grounded\)\)\s*"
                               r"trackedDive\.Record\(lead, guideInLiquid, now\);")

    def test_dive_past_the_edge_keeps_its_spline_until_it_finishes(self):
        keep = body(AI, "bool PlayerbotAI::KeepTrackedShore(")
        finishing = "if (trackedShoreDiving)\n    {"
        self.assertIn(finishing, keep, "the dive has no completion check")
        hold = keep.index(finishing)
        self.assertLess(keep.index("!canTrack(bot)"), hold)
        self.assertLess(keep.index("guide->FindMap() != map"), hold)
        self.assertLess(keep.index("trackedShoreMap != bot->GetMapId()"), hold)
        for interrupt in ("diving != trackedShoreDiving", "bot->IsInCombat()", "LaunchTrackedDive("):
            self.assertLess(hold, keep.index(interrupt))
        dive = body(keep, finishing)
        self.assertRegex(dive, r"if \(!TrackedShoreRunning\(\) && !trackedDiveApproaching\)\s*return release\(\);")
        combat = body(AI, "void PlayerbotAI::OnCombatStarted(")
        self.assertRegex(combat, r"!TrackedDiveFinishing\(\) &&\s*!\(trackedShoreDiving && TrackedShoreRunning\(\) &&\s*"
                                 r"!TrackedDiveFighting\(.*\)\)\s*\{\s*StopMoving\(\);")
        self.assertRegex(dive, r"if \(TrackedDiveFinishing\(\)\)\s*return true;")
        finish = body(AI, "bool PlayerbotAI::TrackedDiveFinishing(")
        self.assertIn("if (!trackedDivePastEdge)", finish)
        self.assertIn("GetHeight(", finish)
        self.assertIn("z - floor > 2.0f", finish)
        self.assertIn("return trackedDivePastEdge;", finish)
        self.assertIn("trackedDivePastEdge = false;", body(keep, "auto const release"))

    def test_dive_finishes_without_its_guide_after_a_map_change(self):
        keep = body(AI, "bool PlayerbotAI::KeepTrackedShore(")
        self.assertIn("if (stopTracking ||", keep, "losing the guide must check the dive before releasing it")
        lost = body(keep, "if (stopTracking ||")
        self.assertLess(keep.index("guide->FindMap() != map"), keep.index(lost))
        self.assertRegex(lost, r"trackedShoreGuide.Clear\(\);\s*if \(TrackedDiveFinishing\(\)\)\s*"
                               r"return true;\s*release\(\);")
        before_guide = keep[:keep.index("GetLiveMaster()")]
        self.assertRegex(before_guide, r"if \(trackedShoreDiving && trackedShoreGuide.IsEmpty\(\)\)\s*"
                                       r"return TrackedDiveFinishing\(\) \|\| release\(\);")
        finish = body(AI, "bool PlayerbotAI::TrackedDiveFinishing(")
        self.assertIn("bot->GetMapId() != trackedShoreMap", finish)
        self.assertIn("bot->GetInstanceId() != trackedShoreInstance", finish)
        self.assertNotIn("guide", finish.lower())

    def test_dive_rejects_idle_packs_on_its_land_route(self):
        launch = body(MOVES_CPP, "bool MovementAction::LaunchTrackedDive(")
        self.assertIn("start.toPointsArray(route)", launch, "the dive does not pass its land points to the pack check")
        walk = launch.index("start.toPointsArray(route)")
        self.assertLess(launch.index("route.push_back(edge)"), walk)
        self.assertLess(walk, launch.index("route.push_back(surface)"))
        self.assertRegex(launch, r'why = "dive refused: idle pack";\s*'
                                 r'if \(ai::HealSightWalkWakes\(ai, bot, edge, &landPoints\)\)\s*return false;')

    def test_recent_dive_owns_follow_before_the_first_formation_move(self):
        keep = body(AI, "bool PlayerbotAI::KeepTrackedShore(")
        early = keep.index("trackedDive.Early(now, here)")
        self.assertLess(early, keep.index("trackedDive.PastEdge(lead)"))
        self.assertIn("InSwimmableWater(guide)", keep)
        self.assertIn("return holdEdge();", keep)
        launch = body(MOVES_CPP, "bool MovementAction::LaunchTrackedDive(")
        self.assertIn("getPathStepFrom(start, bot, true)", body(launch, "if (!early)"))
        for signature, later in (("bool FollowAction::ExecuteFollow(", "FollowOwnerShore("),
                                 ("bool FormationStationAction::Execute(", "TrySwimLeg(")):
            action = body(FOLLOW, signature)
            self.assertLess(action.index("KeepTrackedShore()"), action.index(later))

    def test_dive_yields_to_a_running_cloud_escape(self):
        keep = body(AI, "bool PlayerbotAI::KeepTrackedShore(")
        self.assertIn('GetAction("avoid aoe")', keep)
        guard = body(keep, "if (diving && !bot->movespline->Finalized())")
        self.assertRegex(guard, r"if \(avoid && avoid->OwnsHazardWalk\(\)\)\s*return release\(\);")
        self.assertLess(keep.index(guard), keep.index("auto const holdEdge"))
        self.assertLess(keep.index(guard), keep.index("LaunchTrackedDive("))
        release = body(keep, "auto const release")
        self.assertRegex(release, r"if \(TrackedShoreRunning\(\)\)\s*StopMoving\(\);")

    def test_expired_shore_exit_stops_probing_ground_every_update(self):
        keep = body(AI, "bool PlayerbotAI::KeepTrackedShore(")
        self.assertIn("bool const climbingOut = trackedShore.AwaitingDry(now);", keep)
        self.assertIn("climbingOut || (dungeon && now - trackedGroundMs >= 250)", keep)
        policy = (ROOT / "ai/playerbot/policy/move/OwnerShorePolicy.h").read_text()
        window = body(policy, "bool AwaitingDry(")
        self.assertIn("lastWet && !firstDry && now - wetMs <= 3000", window)
        record = body(policy, "void Record(")
        self.assertIn("AwaitingDry(now)", record)
        self.assertIn("AwaitingDry(now)", body(policy, "void RecordAir("))

    def test_blocked_land_line_walks_a_bounded_path_before_dive(self):
        launch = body(MOVES_CPP, "bool MovementAction::LaunchTrackedDive(")
        self.assertIn("WalkLengthAllowed(start.GetPathLength(route))", launch)
        self.assertLess(launch.index("TrackedShoreLineClear(ai, bot, start, edge)"),
                        launch.index("edge.getPathStepFrom(start, bot, true)"))
        self.assertLess(launch.index("PlayerDungeonShutDoorOnWay(ai, bot, route, guide)"),
                        launch.index("MoveTo2("))
        self.assertLess(launch.index("if (!approaching)"), launch.index("route.push_back(surface)"))
        self.assertLess(launch.index("if (approaching)"), launch.index("gapDropSpline ="))

    def test_ground_below_liquid_level_is_never_recorded_as_dry(self):
        keep = body(AI, "bool PlayerbotAI::KeepTrackedShore(")
        ground = body(keep, "bool const grounded =")
        self.assertIn("GetLiquidStatus(guide->GetPhaseShift(), lead.x, lead.y, ground", ground)
        self.assertIn("TrackedShoreEntry::DryFloor(ground,", ground)
        self.assertLess(keep.index("DryFloor("), keep.index("trackedDive.Record("))

    def test_incidental_combat_does_not_end_the_dive(self):
        keep = body(AI, "bool PlayerbotAI::KeepTrackedShore(")
        self.assertIn("diving ? TrackedDiveFighting(guide)", keep)
        fight = body(AI, "bool PlayerbotAI::TrackedDiveFighting(")
        for check in ("RecentHostileDamager()", "IsValidAttackTarget(", "IsWithinMeleeRange(", "IsWithinLOSInMap("):
            self.assertIn(check, fight)
        self.assertNotIn("IsInCombat()", fight)

    def test_tracked_shore_owns_the_recorded_rejoin_moves(self):
        move = body(MOVES_CPP, "bool MovementAction::MoveTo2(")
        self.assertIn("KeepTrackedShore()", move)
        self.assertLess(move.index("KeepTrackedShore()"), move.index("ResolveMovePath("))
        core_follow = body(MOVES_CPP, "bool MovementAction::GuardedFollow(")
        self.assertLess(core_follow.index("KeepTrackedShore()"), core_follow.index("MoveFollow("))
        self.assertIn("KeepTrackedShore()", body(MOVES_CPP, "bool MovementAction::GuardedChase("))
        self.assertIn("KeepTrackedShore()", body(MOVES_CPP, "bool MovementAction::LaunchLandWalk("))
        self.assertIn("KeepTrackedShore()", body(MOVES_CPP, "bool ai::RunDoorPoint("))
        # Point moves reach MoveTo2 regardless of the action name or the requested height.
        for source, signature, dispatch in (
            (FOLLOW, "bool FormationStationAction::Execute(", "MoveTo(memory.slotMap"),
            (FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(", "MoveTo2(destination,"),
            (FOLLOW, "bool FollowAction::RescueStalledOpenFollow(", "RunDoorPoint("),
            (FOLLOW, "bool FollowAction::StepUpToLeaderInDungeon(", "WalkChecked("),
            (FOLLOW, "bool FollowAction::WalkLeadTrail(", "MoveTo2("),
            (FOLLOW, "bool FollowAction::FollowHoldingBeforePacks(", "MoveTo2("),
            (FOLLOW, "bool FollowAction::FollowOwnerSteps(", "MoveTo2("),
            (FOLLOW, "bool FollowAction::FollowWaterDepth(", "TrySwimLeg("),
            (FOLLOW, "bool FollowAction::FollowPlayerSwim(", "TrySwimLeg("),
            (FOLLOW, "bool ReachLeaderFightAction::Execute(", "MoveTo2("),
            (FOLLOW, "bool FleeToMasterAction::Execute(", "Follow(fTarget)"),
            (MOVES_CPP, "bool MoveToLootAction::Execute(", "MoveTo(WorldPosition(wo))"),
            (MOVES_CPP, "std::optional<bool> MovementAction::TrySwimLeg(", "MoveTo2("),
            (POSITION, "bool ReturnToStayPositionAction::MoveBackToStay(", "MoveTo("),
            (REACH, "bool MovementAction::WalkPartyRaiseLeg(", "MoveTo2("),
            (REACH_H, "bool MoveIntoRange(Unit* target, float distance)", "ChaseTo("),
            (REACH_H, "bool MoveIntoRangeAlongPath(", "MoveTo("),
        ):
            with self.subTest(signature=signature):
                self.assertIn(dispatch, body(source, signature))
        rescue = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        self.assertIn('"follow-rescue"', rescue)
        add_loot = body(ADD_LOOT, "bool AddAllLootAction::Execute(")
        self.assertIn("AddLoot(", add_loot)
        self.assertNotIn("MoveTo(", add_loot)
        free = body(CHAT, "bool FreeChatShortcutAction::Execute(")
        self.assertIn('SetMovementStrategy("free")', free)
        self.assertNotIn("MoveTo(", free)
        self.assertNotIn("endPosRequested", body(AI, "bool PlayerbotAI::KeepTrackedShore("))

    def test_tracked_shore_checks_an_existing_move_before_the_engine_wait(self):
        tick = body(AI, "void PlayerbotAI::UpdateAI(")
        self.assertIn("KeepTrackedShore()", tick)
        self.assertLess(tick.index("KeepTrackedShore()"), tick.index("if(aiInternalUpdateDelay > elapsed)"))
        self.assertIn("!trackedShoreWalking && CanUpdateAIInternal()", tick)
        replay = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        self.assertLess(replay.index("KeepTrackedShore()"), replay.index("init.Launch()"))
        launch = body(MOVES_CPP, "bool MovementAction::LaunchTrackedShore(")
        self.assertLess(launch.index("PlayerDungeonShutDoorOnWay("), launch.index("MoveTo2("))
        self.assertNotIn("getPathStepFrom(", launch)
        self.assertNotIn("Teleport", launch)

    def test_tracked_shore_keeps_the_existing_exceptions_and_fallback(self):
        self.assertTrue("bool PlayerbotAI::KeepTrackedShore(" in AI, "the shore check is missing")
        keep = body(AI, "bool PlayerbotAI::KeepTrackedShore(")
        for gate in ("GetGroup()", "IsRealPlayer(guide)", "guide->FindMap() != map", "guideWet", "GetTransport()",
                     "IsInCombat()", "OwnerFollowRoleAllowed(", "SurfacingForBreath(", "BreathWatchDue(",
                     "LiquidEscapeRunning()", "HoldsMovement(bot)", "!trackedShore.Recent(now)"):
            with self.subTest(gate=gate):
                self.assertLess(keep.index(gate), keep.index("LaunchTrackedShore("))
        self.assertIn("if (!trackedShore.accepted)\n        return false;", keep)
        self.assertNotIn("followPlayerWaterTrack", keep)

    def test_policy_has_the_recorded_limits(self):
        self.assertTrue(POLICY.exists(), "the underwater shore policy header is missing")
        text = POLICY.read_text()
        for line in ("kUnderwaterShortcutMaxStraightYd = 60.0f", "kUnderwaterShortcutPathRatio = 2.0f",
                     "kUnderwaterShortcutEdgeAboveYd = 2.0f", "kUnderwaterShortcutProbeMs = 3000",
                     "kUnderwaterShortcutClimbMs = 10000", "kUnderwaterShortcutRetryMoveYd = 5.0f",
                     "kUnderwaterShortcutRingYd = 2.0f", "kUnderwaterShortcutRingSlackYd = 6.0f",
                     "kUnderwaterShortcutPathSearches = 4"):
            self.assertIn(line, text)
        for name in ("UnderwaterShortcutWanted(", "UnderwaterEdgeInBand(", "UnderwaterShortcutPlaces(",
                     "UnderwaterShortcutAttempt(", "UnderwaterShortcutRetryDue(", "UnderwaterShortcutWaitOver(",
                     "UnderwaterShortcutClimbRunning("):
            self.assertIn(name, text)
        # The recorded tank detour: straight 20.47 yd, the recorded loop over twice that.
        straight = math.dist((-697, -80, -36), (-716, -83, -29))
        loop = math.dist((-697, -80, -36), (-694, -70, -37))
        loop += math.dist((-694, -70, -37), (-688, -48, -37))
        loop += math.dist((-688, -48, -37), (-688, -22, -35))
        loop += math.dist((-688, -22, -35), (-703, -1, -34))
        loop += math.dist((-703, -1, -34), (-724, -55, -37))
        loop += math.dist((-724, -55, -37), (-747, -64, -30))
        self.assertGreater(straight, 20.0)
        self.assertLess(straight, 40.0)
        self.assertGreater(loop, 2.0 * straight)
        # On the loop: (-724,-55,-37) to dry (-716,-83,-29) is 30.2 yd straight and 62.0 yd on foot.
        on_loop = math.dist((-724, -55, -37), (-716, -83, -29))
        self.assertGreater(on_loop, 30.0)
        self.assertLess(on_loop, 30.4)
        self.assertGreater(62.0, 2.0 * on_loop)
        # Live t=665: the priest at (-709,-40,-30), dry members at (-716,-83,-29), 43.6 yd straight.
        live = math.dist((-709, -40, -30), (-716, -83, -29))
        self.assertGreater(live, 43.0)
        self.assertLess(live, 44.0)
        self.assertGreater(170.9, 2.0 * live)

    def test_search_is_bounded_and_retry_waits(self):
        policy = POLICY.read_text()
        self.assertIn("float const offsets[] = {", policy)
        self.assertIn("0.0f, -0.5235988f, 0.5235988f, -1.0471976f, 1.0471976f, -1.5707963f, 1.5707963f",
                      policy)
        self.assertIn("float const reach = straight + kUnderwaterShortcutRingSlackYd + 0.001f;", policy)
        self.assertIn("verdict == UnderwaterPlaceVerdict::Searched && ++searches", policy)
        self.assertIn(">= kUnderwaterShortcutPathSearches", policy)
        method = body(FOLLOW, "bool MovementAction::FollowClimbOut(")
        # No local ring roof over places: the search order and the four-search budget are in the policy.
        self.assertNotIn("std::cos(", method)
        self.assertNotIn("M_PI_F", method)
        self.assertNotIn("UnderwaterShortcutPlaces(", method)
        # The floor path is read once, and one edge path search runs in the candidate check.
        self.assertEqual(method.count("getPathStepFrom("), 2)
        self.assertIn("UnderwaterShortcutWaitOver(climb.watch, now)", method)
        self.assertIn("UnderwaterShortcutRetryDue(climb.watch, now,", method)
        self.assertIn("UnderwaterShortcutRecordAttempt(climb.watch, now,", method)
        self.assertLess(method.index("UnderwaterShortcutWaitOver("), method.index("getPathStepFrom("))
        self.assertLess(method.index("UnderwaterShortcutRetryDue("), method.index("UnderwaterShortcutAttempt("))
        # The cheap tests run before the on-foot path search of a candidate edge.
        try_body = method[method.index("auto const tryPlace"):method.index("found = ai::UnderwaterShortcutAttempt(")]
        self.assertLess(try_body.index("FollowGroundHeight("), try_body.index("clear(rise, candidate)"))
        self.assertLess(try_body.index("clear(rise, candidate)"), try_body.index("GetLiquidStatus("))
        self.assertLess(try_body.index("GetLiquidStatus("), try_body.index("getPathStepFrom(candidate"))

    def test_pure_policy_test_runs_with_a_working_compiler(self):
        compiler = shutil.which(os.environ.get("CXX", "c++"))
        self.assertIsNotNone(compiler)
        probe = subprocess.run([compiler, "--version"], capture_output=True, text=True)
        if probe.returncode != 0:
            self.skipTest("C++ compiler unavailable")
        with tempfile.TemporaryDirectory() as folder:
            executable = Path(folder) / "test_underwater_shore_policy"
            subprocess.run([compiler, "-std=c++17", str(ROOT / "tools/test_underwater_shore_policy.cpp"),
                            "-o", str(executable)], check=True)
            subprocess.run([str(executable)], check=True)

    def test_one_shared_entry_runs_in_every_rejoin_move(self):
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertIn("if (FollowClimbOut(followTarget)) return true;", execute)
        self.assertLess(execute.index("ai->OwnerShoreReady() && FollowOwnerShore("),
                        execute.index("FollowClimbOut("))
        self.assertLess(execute.index("FollowClimbOut("), execute.index("moved = Follow("))
        self.assertLess(execute.index("FollowClimbOut("), execute.index("FollowOwnerSteps("))
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        self.assertIn("if (FollowClimbOut(leader))", station)
        self.assertLess(station.index("FollowClimbOut(leader)"), station.index("TrySwimLeg("))
        self.assertLess(station.index("FollowClimbOut(leader)"), station.index("MoveTo(memory.slotMap"))
        flee = body(FOLLOW, "bool FleeToMasterAction::Execute(")
        self.assertIn("if (FollowClimbOut(fTarget))", flee)
        self.assertLess(flee.index("FollowClimbOut(fTarget)"), flee.index("Follow(fTarget)"))
        self.assertIn("bool FollowClimbOut(Unit* followTarget);", MOVES_H)
        self.assertIn("bool UnderwaterClimbHolds(PlayerbotAI* ai, Player* bot);", MOVES_H)
        self.assertEqual(FOLLOW.count("MovementAction::FollowClimbOut("), 1)
        self.assertNotIn("FollowUnderwaterShortcut", FOLLOW)
        self.assertNotIn("FollowUnderwaterShortcut", FOLLOW_H)
        self.assertIn("ai::UnderwaterClimbMemory underwaterClimb;", LAST)
        self.assertNotIn("underwaterShortcutWatch", FOLLOW_H)

    def test_running_climb_is_held_against_orders_and_loot(self):
        policy = POLICY.read_text()
        self.assertIn("kUnderwaterShortcutClimbMs = 10000", policy)
        self.assertIn("UnderwaterShortcutClimbRunning(", policy)
        method = body(FOLLOW, "bool MovementAction::FollowClimbOut(")
        self.assertIn("UnderwaterShortcutClimbRunning(climb.spline,", method)
        self.assertIn("climb.spline = bot->movespline->GetId();", method)
        self.assertIn("climb.startMs = WorldTimer::getMSTime();", method)
        # A running climb-out holds through a changed follow target and through the formation station.
        self.assertLess(method.index("if (live) return true;"), method.index("if (!guide"))
        self.assertLess(method.index("if (live) return true;"), method.index("if (!bot->IsUnderWater())"))
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        self.assertIn("if (FollowClimbOut(leader))", station)
        self.assertLess(station.index("FollowClimbOut(leader)"), station.index("ai->StopMoving()"))
        shortcut = body(CHAT, "bool FollowChatShortcutAction::Execute(")
        self.assertIn("if (ai::UnderwaterClimbHolds(ai, bot))", shortcut)
        self.assertLess(shortcut.index("UnderwaterClimbHolds"), shortcut.index("ai->Reset()"))
        open_loot = body(LOOT, "bool OpenLootAction::Execute(")
        self.assertIn("if (ai::UnderwaterClimbHolds(ai, bot))", open_loot)
        self.assertLess(open_loot.index("UnderwaterClimbHolds"), open_loot.index("StopForObjectCast"))
        store_loot = body(LOOT, "bool StoreLootAction::Execute(")
        self.assertIn("if (ai::UnderwaterClimbHolds(ai, bot))", store_loot)
        self.assertLess(store_loot.index("UnderwaterClimbHolds"), store_loot.index("if (!window)"))
        move_loot = body(MOVES_CPP, "bool MoveToLootAction::Execute(")
        self.assertIn("if (ai::UnderwaterClimbHolds(ai, bot))", move_loot)
        self.assertLess(move_loot.index("UnderwaterClimbHolds"), move_loot.index("MoveTo("))
        formation_end = body(REACH, "void ai::FormationEndSlotMove(")
        self.assertIn("ai::UnderwaterClimbHolds(botAi, bot)", formation_end)
        self.assertLess(formation_end.index("UnderwaterClimbHolds"), formation_end.index("bot->StopMoving()"))

    def test_rule_guards_and_actions(self):
        method = body(FOLLOW, "bool MovementAction::FollowClimbOut(")
        for token in ("ai->IsRealPlayer(followTarget)", "bot->IsUnderWater()", "BotLiquidRead(bot, level, floor, hazard)",
                      "IsInCombat()", "BOT_STATE_COMBAT", "OwnerFollowRoleAllowed(TortoiseBots::run::RunRoleOf(bot))",
                      "InWaterForApproach(guide)", "LiveGroupMembers(group)", "getPathStepFrom(",
                      "UnderwaterShortcutWaitOver(", "UnderwaterShortcutRetryDue(",
                      "UnderwaterShortcutRecordAttempt(", "UnderwaterShortcutAttempt(",
                      "BotSwimPolicy::SurfaceTargetZ(", "FollowGroundHeight(map", "UnderwaterEdgeInBand(",
                      "FollowLineOfSight(map", "PlayerDungeonShutDoorOnWay(ai, bot,", "MoveTo2(edge,", "true, true)",
                      "NoteFollowPlace(bot, guide,", "UnderwaterPlaceVerdict::Skip",
                      "UnderwaterPlaceVerdict::Searched", "UnderwaterPlaceVerdict::Found"):
            self.assertIn(token, method, token)
        self.assertNotIn("TeleportTo", method)
        self.assertNotIn("MoveJump", method)
        self.assertIn("ai->StopMoving();", method)

    def test_manual_describes_the_climb_out(self):
        for text in (MANUAL, COMMANDS):
            self.assertIn("swims up to the surface", text)
            self.assertIn("at most two yards above the water", text)
            self.assertIn("looks toward the party first", text)
            self.assertIn("60 yards", text)
            self.assertIn("twice as long", text)
            self.assertIn("3 seconds", text)
            self.assertIn("10 seconds", text)


if __name__ == "__main__":
    unittest.main()
