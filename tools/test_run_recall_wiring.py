#!/usr/bin/env python3
"""A member the run calls back to its fight point walks before its next cast (#1265, Scarlet Library t4b).

The walk back weighs 1.5 and Frostbolt 11: the recalled mage cast to the end of the fight. Behind
TortoiseBots.Run.RecallWalkFirst (default 0) the combat stay strategy offers the same walk above the casts, only while the
run has the member's recall walk out (RunRecallPolicy.h, tools/test_run_recall_policy.cpp).

Run: python3 tools/test_run_recall_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def body(text, head):
    start = text.index(head)
    return text[start:text.index("\n}\n", start)]


class RunRecallWiring(unittest.TestCase):
    def test_the_recall_walk_outweighs_the_casts_in_a_fight_only(self):
        text = read("ai/playerbot/strategy/generic/StayStrategy.cpp")
        combat = body(text, "void StayStrategy::InitCombatTriggers(")
        self.assertIn('new TriggerNode(\n        "run recall",', combat)
        self.assertIn('new NextAction("return to stay position", 95.0f)', combat)
        self.assertNotIn("run recall", body(text, "void StayStrategy::InitNonCombatTriggers("))

    def test_the_trigger_is_registered_in_both_contexts(self):
        for rel in ("ai/playerbot/strategy/triggers/TriggerContext.h", "forever/src/slice/SliceAiObjectContext.cpp"):
            self.assertIn('creators["run recall"]', read(rel), rel)

    def test_the_trigger_asks_the_key_first_then_the_run_and_the_policy(self):
        text = read("ai/playerbot/strategy/triggers/GenericTriggers.cpp")
        run = body(text, "bool RunRecallTrigger::IsActive()")
        key = run.index('GetBoolDefault("TortoiseBots.Run.RecallWalkFirst", false, true)')
        self.assertLess(key, run.index("TortoiseBots::run::RunRecallOf(bot, f.backYd)"))
        self.assertIn("bot->getAttackers()", run)
        self.assertIn("f.casting = bot->IsNonMeleeSpellCast(false, false, true);", run)
        self.assertIn("sPlayerbotAIConfig.criticalHealth", run)
        self.assertIn("ReturnToStayPositionTrigger::IsActive()", run)
        self.assertIn("return ai::RunRecallWalksFirst(f) &&", run)

    def test_the_host_answers_only_for_a_live_recall_of_a_running_run(self):
        run = body(read("forever/src/host/run/TbRun.cpp"), "bool RunRecallOf(Player* member, float& backYd)")
        for part in ("DungeonRun::State::Running", "standHoldRecallWalkMs", "standHoldRecallName != member->GetName()",
                     "DungeonRun::StandTankHoldKeeps(", "backYd = DungeonRun::kHoldReturnYd;"):
            self.assertIn(part, run)

    def test_the_key_ships_off(self):
        self.assertRegex(read("forever/conf/tortoisebots.conf.dist"), r"(?m)^TortoiseBots\.Run\.RecallWalkFirst\s*=\s*0\s*$")


if __name__ == "__main__":
    unittest.main()
