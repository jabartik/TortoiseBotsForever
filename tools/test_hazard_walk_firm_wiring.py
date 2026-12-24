#!/usr/bin/env python3
"""The wiring of TortoiseBots.Run.HazardWalkOutFirm (#1265): the run's walk out of a ground effect moves the bot itself.

The rule is DungeonRun::HazardFirmJudge / HazardFirmTick (tools/test_dungeon_run_policy.cpp).
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def text(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


class HazardWalkFirmWiring(unittest.TestCase):
    def test_key_is_read_and_listed(self):
        self.assertIn('"TortoiseBots.Run.HazardWalkOutFirm", defaults.hazardWalkOutFirm',
                      text("forever/src/host/run/TbRunTuning.cpp"))
        self.assertIn("\nTortoiseBots.Run.HazardWalkOutFirm = 1\n", text("forever/conf/tortoisebots.conf.dist"))

    def test_walk_order_of_the_run_is_marked(self):
        orders = text("forever/src/host/run/TbRunOrders.cpp")
        self.assertIn("order == walkRun->hazardWalkOrder", orders)
        self.assertIn("batch.Back().precisePoint = true;\n        batch.Back().hazardFirm = walkRun->hazardWalkFirm;", orders)
        self.assertIn("order.hazardFirm = spec.hazardFirm;", text("forever/src/host/TbOrders.cpp"))

    def test_second_order_stops_what_holds_him_before_the_move(self):
        orders = text("forever/src/host/TbOrders.cpp")
        block = orders[orders.index("if (staying && o.fromRun && o.precisePoint"):]
        block = block[:block.index("MovePointCompat(") + 40]
        for part in ("if (o.hazardFirm)", "InterruptNonMeleeSpells(false)", "SPELL_AURA_FEIGN_DEATH",
                     "UNIT_STAND_STATE_STAND"):
            self.assertIn(part, block)

    def test_facts_name_the_hold_and_skip_the_tried_landing(self):
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("m.hazardHold = HazardHoldOf(memberAi, bot);", facts)
        self.assertIn("return Hold::UrgentHeal;", facts)
        self.assertIn("scan.points[i].floorOk = false;", facts)
        self.assertIn("c.rec->run.hazardFirm.find(e.name)", facts)

    def test_rule_runs_before_the_ordinary_walk_out(self):
        policy = text("runtime/DungeonRunPolicy.h")
        tick = policy[policy.index("inline bool HazardWalkOutTick("):]
        self.assertLess(tick.index("Tuning().hazardWalkOutFirm && !r.hazardRestGaveUp && HazardFirmTick"),
                        tick.index("const MemberFact* pick = nullptr;"))

    def test_no_flee_walks_through_a_cloud(self):
        """The mage of 2026-12-24: "flee from area" ran him back through the cloud his step-out had left."""
        moves = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        self.assertIn("return AoeWalkCrosses(clouds, bot->GetPositionX()", moves)
        flee = moves[moves.index("bool MovementAction::Flee(Unit *target)"):moves.index("void MovementAction::ClearIdleState()")]
        # the member it runs to, the manager's spot, the lead's trail and the step away
        for spot in ("fleeTarget->GetPositionX(), fleeTarget->GetPositionY()))", "FleeCrossesCloud(ai, bot, rx, ry))",
                     "FleeCrossesCloud(ai, bot, point.x, point.y))", "FleeCrossesCloud(ai, bot, cand.getX(), cand.getY()))"):
            self.assertIn(spot, flee)


if __name__ == "__main__":
    unittest.main()
