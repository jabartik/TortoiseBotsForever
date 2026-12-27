#!/usr/bin/env python3
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text()


def body(source, name, end):
    return source[source.index(name):source.index(end, source.index(name) + len(name))]


MGR = read("forever/src/TbBotMgr.cpp")
MAP_CHANGE = body(read("forever/src/host/TbHostAbandoned.cpp"), "void OnPlayerMapChanged(", "void NoteExplicitParty(")
THINK = body(MGR, "void BotMgr::Think(", "void BotMgr::FreeThink(")
AI = read("ai/playerbot/PlayerbotAI.cpp")


class DungeonReleaseWait(unittest.TestCase):
    def test_host_teleport_already_refuses_a_dead_player(self):
        self.assertLess(THINK.index("!master->IsAlive()"), THINK.index('reason = "dead"'))
        self.assertLess(THINK.index('reason = "dead"'), THINK.index("if (wanted && reason.empty())"))
        self.assertLess(THINK.index("if (wanted && reason.empty())"), THINK.index("me->TeleportTo(landing)"))

    def test_ghost_exit_and_return_to_the_same_copy(self):
        self.assertIn("DungeonReleaseCopy(player)", MAP_CHANGE)
        release = body(MGR, "tbhost::dungeonwait::Copy BotMgr::DungeonReleaseCopy(", "bool BotMgr::HoldsDungeonExit(")
        self.assertIn("PLAYER_FLAGS_GHOST", release)
        self.assertIn("GetRecentInstanceId", release)
        self.assertIn("release.Matches(source->GetId(), source->GetInstanceId())", release)
        self.assertIn("source->GetCorpseByPlayer(leader->GetGUID())", release)
        hold = body(AI, "bool PlayerbotAI::PartyHoldFollow(", "bool PlayerbotAI::PartyReturnMarkActive(")
        self.assertIn("HoldsDungeonExit(bot)", hold)

    def test_alive_exit_uses_normal_catch_up(self):
        self.assertIn("ShouldFollowOutOfInstance(facts)", MAP_CHANGE)
        self.assertIn("AllowInstanceExit(bot->GetGUID(), player->GetGUID())", MAP_CHANGE)
        self.assertIn("if (releaseCopy)", MAP_CHANGE)

    def test_resurrection_starts_the_sixty_second_wait(self):
        self.assertIn("dungeonWait.Update(", THINK)
        self.assertIn("master->HasPlayerFlag(PLAYER_FLAGS_GHOST)", THINK)
        self.assertIn('reason = "waiting for dungeon return"', THINK)

    def test_entering_an_instance_ends_the_previous_wait(self):
        self.assertIn("EndDungeonReleaseWaits(player)", MAP_CHANGE)
        self.assertLess(MAP_CHANGE.index("EndDungeonReleaseWaits"), MAP_CHANGE.index("AllowInstanceExit"))

    def assert_party_change_allows_catch_up(self, eligibility_check):
        party = body(MGR, "bool PlayerLeadsDungeonParty(", "bool PartyInFivePlayerInstance(")
        self.assertIn(eligibility_check, party)
        self.assertRegex(
            THINK,
            r"if \(bot\.dungeonWait\.copy && master->GetMap\(\)->Instanceable\(\)\)\s+"
            r"bot\.EndDungeonReleaseWait\(\);\s+"
            r"else if \(bot\.dungeonWait\.Holding\(\) && !PlayerLeadsDungeonParty\(me, master\)\)\s+"
            r"bot\.dungeonWait\.Override\(\);",
        )
        self.assertIn("bot.instanceExit && bot.instanceExitMaster == master->GetGUID()", THINK)

    def test_leader_change_outside_ends_the_wait_and_keeps_exit_permission(self):
        self.assert_party_change_allows_catch_up("group->IsLeader(master->GetGUID())")

    def test_raid_conversion_outside_ends_the_wait_and_keeps_exit_permission(self):
        self.assert_party_change_allows_catch_up("!group->isRaidGroup()")

    def test_follow_and_summon_override_the_wait(self):
        order = body(MGR, "void BotMgr::NoteMovementOrder(", "void BotMgr::GiveMovementBack(")
        self.assertIn('if (verb == "follow" || verb == "summon")', order)
        self.assertIn("dungeonWait.Override()", order)
        summon = read("forever/src/host/TbHostSummon.cpp")
        self.assertLess(summon.index("if (!tele)"), summon.index('NoteMovementOrder(bot, "summon")'))

    def test_logout_ends_the_wait(self):
        logout = body(MGR, "void BotMgr::OnPlayerLogout(", "auto itr = _bots.find(leaving)")
        self.assertLess(logout.index("bot.EndDungeonReleaseWait()"), logout.index("DetachFromMaster(bot)"))

    def test_a_released_bot_walks_to_the_door_and_waits_inside(self):
        self.assertIn("DungeonCorpseForReturn(me, master)", THINK)
        outside = body(MGR, "Corpse* BotMgr::DungeonCorpseForReturn(", "bool BotMgr::BindQuestBuddy(")
        self.assertIn("copy.Matches(corpseMap, partyCopy)", outside)
        self.assertIn("source->GetCorpseByPlayer(me->GetGUID())", outside)
        source = read("ai/playerbot/strategy/actions/ReviveFromCorpseAction.cpp")
        corpse = body(source, "bool FindCorpseAction::Execute(", "bool FindCorpseAction::isUseful(")
        self.assertIn("DungeonCorpseForReturn(bot, master)", corpse)
        self.assertLess(corpse.index("distToPortal <= triggerRadius"), corpse.index("TELE_REVIVE_AT_TELEPORT"))
        self.assertIn("SetPartyReturnWaitFor(", corpse)
        useful = body(source, "bool FindCorpseAction::isUseful(", "bool SpiritHealerAction::")
        self.assertIn("DungeonCorpseForReturn(bot, ai->GetGroupMaster())", useful)

    def test_a_stalled_returning_ghost_can_enter_after_five_minutes(self):
        source = read("ai/playerbot/strategy/actions/ReviveFromCorpseAction.cpp")
        corpse = body(source, "bool FindCorpseAction::Execute(", "bool FindCorpseAction::isUseful(")
        door = body(corpse, "if (botPos.GetMapId() != corpsePos.GetMapId())", "moveToPos = portalPos;")
        self.assertIn("if (distToPortal <= triggerRadius + 2.0f || (returnCopy && deadTime >= 5 * MINUTE))", door)
        self.assertIn("returnCopy ? TELE_REVIVE_AT_TELEPORT : TELE_TO_NONE", door)
        self.assertIn("SetPartyReturnWaitFor(dungeonMapId, returnCopy)", door)

    def test_a_bot_still_fighting_keeps_its_engine_during_release(self):
        self.assertIn("kept = kept || dungeonExitHeld", THINK)
        self.assertLess(THINK.index('reason = "in combat"'), THINK.index('reason = "waiting for dungeon return"'))

    def test_wipe_release_is_observed_before_the_bots_take_their_turns(self):
        scripts = body(read("forever/src/TbScripts.cpp"), "void OnPacketReceive(", "class tortoisebots_commands")
        self.assertIn("CMSG_REPOP_REQUEST", scripts)
        self.assertIn("NoteDungeonWipeRelease(session->GetPlayer())", scripts)
        update = body(MGR, "void BotMgr::Update(uint32 diff)", "auto updateOne =")
        self.assertIn("UpdateDungeonWipeReleases()", update)
        release = body(MGR, "void BotMgr::UpdateDungeonWipeReleases()", "bool BotMgr::DungeonWipeReleaseReady(")
        self.assertIn("PlayerLeadsDungeonParty", release)
        self.assertIn("release.copy.Matches(member->GetMapId(), member->GetInstanceId())", release)
        self.assertIn("release.bodies.insert", release)
        ready = body(MGR, "bool BotMgr::DungeonWipeReleaseReady(", "void BotMgr::NoteDungeonWipeBotReleased(")
        self.assertIn("!release.released.contains(slot.guid)", ready)

    def test_wipe_release_uses_the_existing_auto_release_and_keeps_the_dead_engine(self):
        self.assertIn("DungeonWipeReleaseReady(me)", THINK)
        source = read("ai/playerbot/strategy/actions/ReleaseSpiritAction.h")
        auto = body(source, "class AutoReleaseSpiritAction", "class CorpseRunAction")
        self.assertIn("bool const wipeReady = manager.DungeonWipeReleaseReady(bot)", auto)
        wipe = body(auto, "if (wipeReady)", "if (bot->GetCorpse())")
        for guard in ("IsResurrectRequested()", "InstanceEntranceKnown()", "PetLoadPending(bot)", "HeldByRun(bot)"):
            self.assertIn(guard, wipe)
        self.assertLess(auto.index("if ((leader || wipeReady)"), auto.index("if (wipeReady)"))
        self.assertIn("if (!RepopRequest())", auto)
        dead = read("ai/playerbot/strategy/generic/DeadStrategy.cpp")
        self.assertIn('new NextAction("self resurrect", relevance + 3.0f)', dead)

    def test_returned_leader_counts_before_and_after_the_wipe_is_recorded(self):
        scan = body(MGR, "void BotMgr::UpdateDungeonWipeReleases()", "bool BotMgr::DungeonWipeReleaseReady(")
        self.assertNotIn("member == leader", scan)
        ready = body(MGR, "bool BotMgr::DungeonWipeReleaseReady(", "void BotMgr::NoteDungeonWipeBotReleased(")
        self.assertNotIn("member->GetGUID() != release.leader", ready)

    def test_wipe_checks_every_slot_before_recording_and_before_releasing(self):
        scan = body(MGR, "void BotMgr::UpdateDungeonWipeReleases()", "bool BotMgr::DungeonWipeReleaseReady(")
        ready = body(MGR, "bool BotMgr::DungeonWipeReleaseReady(", "void BotMgr::NoteDungeonWipeBotReleased(")
        for check in (scan, ready):
            self.assertIn("group->GetMemberSlots()", check)
            self.assertIn("ObjectAccessor::FindConnectedPlayer(slot.guid)", check)
            self.assertIn("DungeonWipeMemberHolds(", check)
        member = body(MGR, "bool BotMgr::DungeonWipeMemberHolds(", "void BotMgr::UpdateDungeonWipeReleases()")
        for signal in ("LoginPending(", "IsBeingTeleported()", "PlayerLoading()", "SelfResurrectPossibleCompat(",
                       "requestedAt"):
            self.assertIn(signal, member)

    def test_wipe_backstop_uses_core_release_when_the_engine_cannot_release(self):
        backstop = body(MGR, "void BotMgr::DeadBackstop(", "void BotMgr::TrackLife(")
        self.assertIn("wipeReady = DungeonWipeReleaseReady(me);", backstop)
        self.assertIn("if (!wipeReady || released)", backstop)
        fallback = backstop[backstop.index("if (!wipeReady || released)"):]
        self.assertLess(fallback.index("HandleRepopRequest(packet)"), fallback.index("NoteDungeonWipeBotReleased(me)"))
        self.assertIn("RelocateDungeonRevive(", fallback)
        self.assertIn('bot.move.On(me->GetMapId()) == "stay"', backstop)

    def test_the_wipe_release_scope_preserves_other_release_paths(self):
        scope = body(MGR, "Player* BotMgr::DungeonWipeLeader(", "void BotMgr::NoteDungeonWipeRelease(")
        self.assertIn("InFivePlayerInstance(member)", scope)
        self.assertIn("PlayerLeadsDungeonParty(member, leader)", scope)
        note = body(MGR, "void BotMgr::NoteDungeonWipeRelease(", "void BotMgr::UpdateDungeonWipeReleases()")
        self.assertRegex(note, r"if \(!map \|\| !tbhost::dungeonwait::WipeReleaseScope\(map->IsDungeon\(\), "
                         r"map->IsRaid\(\), map->IsBattlegroundOrArena\(\),\s+"
                         r"PlayerLeadsDungeonParty\(leader, leader\), !run::BotLedRunLeadOfParty\(leader\).IsEmpty\(\)\)\)"
                         r"\s+return;\s+_dungeonWipeReleases")
        ready = body(MGR, "bool BotMgr::DungeonWipeReleaseReady(", "void BotMgr::NoteDungeonWipeBotReleased(")
        self.assertIn("DungeonWipeLeader(bot)", ready)
        party = body(MGR, "bool InFivePlayerInstance(", "bool PartyInFivePlayerInstance(")
        for gate in ("->IsDungeon()", "!who->GetMap()->IsRaid()", "!group->isRaidGroup()", "group->IsLeader("):
            self.assertIn(gate, party)
        backstop = body(MGR, "void BotMgr::DeadBackstop(", "void BotMgr::TrackLife(")
        self.assertIn("tbhost::PlayerPartyReleaseDue(facts)", backstop)
        self.assertIn("facts.sameInstance = master && master->FindMap() == map", backstop)


if __name__ == "__main__":
    unittest.main()
