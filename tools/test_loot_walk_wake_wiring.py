"""Wiring checks for the loot-walk wake guard (MoveToLootAction).

The route rule and the throttle/scope helpers are pure in ai/playerbot/policy/combat/MoveOutCollisionPolicy.h and
tested in C++ by tools/test_loot_walk_wake_policy.cpp. This file pins what the policy cannot see: in dungeons and raids
(bot-led or player-led) the bot's own walk to loot reads the idle packs once, judges the real route (GetPathTo) before
MoveNear/MoveTo, abandons the loot on the same stack and failure memory (next corpse at once, no chat line), keeps an
ordered loot (player, commander or the run's own loot row) and the open world on the old walk, asks a walk under way
again at most once a second, and stops and drops it when a pack wandered into the way.

Run: python3 -m unittest tools/test_loot_walk_wake_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
MOVEMENT_CPP = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
MOVEMENT_H = (ROOT / "ai/playerbot/strategy/actions/MovementActions.h").read_text()
POLICY = (ROOT / "ai/playerbot/policy/combat/MoveOutCollisionPolicy.h").read_text()
CHANGELOG = (ROOT / "CHANGELOG.md").read_text()
DOCS = (ROOT / "docs/play/dungeons-and-raids.md").read_text()

EXECUTE_SIG = "bool MoveToLootAction::Execute(Event& event)"


def braces(text, sig):
    start = text.index(sig)
    open_at = text.index("{", start)
    depth = 0
    for i in range(open_at, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[start:i + 1]
    raise AssertionError("unbalanced body of " + sig)


def block_at(text, anchor):
    start = text.index(anchor, text.index(EXECUTE_SIG))
    open_at = text.index("{", start + len(anchor))
    depth = 0
    for i in range(open_at, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[open_at:i + 1]
    raise AssertionError("unbalanced block at " + anchor)


def class_body(text, name):
    start = text.index("class " + name)
    open_at = text.index("{", start)
    depth = 0
    for i in range(open_at, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[open_at:i + 1]
    raise AssertionError("unbalanced class " + name)


class LootWalkWiring(unittest.TestCase):
    def setUp(self):
        self.execute = braces(MOVEMENT_CPP, EXECUTE_SIG)

    def test_policy_helpers_and_reuse(self):
        self.assertIn('#include "playerbot/policy/combat/MoveOutCollisionPolicy.h"', MOVEMENT_CPP)
        self.assertIn("kLootWalkWakeRecheckMs = 1000", POLICY)
        self.assertIn("LootWalkWakeQuestionDue(", POLICY)
        self.assertIn("LootWalkWakeGuardApplies(", POLICY)
        self.assertIn("MoveOutCollisionRouteRefused(", POLICY)
        self.assertIn("CollisionIdlePacksRead(", self.execute)

    def test_execute_asks_once_and_builds_the_real_route_before_moving(self):
        self.assertEqual(self.execute.count("CollisionIdlePacksRead("), 1)
        read = self.execute.index("CollisionIdlePacksRead(")
        route = self.execute.index("MoveOutCollisionRouteRefused(")
        path = self.execute.index("GetPathTo(")
        move = min(self.execute.index("MoveNear("), self.execute.index("MoveTo("))
        self.assertLess(read, path)
        self.assertLess(path, route)
        self.assertLess(route, move)
        self.assertIn("MoveOutCollisionRouteRefused(route, idlePacks.data(), idlePacks.size())", self.execute)
        self.assertIn("std::vector<ai::StandPullIdlePack> idlePacks", self.execute)

    def test_guard_is_dungeon_or_raid_only_and_not_an_order(self):
        guard = self.execute.index("LootWalkWakeGuardApplies(")
        self.assertIn("loot.playerOrder", self.execute)
        self.assertIn("LootOrders().Watching(", self.execute)
        self.assertLess(self.execute.index("loot.playerOrder"), guard)
        self.assertLess(self.execute.index("LootOrders().Watching("), guard)
        self.assertIn("IsDungeon()", self.execute[:self.execute.index("CollisionIdlePacksRead(")])
        self.assertIn("IsRaid()", self.execute[:self.execute.index("CollisionIdlePacksRead(")])
        self.assertLess(guard, self.execute.index("CollisionIdlePacksRead("))
        # The open world and an ordered loot still run the old walk after the guard block.
        guard_block = block_at(self.execute, "if (wakeGuard)")
        self.assertNotIn("MoveNear(", guard_block)
        self.assertNotIn("MoveTo(", guard_block)
        self.assertLess(self.execute.index("if (wakeGuard)") + len(guard_block), self.execute.index("MoveNear("))

    def test_refused_walk_drops_loot_at_once_on_the_same_stack_and_memory_without_chat(self):
        refused_block = block_at(self.execute, "if (refused)")
        self.assertIn("Abandon(loot.guid)", refused_block)
        self.assertIn('AI_VALUE(LootObjectStack*, "available loot")', refused_block)
        self.assertIn('context->GetValue<LootObject>("loot target")->Set(LootObject())', refused_block)
        self.assertIn("return false;", refused_block)
        self.assertNotIn("Tell", refused_block)
        self.assertLess(self.execute.index("if (refused)"), self.execute.index("MoveNear("))
        self.assertLess(self.execute.index("if (refused)"), self.execute.index("MoveTo("))

    def test_already_walking_rechecks_at_most_once_a_second_and_stops(self):
        self.assertIn("LootWalkWakeQuestionDue(", self.execute)
        self.assertIn("sameLoot", self.execute)
        self.assertIn("wakeAsked", self.execute)
        self.assertIn("wakeAskMs", self.execute)
        self.assertIn("wakeLootGuid", self.execute)
        self.assertIn("wakeWalkLaunched", self.execute)
        self.assertIn("movespline", self.execute)
        self.assertIn("!bot->movespline->Finalized()", self.execute)
        refused_block = block_at(self.execute, "if (refused)")
        self.assertIn("StopMoving()", refused_block)
        self.assertIn("sameLoot && wakeWalkLaunched && walking", refused_block)

    def test_state_is_in_the_action_header(self):
        body = class_body(MOVEMENT_H, "MoveToLootAction")
        for field in ("wakeLootGuid", "wakeAskMs", "wakeAsked", "wakeWalkLaunched"):
            self.assertIn(field, body)

    def test_no_new_config_key(self):
        self.assertNotIn("GetBoolDefault", self.execute)
        self.assertNotIn("GetIntDefault", self.execute)
        self.assertNotIn("sConfigMgr", self.execute)
        self.assertNotIn("GetBoolDefault", POLICY)


class DocsAndChangelog(unittest.TestCase):
    def test_changelog_one_line(self):
        hits = re.findall(r"(?m)^- .*own walk to loot.*idle pack.*$", CHANGELOG)
        self.assertEqual(len(hits), 1)

    def test_dungeon_guide_one_line(self):
        hits = re.findall(r"(?m)^- .*own walk to loot.*idle pack.*$", DOCS)
        self.assertEqual(len(hits), 1)


if __name__ == "__main__":
    unittest.main()
