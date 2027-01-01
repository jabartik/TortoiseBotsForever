#!/usr/bin/env python3
"""Wiring pins for AiPlayerbot.HumanLike (off by default).

The pacing rules are pure in ai/playerbot/policy/world/HumanLikePolicy.h and
tools/test_human_like_policy.cpp exercises them standalone. These pins prove the live code
reaches them: one switch, off in code and template, open-world followers, mount and
rest timing, and free-bot service dwell.

Run: python3 -m unittest forever/tools/test_human_like_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(relative):
    return (ROOT / relative).read_text(encoding="utf-8")


class HumanLikeWiring(unittest.TestCase):
    def test_switch_is_off_in_code_and_shipped_template(self):
        self.assertIn("bool humanLike = false;", read("ai/playerbot/PlayerbotAIConfig.h"))
        self.assertIn('config.GetBoolDefault("AiPlayerbot.HumanLike", false)', read("ai/playerbot/PlayerbotAIConfig.cpp"))
        conf = read("forever/conf/aiplayerbot.conf.dist")
        self.assertRegex(conf, r"(?m)^AiPlayerbot\.HumanLike = 0$")

    def test_pure_policy_has_the_pacing_rules(self):
        policy = read("ai/playerbot/policy/world/HumanLikePolicy.h")
        for token in ("DelayMs", "HoldUntil", "SlotAngleSkew",
                      "kFollow", "kMount", "kSit", "kStand", "kMeal", "kDwell"):
            self.assertIn(token, policy)

    def test_open_world_followers_wait_their_own_beat_and_keep_personal_spacing(self):
        formations = read("ai/playerbot/strategy/values/Formations.cpp")
        self.assertIn("SlotAngleSkew", formations)
        self.assertIn("!bot->GetMap()->IsDungeon() && !bot->InBattleground()", formations)
        ai_h = read("ai/playerbot/PlayerbotAI.h")
        self.assertIn("HumanFollowStartWaitMs() const", ai_h)
        ai_cpp = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertIn("humanMasterMoving", ai_cpp)
        self.assertIn("humanMasterMoveSerial", ai_cpp)
        self.assertIn("ai::humanlike::DelayMs", ai_cpp)
        self.assertIn("HumanLikeHold", ai_h)
        follow = read("ai/playerbot/strategy/actions/FollowActions.cpp")
        self.assertIn("HumanFollowStartWaitMs", follow)

    def test_mount_rest_and_meal_starts_use_the_per_bot_delay(self):
        mount_cpp = read("ai/playerbot/strategy/actions/CheckMountStateAction.cpp")
        self.assertIn("kMount", mount_cpp)
        self.assertIn("HumanLikeHold", mount_cpp)
        self.assertIn("humanMountUntilMs", mount_cpp)
        self.assertIn("humanMountUntilMs", read("ai/playerbot/strategy/actions/CheckMountStateAction.h"))
        ai_cpp = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertIn("kSit", ai_cpp)
        self.assertIn("kStand", ai_cpp)
        self.assertIn("humanSitUntilMs", read("ai/playerbot/PlayerbotAI.h"))
        self.assertIn("humanStandUntilMs", read("ai/playerbot/PlayerbotAI.h"))
        items = read("ai/playerbot/strategy/actions/UseItemAction.h")
        self.assertIn("kMeal", items)
        self.assertIn("humanMealUntilMs", items)

    def test_free_bots_leave_a_service_npc_at_their_own_pace(self):
        rpg = read("ai/playerbot/strategy/actions/RpgSubActions.cpp")
        self.assertIn("kDwell", rpg)
        self.assertIn("HumanLikeOpenWorld", rpg)

    def test_docs_name_the_switch_and_its_default(self):
        settings = read("docs/server/settings/world-population.md")
        self.assertIn("### `AiPlayerbot.HumanLike`", settings)
        self.assertIn("**Default:** `0`", settings)
        self.assertIn("AiPlayerbot.HumanLike", read("docs/play/features.md"))


if __name__ == "__main__":
    unittest.main()
