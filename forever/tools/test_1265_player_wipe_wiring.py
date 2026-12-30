#!/usr/bin/env python3
"""#1265: a player's party wipes and the run is gone. The rules are pure (cmd_binding_life_check.cpp, test_run_stop_policy.cpp,
test_dungeon_run_policy.cpp); these pin the glue that only builds against the core, and that a bot-led run with a parked
commander (outside the party, no real player in it) is left as it was."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


class PlayerWipeWiring(unittest.TestCase):
    def test_only_an_in_party_binding_with_a_live_run_holds_the_lead(self):
        binding = text("forever/src/host/cmd/TbCmdBinding.cpp")
        facts = binding[binding.index("L::Facts FactsFor("):binding.index("return facts;", binding.index("L::Facts FactsFor("))]
        self.assertIn("(m.flags & L::FlagInParty) && run::PlayerRunHolds(lead->GetGUID(), commander)", facts)
        self.assertIn("m.leadDeadSinceMs = NowMs();", facts)  # the grace starts when the run ends
        run = text("forever/src/host/run/TbRun.cpp")
        holds = run[run.index("bool PlayerRunHolds("):]
        holds = holds[:holds.index("\n}\n")]
        self.assertIn("!Ended(*rec)", holds)
        self.assertIn("rec->commander == player || rec->bindingPlayer == player", holds)
        # a player-led run is keyed by its tank, which need not be the binding's lead
        self.assertIn("for (RunRec* other : All())", holds)
        self.assertIn("!Ended(*other) && other->commander == player", holds)

    def test_a_players_run_pauses_on_a_long_dead_lead_and_a_bot_party_does_not(self):
        run = text("forever/src/host/run/TbRun.cpp")
        at = run.index("stoppolicy::DeadLeadPauseDue(")
        pause = run[at:run.index("return;", at)]
        self.assertIn("IsPlayerLed(rec) || !facts.players.empty()", pause)  # no real player, no pause
        self.assertIn('PauseWith(rec, "lead-dead");', pause)
        self.assertIn("rec.leadWatch.deadMs = 0;", pause)

    def test_the_glue_releases_the_held_body_only_for_a_players_party(self):
        orders = text("forever/src/host/run/TbRunOrders.cpp")
        held = orders[orders.index("bool RezBodyHeldByRun("):]
        self.assertIn("ctx.runRec->run.heldBodiesRelease", held[:held.index("\n}\n")])
        # a bot's raise beside the pack is still declined; a player's is taken
        accept = text("forever/src/host/TbOrders.cpp")
        self.assertIn("bool const held = heldRec && BotMgr::Instance().IsBot(offerer->GetGUID()) &&", accept)
        self.assertIn("p.canResurrect = h3::MemberKnowsOocResurrection(bot);", text("forever/src/host/run/TbRunFacts.cpp"))

    def test_the_run_tells_the_player_at_every_event(self):
        run = text("forever/src/host/run/TbRun.cpp")
        tell = run[run.index("void TellPlayer("):]
        tell = tell[:tell.index("\n}\n")]
        self.assertIn("playerwait::TellTarget(IsPlayerLed(rec), rec.commander.GetCounter(), rec.bindingPlayerInParty", tell)
        self.assertIn("SendSysMessage(", tell)
        for call in ("playerwait::Told::Death", "playerwait::Told::Wipe", "playerwait::Told::Pause", "playerwait::Told::End"):
            self.assertIn(call, run)
        self.assertIn("if (!playerwait::PauseIsHisOwn(rec.pauseCode))", run)

    def test_the_revive_refusals_say_whose_fight_or_run_it_is(self):
        cmd = text("forever/src/host/player/TbPlayerCmd.cpp")
        self.assertIn("text = verdict == Verdict::InRun ? ReviveInRunText(bot->GetName())", cmd)
        self.assertIn("ReviveCombatText(live.callerInCombat, args.all ? std::string(\"all\") : bot->GetName())", cmd)
        self.assertIn('code == "in-run" || code == "in-combat" ? " - " + text', cmd)

    def test_the_backstop_releases_in_a_players_own_party_by_the_engine_action(self):
        mgr = text("forever/src/TbBotMgr.cpp")
        backstop = mgr[mgr.index("void BotMgr::DeadBackstop("):]
        backstop = backstop[:backstop.index("\n}\n")]
        self.assertIn("tbhost::PlayerPartyReleaseDue(", backstop)
        self.assertIn("IsBot(bot.master)", backstop)
        self.assertIn("member->IsAlive() && member->IsInCombat()", backstop)
        self.assertIn("IsEncounterInProgress()", backstop)
        self.assertIn("bot.partyQuietMs = fights ? 0 : bot.partyQuietMs + ThinkIntervalMs;", backstop)
        self.assertIn("facts.raid = map->IsRaid();", backstop)
        self.assertIn('ai->DoSpecificAction("release", Event("tb order", std::string(), master), true);', backstop)
        # the guards that exist stay in front of it
        self.assertLess(backstop.index("RunReleaseHold::HeldByRun(me)"), backstop.index('DoSpecificAction("release"'))


if __name__ == "__main__":
    unittest.main()
