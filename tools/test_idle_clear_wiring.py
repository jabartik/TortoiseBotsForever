#!/usr/bin/env python3
"""Wiring checks for TortoiseBots.Run.HoldClearOfIdle: the released stand fight stays clear of idle packs.

Pure rules: tools/test_idle_clear_policy.cpp. This file pins the four places that act on them (the reach and chase hold,
the net on the walk under way, the call-back walk, the tank's enemy in reach), the key and the raid exclusion.

    python3 -m unittest tools/test_idle_clear_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.HoldClearOfIdle"
REACH = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
ORDERS = "forever/src/host/TbOrders.cpp"


def text(rel):
    return (ROOT / rel).read_text()


def body(rel, head):
    src = text(rel)
    start = src.index(head)
    i = src.index("{", start + len(head) - 1)
    depth = 0
    for j in range(i, len(src)):
        depth += (src[j] == "{") - (src[j] == "}")
        if depth == 0:
            return src[i:j + 1]
    raise AssertionError("unbalanced braces after " + head)


class IdleClearWiring(unittest.TestCase):
    def test_the_key_ships_off_and_is_documented(self):
        self.assertRegex(text("forever/conf/tortoisebots.conf.dist"), rf"(?m)^{re.escape(KEY)} = 0$")
        self.assertIn(f"| `{KEY}` | `0` |", text("docs/server/configuration.md"))
        self.assertIn(f'holdClearOfIdle = sConfigMgr->GetBoolDefault("{KEY}", false);', text("forever/src/host/run/TbRunTuning.cpp"))
        self.assertIn("bool holdClearOfIdle = false;", text("runtime/DungeonRunTuning.h"))

    def test_the_key_off_returns_before_any_run_is_read(self):
        read = body("forever/src/host/run/TbRun.cpp", "bool IdleClearOfMember(Player* member,")
        self.assertLess(read.index("!tuning::HoldClearOfIdleOn()"), read.index("RunOfBot(member)"))
        mine = body(REACH, "bool IdleClearReadOf(PlayerbotAI* ai, Player* bot, IdleClearRead& read)")
        self.assertLess(mine.index("TortoiseBots::run::IdleClearOfMember("), mine.index("GetAiObjectContext()"))

    def test_the_rule_is_the_runs_after_the_release_and_off_in_raids(self):
        tick = body("runtime/DungeonRunPolicy.h", "inline void StandTankHoldTick(")
        self.assertIn("r.standIdleClear = Tuning().holdClearOfIdle && !f.raid.on;", tick)
        point = body("runtime/DungeonRunPolicy.h", "TB_RUN_FN const PlanStep* StandIdleClearPoint(const Run& r)")
        self.assertIn("r.standIdleClear && r.standHoldReleased && r.standHoldStep == r.step", point)

    def test_site_one_the_reach_and_chase_hold(self):
        held = body(REACH, "bool ai::LedgeHoldReachHeld(")
        self.assertLess(held.index("IdleClearReachHeld(ai, bot, target)"), held.index("mm.MoveIdle()"))
        rule = body(REACH, "bool ai::IdleClearReachHeld(")
        for needle in ("IsFriendlyTo(bot, target)", "ai::IdleClearRouteHeld(", "IdleClearHurtsHealer(bot, target)",
                       "StandPullPlayerOrdered(ai, target)"):
            self.assertIn(needle, rule)

    def test_site_two_the_net_stops_the_walk_under_way(self):
        net = body(REACH, "void ai::LedgeHoldNet(PlayerbotAI* ai, Player* bot)")
        self.assertLess(net.index("IdleClearReadOf(ai, bot, idle)"), net.index("ai::IdleClearRouteHeld(walk, idle.packs"))
        self.assertLess(net.index("ai::IdleClearRouteHeld(walk"), net.index("bot->StopMoving()"))
        self.assertIn("!IdleClearCriticalPatient(bot)", net)

    def test_site_three_and_four_the_call_back_and_the_enemy_in_reach(self):
        call = body(REACH, "bool ai::IdleClearCallBack(")
        self.assertLess(call.index("ai::IdleClearCallsBack(call)"), call.index("ai::IdleClearRouteHeld(route"))
        supervise = body(ORDERS, "void SuperviseIdleClear(Player* bot, PlayerbotAI* ai)")
        order = [supervise.index(n) for n in ("ai::IdleClearCallBack(", "PartyWalkAllowed(", "MovePointCompat(",
                                              "ai::IdleClearEngageDue(", "PickPartyAttackersForLead(",
                                              "bot->IsWithinMeleeRange(pick.unit)", "EngagePartyAttackerForLead(")]
        self.assertEqual(order, sorted(order))
        tick = body(ORDERS, "void BeforeEngineTick(")
        self.assertLess(tick.index("ai::LedgeHoldNet(ai, bot);"), tick.index("SuperviseIdleClear(bot, ai);"))


if __name__ == "__main__":
    unittest.main()
