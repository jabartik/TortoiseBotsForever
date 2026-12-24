#!/usr/bin/env python3
"""Wiring pins for the player-led party death rules (design 24 Dec, R1/R2/R3).

The pure rules are tested in forever/tools/test_party_res_policy.cpp and
tools/test_run_release_hold_policy.cpp; these check the core glue names them
and puts them in the right actions.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def body(src, start, end):
    i = src.index(start)
    return src[i:src.index(end, i + len(start))]


class PartyRaiseWiring(unittest.TestCase):
    def test_scope_and_pick_are_used_by_the_resurrect_value(self):
        src = text("ai/playerbot/strategy/values/PartyMemberToResurrect.cpp")
        self.assertIn("PartyRaisePolicy.h", src)
        self.assertIn("InPlayerLedDungeon()", src)
        self.assertIn("InPlayerLedOutdoors()", src)
        self.assertIn("PickRaiseTarget(", src)
        self.assertIn("PartyRaiseBlocked(", src)
        self.assertIn("RaiseScope::Dungeon", src)
        self.assertIn("RaiseScope::Outdoors", src)
        # a living member fighting limits the raise to SightDistance (policy facts)
        self.assertIn("livingMemberFighting", src)

    def test_scope_guards_bots_alone_run_raid_battleground(self):
        src = text("ai/playerbot/PlayerbotAI.cpp")
        fn = body(src, "bool PlayerbotAI::InPlayerLedDungeon()", "bool PlayerbotAI::InPlayerLedOutdoors()")
        self.assertIn("InBattleground()", fn)
        self.assertIn("BotInLiveRun(bot)", fn)
        self.assertIn("map->IsRaid()", fn)
        self.assertIn("GetLiveMaster()", fn)
        self.assertIn("IsMember(master->GetGUID())", fn)
        out = body(src, "bool PlayerbotAI::InPlayerLedOutdoors()", "bool PlayerbotAI::PartyRaiseCanRaise()")
        self.assertIn("InBattleground()", out)
        self.assertIn("BotInLiveRun(bot)", out)
        self.assertIn("!map->IsDungeon() && !map->IsRaid()", out)

    def test_reach_action_walks_in_checked_legs_waits_for_mana_and_says_once(self):
        hdr = text("ai/playerbot/strategy/actions/ReachTargetActions.h")
        act = body(hdr, "class ReachPartyMemberToResurrectAction", "class ReachPartyMemberForTotemAction")
        self.assertIn("PartyRaiseManaShort(target)", act)
        self.assertIn("PartyRaiseSayManaOnce(target)", act)
        self.assertIn("PartyRaiseNoteBlocked(target)", act)
        self.assertIn("PartyRaiseSayEnemiesOnce(target)", act)
        self.assertIn("RaiseWalkLegFor(ai, bot, target, stopYd)", act)
        cpp = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        leg = body(cpp, "ai::RaiseWalkLeg ai::RaiseWalkLegFor", "bool ai::StandLeashRouteVetoed")
        self.assertIn("RaiseWalkLegYd(sPlayerbotAIConfig.sightDistance)", leg)
        self.assertIn("StandLeashScanIdlePacks(ai, bot, &legRoute", leg)
        self.assertIn("stopYd", leg)

    def test_follow_stands_down_while_raising_or_waiting_for_mana(self):
        src = text("ai/playerbot/strategy/actions/FollowActions.cpp")
        useful = body(src, "bool FollowAction::isUseful()", "bool FollowAction::ObserveDungeonFollowStall")
        self.assertIn("PartyRaiseShouldSuppressFollow()", useful)
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        sup = body(ai, "bool PlayerbotAI::PartyRaiseShouldSuppressFollow()", "bool PlayerbotAI::PartyRaiserOnWay()")
        self.assertIn("PartyRaiseCanRaise()", sup)
        self.assertIn("PartyRaiseManaShort(target)", sup)
        self.assertIn("PartyRaiseManaHoldActive(target)", sup)
        self.assertIn("party member to resurrect", sup)

    def test_lines_are_the_agreed_ones(self):
        src = text("ai/playerbot/policy/death/PartyRaisePolicy.h")
        self.assertIn('"I need mana first, then I raise "', src)
        self.assertIn('"I cannot reach "', src)
        self.assertIn('", there are enemies in between."', src)


class PartyReturnWiring(unittest.TestCase):
    def test_entrance_mark_set_on_a_release_revive(self):
        src = text("ai/playerbot/strategy/actions/ReleaseSpiritAction.h")
        reloc = body(src, "void RelocateDungeonRevive(uint32 entranceId)", "// A dead, non-ghost player")
        self.assertIn("InPlayerLedDungeon()", reloc)
        self.assertIn("SetPartyReturnWait()", reloc)
        self.assertIn("if (released)", src)

    def test_mark_holds_follow_and_formation_station(self):
        src = text("ai/playerbot/strategy/actions/FollowActions.cpp")
        useful = body(src, "bool FollowAction::isUseful()", "bool FollowAction::ObserveDungeonFollowStall")
        self.assertIn("PartyReturnHoldsMovement()", useful)
        self.assertIn("FOLLOW_MOTION_TYPE", useful)
        self.assertIn("PartyReturnWayWakes(followTarget)", useful)
        station = body(src, "bool FormationStationAction::isUseful()", "bool FleeToMasterAction::isUseful()")
        self.assertIn("PartyReturnHoldsMovement()", station)

    def test_pull_join_and_caller_clears(self):
        pull = text("ai/playerbot/strategy/triggers/PullTriggers.cpp")
        active = body(pull, "bool ShouldPullTrigger::IsActive()", "return PullNearestTargetAction::FindPullTarget(ai) != nullptr;")
        self.assertIn("PartyReturnMarkActive()", active)
        self.assertIn("InPlayerLedDungeon()", active)
        self.assertIn("!master->IsAlive()", active)
        self.assertIn("master->GetMapId() != bot->GetMapId()", active)
        atk = text("ai/playerbot/strategy/values/AttackersValue.cpp")
        self.assertEqual(atk.count("&& !ai->PartyReturnMarkActive()"), 2)
        mgr = text("forever/src/TbBotMgr.cpp")
        note = body(mgr, "void BotMgr::NoteMovementOrder", "// A new engine starts")
        self.assertIn("ClearPartyReturnWait()", note)

    def test_mark_is_cleared_for_every_reason(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        mark = body(ai, "bool PlayerbotAI::PartyReturnMarkActive()", "bool PlayerbotAI::PartyReturnWayWakes")
        for needle in ("!bot->IsAlive()", "!InPlayerLedDungeon()", "GetMapId() != partyReturnMapId_",
                       "GetInstanceId() != partyReturnInstanceId_", "kClearYd", "ClearPartyReturnWait()"):
            self.assertIn(needle, mark)
        self.assertIn("ClearPartyReturnWait", text("ai/playerbot/PlayerbotAI.h"))

    def test_outdoor_revive_runs_the_enemy_check_after_60_s_and_not_the_spirit_healer(self):
        src = text("ai/playerbot/strategy/actions/ReviveFromCorpseAction.cpp")
        block = body(src, "bool const freeReviveCheck =", "sLog.outDetail(\"[BOT CORPSE] %s: revive from corpse - RECLAIMING corpse now\"")
        self.assertIn("InPlayerLedOutdoors()", block)
        self.assertIn("OutdoorReviveWaitExpired", block)
        self.assertIn("GetUnitsAggro", block)
        self.assertIn("!playerMasterOutdoor && decision == TortoiseBots::SafeReviveDecision::SpiritHealer", block)

    def test_wipe_wait_and_300_s_bound_are_wired_into_auto_release(self):
        hold = text("runtime/RunReleaseHold.h")
        self.assertIn("kPlayerLedDeadBoundMs = 300000", hold)
        self.assertIn("kPlayerWipeWaitMs = 60000", hold)
        src = text("ai/playerbot/strategy/actions/ReleaseSpiritAction.h")
        useful = body(src, "virtual bool isUseful() override", "bool ShouldHoldFreeDeathRelease() const")
        self.assertIn("deadSinceMs_", useful)
        self.assertIn("playerLed", useful)
        self.assertIn("PartyRaiserOnWay()", useful)
        self.assertIn("wipeSinceMs_", useful)
        self.assertIn("PlayerMasterInstanceRelease(livingRezzer, crewCombat, playerIsBody, wipeMs)", useful)

    def test_entrance_line_is_the_agreed_one(self):
        src = text("ai/playerbot/policy/death/PartyReturnPolicy.h")
        self.assertIn('"I am at the entrance, enemies are between us. Come here or use .bot summon."', src)


if __name__ == "__main__":
    unittest.main()
