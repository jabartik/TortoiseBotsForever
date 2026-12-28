#!/usr/bin/env python3
"""Wiring pins for a player-led dungeon group while the player is released.

A dead bot of the player's party keeps its dead engine in the dungeon copy while the player is a
ghost or between maps, so it answers a party member's resurrection at once; and a player's map
change does not make the AI reset a still-bound master and interrupt a cast that raises someone
else.

Run: python3 -m unittest forever/tools/test_raise_while_player_out_wiring.py
"""
import pathlib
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
                       "RaiseWalkLegFor(ai, bot, owner, ai->GetRange(\"follow\"), &packs)",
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
