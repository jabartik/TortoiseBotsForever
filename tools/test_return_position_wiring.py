#!/usr/bin/env python3
"""The run's stored "return" position (ReturnPositionPolicy.h): a stale return from an earlier fight or step must not walk a bot off the
place the run gave him. Pure rules: tools/test_return_position_policy.cpp. This file pins the host glue and the AI rule it reads:
a run order replaces it, step change/wipe/release/run end and the arrival after its fight clear it, and a player's own bot outside a
run keeps it.

Run: python3 tools/test_return_position_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def body(text, head, end="\n}\n"):
    start = text.index(head)
    return text[start:text.index(end, start)]


class ReturnPositionWiring(unittest.TestCase):
    def setUp(self):
        self.policy = read("ai/playerbot/policy/dungeon/ReturnPositionPolicy.h")
        self.orders = read("forever/src/host/TbOrders.cpp")
        self.api = read("forever/src/host/TbOrdersApi.h")
        self.run = read("forever/src/host/run/TbRun.cpp")
        self.run_orders = read("forever/src/host/run/TbRunOrders.cpp")

    def test_policy_keeps_a_players_return_and_clears_or_replaces_a_runs(self):
        fate = body(self.policy, "inline ReturnPositionFate ReturnPositionFateFor(")
        self.assertIn("if (!inRun)\n            return ReturnPositionFate::Keep;", fate)
        for event in ("RunMove", "RunStay", "RunStand"):
            self.assertIn(f"ReturnPositionEvent::{event}", fate)
        self.assertIn("return ReturnPositionFate::Replace;", fate)
        self.assertIn("return ReturnPositionFate::Clear;", fate)
        arrival = body(self.policy, "inline bool ReturnPositionClearedOnArrival(")
        self.assertIn("return inRun && !inCombat && arrived;", arrival)

    def test_host_helpers_are_declared_and_apply_the_policy(self):
        self.assertIn("void ApplyReturnPositionEvent(Player* bot, bool inRun, ai::ReturnPositionEvent event", self.api)
        self.assertIn("void SyncRunReturnToStay(Player* bot);", self.api)
        self.assertIn('#include "playerbot/policy/dungeon/ReturnPositionPolicy.h"', self.orders)
        apply = body(self.orders, "void ApplyReturnPositionEvent(Player* bot, bool inRun")
        self.assertIn("ai::ReturnPositionFateFor(inRun, event)", apply)
        self.assertIn('positions["return"].Reset();', apply)
        self.assertIn("place.Set(x, y, z, map);", apply)
        sync = body(self.orders, "void SyncRunReturnToStay(Player* bot)")
        self.assertIn("ai::ReturnPositionEvent::RunStay", sync)
        self.assertIn('positions["stay"]', sync)

    def test_run_orders_replace_the_old_return(self):
        stay = body(self.orders, 'if (o.verb == "stay")', "\n    if (o.verb == \"come\"")
        self.assertIn("if (stayed && o.fromRun)\n            SyncRunReturnToStay(bot);", stay)
        come = body(self.orders, 'if (o.verb == "come")', "\n    if (o.verb == \"attack\"")
        self.assertIn("if (o.fromRun)\n            ApplyReturnPositionEvent(bot, true, ai::ReturnPositionEvent::RunMove, o.x, o.y, o.z, o.map);", come)
        direct = body(self.orders, 'if (o.verb == "move-direct")', "\n    if (o.verb == \"pullback\"")
        self.assertIn("if (o.fromRun)\n            ApplyReturnPositionEvent(bot, true, ai::ReturnPositionEvent::RunMove, o.x, o.y, o.z, o.map);", direct)
        self.assertIn("if (stayed && o.fromRun)\n                    SyncRunReturnToStay(bot);", direct)
        pullback = body(self.orders, 'if (o.verb == "pullback")', "\n    if (o.verb == \"focus\"")
        self.assertIn("if (o.fromRun)\n            SyncRunReturnToStay(bot);", pullback)

    def test_host_holds_replace_and_arrival_clears(self):
        supervise = body(self.orders, "void SuperviseRunReturnPosition(Player* bot, PlayerbotAI* ai)")
        self.assertIn("run::RunRec* const rec = RunOf(bot);", supervise)
        self.assertIn("bool const inRun = rec && !run::Ended(*rec) && !rec->stopped;", supervise)
        self.assertIn("ai::ReturnPositionClearedOnArrival(inRun, bot->IsInCombat(), arrived)", supervise)
        self.assertIn("ai::ReturnPositionEvent::FightEndedArrived", supervise)
        self.assertIn("TortoiseBots::StayPointReached(", supervise)
        tick = body(self.orders, "void BeforeEngineTick(Player* bot, PlayerbotAI* ai)")
        self.assertIn("SuperviseRunReturnPosition(bot, ai);", tick)
        stand_return = body(self.orders, "void SuperviseStandReturnHold(Player* bot, PlayerbotAI* ai)")
        self.assertIn("SyncRunReturnToStay(bot);", stand_return)

    def test_run_lifecycle_clears_every_party_member(self):
        self.assertIn('#include "playerbot/policy/dungeon/ReturnPositionPolicy.h"', self.run)
        clear = body(self.run, "void ClearRunReturnPositions(RunRec& rec, ai::ReturnPositionEvent event)")
        self.assertIn("for (ObjectGuid guid : PartyAsItStands(rec))", clear)
        self.assertIn("h3::ApplyReturnPositionEvent(bot, true, event);", clear)
        self.assertIn("ClearRunReturnPositions(rec, ai::ReturnPositionEvent::StepChange);", self.run)
        self.assertGreaterEqual(self.run.count("ClearRunReturnPositions(rec, ai::ReturnPositionEvent::StepChange);"), 2)
        self.assertGreaterEqual(self.run.count("ClearRunReturnPositions(rec, ai::ReturnPositionEvent::Wipe);"), 2)
        release = body(self.run, "uint32 ReleaseParty(RunRec& rec, uint32 nowMs, bool skipStay)\n{")
        self.assertIn("ClearRunReturnPositions(rec, ai::ReturnPositionEvent::Release);", release)
        self.assertLess(release.index("StayParty(rec, skipStay)"), release.index("ClearRunReturnPositions(rec, ai::ReturnPositionEvent::Release);"))
        stay_party = body(self.run, "uint32 StayParty(RunRec const& rec, bool heldOnly)\n{")
        self.assertIn('std::string("release")', stay_party)
        shortcuts = read("ai/playerbot/strategy/actions/ChatShortcutActions.cpp")
        stay = body(shortcuts, "bool StayChatShortcutAction::Execute(Event& event)\n{")
        self.assertLess(stay.index('SetPosition(bot, "stay");'), stay.index("ResetPosition()"))
        self.assertIn('event.GetParam() == "release"', stay)
        self.assertIn("h3::ApplyReturnPositionEvent(bot, true, ai::ReturnPositionEvent::Release);", body(self.run, "void ReleaseMember("))
        self.assertIn("ClearRunReturnPositions(rec, ai::ReturnPositionEvent::RunEnd);", body(self.run, "uint32 Finish("))

    def test_run_teleports_replace_the_old_return_with_the_landing(self):
        self.assertIn('#include "playerbot/policy/dungeon/ReturnPositionPolicy.h"', self.run_orders)
        self.assertGreaterEqual(self.run_orders.count("h3::ApplyReturnPositionEvent("), 3)
        # RunMove replaces: every teleport must pass the landing, never the default (0, 0, 0, map 0).
        self.assertEqual(self.run_orders.count("ai::ReturnPositionEvent::RunMove, p.x, p.y, ground + 0.5f"), 2)
        self.assertIn("ai::ReturnPositionEvent::RunMove, bot->GetPositionX(), bot->GetPositionY(),", self.run_orders)

    def test_changelog_names_the_player_visible_fix(self):
        log = read("CHANGELOG.md")
        self.assertIn("no longer walks back to a place left over from an earlier fight", log)


if __name__ == "__main__":
    unittest.main()
