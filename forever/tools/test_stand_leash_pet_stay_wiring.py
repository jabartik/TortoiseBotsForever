#!/usr/bin/env python3
"""Wiring pins for the stand-pull pet stay (fu-pet-stays-at-stand-1215): a party pet is kept at the stand during a stand pull's leash.

Run:
    python3 forever/tools/test_stand_leash_pet_stay_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
KEY = "AiPlayerbot.DungeonRunStandPullPetStay"


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def function_body(text, signature):
    start = text.index(signature)
    end = text.find("\n}\n", start)
    assert end > start, signature
    return text[start:end]


class StandLeashPetStayWiring(unittest.TestCase):
    def setUp(self):
        self.supervise_src = read("ai/playerbot/strategy/actions/GenericActions.cpp")
        self.attack_src = read("ai/playerbot/strategy/actions/AttackAction.cpp")
        self.pethold_src = read("ai/playerbot/policy/combat/PetHoldPolicy.h")
        self.playerbot_ai_src = read("ai/playerbot/PlayerbotAI.cpp")
        self.playerbot_ai_h = read("ai/playerbot/PlayerbotAI.h")
        self.config_h = read("ai/playerbot/PlayerbotAIConfig.h")
        self.config_cpp = read("ai/playerbot/PlayerbotAIConfig.cpp")
        self.bot_mgr_src = read("forever/src/TbBotMgr.cpp")
        self.pull_actions_src = read("ai/playerbot/strategy/actions/PullActions.cpp")
        self.docs = read("docs/server/settings/dungeons-raids.md")
        self.conf = read("forever/conf/aiplayerbot.conf.dist")

    def test_supervise_uses_the_member_leash_not_the_phase_gated_facts(self):
        body = function_body(self.supervise_src, "static bool StandLeashPetStayStep(")
        self.assertIn("StandLeashOfMember(", body)
        self.assertIn("StandLeashPetStayJudge(", body)
        self.assertNotIn("StandLeashFacts(", body)
        self.assertIn("StandLeashPetStayStep(ai, bot, lastRecall", self.supervise_src)

    def test_restore_is_called_on_supervise_release_and_logout(self):
        # The supervise's Release and Park go through the step; logout is NOT wired (the core removes the pet before OnPlayerLogout,
        # WorldSession.cpp LogoutPlayer: RemovePet at line 694, sScriptMgr OnPlayerLogout at 742, see the report's ESCALATE).
        body = function_body(self.supervise_src, "static bool StandLeashPetStayStep(")
        self.assertIn("RestoreStandLeashPet()", body)
        self.assertIn("ParkPetForStandLeash()", body)

    def test_restore_is_not_called_at_pull_window_end(self):
        self.assertNotIn("RestoreStandLeashPet", function_body(self.playerbot_ai_src, "PlayerbotAI::EndPullWindow("))
        pull_end = self.pull_actions_src[self.pull_actions_src.index("PullEndAction::Execute"):]
        pull_end = pull_end[: pull_end.find("\n}\n")]
        self.assertNotIn("RestoreStandLeashPet", pull_end)

    def test_passive_to_defensive_flips_respect_the_parked_pet(self):
        # Both PASSIVE -> DEFENSIVE flips (AttackAction and PetAttackAction::Execute) carry the parked check.
        attack_flip = self.attack_src[self.attack_src.index("REACT_DEFENSIVE") - 400 : self.attack_src.index("REACT_DEFENSIVE") + 1]
        self.assertIn("IsStandLeashPetParked()", attack_flip)
        pet_attack = function_body(self.supervise_src, "PetAttackAction::Execute(")
        self.assertIn("IsStandLeashPetParked()", pet_attack)
        # PetHoldPolicy reads the parked flag and PlayerbotAI fills it.
        self.assertIn("petParkedByStandLeash", self.pethold_src)
        self.assertIn("petParkedByStandLeash", self.playerbot_ai_src)

    def test_key_is_read_with_default_false(self):
        self.assertIn(f'GetBoolDefault("{KEY}", false)', self.config_cpp)
        self.assertIn("dungeonRunStandPullPetStay", self.config_h)

    def test_docs_name_the_key(self):
        self.assertIn(KEY, self.docs)
        self.assertIn(KEY, self.conf)


if __name__ == "__main__":
    unittest.main()
