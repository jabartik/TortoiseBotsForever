#!/usr/bin/env python3
"""Wiring pins for a player-led dungeon group while the player is released.

A dead bot of the player's party keeps its dead engine in the dungeon copy while the player is a
ghost or between maps, so it answers a party member's resurrection at once; and a player's map
change does not make the AI reset a still-bound master and interrupt a cast that raises someone
else.

Run: python3 -m unittest forever/tools/test_raise_while_player_out_wiring.py
"""
import math
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def between(src, start, end):
    at = src.index(start)
    return src[at:src.index(end, at)]


class RaiseWhilePlayerOut(unittest.TestCase):
    def test_dead_party_bot_keeps_its_dead_engine_in_the_dungeon(self):
        pure = text("forever/src/host/TbEngineMapPure.h")
        self.assertIn("DeadEngineKeptOnOtherMap(bool dead, bool inInstance, bool partyHere, bool realMasterInGroup)", pure)
        self.assertIn("return dead && ((inInstance && partyHere) || realMasterInGroup);", pure)
        mgr = text("forever/src/TbBotMgr.cpp")
        think = between(mgr, "void BotMgr::Think(Bot& bot, Player* me)", "\nvoid BotMgr::")
        # The party question is read before the no-master return, so a bot whose master is between
        # maps keeps its dead engine too.
        self.assertLess(think.index("partyHere"), think.index("if (!master)"))
        noMaster = between(think, "if (!master)", "// The hire flow's party")
        self.assertIn("DeadEngineKeptOnOtherMap(", noMaster)
        self.assertIn("if (!deadKept)", noMaster)
        self.assertIn("DropBrain(bot);", noMaster)
        cross = between(think, "bool kept = reclaimHeld;", "if (changed)")
        dead = between(cross, "if (!me->IsAlive() &&", "else if (!kept)")
        self.assertIn("IsCommandedHere(bot, me)", dead)
        self.assertIn("DungeonCorpseForReturn(me, master)", dead)
        self.assertIn("DeadEngineKeptOnOtherMap(true, inInstance, partyHere, realMasterInGroup)", dead)
        self.assertIn("engine::Create(me, master, error)", dead)
        self.assertIn("PartyMemberOnMap(", think[:think.index("if (!master)")])

    def test_same_master_after_a_map_load_does_not_reset_or_interrupt(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        update = between(ai, "void PlayerbotAI::UpdateAI(", "bool PlayerbotAI::UpdateAIReaction(")
        restoredMaster = update.index("master = boundMaster;")
        self.assertIn("ObjectAccessor::FindConnectedPlayer(masterGuid)", update[:restoredMaster])
        self.assertIn("IsInWorld()", update[:restoredMaster])
        restoreIf = update.index("if (!master", update.index("FindConnectedPlayer(masterGuid)"))
        self.assertIn("!boundMasterBetweenMaps", update[restoreIf:restoredMaster])
        adopt = between(ai, "// Issue #1014: never hand a hire to a bot", "// fix bots in BG not having proper strategies")
        restored = adopt.index("bool const restored = ")
        self.assertIn("masterGuid == newMaster->GetGUID()", adopt[restored:restored + 200])
        setMaster = adopt.index("if (restored)", restored)
        pending = adopt.index("bool masterChanged", setMaster)
        self.assertIn("SetMaster(newMaster);", adopt[setMaster:pending])
        self.assertLess(pending, adopt.index("Reset(true);"))
        self.assertIn("if (!restored)", adopt[pending:adopt.index("ResetStrategies();")])

    def test_far_follow_in_a_player_led_dungeon_walks_checked_legs(self):
        reach_cpp = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        way = between(reach_cpp, "static std::vector<WorldPosition> PartyWayPath", "// HealSightWalkPolicy.h")
        self.assertIn("InPlayerLedDungeon()", way)
        self.assertIn("GetLiveMaster()", way)
        self.assertIn("GetRaisePathTo(to, bot)", way)
        leg = between(reach_cpp, "ai::RaiseWalkLeg ai::RaiseWalkLegFor", "bool ai::StandLeashRouteVetoed")
        self.assertIn("liveOwner", leg)
        self.assertIn("nearerPartial", leg)
        self.assertIn("PlayerDungeonShutDoorOnWay(ai, bot, route)", leg)
        self.assertIn("if (partial && read)", leg)
        follow = text("ai/playerbot/strategy/actions/FollowActions.cpp")
        helper = between(follow, "bool FollowAction::FollowOwnerLegs", "bool FollowAction::WalkLeadTrail")
        for needle in ("InPlayerLedDungeon()", "owner != ai->GetLiveMaster()", "kMaxTravelPathSearchYd",
                       "RaiseWalkLegFor(ai, bot, owner, ai->GetRange(\"follow\"), &packs, 0, completeFollow)",
                       "WalkPartyRaiseLeg(leg.route, &packs, false)", "NoteFollowPlace(", "follow-owner-legs"):
            self.assertIn(needle, helper, needle)
        self.assertNotIn("TeleportTo", helper)
        self.assertNotIn("NotePartyRaiseMove", helper)
        execute = between(follow, "bool FollowAction::ExecuteFollow", "bool FollowAction::FollowOwnerShore")
        self.assertIn("FollowOwnerLegs(followTarget, moved)", execute)
        moves_h = text("ai/playerbot/strategy/actions/MovementActions.h")
        self.assertIn("WalkPartyRaiseLeg(std::vector<WorldPosition> const& route, "
                      "std::vector<ObjectGuid>* blockers = nullptr,", moves_h)
        self.assertIn("bool raiseMove = true);", moves_h)
        walk = between(reach_cpp, "bool MovementAction::WalkPartyRaiseLeg", "static std::vector<WorldPosition> ContinueRaisePart")
        self.assertIn("bool raiseMove", walk)
        self.assertIn("if (raiseMove && moved", walk)

    def test_return_from_the_entrance_replay(self):
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        leg = between(reach, "ai::RaiseWalkLeg ai::RaiseWalkLegFor", "bool ai::StandLeashRouteVetoed")
        gate = re.search(r"if \(completeFollow && \((.*?)\)\)\n +return out;", leg, re.S)
        self.assertIsNotNone(gate, "The short direct distance must admit a complete way in legs")
        rule = " ".join(gate[1].split())
        for cpp, python in (("route.size()", "points"), ("!to.isPathTo(route, 1.5f)", "not arrives"),
                            ("std::fabs(from.z - to.z)", "dz"), ("from.getPathLength(route)", "walked"),
                            ("from.distance(to)", "straight"), ("||", "or"), ("&&", "and")):
            rule = rule.replace(cpp, python)
        policy = text("ai/playerbot/RouteReplayPolicy.h")
        limits = {key: float(re.search(rf"{key} = ([0-9.]+)f;", policy)[1])
                  for key in ("kGroundWalkCheckDz", "kFollowDetourExtraYd")}
        pack_stop = between(leg, "if (!found.empty())", "// One leg at most")
        self.assertIn("out.blocked = true;\n        return out;", pack_stop)

        follow = text("ai/playerbot/strategy/actions/FollowActions.cpp")
        helper = between(follow, "bool FollowAction::FollowOwnerLegs", "bool FollowAction::WalkLeadTrail")
        failed_leg = re.search(r"if \(!moved\)\s+return ([^;]+);", helper)
        self.assertIsNotNone(failed_leg)
        handles_failure = failed_leg[1].replace('AI_VALUE(LastMovement&, "last movement").moveFailReason', 'failure')
        handles_failure = handles_failure.replace("!completeFollow", "not completeFollow").replace("||", "or")

        def replay(start, player, walked, *, normal=True, arrives=True, pack=False, failure=None, complete=True):
            refused = eval(rule, {"__builtins__": {}}, dict(
                limits, type=int(normal), PATHFIND_NORMAL=1, points=4, arrives=arrives,
                dz=abs(start[2] - player[2]), straight=math.dist(start, player), walked=walked))
            if refused:
                return "ordinary follow"
            if pack:
                return "wait for pack"
            if failure:
                held = eval(handles_failure, {"__builtins__": {}}, dict(
                    true=True, completeFollow=complete, failure=failure, MOVE_FAIL_NO_LAND_PATH="no-land-path"))
                return "wait" if held else "ordinary follow"
            return "walk first leg"

        entrance = (190.8, 126.3, 137.2)
        self.assertAlmostEqual(math.dist(entrance[:2], (202, 125)), 11, delta=0.5)
        self.assertAlmostEqual(entrance[2] - 110, 27, delta=0.5)
        start = (196, 128, 136)
        for player, walked in (((202, 125, 110), 192), ((259, 101, 110), 290)):
            with self.subTest(player=player, walked=walked):
                self.assertEqual(replay(start, player, walked), "walk first leg")
                self.assertEqual(replay(start, player, walked, normal=False), "ordinary follow")
                self.assertEqual(replay(start, player, walked, arrives=False), "ordinary follow")
                self.assertEqual(replay(start, player, walked, pack=True), "wait for pack")
                self.assertEqual(replay(start, player, walked, failure="no-land-path"), "ordinary follow")
                self.assertEqual(replay(start, player, walked, failure="held-shut-door"), "wait")
                self.assertEqual(replay(start, player, walked, failure="ground-cloud"), "wait")
        self.assertEqual(replay(start, (196, 440, 136), 340, failure="no-land-path", complete=False), "wait")
        self.assertEqual(replay(start, (196, 139, 136), 12), "ordinary follow")
        self.assertEqual(replay(start, (196, 139, 136), 290), "walk first leg")

    def test_complete_owner_way_uses_the_checked_leg_before_formation(self):
        follow = text("ai/playerbot/strategy/actions/FollowActions.cpp")
        helper = between(follow, "bool FollowAction::FollowOwnerLegs", "bool FollowAction::WalkLeadTrail")
        for check in ("IsNonRaidDungeon()", "ai::GroundDropLeader(ai, bot) != owner", "isRaidGroup()",
                      "bot->IsInCombat()", "owner->IsInCombat()", "GetInstanceId()", "ExitLatchBlocks(",
                      "completeFollow && !packs.empty()", "ai->TellPlayerNoFacing(owner,", "ai->StopMoving()"):
            self.assertIn(check, helper)
        execute = between(follow, "bool FollowAction::ExecuteFollow", "bool FollowAction::FollowOwnerShore")
        self.assertLess(execute.index("FollowOwnerLegs(followTarget, moved)"),
                        execute.index("FollowHoldingBeforePacks(followTarget, moved)"))
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        leg = between(reach, "ai::RaiseWalkLeg ai::RaiseWalkLegFor", "bool ai::StandLeashRouteVetoed")
        self.assertIn("if (reaches && !drop && !completeFollow)", leg)
        self.assertLess(leg.index("PlayerDungeonShutDoorOnWay(ai, bot, prefix)"),
                        leg.index("RaiseWalkLegYd(sPlayerbotAIConfig.sightDistance)"))
        walk = between(reach, "bool MovementAction::WalkPartyRaiseLeg",
                       "static std::vector<WorldPosition> ContinueRaisePart")
        for check in ("RaiseRoutePacks(ai, bot, walked", "CloudWalkVerdict(", '"move_raise", &route'):
            self.assertIn(check, walk)
        move = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        dispatch = between(move, "bool MovementAction::DispatchMovement(", "int32 const launchMs = init.Launch();")
        for guard in ("GroundWalkSupported(", "RunWalkDoorVetoed(", "PathCrossesExit(", "!launchGuard(pointPath)"):
            self.assertIn(guard, dispatch)

    def test_unsupported_owner_leg_reaches_ordinary_floor_repair(self):
        follow = text("ai/playerbot/strategy/actions/FollowActions.cpp")
        helper = between(follow, "bool FollowAction::FollowOwnerLegs", "bool FollowAction::WalkLeadTrail")
        self.assertLess(helper.index("WalkPartyRaiseLeg(leg.route, &packs, false)"),
                        helper.index("if (completeFollow && !packs.empty())"))
        self.assertLess(helper.index("if (completeFollow && !packs.empty())"), helper.index("if (!moved)"))
        execute = between(follow, "bool FollowAction::ExecuteFollow", "bool FollowAction::FollowOwnerShore")
        self.assertLess(execute.index("FollowOwnerLegs(followTarget, moved)"),
                        execute.index("RescueStalledDungeonFollow(followTarget, moved)"))
        self.assertIn("moved = Follow(followTarget,", execute)
        move = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        repair = between(move, "bool const repairableFollow =", "if (drop && following")
        self.assertIn("!exactRoute", repair)
        self.assertIn("GroundWalkSupported(", repair)
        self.assertIn("repairableFollow ? TryFollowFloorPoints(", repair)
        self.assertIn("dispatchMove.moveFailReason = MOVE_FAIL_NO_LAND_PATH;", repair)

    def test_the_living_owners_leg_uses_the_route_pack_scan(self):
        reach_cpp = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        leg = between(reach_cpp, "ai::RaiseWalkLeg ai::RaiseWalkLegFor", "bool ai::StandLeashRouteVetoed")
        self.assertIn("if (checkedWay || liveOwner)", leg)
        self.assertLess(leg.index("found = RaiseRoutePacks(ai, bot, prefix, packs);"),
                        leg.index("StandLeashScanIdlePacks(ai, bot, &prefix"))
        self.assertIn("StandPullIdlePackFloorYd(bot, unit, true)", reach_cpp)

    def test_an_alive_bot_alone_in_the_old_copy_keeps_its_controller(self):
        pure = text("forever/src/host/TbEngineMapPure.h")
        self.assertIn("AloneInOldCopyKeepsController(bool alive, bool inInstance, bool partyHere, bool masterInInstance)",
                      pure)
        self.assertIn("return alive && inInstance && !partyHere && !masterInInstance;", pure)
        mgr = text("forever/src/TbBotMgr.cpp")
        think = between(mgr, "void BotMgr::Think(Bot& bot, Player* me)", "\nvoid BotMgr::")
        cross = between(think, "bool kept = reclaimHeld;", "if (changed)")
        self.assertIn("AloneInOldCopyKeepsController(me->IsAlive(), inInstance, partyHere, masterInInstance)", cross)
        self.assertLess(cross.index("EngineKeptOnOtherMap("), cross.index("AloneInOldCopyKeepsController("))
        self.assertIn("kept = true;", cross)
        # The usual way out after the wait still runs before the drop.
        self.assertLess(think.index("instanceExitHere ? me->GetInstanceId() : 0"), think.index("if (!sameMap && !kept)"))


if __name__ == "__main__":
    unittest.main()
