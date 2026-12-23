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

    def test_the_entry_is_the_core_checked_one(self):
        body = MGR[MGR.index("bool BotMgr::FollowThroughPortal("):MGR.index("void BotMgr::Think(Bot& bot, Player* me)")]
        self.assertIn("FollowsThroughPortal(", body)
        # The player is the entry's leader: only into his copy of the dungeon, and only for a bot in his party.
        self.assertIn("StartEntry(me->GetGUID(), triggerId, master->GetGUID(), false)", body)
        self.assertIn("me->GetGroup()->IsMember(master->GetGUID())", body)
        # Of the doors in reach, the one whose far side is by him.
        self.assertIn("BetterPortal(", body)
        self.assertIn("master->GetExactDist(target->Loc", body)
        # A bot told to stay (a `.bot` order or a chat one), guarding, or walking a destination of its own is not taken in.
        self.assertIn("StaysOutside(", body)
        self.assertIn("engine::ToldToStay(me)", body)
        self.assertIn("bot.brain ? engine::HeldMovement(bot.brain.get()) : bot.held.movement", body)
        self.assertNotIn("TeleportTo", body)

    def test_the_word_outlives_the_engine(self):
        drop = MGR[MGR.index("void BotMgr::DropBrain(Bot& bot)"):MGR.index("void BotMgr::DetachFromMaster(")]
        self.assertLess(drop.index("bot.held.Dropped(engine::HeldMovement(bot.brain.get())"), drop.index("bot.brain.reset();"))
        think = MGR[MGR.index("void BotMgr::Think(Bot& bot, Player* me)"):MGR.index("void BotMgr::FreeThink(")]
        # Both places that build a commanded bot's engine: beside its player, and a dead bot whose player is away.
        self.assertEqual(think.count("engine::Create(me, master, error)"), 2)
        self.assertEqual(think.count("engine::HoldMovement(bot.brain.get(), bot.held.Rebuilt(me->GetMapId()))"), 2)
        bind = MGR[MGR.index("void BotMgr::BindMaster(Bot& bot, ObjectGuid master)"):MGR.index("std::string BotMgr::GroupWith(")]
        self.assertIn("if (bot.master != master)\n        bot.held = HeldMovement();", bind)

    def test_the_new_engine_holds_where_the_bot_stands(self):
        # A saved "stay"/"guard" point can be an old one from anywhere on the map: the bot would walk to it.
        brain = (ROOT / "forever/src/host/TbEngineBrain.cpp").read_text()
        hold = brain[brain.index("void HoldMovement(Brain* brain, std::string const& movement)\n{"):]
        hold = hold[:hold.index("\n}\n")]
        self.assertIn('->Get()[movement].Set(ai::WorldPosition(brain->bot));', hold)
        self.assertNotIn("isSet()", hold)

    def test_a_placement_that_ends_takes_its_stay_along(self):
        place = (ROOT / "forever/src/host/cmd/TbPlace.cpp").read_text()
        release = place[place.index("void ReleaseRow(HoldRow const& row, Release how)"):place.index("void ReleaseDropped(")]
        self.assertIn("if (!NewerOrderOwns(h3::LastOrder(bot->GetGUID()).seq, row.seq))\n        BotMgr::Instance().ForgetHeld(bot->GetGUID());", release)

    def test_both_builds_have_the_engine_calls(self):
        brain = (ROOT / "forever/src/host/TbEngineBrain.cpp").read_text()
        self.assertIn("std::string HeldMovement(Brain*) { return {}; }", brain)
        self.assertIn("void HoldMovement(Brain*, std::string const&) {}", brain)

    def test_the_player_reads_why_a_bot_stayed_outside(self):
        fail = MGR[MGR.index("void BotMgr::FailEntry("):MGR.index("void BotMgr::UndoEntryLanding(")]
        self.assertIn("bot.entry.portal", fail)
        self.assertIn("TellStaysOutside(", fail)
        body = MGR[MGR.index("bool BotMgr::FollowThroughPortal("):MGR.index("void BotMgr::Think(Bot& bot, Player* me)")]
        self.assertIn("TellStaysOutside(master, me, started.text)", body)
        self.assertIn("bot.entry.portal = true;", body)


if __name__ == "__main__":
    unittest.main()
