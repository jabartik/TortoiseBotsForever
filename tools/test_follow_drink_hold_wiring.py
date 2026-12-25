#!/usr/bin/env python3
"""Wiring pins for the player-led drink hold (FollowDrinkHoldPolicy.h).

The pure rules are exercised in tools/test_follow_drink_hold_policy.cpp; these
checks pin that the real callers ask them:

  * PlayerbotAI computes playerLed from the real master and RunRoleOf(bot) !=
    BotLed (a bot-led run with a commander stays as dev).
  * MaintenanceValues and ResumeDrinkTrigger read the hold stop line, with
    rest to full kept at 100%.
  * DoNextAction asks the stay-seated rule before standing on a sleep end or a
    standing master; the hold stands only for a break reason, never for 90%.
  * The 5-second resume gap keeps the hold.
  * The formation station action yields to the hold (a held drinker keeps his seat).

Run: python3 -m unittest tools/test_follow_drink_hold_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def body(src, start, end):
    at = src.index(start)
    return src[at:src.index(end, at)]


class FollowDrinkHoldWiring(unittest.TestCase):
    def test_bot_led_commander_uses_run_role(self):
        policy = read("ai/playerbot/FollowDrinkHoldPolicy.h")
        helper = body(policy, "inline bool FollowDrinkHoldPlayerLed(", "\n    }\n")
        self.assertIn("return hasRealPlayerMaster && !botLedRun;", helper)
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertIn("ai::FollowDrinkHoldPlayerLed(HasRealPlayerMaster(),", ai)
        self.assertIn("TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed", ai)

    def test_rest_to_full_keeps_full_stop(self):
        policy = read("ai/playerbot/FollowDrinkHoldPolicy.h")
        stop = body(policy, "inline std::uint32_t FollowDrinkHoldStopManaPct(", "\n    }\n")
        self.assertIn("if (restToFull)", stop)
        self.assertLess(stop.index("return kDrinkHoldFullManaPct;"),
                        stop.index("return holding ? kDrinkHoldFinishManaPct"))
        vals = read("ai/playerbot/strategy/values/MaintenanceValues.h")
        self.assertIn("FollowDrinkHoldStopManaPct(hold,", vals)
        self.assertIn('AI_VALUE(bool, "rest to full")', vals)
        trig = read("ai/playerbot/strategy/triggers/GenericTriggers.cpp")
        self.assertIn("FollowDrinkHoldStopManaPct(ai->IsFollowDrinkHold(),", trig)
        self.assertIn("FollowDrinkHoldPolicy.h", trig)

    def test_sleep_end_and_master_stand_ask_hold_seat(self):
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertIn("seatKeep = ai::FollowDrinkHoldStaysSeated(in.playerLed, in.raid, seatedMeal,", ai)
        self.assertIn("!followDrinkHoldSeat)", ai)
        self.assertIn("else if (aiInternalUpdateDelay < 1000 && m_campState.phase != CampPhase::Camping &&", ai)
        self.assertLess(ai.index("aiInternalUpdateDelay < 1000 && m_campState.phase != CampPhase::Camping &&"),
                        ai.index("!followDrinkHoldSeat)"))
        self.assertNotIn("if (followDrinkHold && !newHold", ai)

    def test_hold_stands_only_for_break_reasons(self):
        policy = read("ai/playerbot/FollowDrinkHoldPolicy.h")
        breaks = body(policy, "inline bool FollowDrinkHoldBreaks(", "\n    }\n")
        for key in ("in.anyoneInCombat", "in.anyoneBelowHealth", "in.masterOnSameMap",
                    "kDrinkHoldMasterDistanceYd"):
            self.assertIn(key, breaks)
        self.assertNotIn("manaPct", breaks)
        self.assertNotIn("drinkingNow", breaks)
        seat = body(policy, "inline bool FollowDrinkHoldStaysSeated(", "\n    }\n")
        self.assertIn("playerLed && !raid && !breakHold && (seatedMeal || holding)", seat)
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertIn("breakHold = ai::FollowDrinkHoldBreaks(in);", ai)
        self.assertIn("if (followDrinkHold && breakHold && bot && bot->IsSitState() &&", ai)
        self.assertIn("FollowDrinkHoldNext(followDrinkHold, in)", ai)

    def test_resume_gap_and_five_seconds(self):
        policy = read("ai/playerbot/FollowDrinkHoldPolicy.h")
        self.assertIn("kDrinkHoldAuraGapMs = 5000", policy)
        self.assertIn("holding && in.msSinceDrinkAura <= kDrinkHoldAuraGapMs", policy)
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertIn("followDrinkHoldDrinkSeenMs", ai)
        self.assertIn("ai::kDrinkHoldAuraGapMs + 1", ai)

    def test_formation_station_asks_the_hold(self):
        follow = read("ai/playerbot/strategy/actions/FollowActions.cpp")
        useful = body(follow, "bool FormationStationAction::isUseful()", "\n}\n")
        self.assertIn("if (ai->IsFollowDrinkHold())", useful)

    def test_dispel_echo_is_gone(self):
        for rel in ("ai/playerbot/PlayerbotAI.h", "ai/playerbot/PlayerbotAI.cpp",
                    "ai/playerbot/PlayerbotAISpells.cpp",
                    "ai/playerbot/policy/heal/DispelTargetPolicy.h",
                    "tools/test_follow_drink_hold_policy.cpp",
                    "docs/classes/overview.md", "CHANGELOG.md"):
            text = read(rel)
            self.assertNotIn("NoteDispelCast", text)
            self.assertNotIn("dispelEcho", text)
            self.assertNotIn("DispelEchoSkips", text)


if __name__ == "__main__":
    unittest.main()
