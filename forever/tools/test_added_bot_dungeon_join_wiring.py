#!/usr/bin/env python3
"""Wiring pins: a party bot of a real player that was just added and waits for its placement is brought into the
player's dungeon once per login through the existing summon, or told in one chat line why not, and keeps its controller.
The pure rule is tested in forever/tools/test_added_dungeon_join.cpp."""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
MGR = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
HDR = (ROOT / "forever/src/TbBotMgr.h").read_text()
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
PURE = (ROOT / "forever/src/host/TbAddedDungeonJoinPure.h").read_text()
DOCS = (ROOT / "docs/play/dungeons-and-raids.md").read_text()


def body(source, begin, end):
    return source[source.index(begin):source.index(end, source.index(begin))]


class AddedDungeonJoinWiring(unittest.TestCase):
    def test_think_tries_the_added_bot_join_after_the_party_join(self):
        think = body(MGR, "void BotMgr::Think(", "void BotMgr::FreeThink(")
        self.assertIn('#include "host/TbAddedDungeonJoinPure.h"', MGR)
        call = "TryAddedDungeonJoin(bot, me, master, sameMap)"
        self.assertIn(call, think)
        self.assertLess(think.index("JoinParty(me, master, bot.allowRaid)"), think.index(call))
        self.assertLess(think.index(call), think.index("if (bot.questBuddy)"))
        self.assertIn("bool addedDungeonDecided = false;", HDR)
        self.assertIn("bool addedDungeonRefused = false;", HDR)

    def test_the_join_uses_the_existing_summon_and_shared_checks(self):
        fn = body(MGR, "void BotMgr::TryAddedDungeonJoin(", "void BotMgr::Think(")
        self.assertIn("addedjoin::Decide(facts)", fn)
        self.assertIn("PartyInFight(master)", fn)
        self.assertIn("TortoiseBots::arena::Holds(me->GetGUID())", fn)
        self.assertIn("PlayerConvenience::Instance().RequestSummon(master, me)", fn)
        self.assertIn("addedjoin::Resolve(action, summonStarted, summonText, summonCode, me->GetName())", fn)
        self.assertIn("TellStaysOutside(master, me, result.reason);", fn)
        self.assertIn("bot.addedDungeonDecided = true;", fn)
        self.assertLess(fn.index("addedjoin::Decide(facts)"), fn.index("bot.addedDungeonDecided = true;"))
        self.assertLess(fn.index("bot.addedDungeonDecided = true;"), fn.index("RequestSummon(master, me)"))

    def test_a_refused_bot_keeps_its_controller_where_it_stands(self):
        self.assertIn("bot.owned && bot.addedDungeonRefused && !bot.placed", MGR)
        placement = body(MGR, "bool kept = reclaimHeld;", "if (changed)")
        self.assertIn("bot.owned && bot.addedDungeonRefused && !bot.placed", placement)
        self.assertIn("kept = true;", placement)
        self.assertIn("bot.addedDungeonRefused = true;", body(MGR, "void BotMgr::TryAddedDungeonJoin(",
                                                                     "void BotMgr::Think("))

    def test_a_staying_bot_is_not_summoned_and_keeps_its_controller(self):
        fn = body(MGR, "void BotMgr::TryAddedDungeonJoin(", "void BotMgr::Think(")
        self.assertIn("facts.staysOutside = facts.ready && PortalStaysOutside(bot, me);", fn)
        self.assertLess(fn.index("PortalStaysOutside(bot, me)"), fn.index("tbhost::addedjoin::Decide(facts)"))
        self.assertLess(fn.index("tbhost::addedjoin::Decide(facts)"), fn.index("RequestSummon(master, me)"))
        self.assertIn("bot.addedDungeonRefused = true;", fn)
        self.assertIn("RefuseStay", PURE)
        self.assertIn("a movement order keeps it outside", PURE)

    def test_the_engine_does_not_repeat_an_added_bots_dungeon_summon(self):
        self.assertIn("bool AddedBotNotPlaced(ObjectGuid characterGuid) const;", HDR)
        catch_up = body(AI, "bool const exitHeld", "UpdatePortalFollow(master, group);")
        self.assertIn("AddedBotNotPlaced(bot->GetGUID())", catch_up)
        self.assertLess(catch_up.index("AddedBotNotPlaced(bot->GetGUID())"), catch_up.index("RequestSummon(master, bot)"))
        method = body(MGR, "bool BotMgr::AddedBotNotPlaced(", "std::string BotMgr::Login(")
        self.assertIn("itr->second.owned && !itr->second.placed && !itr->second.master.IsEmpty()", method)

    def test_docs_follow_the_code(self):
        self.assertIn("waiting to be placed", DOCS)
        self.assertIn("once per login", DOCS)


if __name__ == "__main__":
    unittest.main()
