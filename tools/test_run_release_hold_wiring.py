"""A dead run bot waits at its body: the playerbot gate (SM-REVIVE-PATH-2026-10-23 fix 3).

The pure verdict (RunReleaseHold::Decide, HeldByRun with and without a query)
is tested in tools/test_run_release_hold_policy.cpp; this pins where the
auto release (ai/playerbot/strategy/actions/ReleaseSpiritAction.h) obeys it,
since that file only builds against the core:
- AutoReleaseSpiritAction::isUseful asks Decide with the bot's lease, the
  registered run query and the crew's rezzer and combat reads, after the
  ghost check and before every stock rule (group, master, distance);
- Wait returns false, Release returns true, Stock falls through to the stock
  rules, so a bot whose run is over releases as before;
- the seam is header-only and does nothing until a run leader registers its
  query, so the module without the run leader keeps the old gate.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ACTION = (ROOT / "ai/playerbot/strategy/actions/ReleaseSpiritAction.h").read_text()
SEAM = (ROOT / "runtime/RunReleaseHold.h").read_text()
REVIVE = (ROOT / "ai/playerbot/strategy/actions/ReviveFromCorpseAction.cpp").read_text()
BOTMGR = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
RUN = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
ATTACKERS = (ROOT / "ai/playerbot/strategy/values/AttackersValue.cpp").read_text()


def body(text, start, end):
    i = text.index(start)
    j = text.index(end, i + len(start))
    return text[i:j]


class RunReleaseHoldWiringTest(unittest.TestCase):
    def setUp(self):
        auto = body(ACTION, "class AutoReleaseSpiritAction", "class CorpseRunAction")
        self.useful = body(auto, "virtual bool isUseful() override", "\n        }\n")

    def test_the_gate_asks_the_verdict_before_the_stock_rules(self):
        u = self.useful
        self.assertIn('#include "runtime/RunReleaseHold.h"', ACTION)
        gate = u.index("TortoiseBots::RunReleaseHold::Decide(")
        # slice 4 (P4): the ghost-flag read goes through the both-core helper (Turtle: the same HasFlag call); the gate still comes after it
        self.assertLess(u.index("if (bot->HasPlayerFlag(PLAYER_FLAGS_GHOST))"), gate)
        for stock in ("if (!bot->GetGroup())", "if (!ai->GetGroupMaster())", "if (!ai->HasActivePlayerMaster())",
                      'AI_VALUE2(float, "distance", "master target")'):
            self.assertLess(gate, u.index(stock), stock)
        call = body(u, "TortoiseBots::RunReleaseHold::Decide(", ";")
        self.assertIn("BotActivityLeaseManager::Instance().GetActivity(bot->GetGUID().GetCounter())", call)
        self.assertIn("TortoiseBots::RunReleaseHold::HeldByRun(bot)", call)
        self.assertIn("DungeonCrewHasLivingResurrecter()", u)
        self.assertIn("DungeonCrewInCombat()", u)
        self.assertIn("livingRezzer", call)
        self.assertIn("crewCombat", call)
        self.assertIn("playerLed", call)
        self.assertIn("deadMs", call)
        self.assertIn("raiserOnWay", call)

    def test_a_complete_wipe_releases_over_a_released_raiser_until_the_player_asks_for_it(self):
        decide = body(SEAM, "inline AutoRelease Decide(", "\n}\n")
        self.assertIn("wipeComplete && !playerComing && (playerReleased || wipeMs >= kPlayerWipeWaitMs)", decide)
        self.assertIn("wipeComplete", self.useful)
        self.assertIn("playerReleased", self.useful)
        self.assertIn("playerComing", self.useful)
        self.assertIn("allGroupDead", self.useful)
        self.assertIn("PartyPlayerComingToRaise()", self.useful)

    def test_the_wipe_clock_runs_for_a_dead_player_body_no_one_can_raise(self):
        tick = body(SEAM, "struct WipeClock", "\n};\n")
        self.assertIn("playerIsBody && !crewCanCastNow && !crewInCombat", tick)
        self.assertIn("complete = true", tick)
        self.assertIn("wipeClock_.Tick(nowMs, allGroupDead, playerIsBody, crewCanCastNow, crewCombat)", self.useful)
        self.assertIn("wipeComplete = wipeClock_.Complete()", self.useful)
        self.assertIn("wipeClock_.Reset()", ACTION)
        decide = body(SEAM, "inline AutoRelease Decide(", "\n}\n")
        self.assertIn("if (playerLedParty && playerIsBody && !crewInCombat && !playerComing && wipeMs >= kPlayerWipeWaitMs)", decide)

    def test_the_verdicts_map_to_wait_release_and_fall_through(self):
        u = self.useful
        self.assertIn("if (verdict == TortoiseBots::RunReleaseHold::AutoRelease::Wait)\n                return false;", u)
        self.assertIn("if (verdict == TortoiseBots::RunReleaseHold::AutoRelease::Release)\n"
            "                return !castHolds();", u)
        # The old Dungeon-lease line is gone (Decide holds it now), so there is one gate only.
        self.assertNotIn("== TortoiseBots::BotActivity::Dungeon)\n                return !DungeonCrewHasLivingResurrecter()", u)

    def test_the_seam_does_nothing_until_registered(self):
        self.assertIn("static Query query = nullptr;", SEAM)
        self.assertIn("return bot && query && query(bot);", body(SEAM, "inline bool HeldByRun(", "}"))
        decide = body(SEAM, "inline AutoRelease Decide(", "\n}\n")
        self.assertIn("lease == BotActivity::PlayerMaster && heldByRun", decide)

    def test_player_master_on_the_instance_map_asks_for_a_rezzer(self):
        # #1272: no longer a blind "return false"; the bot waits only while someone alive on the map can resurrect.
        # R2: and with nobody able to raise and no fight, a dead player's body holds the crew up to 60 s.
        u = self.useful
        self.assertIn("return TortoiseBots::RunReleaseHold::PlayerMasterInstanceRelease(livingRezzer, crewCombat, playerIsBody, wipeMs, playerComing) ==", u)
        self.assertNotIn("(bot->GetMap()->IsRaid() || bot->GetMap()->IsDungeon()))\n                return false;", u)
        pm = body(SEAM, "inline AutoRelease PlayerMasterInstanceRelease(", "\n}\n")
        self.assertIn("if (playerIsBody && !crewInCombat && !playerComing && wipeMs >= kPlayerWipeWaitMs)", pm)
        self.assertLess(pm.index("wipeMs >= kPlayerWipeWaitMs"), pm.index("if (livingRezzerOnMap || crewInCombat)"))
        self.assertIn("if (livingRezzerOnMap || crewInCombat)", pm)
        self.assertIn("return AutoRelease::Wait;", pm)
        self.assertIn("if (playerIsBody && wipeMs < kPlayerWipeWaitMs)", pm)
        self.assertIn("return AutoRelease::Release;", pm)

    def test_fresh_instance_falls_back_to_the_map_entrance_trigger(self):
        # #1272: a fresh instance has no entrance (only a saved lock restores one) and the host sets one only for a commanded
        # crew; a player-led party releases at the map's own entrance trigger, for that release only.
        fb = body(ACTION, "uint32 FallbackEntrance() const", "\n        }\n")
        self.assertIn("return MapEntranceFallbackDoor(bot);", fb)
        door = body(REVIVE, "uint32 ai::MapEntranceFallbackDoor(", "\n}\n")
        self.assertIn("sObjectMgr->GetMapEntranceTrigger(map->GetId())", door)
        self.assertIn("sObjectMgr->GetWorldSafeLoc(first->ID)", door)
        known = body(ACTION, "bool InstanceEntranceKnown() const", "\n        }\n")
        self.assertIn("|| FallbackEntrance() != 0", known)
        repop = body(ACTION, "static bool RepopRequest(", "\n        }\n")
        self.assertIn("if (!door)\n                door = MapEntranceFallbackDoor(", repop)
        self.assertIn("script->SetTemporaryEntranceLocation(door);", repop)
        self.assertIn("script->SetTemporaryEntranceLocation(0);", repop)

    def test_host_release_gates_count_the_fallback_door(self):
        # #1272 live: the addon `release` order and the commanded bounded wait read the host's ReleaseHasEntrance; without the
        # fallback it refused `no-entrance` in a fresh instance the engine could already release in.
        has = body(BOTMGR, "bool BotMgr::ReleaseHasEntrance(Player* bot) const", "\n}\n")
        self.assertIn("return ai::MapEntranceFallbackDoor(bot) != 0;", has)
        backstop = body(BOTMGR, "void BotMgr::DeadBackstop(Bot& bot, Player* me)", "\n}\n")
        self.assertIn("door = ai::MapEntranceFallbackDoor(me);", backstop)

    def test_the_entrance_hold_covers_the_releases_that_never_reach_decide(self):
        # #1265: the commanded bounded wait (a dead leader past 180 s) and the stale-corpse branch ask the same query.
        backstop = body(BOTMGR, "void BotMgr::DeadBackstop(Bot& bot, Player* me)", "\n}\n")
        self.assertLess(backstop.index("RunReleaseHold::HeldByRun(me)"), backstop.index("HandleRepopRequest("))
        stale = body(self.useful, "if (bot->GetCorpse())", "\n            }\n")
        self.assertIn("!TortoiseBots::RunReleaseHold::HeldByRun(bot) && !castHolds();", stale)
        # a player's own order is no auto release: nothing before the auto action asks the hold
        self.assertNotIn("HeldByRun", ACTION[:ACTION.index("class AutoReleaseSpiritAction")])

    def test_the_ledge_rule_asks_for_the_run_not_the_dead_bots_hold(self):
        # #1265: the hold's query answers for dead bots only; the ledge let-go is a living bot's question, behind its own key.
        ledge = body(ATTACKERS, "bool AttackersValue::RunnerLetGoAtLedge(", "\n}\n")
        self.assertIn("!TortoiseBots::DungeonRun::Tuning().ledgeLetGo || !TortoiseBots::run::BotInLiveRun(bot))", ledge)
        self.assertNotIn("HeldByRun", ledge)

    def test_a_paused_or_stopped_run_releases_as_before(self):
        live = body(RUN, "bool LiveRunMember(ObjectGuid bot, bool entranceHeld)", "\n}\n")
        self.assertIn("(!entranceHeld || (rec->run.state == DungeonRun::State::Running && rec->run.entranceWay)))", live)


if __name__ == "__main__":
    unittest.main()
