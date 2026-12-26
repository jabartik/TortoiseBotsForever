#!/usr/bin/env python3
"""Wiring checks for TortoiseBots.Run.BlinkMindsLanding (on by default).

The rule is tested in C++ (tools/test_blink_landing_policy.cpp). This file pins that it sits in the real cast path: both Blink
actions ask it before the cast and turn before it, the glue reads what walks read, and with the key off the base code runs.

No compiler is needed: `python3 -m unittest tools/test_blink_landing_wiring.py`
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_blink_idle_guard_wiring import function_body, text  # noqa: E402

KEY = "TortoiseBots.Run.BlinkMindsLanding"
GLUE = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
MAGE = "ai/playerbot/strategy/mage/MageActions.cpp"


class KeyAndScope(unittest.TestCase):
    def setUp(self):
        self.on = function_body(text(GLUE), "bool ai::BlinkLandingRuleOn(PlayerbotAI* ai, Player* bot)")

    def test_role_first_then_the_key_read_at_config_load(self):
        """A bot outside a bot-led run asks no key at all; the key is never looked up by name per cast."""
        self.assertNotIn("sConfigMgr", self.on)
        self.assertLess(self.on.index("RunRoleOf(bot)"), self.on.index("tuning::BlinkMindsLandingOn()"))
        tuning = text("forever/src/host/run/TbRunTuning.cpp")
        self.assertIn("return tbhost::livekeys::Get().blinkMindsLanding;",
                      function_body(tuning, "bool BlinkMindsLandingOn()"))
        self.assertIn(f'k.blinkMindsLanding = flag("{KEY}", true);', text("forever/src/host/TbLiveKeys.cpp"))

    def test_bot_led_dungeon_only_never_a_players_bot(self):
        for needle in ("map->IsDungeon()", "map->IsRaid()", "ai::OwnerRunRole::BotLed", "ai->HasRealPlayerMaster()"):
            self.assertIn(needle, self.on)

    def test_conf_and_docs(self):
        self.assertRegex(text("forever/conf/tortoisebots.conf.dist"), rf"(?m)^{KEY} = 1$")
        self.assertIn(f"| `{KEY}` | `1` |", text("docs/server/configuration.md"))


class Glue(unittest.TestCase):
    def setUp(self):
        self.pick = function_body(text(GLUE), "bool ai::BlinkLandingPickHeading(")

    def test_landing_is_the_cores_own(self):
        self.assertIn("effect.CalcRadius(bot, index).Max", self.pick)
        self.assertIn("bot->MovePositionToFirstCollision(land, radius, turn);", self.pick)

    def test_asks_what_walks_are_refused_for(self):
        for needle in ("ai::CollisionIdlePacksRead(ai, bot, packs);", "TortoiseBots::run::LedgeHoldRowOfMember(bot, ledge)",
                       "ai::LedgeHoldBeyond(ledge, x, y)", "ai::OwnStepShutDoorVetoed(ai, bot, way, action)",
                       "ai::SideRoomRouteRefused(ai, bot,", "StandLeashBlinkHeld(ai, bot, candidate, radius)",
                       "GetHeightCompat(bot->GetMap(), x, y, z)", "ai::BlinkLandingAllowed(facts, desperate)"):
            self.assertIn(needle, self.pick)


class CastPath(unittest.TestCase):
    def setUp(self):
        self.mage = text(MAGE)

    def test_blink_is_not_useful_without_a_heading(self):
        useful = function_body(self.mage, "bool CastBlinkAction::isUseful()")
        rule = useful.index("if (ai::BlinkLandingRuleOn(ai, bot))")
        self.assertIn("return CastBuffSpellAction::isUseful() && LandingHeading(heading, picked);", useful[rule:])
        # Before the base checks of the straight 20 yd way, which would refuse ahead of any turn.
        self.assertLess(rule, useful.index("OwnStepShutDoorVetoed("))

    def test_blink_asks_and_turns_before_the_cast(self):
        execute = function_body(self.mage, "bool CastBlinkAction::Execute(Event& event)")
        pick = execute.index("LandingHeading(facing, heading)")
        turn = execute.index("bot->SetOrientation(heading);")
        self.assertLess(pick, turn)
        self.assertLess(turn, execute.index("return CastBuffSpellAction::Execute(event);"))

    def test_blink_back_asks_and_turns_before_the_cast(self):
        execute = function_body(self.mage, "bool CastBlinkBackAction::Execute(Event& event)")
        pick = execute.index("LandingHeading(away, heading)")
        turn = execute.index("bot->SetOrientation(away);")
        self.assertLess(pick, turn)
        self.assertLess(turn, execute.index("CastBuffSpellAction::Execute(event)"))

    def test_key_off_keeps_the_base_cast(self):
        execute = function_body(self.mage, "bool CastBlinkAction::Execute(Event& event)")
        self.assertRegex(execute, r"^\{\s*if \(ai::BlinkLandingRuleOn\(ai, bot\)\)")
        useful = function_body(self.mage, "bool CastBlinkAction::isUseful()")
        for needle in ("StandLeashBlinkHeld(ai, bot, heading, 20.0f)", "BlinkIdleGuardHeld(ai, bot, heading, 20.0f)"):
            self.assertIn(needle, useful)


if __name__ == "__main__":
    unittest.main()
