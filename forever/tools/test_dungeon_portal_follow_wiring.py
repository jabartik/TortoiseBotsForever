#!/usr/bin/env python3
"""Wiring pins: a bot that stands by the dungeon portal its player went through walks in after him.

The rule itself is tested in forever/tools/test_engine_map.cpp.

Run: python3 -m unittest forever/tools/test_dungeon_portal_follow_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
MGR = (ROOT / "forever/src/TbBotMgr.cpp").read_text()


class PortalFollow(unittest.TestCase):
    def test_think_tries_the_portal_before_it_leaves_the_bot_outside(self):
        think = MGR[MGR.index("void BotMgr::Think(Bot& bot, Player* me)"):MGR.index("void BotMgr::FreeThink(")]
        call = think.index("if (!inInstance && FollowThroughPortal(bot, me, master))")
        self.assertLess(call, think.index('reason = "commander in an instance'))
        self.assertIn("bot.portalTriedInstance = 0;", think)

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

    def test_the_entry_is_the_core_checked_one(self):
        body = MGR[MGR.index("bool BotMgr::FollowThroughPortal("):MGR.index("void BotMgr::Think(Bot& bot, Player* me)")]
        self.assertIn("FollowsThroughPortal(", body)
        # The player is the entry's leader: only into his copy of the dungeon, and only for a bot in his party.
        self.assertIn("StartEntry(me->GetGUID(), triggerId, master->GetGUID(), false)", body)
        self.assertIn("me->GetGroup()->IsMember(master->GetGUID())", body)
        # The door into the wing he is in, picked by PickPortalDoor, and picked again as the bot is placed.
        self.assertIn("PortalDoorFor(me, master)", body)
        scan = MGR[MGR.index("DoorPick PortalDoorFor("):MGR.index("void SummonAfterEntry(")]
        self.assertIn("master->GetExactDist(target->Loc", scan)
        self.assertIn("PickPortalDoor(doors)", scan)
        entry = MGR[MGR.index("void BotMgr::UpdateEntry("):]
        self.assertIn("PortalDoorFor(me, player)", entry)
        self.assertIn("SummonAfterEntry(me, e.leader);", entry)
        # A bot told to stay (a `.bot` order or a chat one), guarding, or walking a destination of its own is not taken in.
        self.assertIn("StaysOutside(", body)
        self.assertIn("bot.move.On(me->GetMapId())", body)
        self.assertIn("bot.brain ? engine::HasPinnedTravelTarget(me) : bot.onTrip", body)
        self.assertNotIn("TeleportTo", body)

    def test_a_follower_left_behind_is_said_and_not_moved(self):
        think = MGR[MGR.index("void BotMgr::Think(Bot& bot, Player* me)"):MGR.index("void BotMgr::FreeThink(")]
        self.assertIn("if (far && me->GetMap()->IsDungeon())\n        NoteBehind(bot, me, master);", think)
        body = MGR[MGR.index("void BotMgr::NoteBehind("):MGR.index("bool BotMgr::FollowThroughPortal(")]
        for needle in ("BotLedRunLead(me).IsEmpty()", "engine::FollowsNow(me)", "StaysOutside(",
                       "WatchBehind(bot.behind,", "BehindLine(names, farthest, master->IsAlive())"):
            self.assertIn(needle, body)
        for never in ("MovePoint", "GetMotionMaster", "SetStandState", "TeleportTo"):
            self.assertNotIn(never, body)

    def test_a_new_engine_gets_the_players_word(self):
        think = MGR[MGR.index("void BotMgr::Think(Bot& bot, Player* me)"):MGR.index("void BotMgr::FreeThink(")]
        # Both places that build a commanded bot's engine: beside its player, and a dead bot whose player is away.
        self.assertEqual(think.count("engine::Create(me, master, error)"), 2)
        self.assertEqual(think.count("GiveMovementBack(bot, me);"), 2)
        give = MGR[MGR.index("void BotMgr::GiveMovementBack("):MGR.index("void BotMgr::DetachFromMaster(")]
        self.assertLess(give.index("if (!bot.brain)"), give.index("engine::HoldMovement(me, order);"))
        self.assertNotIn("bot.move =", give)        # read, never used up
        bind = MGR[MGR.index("void BotMgr::BindMaster(Bot& bot, ObjectGuid master)"):MGR.index("std::string BotMgr::GroupWith(")]
        self.assertIn("if (bot.master != master)\n        bot.move = MovementOrder();", bind)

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


if __name__ == "__main__":
    unittest.main()
