#!/usr/bin/env python3
"""Wiring checks for creature charm in a player-led dungeon."""
import re
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def body(path, signature):
    source = (ROOT / path).read_text(encoding="utf-8")
    match = re.search(r"^( *)" + re.escape(signature) + r"[^;{}]*\{\n(.*?)^\1\}", source, re.M | re.S)
    return match.group(2) if match else ""


class PlayerLedCharmWiring(unittest.TestCase):
    def test_charm_during_swing(self):
        hold = body("ai/playerbot/PlayerbotAI.cpp", "void PlayerbotAI::UpdateCharmedAllyAttackHold()")
        self.assertIn("PlayerLedCharmedAlly(victim, bot)", hold)
        self.assertIn("bot->AttackStop();", hold)
        self.assertIn("protectedVictim && (melee || (repeat && targetGuid.IsEmpty()))", hold)
        for slot in ("CURRENT_MELEE_SPELL", "CURRENT_AUTOREPEAT_SPELL"):
            self.assertIn(slot, hold)
        self.assertIn("bot->InterruptSpell(slot)", hold)

    def test_multi_target_shot_beside_creature(self):
        area = body("forever/src/slice/SliceCharmYield.cpp", "bool BlocksAreaSpell(")
        self.assertIn("GuardedAreaOf(info, areaAtTarget, areaRadius, reach)", area)
        self.assertIn("CharmedAllyRunningAreaReaches", area)
        self.assertIn("target->GetPositionX()", area)
        hook = body("forever/src/TbScripts.cpp", "void OnDamage(Unit* attacker, Unit* victim, uint32& damage)")
        self.assertIn("FilterPlayerLedCharmDamage(attacker, victim, damage)", hook)
        damage = body("forever/src/host/TbHostBehaviourFeed.cpp", "void FilterPlayerLedCharmDamage(")
        self.assertIn("PlayerLedCharmedAlly(victim, bot)", damage)
        self.assertIn("damage = 0", damage)

    def test_charm_ends_and_pet_stance_returns(self):
        ally = body("ai/playerbot/strategy/values/AttackersValue.cpp", "bool AttackersValue::PlayerLedCharmedAlly(")
        self.assertIn("CreatureCharmGuid(target)", ally)
        self.assertIn("CreatureCharmGuid(member)", ally)
        self.assertIn("member->GetGroup() != bot->GetGroup()", ally)
        scope = body("ai/playerbot/PlayerbotAI.cpp", "bool PlayerbotAI::PlayerLedCharmProtection() const")
        self.assertIn("IsNonRaidDungeon()", scope)
        self.assertIn("bot->duel", scope)
        self.assertIn("BotLedRunLeadOfParty(bot).IsEmpty()", scope)
        pets = body("ai/playerbot/PlayerbotAI.cpp", "void PlayerbotAI::UpdateCharmedAllyPetHold()")
        self.assertIn("PlayerLedCharmProtection()", pets)
        self.assertIn("charmHoldActive_ = false", pets)

    def test_charmed_bot_yields_in_both_engines(self):
        for update in ("bool PlayerbotAI::UpdateAIReaction(", "void PlayerbotAI::UpdateAIInternal("):
            engine = body("ai/playerbot/PlayerbotAI.cpp", update)
            self.assertIn("PlayerLedCharmProtection()", engine)
            self.assertIn("CreatureCharmYields", engine)


if __name__ == "__main__":
    unittest.main()
