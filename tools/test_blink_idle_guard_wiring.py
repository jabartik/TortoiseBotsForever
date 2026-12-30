#!/usr/bin/env python3
"""Wiring checks for the Blink idle-pack guard (TortoiseBots.Run.BlinkIdleGuard, off by default).

The landing check is tested in C++ (tools/test_blink_idle_guard_policy.cpp). This file pins the pieces that connect it: the key
cached at config load with default false, the dungeon-run gate, the ground-height landing read, the mage's Blink action asking the guard
before the cast, the guard declaration, the shipped conf default, and the docs rows.

No compiler is needed: `python3 -m unittest tools/test_blink_idle_guard_wiring.py`
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.BlinkIdleGuard"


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
    raise AssertionError("unbalanced braces")


class KeyIsReadAndDefaultsOff(unittest.TestCase):
    def setUp(self):
        self.glue = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        self.body = function_body(
            self.glue, "bool ai::BlinkIdleGuardHeld(PlayerbotAI* ai, Player* bot, float heading, float jumpYd)")

    def test_guard_reads_the_key_on_use_with_default_false(self):
        self.assertIn("if (!tbhost::livekeys::Get().blinkIdleGuard)", self.body)

    def test_key_off_is_checked_before_the_run_and_idle_reads(self):
        key = self.body.index("livekeys::Get().blinkIdleGuard")
        run = self.body.index("TortoiseBots::BotCommands::IsInRunningDungeonRun(bot)")
        idle = self.body.index("StandLeashIdlePacksOf(ai, bot, packs)")
        self.assertLess(key, run)
        self.assertLess(run, idle)

    def test_not_a_run_returns_before_any_landing_read(self):
        run = self.body.index("if (!TortoiseBots::BotCommands::IsInRunningDungeonRun(bot))")
        landing = self.body.index("ai::BlinkIdleLandingPoint(")
        self.assertLess(run, landing)

    def test_shipped_conf_default_is_zero(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{KEY} = 0$")

    def test_config_docs_row_present(self):
        docs = text("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `0` |", docs)
        self.assertIn(KEY, text("docs/classes/mage.md"))


class LandingCheckWiring(unittest.TestCase):
    def setUp(self):
        glue = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        self.body = function_body(
            glue, "bool ai::BlinkIdleGuardHeld(PlayerbotAI* ai, Player* bot, float heading, float jumpYd)")

    def test_landing_point_is_measured_at_ground_height(self):
        self.assertIn("ai::BlinkIdleLandingPoint(", self.body)
        self.assertIn("WorldPosition const landing(", self.body)
        self.assertIn(".GetHeight()", self.body)
        self.assertLess(self.body.index("GetHeight()"), self.body.index("ai::BlinkIdleLandingClear("))

    def test_guard_holds_when_the_landing_is_not_clear(self):
        self.assertIn("return !ai::BlinkIdleLandingClear(", self.body)

    def test_every_idle_pack_of_the_read_is_passed(self):
        self.assertIn("StandLeashIdlePacksOf(ai, bot, packs)", self.body)
        self.assertIn("packs.empty() ? nullptr : packs.data(), packs.size()", self.body)

    def test_pure_landing_check_is_declared_and_tested(self):
        policy = text("ai/playerbot/policy/combat/BlinkIdleGuardPolicy.h")
        for name in ("BlinkIdleLandingPoint", "BlinkIdleLandingClear"):
            self.assertRegex(policy, rf"inline [^\n]*\b{name}\(")
        tests = text("tools/test_blink_idle_guard_policy.cpp")
        for name in ("BlinkIdleLandingPoint", "BlinkIdleLandingClear"):
            self.assertIn(name, tests)


class ActionWiring(unittest.TestCase):
    def test_blink_action_asks_the_guard_before_cast(self):
        mage = function_body(text("ai/playerbot/strategy/mage/MageActions.cpp"), "bool CastBlinkAction::isUseful()")
        guard = "if (BlinkIdleGuardHeld(ai, bot, heading, 20.0f))\n        return false;"
        self.assertLess(mage.index(guard), mage.index("if (!CastBuffSpellAction::isUseful())"))
        self.assertIn("StandLeashBlinkHeld(ai, bot, heading, 20.0f)", mage)

    def test_blink_back_shares_the_guarded_useful_check(self):
        mage = text("ai/playerbot/strategy/mage/MageActions.cpp")
        useful = function_body(mage, "bool CastBlinkBackAction::isUseful()")
        self.assertIn("CastBlinkAction::isUseful()", useful)
        self.assertIn('ai->HasStrategy("hold position", BotState::BOT_STATE_COMBAT)', useful)
        header = text("ai/playerbot/strategy/mage/MageActions.h")
        self.assertIn("bool isUseful() override;", header)

    def test_blink_back_asks_for_sleepers_in_a_dungeon_a_player_leads(self):
        useful = function_body(text("ai/playerbot/strategy/mage/MageActions.cpp"), "bool CastBlinkBackAction::isUseful()")
        free = useful.index("if (!ai::ClearOfIdleStepsOn(bot) && !TortoiseBots::aoe::PlayerLedDungeon(bot))")
        self.assertLess(free, useful.index("ai::BlinkBackLineWakes("))
        # Stratholme, a player leading: from (3630,-3330) the mage blinked away from his enemy to (3673,-3334), into the next pack.

    def test_guard_is_declared_for_the_action(self):
        header = text("ai/playerbot/strategy/actions/MovementActions.h")
        self.assertIn("bool BlinkIdleGuardHeld(PlayerbotAI* ai, Player* bot, float heading, float jumpYd);", header)


if __name__ == "__main__":
    unittest.main()
