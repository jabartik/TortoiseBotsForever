#!/usr/bin/env python3
"""Wiring pins for junk at a run's rests (TortoiseBots.Run.JunkAtRests, #1265): the key, the once-per-rest gate, the party
filter and the destroy path that must never throw out more than grey junk the run start's keep-list allows.

Run: python3 -m unittest forever/tools/test_run_rest_junk_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def function_body(source, signature):
    start = source.index(signature)
    start = source.index("{", start)
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


POLICY = read("ai/playerbot/policy/loot/RunRestJunkPolicy.h")
LOOT = read("ai/playerbot/strategy/actions/LootRollAction.cpp")
LOOT_H = read("ai/playerbot/strategy/actions/LootRollAction.h")
HOST = read("forever/src/host/run/TbRunRestJunk.cpp")
TUNING = read("forever/src/host/run/TbRunTuning.cpp")
TB_RUN = read("forever/src/host/run/TbRun.cpp")
CONF = read("forever/conf/tortoisebots.conf.dist")
DOC = read("docs/server/configuration.md")
TRADE = read("forever/src/host/TbAddonTrade.cpp")
CRAFT = read("forever/src/host/TbHostCraftWhisper.cpp")
ENCHANT = read("forever/src/host/TbHostGuildOrderEnchant.cpp")
TOWN = read("forever/src/host/TbHostTown.cpp")
RPG = read("forever/src/host/TbRpgHelpers.h")


class RestJunkWiring(unittest.TestCase):
    def test_key_default_off_documented_and_read_at_config_load(self):
        self.assertIn('sConfigMgr->GetBoolDefault("TortoiseBots.Run.JunkAtRests", false, true)', TUNING)
        self.assertRegex(CONF, r"(?m)^TortoiseBots\.Run\.JunkAtRests = 0$")
        self.assertIn("`TortoiseBots.Run.JunkAtRests`", DOC)
        block = re.search(r"(?:^#.*\n|\n)+^TortoiseBots\.Run\.JunkAtRests\s*=", CONF, re.M).group(0)
        self.assertIn(".reload config", block)
        self.assertIn("next tick", block)

    def test_the_tick_calls_it_once_beside_the_ammo_refill(self):
        tick = function_body(TB_RUN, "void TickRun(RunRec& rec, uint32 nowMs)")
        self.assertEqual(tick.count("ClearRunRestJunk(rec, nowMs);"), 1)
        self.assertLess(tick.index("RefillRunAmmo(rec, nowMs);"), tick.index("ClearRunRestJunk(rec, nowMs);"))
        self.assertLess(tick.index("ClearRunRestJunk(rec, nowMs);"), tick.index("Observe(rec, nowMs, &facts);", tick.index("ClearRunRestJunk(rec, nowMs);")))
        # On every run tick, never inside a block: the clean-up returns without a word while anybody is still in combat and
        # has to be asked again during the same rest.
        before = tick[:tick.index("ClearRunRestJunk(rec, nowMs);")]
        self.assertEqual(before.count("{") - before.count("}"), 1, "the call stands inside a block of the tick")

    def test_host_gate_key_off_does_nothing_and_a_rest_gets_one_clean_up(self):
        body = function_body(HOST, "void ClearRunRestJunk(RunRec& rec, std::uint32_t")
        # off the rest phase the flag resets and nothing else runs; the key and the flag are read before any bag work
        self.assertIn("rec.restJunkDone = false;", body)
        self.assertLess(body.index("rec.restJunkDone = false;"), body.index("JunkAtRestsOn()"))
        self.assertLess(body.index("if (!tuning::JunkAtRestsOn() || rec.restJunkDone)"), body.index("RunItemNeed::PlanNeedItems"))
        self.assertLess(body.index("if (!tuning::JunkAtRestsOn() || rec.restJunkDone)"), body.index("ai::ClearRunRestJunk("))
        # the policy gate, then the flag, then the work
        self.assertLess(body.index("ai::RestJunkMayRun(facts)"), body.index("rec.restJunkDone = true;"))
        self.assertLess(body.index("rec.restJunkDone = true;"), body.index("ai::ClearRunRestJunk("))
        self.assertIn("facts.anyInCombat = !lead || AnyInCombat(rec, lead);", body)
        self.assertIn("facts.playerLed = IsPlayerLed(rec);", body)
        self.assertIn("facts.playerBound = !rec.bindingPlayer.IsEmpty();", body)
        self.assertIn("rec.run.state == DungeonRun::State::Running && !rec.endedMs && !rec.stopped", body)
        self.assertEqual(body.count("ai::ClearRunRestJunk("), 1)

    def test_host_cleans_only_host_bots_of_the_party_with_the_plans_needs(self):
        body = function_body(HOST, "void ClearRunRestJunk(RunRec& rec, std::uint32_t")
        self.assertIn("RunItemNeed::PlanNeedItems(*rec.run.plan, rec.run.step)", body)
        self.assertIn("BotMgr::Instance().IsBot(guid)", body)
        self.assertIn("ai::ClearRunRestJunk(botAi, bot, true, playersBot, needed)", body)
        self.assertIn("party{ rec.leader }", body)
        self.assertIn("rec.bound", body)
        self.assertEqual(body.count("sLog.outString"), 1)       # one log line per rest

    def test_bag_walk_and_destroy_never_leave_grey_plain_bag_stacks(self):
        walk = function_body(LOOT, "void RestJunkStacks(")
        self.assertIn("proto->GetQuality() != ITEM_QUALITY_POOR", walk)
        self.assertIn("ItemInPlainBag(bot, item)", walk)
        clear = function_body(LOOT, "uint32 ai::ClearRunRestJunk(")
        # who is never cleaned
        for needle in ("HireLifecycle::Instance().IsHired(", "AltBotService::Instance().IsAutonomous(", "BotOnTestOrPoolAccount(bot)",
                       "RestJunkBotMayBeCleaned(who)", "if (!hostBot || playersBot || !who.alive || who.hired || who.claimed || who.autonomous)"):
            self.assertIn(needle, clear)
        # the floor and the plan
        self.assertIn("RestJunkSlotsToFree(free)", clear)
        self.assertIn("PlanRestJunk(candidates, free, protectedItems)", clear)
        self.assertIn("if (destroyed >= need)", clear)
        # each stack is read again before it goes: same instance, still grey, still plain bag, still eligible
        self.assertIn("bot->GetItemByGuid(guids[index])", clear)
        self.assertIn("item->GetTemplate()->GetQuality() != ITEM_QUALITY_POOR", clear)
        self.assertIn("IsRestJunkEligible(fresh, protectedItems.data(), protectedItems.size())", clear)
        # the only destroying call is one stack at its own slot (never a count of an item id)
        self.assertEqual(clear.count("DestroyItem("), 1)
        self.assertIn("bot->DestroyItem(item->GetBagSlot(), item->GetSlot(), true);", clear)
        self.assertNotIn("DestroyItemCount", clear)
        # the facts of the never cases
        build = function_body(LOOT, "RestJunkCandidate BuildRestJunkCandidate(")
        self.assertIn("proto->HasFlag(ITEM_FLAG_CONJURED)", build)
        self.assertIn("RunGivenItems::Has(item->GetGUID().GetCounter())", build)
        self.assertIn("item->IsEquipped()", build)
        self.assertIn("trade->HasItem(item->GetGUID())", build)
        self.assertIn("BuildReliefCandidate(ai, bot, item, true)", build)
        self.assertIn("uint32 ClearRunRestJunk(PlayerbotAI* ai, Player* bot, bool hostBot", LOOT_H)

    def test_a_players_bot_is_never_cleaned(self):
        clear = function_body(LOOT, "uint32 ai::ClearRunRestJunk(")
        # a claimed guild bot sits on a pool account, so the account check alone lets it through
        self.assertIn("who.claimed = TortoiseBots::ClaimLifecycle::Instance().MayBeClaimed(", clear)
        body = function_body(HOST, "void ClearRunRestJunk(RunRec& rec, std::uint32_t")
        self.assertIn("auto const bound = rec.bound.find(guid);", body)
        self.assertIn("holders.beforeRun = bound != rec.bound.end() && RealPlayer(bound->second.master);", body)
        # who holds it now, asked for every member at every rest (`.tb master` mid-run; the lead included)
        loop = body[body.index("for (ObjectGuid guid : party)"):]
        self.assertIn("holders.commander = RealPlayer(h3::CommanderGuid(guid));", loop)
        self.assertIn("holders.master = RealPlayer(BotMgr::Instance().MasterOf(guid));", loop)
        self.assertLess(loop.index("ai::RestJunkPlayersBot(holders)"), loop.index("ai::ClearRunRestJunk("))
        self.assertIn("!guid.IsEmpty() && !BotMgr::Instance().IsBot(guid)", function_body(HOST, "bool RealPlayer("))

    def test_a_trade_the_bot_offered_is_noted_too(self):
        accept = function_body(RPG, "inline void AcceptTrade(Player* bot)")
        self.assertLess(accept.index("tbhost::playergiven::NoteTradeOffer(bot);"), accept.index("HandleAcceptTradeOpcode("))

    def test_an_item_a_player_traded_or_mailed_is_noted_and_kept(self):
        self.assertRegex(function_body(LOOT, "RestJunkCandidate BuildRestJunkCandidate("),
                         r"PlayerGivenItems::Has\(uint32\(bot->GetGUID\(\)\.GetCounter\(\)\), item->GetEntry\(\),\s*uint32\(item->GetGUID\(\)\.GetCounter\(\)\)\)")
        for source in (TRADE, CRAFT, ENCHANT):
            note = source.index("playergiven::NoteTradeOffer(bot);")
            self.assertLess(note, source.index("HandleAcceptTradeOpcode(accept)", note))
            self.assertEqual(source.count("HandleAcceptTradeOpcode("), source.count("playergiven::NoteTradeOffer(bot);"))
        take = function_body(TOWN, "bool TakeMailItem(")
        self.assertLess(take.index("playergiven::Note(bot, it);"), take.index("HandleMailTakeItem(packet)"))
        self.assertIn("MAIL_NORMAL", take)
        helper = read("forever/src/host/TbPlayerGiven.h")
        offer = function_body(helper, "inline void NoteTradeOffer(")
        self.assertIn("BotMgr::Instance().IsBot(trader->GetGUID())", offer)
        self.assertIn("TRADE_SLOT_TRADED_COUNT", offer)
        # a given stack can merge into one the bot holds: those are noted too
        note = function_body(helper, "inline void Note(Player* bot, Item* item)")
        self.assertIn("held->GetEntry() == item->GetEntry()", note)
        self.assertIn("PlayerGivenItems::Add(botLow, item->GetEntry(),", note)

    def test_policy_keeps_grey_only_and_the_start_keep_list(self):
        self.assertIn("if (c.base.quality != 0)", POLICY)
        self.assertIn("return IsRunBagReliefEligible(c.base, false, protectedIds, protectedCount);", POLICY)
        self.assertIn("kRestJunkFreeSlotsFloor = 8", POLICY)
        # the run start's own sweep is untouched: it still selects white trash and gear through SelectRunBagRoom
        self.assertIn("ai::SelectRunBagRoom(", TB_RUN)
        self.assertEqual(TB_RUN.count("ai::DestroyRunBagPicks("), 1)


if __name__ == "__main__":
    unittest.main()
