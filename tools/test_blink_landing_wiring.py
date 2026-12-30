#!/usr/bin/env python3
"""Wiring checks for bot-led Blink landing and the floor check for player groups.

The policies are tested in C++ (tools/test_blink_landing_policy.cpp). Both Blink actions check their landings for usefulness
and again before casting. The bot-led rule can choose a turn, and the player group check uses the intended heading.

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
                       "ai::LedgeHoldBeyond(ledge, x, y)", "ai::OwnStepShutDoorVetoed(ai, bot, way, action, false)",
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


class PlayerGroupFloor(unittest.TestCase):
    def setUp(self):
        self.mage = text(MAGE)

    def test_scope_uses_the_group_and_exempts_air_and_water(self):
        signature = "bool ShouldCheckPlayerBlinkFloor("
        self.assertIn(signature, self.mage)
        scope = function_body(self.mage, signature)
        for needle in ("map->IsNonRaidDungeon()", "map->IsRaid()", "LiveGroupMembers(bot->GetGroup())",
                       "ai->IsRealPlayer(member)", "RunRoleOf(bot)", "OwnerRunRole::BotLed", "bot->IsFalling()",
                       "bot->IsFlying()", "bot->IsHovering()", "bot->IsInWater()", "MOVEMENTFLAG_SWIMMING"):
            self.assertIn(needle, scope)
        self.assertNotIn("BlinkMindsLanding", scope)

    def test_refusal_reads_the_final_core_destination_and_floor(self):
        signature = "bool ReadBlinkDestination("
        self.assertIn(signature, self.mage)
        landing = function_body(self.mage, signature)
        for needle in ("TARGET_DEST_CASTER_FRONT_LEAP", "effect.CalcRadius(bot, index).Max",
                       "heading - bot->GetOrientation()", "SPELL_ATTR9_FORCE_DEST_LOCATION",
                       "bot->MovePositionToFirstCollision(land, radius, turn)"):
            self.assertIn(needle, landing)
        check = function_body(self.mage, "bool CastBlinkAction::CheckPlayerBlinkFloor(")
        self.assertIn("bot->GetMapHeight(land.GetPositionX(), land.GetPositionY(), landingZ)", check)
        self.assertIn("PlayerGroupBlinkFloorRefused(floorZ > INVALID_HEIGHT, fromZ, landingZ, floorZ)", check)
        self.assertNotIn("LandingHeading(", check)
        self.assertNotIn("SetFacingTo(", check)
        self.assertIn('"CAST_GATE", "spell=%u reason=blink-floor"', check)
        self.assertIn('AI_VALUE(LastMovement&, "last movement").blinkFloorRefusedLogMs', check)
        self.assertIn("nowMs - *lastLogMs", check)
        self.assertIn(">= 5000", check)

    def test_both_usefulness_checks_ask_the_floor_at_the_action_heading(self):
        useful = function_body(self.mage, "bool CastBlinkAction::isUseful()")
        self.assertIn("!ShouldCheckPlayerBlinkFloor(ai, bot) || CheckPlayerBlinkFloor(heading)", useful)
        check = useful.index("CheckPlayerBlinkFloor(heading)")
        for needle in ("bot->GetOrientation()", "dynamic_cast<CastBlinkBackAction*>(this)",
                       "heading = bot->GetAbsoluteAngle(threat) + M_PI_F", "if (ai::BlinkLandingRuleOn(ai, bot))"):
            self.assertLess(useful.index(needle), check)
        back = function_body(self.mage, "bool CastBlinkBackAction::isUseful()")
        self.assertRegex(back, r"if \(!CastBlinkAction::isUseful\(\).*\)\s*return false;")

    def test_both_execute_checks_refuse_before_facing_or_casting(self):
        blink = function_body(self.mage, "bool CastBlinkAction::Execute(Event& event)")
        self.assertRegex(blink, r"else if \(ShouldCheckPlayerBlinkFloor\(ai, bot\) && "
                                r"!CheckPlayerBlinkFloor\(bot->GetOrientation\(\)\)\)\s*return false;")
        self.assertLess(blink.index("CheckPlayerBlinkFloor(bot->GetOrientation())"),
                        blink.index("CastBuffSpellAction::Execute(event)"))
        back = function_body(self.mage, "bool CastBlinkBackAction::Execute(Event& event)")
        self.assertRegex(back, r"else if \(checkPlayerFloor && !CheckPlayerBlinkFloor\(away\)\)\s*return false;")
        check = back.index("CheckPlayerBlinkFloor(away)")
        self.assertLess(back.index("ShouldCheckPlayerBlinkFloor(ai, bot)"), back.index("ai->StopMoving()"))
        self.assertLess(back.index("float away = bot->GetAbsoluteAngle(threat) + M_PI_F"), check)
        self.assertLess(check, back.index("sServerFacade.SetFacingTo(bot, away, true)"))
        self.assertLess(check, back.index("CastBuffSpellAction::Execute(event)"))


if __name__ == "__main__":
    unittest.main()
