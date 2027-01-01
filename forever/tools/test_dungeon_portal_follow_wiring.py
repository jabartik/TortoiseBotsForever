#!/usr/bin/env python3
"""Wiring pins: a bot that stands by the dungeon portal its player went through walks in after him.

The rule itself is tested in forever/tools/test_engine_map.cpp.

Run: python3 -m unittest forever/tools/test_dungeon_portal_follow_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
MGR = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
THINK = MGR[MGR.index("void BotMgr::Think("):MGR.index("void BotMgr::FreeThink(")]


class PortalFollow(unittest.TestCase):
    def test_the_dungeon_summon_uses_the_same_fight_check_as_portal_entry(self):
        ai = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        catch_up = ai[ai.index("bool const exitHeld"):ai.index("UpdatePortalFollow(master, group);")]
        gate = "TortoiseBots::BotMgr::AutomaticCatchUp(bot).allowCatchUp"
        self.assertIn(gate, catch_up)
        self.assertLess(catch_up.index(gate), catch_up.index("RequestSummon(master, bot)"))
        self.assertIn("AutomaticCatchUp(me, bot.entry.portal)", THINK)
        self.assertIn("if (!AutomaticCatchUp(member).allowCatchUp)", MGR)

    def test_fight_cancels_the_walk_and_keeps_the_brain_path(self):
        cancel = ("if (movement.cancelPortal)\n    {\n"
                  "        bot.entry = Entry();\n        bot.portalTriedInstance = 0;\n    }")
        self.assertIn(cancel, THINK)
        start = THINK.index("AutomaticCatchUp(me, bot.entry.portal)")
        self.assertLess(start, THINK.index(cancel))
        self.assertLess(THINK.index(cancel), THINK.index("FreeThink(bot, me)"))
        self.assertLess(THINK.index(cancel), THINK.index("if (bot.entry.portal)"))
        self.assertLess(THINK.index("if (bot.entry.portal)"), THINK.index("if (!master)"))
        party = THINK.index("JoinParty(me, master, bot.allowRaid)")
        self.assertLess(THINK.index("if (!master)"), party)
        self.assertLess(party, THINK.rindex("engine::Create(me, master, error)"))
        self.assertNotIn("return;", THINK[start:THINK.index(cancel) + len(cancel)])

    def test_fight_blocks_automatic_catch_up(self):
        self.assertRegex(THINK, r"if \(movement\.allowCatchUp && master->IsInWorld\(\)[^\n]*\n"
                         r"\s*master->GetMap\(\)->Instanceable\(\)\)\n"
                         r"\s*FollowThroughPortal\(bot, me, master\);")
        arena = ("else if (!movement.allowCatchUp)\n        {\n"
                 "            wanted = false;\n            bot.followBlocked = false;")
        self.assertIn(arena, THINK)
        self.assertLess(THINK.index("if (bot.questBuddy)"), THINK.index(arena))
        self.assertLess(THINK.index(arena), THINK.index("else if (me->IsInCombat()"))
        self.assertLess(THINK.index(arena), THINK.index("if (wanted && reason.empty())"))

    def test_wipe_return_leaves_a_bot_in_a_fight(self):
        wipe = MGR[MGR.index("void BotMgr::UpdateDungeonWipeReleases()"):MGR.index("bool BotMgr::ReleaseHasEntrance(")]
        self.assertRegex(wipe, r"if \(!AutomaticCatchUp\(member\).allowCatchUp\)\s*return false;\s*"
                         r"bot.portalTriedInstance = 0;"
                         r"\s*return FollowThroughPortal\(")

    def test_think_tries_the_portal_before_it_leaves_the_bot_outside(self):
        call = THINK.index("if (!inInstance && movement.allowCatchUp && FollowThroughPortal(bot, me, master))")
        self.assertLess(call, THINK.index('reason = "commander in an instance'))
        self.assertIn("bot.portalTriedInstance = 0;", THINK)

    def test_the_wing_transfer_waits_while_the_party_fights(self):
        follow = MGR[MGR.index("bool BotMgr::FollowThroughPortal("):MGR.index("void BotMgr::Think(Bot& bot, Player* me)")]
        self.assertIn("PortalTransferQuiet(PartyInFight(master))", follow)
        self.assertLess(follow.index("PortalTransferQuiet(PartyInFight(master))"),
                        follow.index("bot.portalTriedInstance = master->GetInstanceId();"))
        update = MGR[MGR.index("void BotMgr::UpdateEntry("):MGR.index("BotMgr::EntryInfo BotMgr::GetEntryInfo(")]
        self.assertIn("PortalTransferQuiet(PartyInFight(leader))", update)
        quiet = update.index("PortalTransferQuiet(PartyInFight(leader))")
        self.assertLess(quiet, update.index("if (e.direct)", quiet))
        self.assertLess(quiet, update.index("HandleAreaTriggerOpcode(packet)", quiet))
        self.assertLess(quiet, update.index("me->TeleportTo(", quiet))

    def test_portal_walk_stands_resting_bots_only_for_player_led_five_player_dungeons(self):
        start = MGR.index("void BotMgr::UpdateEntry(")
        end = MGR.index("BotMgr::EntryInfo BotMgr::GetEntryInfo(", start)
        update = MGR[start:end]
        walk = update[update.index("// A walk after a player through a portal:"):]
        stand_branch = walk[:walk.index("me->SetStandState(UNIT_STAND_STATE_STAND)")]
        self.assertIn("if (e.portal && leaderIn)", stand_branch)
        self.assertRegex(stand_branch, r"if \(InFivePlayerInstance\(player\) && PlayerLeadsDungeonParty\(me, player\) &&"
                         r"\s*run::BotLedRunLeadOfParty\(player\).IsEmpty\(\)\)")
        self.assertIn("if (me->HasUnitState(", stand_branch)
        stand = walk.index("me->SetStandState(UNIT_STAND_STATE_STAND)")
        self.assertLess(stand, walk.index("me->GetMotionMaster()->MovePoint("))
        self.assertLess(stand, walk.index("HandleAreaTriggerOpcode(packet)"))

    def test_an_outside_fight_interrupts_the_walk_and_allows_a_retry(self):
        start = MGR.index("void BotMgr::UpdateEntry(")
        combat = MGR[MGR.index("if (me->IsInCombat())", start):MGR.index("bool leaderIn = true;", start)]
        self.assertIn("if (e.portal && e.leader == bot.master)", combat)
        self.assertIn("me->StopMoving();", combat)
        self.assertIn("bot.portalTriedInstance = 0;", combat)

    def test_a_dead_bot_fails_before_the_portal_walk(self):
        start = MGR.index("void BotMgr::UpdateEntry(")
        walk = MGR.index("// A walk after a player through a portal:", start)
        self.assertRegex(MGR[start:walk], r'if \(!me->IsAlive\(\)\)\s*\{\s*FailEntry\(bot, "dead",[^\n]*\n\s*return;')

    def test_a_player_who_leaves_during_the_walk_cancels_the_entry(self):
        start = MGR.index("void BotMgr::UpdateEntry(")
        walk = MGR.index("// A walk after a player through a portal:", start)
        self.assertRegex(MGR[start:walk], r'case enterpure::Follow::LeaderRefused:\s*'
                         r'FailEntry\(bot, "leader-refused",[^\n]*\n\s*return;')
        fail = MGR[MGR.index("void BotMgr::FailEntry("):MGR.index("void BotMgr::UndoEntryLanding(")]
        self.assertIn("walker->StopMoving();", fail)

    def test_a_distant_errand_can_be_reported_without_interrupting_it(self):
        start = MGR.index("bool BotMgr::FollowThroughPortal(")
        body = MGR[start:MGR.index("void BotMgr::Think(Bot& bot, Player* me)", start)]
        self.assertIn("tbhost::downtime::IsActive(me->GetGUID())", body)
        self.assertLess(body.index("_portalOutside["), body.index("if (onErrand)\n        return false;"))
        self.assertLess(body.index("if (onErrand)\n        return false;"), body.index("StartEntry("))

    def test_successful_instance_exit_remembers_the_source_copy(self):
        start = MGR.index("void BotMgr::Think(Bot& bot, Player* me)")
        end = MGR.index('reason = "Player::TeleportTo refused the teleport"', start)
        catchup = MGR[MGR.index("bool foundLanding = false;", start):end]
        self.assertIn("instanceExitHere ? me->GetInstanceId() : 0", catchup)
        self.assertLess(catchup.index("me->GetInstanceId()"), catchup.index("if (me->TeleportTo(landing))"))
        self.assertRegex(catchup, r"if \(me->TeleportTo\(landing\)\)\s*\{\s*(?:bot\.sharedShipMaster\.Clear\(\);\s*)?if \(returnInstance\)"
                                  r"\s*bot.returnInstance = returnInstance;")

    def test_return_memory_clears_on_landing_rebinding_and_dismissal(self):
        update = MGR[MGR.index("void BotMgr::Update(uint32 diff)"):MGR.index("void BotMgr::Think(Bot& bot, Player* me)")]
        landed = "if (bot.returnInstance && me->GetMap()->Instanceable())\n                bot.returnInstance = 0;"
        self.assertIn(landed, update)
        self.assertLess(update.index(landed), update.index("UpdateEntry(bot, me, diff);"))
        bind = MGR[MGR.index("void BotMgr::BindMaster("):MGR.index("std::string BotMgr::GroupWith(")]
        self.assertRegex(bind, r"if \(bot.master != master\)\s*\{[^}]*bot.returnInstance = 0;")
        logout = MGR[MGR.index("bool BotMgr::Logout("):MGR.index("bool BotMgr::LoginPending(")]
        self.assertLess(logout.index("itr->second.returnInstance = 0;"), logout.index("RequestLogout(reason);"))

    def test_return_option_reaches_both_door_picks(self):
        follow = MGR[MGR.index("bool BotMgr::FollowThroughPortal("):MGR.index("void BotMgr::Think(Bot& bot, Player* me)")]
        self.assertIn("PortalReturnFor(master, _returnThroughPortal, bot.returnInstance)", follow)
        self.assertIn("portalYd, returning);", follow)
        self.assertIn("PortalDoorFor(me, master, returning)", follow)
        self.assertLess(follow.index("if (!follows(0.0f))"),
                        follow.index("bot.portalTriedInstance = master->GetInstanceId();"))
        update = MGR[MGR.index("void BotMgr::UpdateEntry("):MGR.index("BotMgr::EntryInfo BotMgr::GetEntryInfo(")]
        self.assertIn("PortalReturnFor(player, _returnThroughPortal, bot.returnInstance)", update)
        self.assertIn("PortalDoorFor(me, player, returning)", update)
        combat = update[update.index("if (me->IsInCombat())"):update.index("bool leaderIn = true;")]
        self.assertIn("bot.portalTriedInstance = 0;", combat)
        self.assertIn("else if (e.portalRangeBypassed)", update)
        self.assertIn('GetBoolDefault("TortoiseBots.Player.ReturnThroughPortal", false, true)', MGR)
        conf = (ROOT / "forever/conf/tortoisebots.conf.dist").read_text()
        self.assertRegex(conf, r"(?m)^TortoiseBots.Player.ReturnBotsMinutes = 0\n(?:\n|#[^\n]*\n)*"
                               r"TortoiseBots.Player.ReturnThroughPortal = 0$")

    def test_the_entry_is_the_core_checked_one(self):
        body = MGR[MGR.index("bool BotMgr::FollowThroughPortal("):MGR.index("void BotMgr::Think(Bot& bot, Player* me)")]
        self.assertIn("FollowsThroughPortal(", body)
        # The player is the entry's leader: only into his copy of the dungeon, and only for a bot in his party.
        self.assertIn("StartEntry(me->GetGUID(), triggerId, master->GetGUID(), false)", body)
        self.assertIn("group == master->GetGroup() && group->IsMember(master->GetGUID())", body)
        self.assertIn("!master->GetSession()->IsBot()", body)
        # The door into the wing he is in, picked by PickPortalDoor, and picked again as the bot is placed.
        self.assertIn("PortalDoorFor(me, master, returning)", body)
        scan = MGR[MGR.index("DoorPick PortalDoorFor("):MGR.index("void SummonAfterEntry(")]
        self.assertIn("master->GetExactDist(target->Loc", scan)
        self.assertIn("PickPortalDoor(doors, returning)", scan)
        entry = MGR[MGR.index("void BotMgr::UpdateEntry("):]
        self.assertIn("PortalDoorFor(me, player, returning)", entry)
        self.assertIn("SummonAfterEntry(me, e.leader);", entry)
        # A bot told to stay (a `.bot` order or a chat one), guarding, or walking a destination of its own is not taken in.
        self.assertIn("PortalStaysOutside(bot, me)", body)
        stays = MGR[MGR.index("bool BotMgr::PortalStaysOutside("):MGR.index("void BotMgr::TellPortalOutside()")]
        self.assertIn("StaysOutside(", stays)
        self.assertIn("bot.move.On(me->GetMapId())", stays)
        self.assertIn("bot.brain ? engine::HasPinnedTravelTarget(me) : bot.onTrip", body)
        self.assertNotIn("TeleportTo", body)

    def test_a_follower_left_behind_is_said_and_not_moved(self):
        think = MGR[MGR.index("void BotMgr::Think(Bot& bot, Player* me)"):MGR.index("void BotMgr::FreeThink(")]
        self.assertIn("if (far && me->GetMap()->IsDungeon())\n        NoteBehind(bot, me, master);", think)
        body = MGR[MGR.index("void BotMgr::NoteBehind("):MGR.index("bool BotMgr::PortalStaysOutside(")]
        for needle in ("BotLedRunLead(me).IsEmpty()", "engine::FollowsNow(me)", "StaysOutside(",
                       "WatchBehind(bot.behind,", "BehindLine(names, farthest, master->IsAlive())"):
            self.assertIn(needle, body)
        for never in ("MovePoint", "GetMotionMaster", "SetStandState", "TeleportTo"):
            self.assertNotIn(never, body)

    def test_follower_notice_cooldown_is_erased_on_player_logout(self):
        logout = MGR[MGR.index("void BotMgr::OnPlayerLogout("):MGR.index("void RollAppearance(")]
        self.assertIn("_behindTold.erase(leaving);", logout.split("_bots.find(leaving)", 1)[0])

    def test_a_new_engine_gets_the_players_word(self):
        think = MGR[MGR.index("void BotMgr::Think(Bot& bot, Player* me)"):MGR.index("void BotMgr::FreeThink(")]
        # Both places that build a commanded bot's engine: beside its player, and a dead bot whose player is away.
        self.assertEqual(think.count("engine::Create(me, master, error)"), 2)
        self.assertEqual(think.count("GiveMovementBack(bot, me);"), 2)
        give = MGR[MGR.index("void BotMgr::GiveMovementBack("):MGR.index("void BotMgr::DetachFromMaster(")]
        self.assertLess(give.index("if (!bot.brain)"), give.index("engine::HoldMovement(me, order);"))
        self.assertNotIn("bot.move =", give)        # read, never used up
        bind = MGR[MGR.index("void BotMgr::BindMaster(Bot& bot, ObjectGuid master)"):MGR.index("std::string BotMgr::GroupWith(")]
        self.assertRegex(bind, r"if \(bot.master != master\)\s*\{\s*bot.move = MovementOrder\(\);")

    def test_only_the_players_orders_write_it(self):
        writers = []
        for root in ("forever/src", "ai/playerbot"):
            for path in sorted((ROOT / root).rglob("*.cpp")):
                if ".NoteMovementOrder(" in path.read_text(errors="replace"):
                    writers.append(path.name)
        self.assertEqual(sorted(writers), ["AttackAction.cpp", "ChangeStrategyAction.cpp", "ChatShortcutActions.cpp", "EmoteAction.cpp", "TbHostSummon.cpp", "TbOrders.cpp"])
        orders = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
        self.assertIn("if (PlayersMovementOrder(o.fromRun, o.placed || o.disengage || o.placeMaintenance, result))\n        BotMgr::Instance().NoteMovementOrder(bot, o.verb != \"nc\" ? o.verb : EditedMovement(o.arg,", orders)
        actions = ROOT / "ai/playerbot/strategy/actions"
        attack = (actions / "AttackAction.cpp").read_text()
        mine = attack[attack.index("bool AttackMyTargetAction::Execute("):attack.index("bool AttackRTITargetAction::Execute(")]
        self.assertLess(mine.index("if (Attack(requester, tgt, orderDistance, true))"), mine.index('host.NoteMovementOrder(bot, "attack");'))   # only one that worked
        self.assertIn("if (!host.IsBot(requester->GetGUID()))", mine)
        for name in ("ChangeStrategyAction.cpp", "ChatShortcutActions.cpp", "EmoteAction.cpp"):    # a bot's word is no order
            self.assertIn("!TortoiseBots::BotMgr::Instance().IsBot(requester->GetGUID())", (actions / name).read_text())
        chat = (actions / "ChatShortcutActions.cpp").read_text()
        self.assertIn('source != "tb order" && source != "host summon"', chat)
        for word, times in (("follow", 2), ("stay", 1), ("guard", 1), ("free", 1), ("wander", 1), ("flee", 1), ("goaway", 1), ("grind", 1)):
            self.assertEqual(chat.count('NotePlayerMove(bot, requester, event, "%s");' % word), times, word)

    def test_every_end_goes_back_to_it(self):
        place = (ROOT / "forever/src/host/cmd/TbPlace.cpp").read_text()
        release = place[place.index("void ReleaseRow(HoldRow const& row, Release how)"):place.index("void ReleaseDropped(")]
        self.assertIn("engine::HoldMovement(bot, order);", release)
        orders = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
        role = orders[orders.index("bool RestoreBotRole("):orders.index("uint32 CancelRunOrders(")]
        self.assertLess(role.index("SetBotRole(bot, role, code, detail, false)"), role.index("engine::HoldMovement(bot, back);"))
        back = (ROOT / "forever/src/host/TbOwnedReturn.cpp").read_text()
        self.assertIn("SetMovementOrder(bot, itr->second.moves[bot]);", back)

    def test_both_builds_have_the_engine_call(self):
        self.assertIn("void HoldMovement(Player*, MovementOrder const&) {}", (ROOT / "forever/src/host/TbEngineBrain.cpp").read_text())
        self.assertIn("bool IsPlaced(ObjectGuid) { return false; }", (ROOT / "forever/src/host/cmd/TbPlace.cpp").read_text())

    def test_the_player_reads_why_a_bot_stayed_outside(self):
        fail = MGR[MGR.index("void BotMgr::FailEntry("):MGR.index("void BotMgr::UndoEntryLanding(")]
        self.assertIn("bot.entry.portal", fail)
        self.assertIn("TellStaysOutside(", fail)
        body = MGR[MGR.index("bool BotMgr::FollowThroughPortal("):MGR.index("void BotMgr::Think(Bot& bot, Player* me)")]
        self.assertIn("TellStaysOutside(master, me, started.text)", body)
        self.assertIn("bot.entry.portal = true;", body)

    def test_only_the_unreachable_door_queues_the_grouped_notice(self):
        body = MGR[MGR.index("bool BotMgr::FollowThroughPortal("):MGR.index("void BotMgr::Think(Bot& bot, Player* me)")]
        branch = body[body.index("if (!door.triggerId || !follows(door.nearestYd))"):body.index("uint32 const triggerId")]
        self.assertEqual(body.count("_portalOutside["), 1)
        self.assertIn("_portalOutside[", branch)
        self.assertIn("BotLedRunLeadOfParty(master).IsEmpty()", branch)

    def test_the_notice_rechecks_the_copy_and_the_bots_before_sending(self):
        update = MGR[MGR.index("void BotMgr::Update(uint32 diff)"):MGR.index("void BotMgr::TickQuestGroups(")]
        self.assertLess(update.index("updateOne(guid,"), update.index("TellPortalOutside();"))
        body = MGR[MGR.index("void BotMgr::TellPortalOutside()"):MGR.index("bool BotMgr::FollowThroughPortal(")]
        for needle in ("master->GetMap()->IsDungeon()", "master->GetInstanceId()", "master->IsBeingTeleported()",
                       "BotLedRunLeadOfParty(master).IsEmpty()", "batch.Due(", "me->GetMap()->Instanceable()",
                       "me->GetGroup()->IsMember(", "PortalStaysOutside(", "me->IsInCombat()", "PortalOutsideLine(names)"):
            self.assertIn(needle, body)


if __name__ == "__main__":
    unittest.main()
