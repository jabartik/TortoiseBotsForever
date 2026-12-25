#!/usr/bin/env python3
"""Wiring checks for TortoiseBots.Run.HoldClearOfIdle: the released stand fight stays clear of idle packs.

Pure rules: tools/test_idle_clear_policy.cpp. This file pins the two places that act on them (the start of a reach, the
tank's enemy in reach), the way out, the key and the raid exclusion.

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
        rule = body(REACH, "bool ai::IdleClearReachHeld(")
        self.assertLess(rule.index("TortoiseBots::run::IdleClearOfMember("), rule.index("GetAiObjectContext()"))
        due = body(REACH, "bool ai::IdleClearEngageDue(")
        self.assertLess(due.index("TortoiseBots::run::IdleClearOfMember("), due.index("GetVictim()"))

    def test_the_rule_is_the_runs_after_the_release_and_off_in_raids(self):
        tick = body("runtime/DungeonRunPolicy.h", "inline void StandTankHoldTick(")
        self.assertIn("r.standIdleClear = Tuning().holdClearOfIdle && !f.raid.on;", tick)
        now = body("runtime/DungeonRunPolicy.h", "TB_RUN_FN bool StandIdleClearNow(const Run& r)")
        self.assertIn("r.standIdleClear && r.standHoldReleased && r.standHoldStep == r.step", now)

    def test_only_the_start_of_a_reach_is_held(self):
        actions = text("ai/playerbot/strategy/actions/ReachTargetActions.h")
        self.assertIn("if (!isFriend && IdleClearReachHeld(ai, bot, target,", actions)
        self.assertIn("IdleClearReachStopYd(range, inLos, sPlayerbotAIConfig.contactDistance))", actions)
        self.assertLess(actions.index("IdleClearReachHeld(ai, bot, target,"),
                        actions.index("MoveIntoRange(target, chaseDist)"))
        rule = body(REACH, "bool ai::IdleClearReachHeld(")
        for needle in ("IdleClearRoleHeld(", "ai::IdleClearWalkEnd(", "ai::IdleClearEndHeld(end, packs",
                       "IdleClearHurtsHealer(bot, target)", "StandPullPlayerOrdered(ai, target)",
                       "ai::FormationPackSeen(bot, end.x, end.y, end.z, pack)"):
            self.assertIn(needle, rule)
        # A running walk is left alone: the rule ends no motion.
        for banned in ("StopMoving", "MoveIdle", "Clear()"):
            self.assertNotIn(banned, rule)
        for untouched in ("bool ai::LedgeHoldReachHeld(", "void ai::LedgeHoldNet(PlayerbotAI* ai, Player* bot)",
                          "void ai::LedgeHoldSupervise("):
            self.assertNotIn("IdleClear", body(REACH, untouched))

    def test_the_way_out_is_kept_once_a_fight_on_the_lead(self):
        rule = body(REACH, "bool ai::IdleClearReachHeld(")
        self.assertIn("GetAI(lead)", rule)
        order = [rule.index(n) for n in ("run.fight != fight", "run.stall.off", "IdleClearPartyInReach(ai, bot, health)",
                                         "ai::IdleClearStallTick(run.stall, inReach, health,")]
        self.assertEqual(order, sorted(order))

    def test_the_tank_takes_an_enemy_in_reach(self):
        supervise = body(ORDERS, "void SuperviseIdleClear(Player* bot, PlayerbotAI* ai)")
        order = [supervise.index(n) for n in ("ai::IdleClearEngageDue(", "PickPartyAttackersForLead(",
                                              "bot->IsWithinMeleeRange(pick.unit)", "EngagePartyAttackerForLead(")]
        self.assertEqual(order, sorted(order))
        self.assertIn("SuperviseIdleClear(bot, ai);", body(ORDERS, "void BeforeEngineTick("))


if __name__ == "__main__":
    unittest.main()
