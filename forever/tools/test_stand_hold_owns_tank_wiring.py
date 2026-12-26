#!/usr/bin/env python3
"""Wiring pins for TortoiseBots.Run.StandHoldOwnsTank: the run's `focus` leaves out a lead bot the stand hold walks back.

`focus` ends a bot's `stay`, and it goes to every bot, so the policy's own vetoes are not enough: DoFocus (the host's
order code, which no policy test compiles) must skip the lead bot, for a run's own order alone, and still send the rest.

Run: python3 -m unittest forever/tools/test_stand_hold_owns_tank_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
ORDERS = (ROOT / "forever" / "src" / "host" / "run" / "TbRunOrders.cpp").read_text()
POLICY = (ROOT / "runtime" / "DungeonRunPolicy.h").read_text()
API = (ROOT / "runtime" / "DungeonRunApi.gen.h").read_text()
LOADER = (ROOT / "forever" / "src" / "host" / "run" / "TbRunTuning.cpp").read_text()


def body(signature):
    start = ORDERS.index(signature)
    return ORDERS[start:ORDERS.index("\n}\n", start)]


def focus_body():
    return body("OrderAnswer DoFocus(")


class StandHoldOwnsTankWiringTest(unittest.TestCase):
    def test_the_lead_is_left_out_only_of_a_runs_own_focus_while_the_hold_owns_him(self):
        body = focus_body()
        self.assertIn("bool const tankWalksBack = ctx.fromRun && ctx.runRec && "
                      "DungeonRun::StandHoldOwnsTankNow(ctx.runRec->run);", body)
        self.assertRegex(body, r"if \(tankWalksBack && bot == party\.lead\)\s*\{\s*leftOut = true;\s*continue;")

    def test_the_others_still_get_it_and_a_lone_lead_is_accepted_with_the_skull_set(self):
        body = focus_body()
        self.assertLess(body.index("leftOut = true;"), body.index('batch.Add(bot, "focus", true, false);'))
        lone = body[body.index("if (batch.items.empty() && leftOut)"):]
        self.assertLess(lone.index("SetPersistentSkull(ctx, party, target);"),
                        lone.index('return Accept(OrderAnswer(), "party", 0);'))
        self.assertLess(body.index("if (batch.items.empty() && leftOut)"), body.index('Refuse("failed"'))

    def test_a_party_wide_attack_of_the_run_leaves_him_out_a_named_one_does_not(self):
        attack = body("OrderAnswer DoAttack(")
        party_wide = attack[attack.index("if (!named)\n        {"):attack.index('batch.Add(bot, "attack"')]
        self.assertIn("if (ctx.fromRun && ctx.runRec && bot == party.lead && "
                      "DungeonRun::StandHoldOwnsTankNow(ctx.runRec->run))\n                continue;", party_wide)
        self.assertEqual(attack.count("StandHoldOwnsTankNow"), 1)

    def test_the_runs_follow_leaves_his_return_point_alone_and_is_accepted_with_nobody_left(self):
        self.assertIn("bool const tankWalksBack = botLed && ctx.runRec && "
                      "DungeonRun::StandHoldOwnsTankNow(ctx.runRec->run);", ORDERS)
        self.assertIn("run::RunFollowVerb(botLed, bot == party.lead, tankWalksBack)", ORDERS)
        party_wide = body("OrderAnswer DoPartyWide(")
        self.assertRegex(party_wide, r"if \(verb\.empty\(\)\)\s*\{\s*leftOut = true;\s*continue;")
        self.assertIn('if (batch.items.empty() && leftOut)\n        return Accept(OrderAnswer(), "party", 0);', party_wide)

    def test_the_condition_is_the_live_hold_and_the_key_reaches_it(self):
        self.assertIn("return r.standHoldOwnsTank && StandTankHoldKeeps(r);", POLICY)
        self.assertIn("r.standHoldOwnsTank = Tuning().standHoldOwnsTank && f.leadIsTank && !f.raid.on && !InEvent(r);", POLICY)
        self.assertIn("r.standHoldOwnsTank = false; // arrived", POLICY)
        self.assertIn("bool StandHoldOwnsTankNow(const Run& r);", API)
        self.assertIn('sConfigMgr->GetBoolDefault("TortoiseBots.Run.StandHoldOwnsTank", defaults.standHoldOwnsTank, true)', LOADER)


if __name__ == "__main__":
    unittest.main()
