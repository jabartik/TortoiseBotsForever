#!/usr/bin/env python3
"""Wiring checks for TortoiseBots.Run.HoldClearOfIdle: a flee and a mage's blink back stay clear of sleeping packs.

Pure rules: tools/test_flee_clear_idle_policy.cpp. This file pins the key gate (key 0 keeps the base code), every flee
way asking the walk guard with the packs read once per Flee call, the blink-back direction table and its refusals.

    python3 -m unittest tools/test_flee_clear_idle_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.HoldClearOfIdle"


def text(rel):
    return (ROOT / rel).read_text()


def function_body(source, signature):
    start_sig = source.index(signature)
    start = source.index("{", start_sig)
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces for " + signature)


class FleeWiringTest(unittest.TestCase):
    def setUp(self):
        self.move = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        self.flee = function_body(self.move, "bool MovementAction::Flee(Unit *target)")
        self.step = function_body(self.move, "bool MovementAction::FleeStepAway(Unit* target, float distance)")
        self.trail = function_body(self.move, "bool MovementAction::FleeAlongLeadTrail(Unit* target, float distance, IdleMobVeto const& idleMobs, uint32 nowMs)")
        self.reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        self.header = text("ai/playerbot/strategy/actions/MovementActions.h")

    def test_key_gate_reads_the_key_and_keeps_key_zero_base(self):
        clear = function_body(self.reach, "bool ai::ClearOfIdleStepsOn(Player* bot)")
        self.assertLess(clear.index("HoldClearOfIdleOn()"), clear.index("RunRoleOf(bot)"))
        self.assertIn("bool ClearOfIdleStepsOn(Player* bot);", self.header)
        self.assertIn("fleeIdleSteps = ai::ClearOfIdleStepsOn(bot);", self.flee)
        self.assertIn("if (fleeIdleSteps && ai::FleeClearBackedOff(fleeIdleRefusedMs, nowMs))", self.flee)
        # The key-off path still does the old member/trail work unchanged.
        self.assertIn("ai::PoolFleePathWakes(", self.flee)
        self.assertIn("FleeAlongLeadTrail(target, trailDistance, trailVeto, nowMs)", self.flee)

    def test_packs_are_read_once_per_flee_call(self):
        self.assertEqual(self.flee.count("ai::CollisionIdlePacksRead("), 1)
        self.assertIn("if (fleeIdleSteps)\n        ai::CollisionIdlePacksRead(ai, bot, fleeIdlePacks);", self.flee)
        self.assertLess(self.flee.index("ai::CollisionIdlePacksRead("), self.flee.index("ai::WalkWakesIdlePack("))

    def test_every_flee_way_asks_the_wake_guard_with_the_read_packs(self):
        for name, body in (("Flee", self.flee), ("FleeStepAway", self.step), ("FleeAlongLeadTrail", self.trail)):
            with self.subTest(way=name):
                self.assertIn("ai::WalkWakesIdlePack(", body)
                self.assertIn("fleeIdlePacks", body)
                self.assertIn("fleeIdleSteps", body)
        # Member list: another member is tried after a refusal.
        self.assertIn("for (Unit* const candidate : candidates)", self.flee)
        member_refusal = self.flee.index("ai::WalkWakesIdlePack(")
        self.assertLess(member_refusal, self.flee.index("ai::PoolFleeMemberBackedOff("))
        self.assertIn("ai::IdleStepRefusedLog(bot, \"flee\")", self.flee[member_refusal:])
        # The manager's spot is asked before MoveTo too.
        manager = self.flee.index("IdleMobVeto const idleMobs(ai, bot, AI_VALUE(std::list<ObjectGuid>, \"possible targets no los\"), target, fleeDistance);")
        self.assertIn("ai::WalkWakesIdlePack(", self.flee[manager:])
        self.assertLess(self.flee.index("ai::WalkWakesIdlePack(", manager), self.flee.index("MoveTo(target->GetMapId(), rx, ry, rz)"))

    def test_every_refusal_logs_and_all_refused_waits_two_seconds(self):
        for body in (self.flee, self.step, self.trail):
            self.assertIn('ai::IdleStepRefusedLog(bot, "flee")', body)
        self.assertIn("fleeIdleRefused = true;", self.flee)
        self.assertIn("fleeIdleRefused = true;", self.trail)
        self.assertIn("fleeIdleRefused = true;", self.step)
        # All refused: no walk, stand and cast; stamped for the 2 s pure backoff.
        self.assertIn("fleeIdleRefusedMs = nowMs ? nowMs : 1;", self.flee)
        policy = text("ai/playerbot/policy/combat/FleeClearIdlePolicy.h")
        self.assertIn("kFleeClearRetryMs = 2000", policy)
        self.assertIn("FleeClearBackedOff", policy)
        # Any dispatched walk clears the wait.
        self.assertIn("fleeIdleRefusedMs = 0;", self.flee)
        self.assertIn("fleeIdleRefusedMs = 0;", function_body(self.move, "void MovementAction::NoteFleeDispatch(Unit* target, float heading, float startDistance, uint32 nowMs)"))
        self.assertIn("std::uint32_t fleeIdleRefusedMs = 0;", self.header)
        self.assertIn("std::vector<StandPullIdlePack> fleeIdlePacks;", self.header)


class BlinkBackWiringTest(unittest.TestCase):
    def setUp(self):
        self.mage = text("ai/playerbot/strategy/mage/MageActions.cpp")
        self.header = text("ai/playerbot/strategy/mage/MageActions.h")
        self.execute = function_body(self.mage, "bool CastBlinkBackAction::Execute(Event& event)")
        self.policy = text("ai/playerbot/policy/combat/FleeClearIdlePolicy.h")

    def test_key_gate_and_packs_read_once(self):
        self.assertIn("if (ai::ClearOfIdleStepsOn(bot))", self.execute)
        self.assertEqual(self.execute.count("ai::CollisionIdlePacksRead("), 1)
        self.assertIn("ai::CollisionIdlePacksRead(ai, bot, idlePacks);", self.execute)

    def test_four_directions_and_no_blink_when_all_refused(self):
        for needle in (
            "ai::BlinkBackDirectionOffsets(offsets)",
            "ai::BlinkBackAwayEnough(",
            "ai::BlinkBackLineWakes(",
            "ai::IdleClearFirstAllowed(refused, ai::kBlinkBackDirectionCount)",
            'ai::IdleStepRefusedLog(bot, "blink back")',
            "return false;",
        ):
            self.assertIn(needle, self.execute)
        self.assertIn("ai::BlinkIdleLandingPoint(", self.execute)
        self.assertIn("GetHeight()", self.execute)
        self.assertLess(self.execute.index("ai::BlinkIdleLandingPoint("), self.execute.index("ai::BlinkBackLineWakes("))
        # The chosen direction is faced before the buff cast.
        chosen = self.execute.index("ai::IdleClearFirstAllowed(")
        self.assertLess(chosen, self.execute.index("sServerFacade.SetFacingTo(bot, away, true)"))
        self.assertLess(self.execute.index("sServerFacade.SetFacingTo(bot, away, true)"),
                        self.execute.index("CastBuffSpellAction::Execute(event)"))

    def test_plain_blink_stays_as_it_is(self):
        self.assertNotIn("CastBlinkAction::Execute", self.mage)
        self.assertNotIn("CastBlinkAction::Execute", self.header)
        self.assertIn("bool isUseful() override;", self.header)

    def test_policy_and_docs_present(self):
        for name in ("FleeClearBackedOff", "IdleClearFirstAllowed", "BlinkBackDirectionOffsets",
                     "BlinkBackAwayEnough", "BlinkBackLineWakes", "kBlinkBackDirectionCount"):
            self.assertRegex(self.policy, rf"inline [^\n]*\b{name}\b|\b{name} =")
        tests = text("tools/test_flee_clear_idle_policy.cpp")
        for name in ("IdleClearFirstAllowed", "FleeClearBackedOff", "BlinkBackDirectionOffsets",
                     "BlinkBackAwayEnough", "BlinkBackLineWakes"):
            self.assertIn(name, tests)
        docs = text("docs/server/configuration.md")
        row = next(line for line in docs.splitlines() if line.startswith(f"| `{KEY}` |"))
        self.assertIn("blink back", row)
        self.assertIn("flee", row)
        changelog = text("CHANGELOG.md")
        lines = [line for line in changelog.splitlines() if KEY in line and "blink back" in line]
        self.assertTrue(lines)
        self.assertLessEqual(len(lines[0]), 250)


if __name__ == "__main__":
    unittest.main()
