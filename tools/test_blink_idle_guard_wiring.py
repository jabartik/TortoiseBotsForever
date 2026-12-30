#!/usr/bin/env python3
"""Wiring checks for the Blink idle-pack guard (TortoiseBots.Run.BlinkIdleGuard, off by default).

The landing check is tested in C++ (tools/test_blink_idle_guard_policy.cpp). This file pins the pieces that connect it: the key
cached at config load with default false, the dungeon-run gate, the ground-height landing read, the mage's Blink action asking the guard
before the cast, the guard declaration, the shipped conf default, and the docs rows.

No compiler is needed: `python3 -m unittest tools/test_blink_idle_guard_wiring.py`
"""
import re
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

    def test_player_led_blink_back_checks_the_real_landing_and_the_key(self):
        useful = function_body(text("ai/playerbot/strategy/mage/MageActions.cpp"), "bool CastBlinkBackAction::isUseful()")
        policy = text("ai/playerbot/policy/combat/MoveOutCollisionPolicy.h")
        margin = float(re.search(r"kMoveOutCollisionWakeMarginYd = ([\d.]+)f", policy)[1])
        actual = "ReadBlinkDestination(bot, GetSpellID(), heading, land)" in useful
        for pack, key, allowed in ((17, True, True), (10, True, False), (10, False, True)):
            with self.subTest(pack=pack, key=key):
                end = 10 if actual else 20
                wakes = pack <= end + 1 + margin
                if not key and "playerKeepClearOfIdle" in useful:
                    wakes = False
                self.assertEqual(not wakes, allowed)
        self.assertLess(useful.index("bot->GetAbsoluteAngle(threat) + M_PI_F"),
                        useful.index("ReadBlinkDestination("))
        self.assertIn("TortoiseBots::aoe::PlayerLedDungeon(bot)", useful)

    def test_player_order_skips_the_player_led_blink_back_guard_and_pause(self):
        useful = function_body(text("ai/playerbot/strategy/mage/MageActions.cpp"), "bool CastBlinkBackAction::isUseful()")
        self.assertRegex(useful.split("ai::FleeClearBackedOff", 1)[0],
                         r"if \(playerLed \? playerOrder \|\| !tbhost::livekeys::Get\(\).playerKeepClearOfIdle"
                         r" : !ai::ClearOfIdleStepsOn\(bot\)\)\s*return true;")

    def test_guard_is_declared_for_the_action(self):
        header = text("ai/playerbot/strategy/actions/MovementActions.h")
        self.assertIn("bool BlinkIdleGuardHeld(PlayerbotAI* ai, Player* bot, float heading, float jumpYd);", header)


if __name__ == "__main__":
    unittest.main()
