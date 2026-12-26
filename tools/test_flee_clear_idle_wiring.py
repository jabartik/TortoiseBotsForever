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
        self.flee = function_body(self.move, "bool MovementAction::Flee(Unit *target,")
        self.step = function_body(self.move, "bool MovementAction::FleeStepAway(Unit* target, float distance)")
        self.trail = function_body(self.move, "bool MovementAction::FleeAlongLeadTrail(Unit* target, float distance, IdleMobVeto const& idleMobs, uint32 nowMs)")
        self.reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        self.header = text("ai/playerbot/strategy/actions/MovementActions.h")

    def test_key_gate_reads_the_key_and_keeps_key_zero_base(self):
        clear = function_body(self.reach, "bool ai::ClearOfIdleStepsOn(Player* bot)")
        self.assertLess(clear.index("HoldClearOfIdleOn()"), clear.index("RunRoleOf(bot)"))
        self.assertIn("bool ClearOfIdleStepsOn(Player* bot);", self.header)
        self.assertIn("fleeIdleSteps = ai::ClearOfIdleStepsOn(bot) || playerLeash;", self.flee)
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
        self.useful = function_body(self.mage, "bool CastBlinkBackAction::isUseful()")
        self.execute = function_body(self.mage, "bool CastBlinkBackAction::Execute(Event& event)")
        self.policy = text("ai/playerbot/policy/combat/FleeClearIdlePolicy.h")

    def test_key_gate_and_packs_read_once(self):
        self.assertIn("bool isUseful() override;", self.header)
        self.assertLess(self.useful.index("CastBlinkAction::isUseful()"),
                        self.useful.index("ai::ClearOfIdleStepsOn(bot)"))
        self.assertRegex(self.useful, r"if \(!ai::ClearOfIdleStepsOn\(bot\)\)\s*return true;")
        self.assertEqual(self.useful.count("ai::CollisionIdlePacksRead("), 1)
        self.assertIn("ai::CollisionIdlePacksRead(ai, bot, idlePacks);", self.useful)
        self.assertIn("uint32 blinkIdleRefusedMs = 0;", self.header)

    def test_refusal_leaves_the_running_flee_walk_alone(self):
        # The question is asked in isUseful, before Execute stops or turns the mage; Execute keeps the base path.
        self.assertIn("ai::BlinkBackLineWakes(", self.useful)
        self.assertIn("return false;", self.useful)
        self.assertNotIn("ai->StopMoving()", self.useful)
        for needle in ("ai::ClearOfIdleStepsOn(", "ai::CollisionIdlePacksRead(", "ai::BlinkBackLineWakes(",
                       "ai::IdleStepRefusedLog(", "ai::FleeClearBackedOff(", "blinkIdleRefusedMs"):
            self.assertNotIn(needle, self.execute)
        self.assertIn("ai->StopMoving()", self.execute)
        self.assertLess(self.execute.index("ai->StopMoving()"),
                        self.execute.index("sServerFacade.SetFacingTo(bot, away, true)"))
        self.assertLess(self.execute.index("sServerFacade.SetFacingTo(bot, away, true)"),
                        self.execute.index("CastBuffSpellAction::Execute(event)"))

    def test_refused_twice_within_two_seconds_asks_once(self):
        gate = self.useful.index("ai::FleeClearBackedOff(blinkIdleRefusedMs, nowMs)")
        self.assertLess(gate, self.useful.index('AI_VALUE(Unit*, "current target")'))
        self.assertLess(gate, self.useful.index("ai::CollisionIdlePacksRead("))
        self.assertLess(gate, self.useful.index("ai::BlinkIdleLandingPoint("))
        self.assertRegex(self.useful, r"if \(ai::FleeClearBackedOff\(blinkIdleRefusedMs, nowMs\)\)\s*return false;")
        self.assertIn("blinkIdleRefusedMs = nowMs ? nowMs : 1;", self.useful)
        refusal = self.useful.index("ai::BlinkBackLineWakes(")
        self.assertIn('ai::IdleStepRefusedLog(bot, "blink back")', self.useful[refusal:])
        self.assertIn("kFleeClearRetryMs = 2000", self.policy)
        self.assertIn("FleeClearBackedOff", self.policy)

    def test_landing_uses_the_existing_blink_landing_function(self):
        self.assertIn("ai::BlinkIdleLandingPoint(", self.useful)
        self.assertIn("GetHeight()", self.useful)
        self.assertLess(self.useful.index("ai::BlinkIdleLandingPoint("), self.useful.index("ai::BlinkBackLineWakes("))

    def test_turned_directions_removed(self):
        sources = (self.policy, self.mage, text("tools/test_flee_clear_idle_policy.cpp"))
        for needle in ("BlinkBackDirectionOffsets", "kBlinkBackDirectionCount", "BlinkBackAwayEnough",
                       "kBlinkBackAwayGainYd", "IdleClearFirstAllowed"):
            for source in sources:
                self.assertNotIn(needle, source)

    def test_plain_blink_stays_as_it_is(self):
        # The plain Blink's Execute is BlinkMindsLanding's alone (tools/test_blink_landing_wiring.py): nothing of this key.
        execute = function_body(self.mage, "bool CastBlinkAction::Execute(Event& event)")
        for needle in ("ClearOfIdle", "IdlePacks", "BlinkBackLineWakes", "blinkIdleRefusedMs"):
            self.assertNotIn(needle, execute)

    def test_policy_and_docs_present(self):
        for name in ("FleeClearBackedOff", "BlinkBackLineWakes"):
            self.assertRegex(self.policy, rf"inline [^\n]*\b{name}\b|\b{name} =")
        tests = text("tools/test_flee_clear_idle_policy.cpp")
        for name in ("FleeClearBackedOff", "BlinkBackLineWakes"):
            self.assertIn(name, tests)
        docs = text("docs/server/configuration.md")
        row = next(line for line in docs.splitlines() if line.startswith(f"| `{KEY}` |"))
        self.assertIn("blink back", row)
        self.assertIn("flee", row)
        self.assertNotIn("45, -45", row)
        changelog = text("CHANGELOG.md")
        lines = [line for line in changelog.splitlines() if KEY in line and "blink back" in line]
        self.assertTrue(lines)
        self.assertNotIn("45°", lines[0])
        self.assertLessEqual(len(lines[0]), 250)


if __name__ == "__main__":
    unittest.main()
