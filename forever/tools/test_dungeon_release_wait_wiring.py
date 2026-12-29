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


def check_wipe_stop_guard(mgr):
    start = mgr.index("void BotMgr::UpdateEntry(")
    end = mgr.index("BotMgr::EntryInfo BotMgr::GetEntryInfo(", start)
    update = mgr[start:end]
    combat = update[update.index("if (me->IsInCombat())"):]
    wipe = combat[combat.index("if (e.wipeInsideSince)"):combat.index("if (e.portal && e.leader == bot.master)")]
    guard = wipe[:wipe.index("me->StopMoving();")]
    for needle in ("me->IsFalling()", "me->IsInFlight()", "EFFECT_MOTION_TYPE"):
        if needle not in guard:
            raise AssertionError("the post-wipe stop asks the brain for a knockback or fall: " + needle)


class DungeonReleaseWait(unittest.TestCase):
    def test_pending_wipe_survives_a_long_fight_and_ends_on_timeout(self):
        release = body(MGR, "void BotMgr::UpdateDungeonWipeReleases()", "bool BotMgr::ReleaseHasEntrance(")
        policy = read("forever/src/host/TbDungeonReleaseWaitPolicy.h")
        self.assertIn("kWipeRequestMs = 15 * 60 * 1000", policy)
        self.assertRegex(release, r"if \(release.window.Expired\(now\)\)\s*\{\s*"
                         r"it = _dungeonWipeReleases.erase\(it\);")
        self.assertRegex(release, r"if \(!WipeRelease\([^\n]+\)\)\s*\{\s*\+\+it;\s*continue;\s*\}"
                         r"\s*release.window.confirmedAt = now;")
        self.assertIn("release.window.CanRetry(now)", release)

    def test_the_entrance_mark_exists_from_the_release_not_the_release_entry(self):
        # (a): a healer who released before the player died and before the release entry was made
        # still carries the entrance mark, because the release revive sets it by itself.
        source = read("ai/playerbot/strategy/actions/ReleaseSpiritAction.h")
        reloc = body(source, "static void RelocateDungeonRevive(", "\n        }")
        self.assertRegex(reloc, r"if \(ai && ai->InPlayerLedDungeon\(\) && bot->IsAlive\(\)\)\s*"
                                r"(?:\{\s*)?ai->SetPartyReturnWait\(\);")
        self.assertNotIn("DungeonWipeLeader", reloc)
        self.assertNotIn("_dungeonWipeReleases", reloc)

    def test_a_released_entrance_healer_is_not_a_raiser_in_auto_release_or_party_raise(self):
        # (b): the marked entrance healer does not count as somebody who can raise in the
        # auto release, the wipe latch or PartyRaise, and the bot waits for the host wipe window.
        src = read("ai/playerbot/strategy/actions/ReleaseSpiritAction.h")
        auto = body(src, "class AutoReleaseSpiritAction", "class CorpseRunAction")
        self.assertIn("static bool MarkedAtEntrance(Player* member)", auto)
        living = body(auto, "bool DungeonCrewHasLivingResurrecter() const", "bool DungeonCrewHasManaResurrecter() const")
        self.assertIn("MarkedAtEntrance(member)", living)
        mana = body(auto, "bool DungeonCrewHasManaResurrecter() const", "bool DungeonCrewInCombat() const")
        self.assertIn("MarkedAtEntrance(member)", mana)
        useful = body(auto, "virtual bool isUseful() override", "bool ShouldHoldFreeDeathRelease() const")
        dead = body(useful, "bool allGroupDead = false;", "if (leader && wipeClock_.Complete()")
        self.assertIn("MarkedAtEntrance(member)", dead)
        self.assertRegex(useful, r"bool const playerReleased = playerLed && player && \(player->IsAlive\(\) \|\|\s*\n\s*"
                                 r"player->HasPlayerFlag\(PLAYER_FLAGS_GHOST\)\);")
        self.assertIn("DungeonWipeReleasePending(bot)", useful)
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        raiser = body(ai, "bool PlayerbotAI::PartyRaiserOnWay()", "bool PlayerbotAI::PartyHoldFollow")
        self.assertIn("other->PartyReturnWaitMarked()", raiser)
        self.assertIn("bool DungeonWipeReleasePending(Player* bot) const;", read("forever/src/TbBotMgr.h"))
        self.assertIn("bool BotMgr::DungeonWipeReleasePending(Player* bot) const", MGR)

    def test_the_release_starts_when_the_player_is_already_inside_again(self):
        # (c): returning alive inside does not drop the pending release; only a living member
        # that still holds the bodies does (the marked entrance healer does not).
        release = body(MGR, "void BotMgr::UpdateDungeonWipeReleases()", "bool BotMgr::ReleaseHasEntrance(")
        self.assertNotRegex(release, r"if \(leaderInside && leader->IsAlive\(\)\)\s*\{\s*"
                                     r"it = _dungeonWipeReleases\.erase\(it\);")
        self.assertIn("livingHolds = true;", release)
        self.assertRegex(release, r"if \(leaderInside && leader->IsAlive\(\) && livingHolds && !encounter\)")
        self.assertLess(release.index("WipeScanLivingHolds("), release.index("livingHolds = true;"))
        self.assertIn("WipeRelease(true, leader->IsAlive(), ghost, memberHolds, encounter)", release)

    def test_the_recorded_case_with_the_healer_released_first(self):
        policy = read("forever/src/host/TbDungeonReleaseWaitPolicy.h")
        self.assertIn("inline bool WipeSelfRaiseHolds(bool ready, std::uint32_t elapsed)", policy)
        self.assertIn("kWipeSelfRaiseMs = 30 * 1000", policy)
        tests = read("tools/test_dungeon_release_wait.cpp")
        self.assertIn("TestWipeReleaseWithTheHealerReleasedFirst", tests)
        hold_tests = read("tools/test_run_release_hold_policy.cpp")
        self.assertIn("TestRecordedWipeReleasesWhenThePlayerReturns", hold_tests)
        scan = body(MGR, "void BotMgr::UpdateDungeonWipeReleases()", "bool BotMgr::ReleaseHasEntrance(")
        self.assertIn("WipeSelfRaiseHolds(SelfResurrectPossibleCompat(member), elapsed)", scan)

    def test_a_marked_healer_does_not_count_as_a_raiser_in_the_wipe_scan(self):
        release = body(MGR, "void BotMgr::UpdateDungeonWipeReleases()", "bool BotMgr::ReleaseHasEntrance(")
        scan = release[release.index("bool memberHolds = false;"):release.index("if (!WipeRelease(true")]
        self.assertNotIn("MemberKnowsRaiseSpell", release)
        self.assertNotIn("recovered", release)
        self.assertNotIn("break;", scan)
        marked = scan.index("WipeScanLivingHolds(")
        self.assertLess(marked, scan.index("memberHolds = true;"))
        self.assertIn("ai && ai->PartyReturnWaitMarked()", scan[marked:scan.index("continue;", marked)])

    def test_a_living_healer_only_delays_and_a_fall_lets_the_joint_release_go(self):
        release = body(MGR, "void BotMgr::UpdateDungeonWipeReleases()", "bool BotMgr::ReleaseHasEntrance(")
        scan = release[release.index("bool memberHolds = false;"):release.index("if (!WipeRelease(true")]
        self.assertIn("if (!WipeScanLivingHolds(", scan)
        self.assertIn("memberHolds = true;", scan)
        self.assertRegex(release, r"if \(!WipeRelease\(true, leader->IsAlive\(\), ghost, memberHolds, encounter\)\)")
        policy = read("forever/src/host/TbDungeonReleaseWaitPolicy.h")
        self.assertIn("inline bool WipeScanLivingHolds(bool isBot, bool here, bool inCombat, bool entranceMarked)", policy)
        self.assertIn("return !(isBot && here && !inCombat && entranceMarked);", policy)
        tests = read("tools/test_dungeon_release_wait.cpp")
        self.assertIn("TestMarkedHealerInTheWipeScan", tests)
        self.assertIn("TestHealerWhoFallsLaterReleases", tests)

    def test_a_living_owner_can_lead_their_bot_inside_and_follow_ends_the_exit_hold(self):
        hold = body(AI, "bool PlayerbotAI::PartyHoldFollow(", "bool PlayerbotAI::PartyReturnMarkActive(")
        self.assertIn("followTarget->FindMap() != bot->FindMap()", hold)
        self.assertIn("HoldsDungeonExit(bot)", hold)
        order = body(MGR, "void BotMgr::NoteMovementOrder(", "void BotMgr::GiveMovementBack(")
        self.assertRegex(order, r'if \(verb == "summon" \|\| verb == "follow"\)\s*itr->second.dungeonWait.Override\(\);')

    def test_a_second_player_with_a_self_raise_delays_the_wipe_for_up_to_thirty_seconds(self):
        release = body(MGR, "void BotMgr::UpdateDungeonWipeReleases()", "bool BotMgr::ReleaseHasEntrance(")
        policy = read("forever/src/host/TbDungeonReleaseWaitPolicy.h")
        self.assertIn("kWipeSelfRaiseMs = 30 * 1000", policy)
        self.assertIn("elapsed < kWipeSelfRaiseMs", policy)
        self.assertRegex(release, r"if \(here && !member->IsAlive\(\)\)\s*\{\s*"
                         r"memberHolds \|= !member->HasPlayerFlag\(PLAYER_FLAGS_GHOST\) &&\s*"
                         r"WipeSelfRaiseHolds\(SelfResurrectPossibleCompat\(member\), elapsed\);"
                         r"\s*if \(isBot\)")

    def test_a_released_player_is_skipped_so_the_healer_can_raise_other_members(self):
        pick = read("ai/playerbot/strategy/values/PartyMemberToResurrect.cpp")
        cast = read("ai/playerbot/strategy/actions/GenericSpellActions.cpp")
        self.assertIn("member->HasPlayerFlag(PLAYER_FLAGS_GHOST) || member->IsResurrectRequested()", pick)
        self.assertNotIn("ReleasedDungeonLeaderCorpse", pick)
        self.assertNotIn("TARGET_FLAG_CORPSE_ALLY", cast)
        docs = read("docs/play/dungeons-and-raids.md")
        self.assertIn("After you release, walk back into the dungeon", docs)

    def test_living_tank_and_healer_keep_the_death_copy_after_release(self):
        scripts = read("forever/src/TbScripts.cpp")
        self.assertIn("NoteDungeonLeaderDeath(player)", scripts)
        self.assertIn("UpdateDungeonLeaderDeaths()", MGR)
        self.assertLess(THINK.index('reason = "waiting for dungeon return"'), THINK.index("me->TeleportTo(landing)"))
        self.assertIn("kept = kept || dungeonExitHeld", THINK)

    def test_return_to_death_copy_restores_follow(self):
        self.assertIn("EndDungeonReleaseWaits(player)", MAP_CHANGE)
        self.assertIn("bot.dungeonWait.LeaderEndsWait(", THINK)

    def test_living_leader_in_town_has_ten_minutes(self):
        policy = read("forever/src/host/TbDungeonReleaseWaitPolicy.h")
        self.assertIn("kAliveGraceMs = 10 * 60 * 1000", policy)
        self.assertIn("now - *aliveSince >= kAliveGraceMs", policy)

    def test_movement_orders_override_the_wait(self):
        order = body(MGR, "void BotMgr::NoteMovementOrder(", "void BotMgr::GiveMovementBack(")
        self.assertLess(order.index('if (verb == "summon" || verb == "follow")'), order.index("dungeonWait.Override()"))
        summon = read("forever/src/host/TbHostSummon.cpp")
        self.assertLess(summon.index("if (!tele)"), summon.index('NoteMovementOrder(bot, "summon")'))
        leave = body(MGR, "void BotMgr::NoteTeleportStarted(", "void BotMgr::MarkPractice(")
        self.assertIn('std::string_view(how) == "order"', leave)
        self.assertIn("dungeonWait.Override()", leave)

    def test_post_wipe_stop_checks_the_units_own_flight_without_a_brain(self):
        check_wipe_stop_guard(MGR)
        start = body(MGR, "BotMgr::EntryStart BotMgr::StartEntry(", "BotMgr::EntryStart BotMgr::StartObjectEntries(")
        self.assertIn("DropBrain(bot);", start)   # the portal walk has already dropped the brain
        needs_brain = MGR.replace(
            "!me->IsFalling() && !me->IsInFlight() &&\n"
            "                me->GetMotionMaster()->GetCurrentMovementGeneratorType() != EFFECT_MOTION_TYPE &&\n"
            "                ", "")
        self.assertNotEqual(needs_brain, MGR)
        with self.assertRaises(AssertionError):
            check_wipe_stop_guard(needs_brain)

    def test_confirmed_wipe_releases_on_the_world_tick(self):
        release = body(MGR, "void BotMgr::UpdateDungeonWipeReleases()", "bool BotMgr::ReleaseHasEntrance(")
        self.assertIn("if (slot.guid == release.leader)", release)
        self.assertIn("bot->IsAlive()", release)
        self.assertIn("ReleaseSpiritAction::ReleaseAtDungeonEntrance(bot, ai, reason)", release)
        self.assertNotIn("ClearActionClock()", release)
        self.assertIn("release.window.CanRetry(now)", release)

    def test_repop_uses_the_inside_portal_landing_without_a_graveyard(self):
        source = read("ai/playerbot/strategy/actions/ReleaseSpiritAction.h")
        self.assertIn("static bool RepopRequest(", source)
        repop = body(source, "static bool RepopRequest(", "static void RelocateDungeonRevive(")
        self.assertIn("MapEntranceFallbackDoor(bot, wipeRefusal ? &landing : nullptr)", repop)
        self.assertIn("TELE_REVIVE_AT_TELEPORT", repop)
        self.assertIn("SetTemporaryEntranceLocation(door)", repop)
        self.assertIn("HandleRepopRequest(packet)", repop)
        self.assertIn("bot->GetInstanceId()", repop)

    def test_wipe_return_uses_checked_portal_entry_and_its_deadline(self):
        release = body(MGR, "void BotMgr::UpdateDungeonWipeReleases()", "bool BotMgr::ReleaseHasEntrance(")
        self.assertIn("FollowThroughPortal(bot, member, leader, release.insideSince)", release)
        self.assertIn("TellStaysOutside(leader, member,", release)
        follow = body(MGR, "bool BotMgr::FollowThroughPortal(", "void BotMgr::Think(")
        self.assertIn("wipeInsideSince || PortalReturnFor", follow)
        self.assertIn("StartEntry(me->GetGUID(), triggerId, master->GetGUID(), false)", follow)
        entry = body(MGR, "void BotMgr::UpdateEntry(", "BotMgr::EntryInfo BotMgr::GetEntryInfo(")
        self.assertIn("e.wipeInsideSince", entry)
        self.assertIn("kWipeReturnMs", entry)
        self.assertIn("leader->GetInstanceId() != e.instanceId", entry)

    def test_logout_and_another_copy_cancel_wipe_recovery(self):
        logout = body(MGR, "void BotMgr::OnPlayerLogout(", "auto itr = _bots.find(leaving)")
        self.assertIn("_dungeonWipeReleases.erase(it)", logout)
        release = body(MGR, "void BotMgr::UpdateDungeonWipeReleases()", "bool BotMgr::ReleaseHasEntrance(")
        self.assertIn("release.copy.AllowsLeader", release)
        self.assertIn("_dungeonWipeReleases.erase(it)", release)

    def test_a_living_player_can_still_keep_a_bot_at_its_body_for_a_raise(self):
        source = read("runtime/RunReleaseHold.h")
        rule = source[source.index("inline AutoRelease PlayerMasterInstanceRelease("):]
        self.assertIn("if (livingRezzerOnMap || crewInCombat)\n        return AutoRelease::Wait;", rule)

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

    def test_resurrection_outside_starts_the_wait(self):
        self.assertIn("dungeonWait.Update(leader->IsAlive(), ghost", THINK)
        self.assertIn("leader->HasPlayerFlag(PLAYER_FLAGS_GHOST)", THINK)
        self.assertIn('reason = "waiting for dungeon return"', THINK)

    def test_entering_an_instance_ends_the_previous_wait(self):
        self.assertIn("EndDungeonReleaseWaits(player)", MAP_CHANGE)
        self.assertLess(MAP_CHANGE.index("EndDungeonReleaseWaits"), MAP_CHANGE.index("AllowInstanceExit"))

    def assert_party_change_allows_catch_up(self, eligibility_check):
        party = body(MGR, "bool PlayerLeadsDungeonParty(", "bool PartyInFivePlayerInstance(")
        self.assertIn(eligibility_check, party)
        self.assertRegex(
            THINK,
            r"if \(!PlayerLeadsDungeonParty\(me, leader\)\)\s+"
            r"bot\.dungeonWait\.Override\(\);",
        )
        self.assertIn("bot.instanceExit && bot.instanceExitMaster == master->GetGUID()", THINK)

    def test_leader_change_outside_ends_the_wait_and_keeps_exit_permission(self):
        self.assert_party_change_allows_catch_up("group->IsLeader(master->GetGUID())")

    def test_raid_conversion_outside_ends_the_wait_and_keeps_exit_permission(self):
        self.assert_party_change_allows_catch_up("!group->isRaidGroup()")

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
        release = body(MGR, "void BotMgr::UpdateDungeonWipeReleases()", "bool BotMgr::ReleaseHasEntrance(")
        self.assertIn("PlayerLeadsDungeonParty", release)
        self.assertIn("release.copy.Matches(member->GetMapId(), member->GetInstanceId())", release)
        self.assertIn("release.bodies.insert", release)
        self.assertLess(release.index("WipeRelease(true"), release.index("ReleaseAtDungeonEntrance(bot"))

    def test_wipe_release_obeys_orders_and_leaves_self_resurrection_available(self):
        release = body(MGR, "void BotMgr::UpdateDungeonWipeReleases()", "bool BotMgr::ReleaseHasEntrance(")
        for guard in ('== "stay"', "PartyPlayerComingToRaise()", "HeldByRun(bot)", "IsResurrectRequested()"):
            self.assertLess(release.index(guard), release.index("ReleaseAtDungeonEntrance(bot"))
        dead = read("ai/playerbot/strategy/generic/DeadStrategy.cpp")
        self.assertIn('new NextAction("self resurrect", relevance + 3.0f)', dead)

    def test_wipe_checks_every_slot_and_skips_offline_members(self):
        scan = body(MGR, "void BotMgr::UpdateDungeonWipeReleases()", "bool BotMgr::ReleaseHasEntrance(")
        for signal in ("group->GetMemberSlots()", "ObjectAccessor::FindConnectedPlayer(slot.guid)",
                       "LoginPending(", "IsBeingTeleported()", "PlayerLoading()", "SelfResurrectPossibleCompat("):
            self.assertIn(signal, scan)

    def test_the_wipe_release_scope_preserves_other_release_paths(self):
        scope = body(MGR, "Player* BotMgr::DungeonWipeLeader(", "void BotMgr::NoteDungeonWipeRelease(")
        self.assertIn("InFivePlayerInstance(member)", scope)
        self.assertIn("PlayerLeadsDungeonParty(member, leader)", scope)
        note = body(MGR, "void BotMgr::NoteDungeonWipeRelease(", "void BotMgr::UpdateDungeonWipeReleases()")
        self.assertRegex(note, r"if \(!map \|\| !tbhost::dungeonwait::WipeReleaseScope\(map->IsDungeon\(\), "
                         r"map->IsRaid\(\), map->IsBattlegroundOrArena\(\),\s+"
                         r"PlayerLeadsDungeonParty\(leader, leader\), !run::BotLedRunLeadOfParty\(leader\).IsEmpty\(\)\)\)"
                         r"\s+return;\s+_dungeonWipeReleases")
        party = body(MGR, "bool InFivePlayerInstance(", "bool PartyInFivePlayerInstance(")
        for gate in ("->IsDungeon()", "!who->GetMap()->IsRaid()", "!group->isRaidGroup()", "group->IsLeader("):
            self.assertIn(gate, party)
        backstop = body(MGR, "void BotMgr::DeadBackstop(", "void BotMgr::TrackLife(")
        self.assertIn("tbhost::PlayerPartyReleaseDue(facts)", backstop)
        self.assertIn("facts.sameInstance = master && master->FindMap() == map", backstop)


if __name__ == "__main__":
    unittest.main()
