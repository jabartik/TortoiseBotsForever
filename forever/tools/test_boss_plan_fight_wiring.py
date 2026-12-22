#!/usr/bin/env python3
"""The boss plan's hooks in the fight code: each place that must ask the plan does, in the order the rules need."""
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as handle:
        return handle.read()


def body(text, start):
    """The function that starts at `start`, up to the first closing brace in column 0."""
    at = text.index(start)
    return text[at:text.index("\n}", at)]


class BossPlanFightWiring(unittest.TestCase):
    def test_dps_target_asks_after_the_hard_rules_and_before_the_explicit_target(self):
        source = read("ai/playerbot/strategy/values/DpsTargetValue.cpp")
        for value in ("Unit* DpsTargetValue::Calculate()", "Unit* DpsAoeTargetValue::Calculate()"):
            code = body(source, value)
            plan = code.index("bossplan::PickKill(ai, bot).unit")
            self.assertLess(code.index("GetFankrissDpsTarget(ai)"), plan)
            self.assertLess(plan, code.index("GetExplicitAttackTarget()"))
            self.assertLess(plan, code.index("CalculateFocus()"))

    def test_a_run_order_is_not_a_player_order(self):
        source = read("ai/playerbot/strategy/values/DpsTargetValue.cpp")
        self.assertIn('"automated attack target"', body(source, "bool ai::TargetOrderedByPlayer("))
        self.assertIn("bossplan::IsRunMark(", body(source, "bool ai::TargetMarkedByPlayer("))
        orders = read("forever/src/host/TbOrders.cpp")
        self.assertEqual(orders.count("bossplan::OverridesRunOrder("), 2)
        self.assertEqual(len(re.findall(r"o\.fromRun && bossplan::OverridesRunOrder\(", orders)), 2)
        run = read("forever/src/host/run/TbRunOrders.cpp")
        self.assertIn("bossplan::NoteMark(group, target->GetGUID(), ctx.fromRun);", run)
        cc = body(run, "OrderAnswer DoCc(")
        self.assertLess(cc.index("bossplan::NoteMark("), cc.index("h8::ApplyCcOrder("))

    def test_default_kill_first_rows_yield_to_the_plan(self):
        code = body(read("forever/src/slice/SliceBossTactics.cpp"), "Unit* FindBossKillFirst(")
        self.assertLess(code.index("bossplan::PickKill(ai,bot)"), code.index("Ordered(ai)"))
        self.assertIn("plan.playerOrder || Ordered(ai)", code)

    def test_every_cast_gate_asks_about_area_spells(self):
        spells = read("ai/playerbot/PlayerbotAISpells.cpp")
        self.assertEqual(spells.count("FankrissBlocksAoe(this,"), spells.count("bossplan::BlocksSpell(this,"))
        self.assertIn("bossplan::BlocksSpell(", read("ai/playerbot/strategy/actions/UseItemAction.cpp"))

    def test_every_reader_of_the_denied_kinds_adds_the_plan(self):
        for path in ("ai/playerbot/PlayerbotAISpells.cpp", "ai/playerbot/strategy/values/CcTargetValue.cpp",
                     "ai/playerbot/strategy/values/TargetValue.cpp"):
            source = read(path)
            self.assertEqual(source.count("GetCcDeniedMask()"), source.count("bossplan::DeniedCc("), path)

    def test_the_party_switch_strategy_is_left_alone(self):
        for path in ("forever/src/host/TbHostBossPlanFight.cpp", "forever/src/host/TbHostBossPlanCmd.cpp"):
            self.assertNotRegex(read(path), r'ChangeStrategy\(')

    def test_the_pick_never_asks_the_movement_owner(self):
        # The owner asks FindBossKillFirst for its kill-pick reach, which asks the plan: asking it back never ends.
        pick = body(read("forever/src/host/TbHostBossPlanFight.cpp"), "Unit* PickUnit(")
        for owner in ("BossSeatVetoesReach", "BossMovementOwnerOf", "BossOwnerHolds", "BossSurvivalMoveDue", "FindBossKillFirst"):
            self.assertNotIn(owner, pick)

    def test_a_run_order_does_not_lift_a_hold_for_the_plan(self):
        source = read("ai/playerbot/strategy/values/DpsTargetValue.cpp")
        self.assertIn("HeldDpsTarget(ai, bot, unit, false)", body(source, "char const* ai::DamageDealerRefusal("))

    def test_the_tank_spot_works_on_maps_without_rows(self):
        source = read("forever/src/slice/SliceBossTactics.cpp")
        self.assertIn('new NextAction("boss plan tank spot"', body(source, "void DungeonStrategy::InitCombatTriggers("))
        self.assertIn("bossplan::SkipsSeats(bot,unit->GetEntry())", body(source, "BossStandTarget FindBossStand("))
        context = read("forever/src/slice/SliceAiObjectContext.cpp")
        self.assertEqual(context.count('creators["boss plan tank spot"]'), 2)


if __name__ == "__main__":
    unittest.main()
