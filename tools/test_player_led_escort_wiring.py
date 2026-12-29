"""An active escort's attacker enters the ordinary tank target check."""

import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ATTACKERS = (ROOT / "ai/playerbot/strategy/values/AttackersValue.cpp").read_text()
ATTACK_TARGETS = (ROOT / "ai/playerbot/strategy/values/PossibleAttackTargetsValue.cpp").read_text()
TANK_TARGET = (ROOT / "ai/playerbot/strategy/values/TargetValue.cpp").read_text()


class PlayerLedEscortWiringTest(unittest.TestCase):
    def test_escort_attacker_uses_the_existing_target_path(self):
        valid = ATTACKERS.split("bool AttackersValue::IsValid(", 1)[1]
        npc_branch = valid.split("else if (!enemyPlayer)", 1)[1].split("if (!selfDefence && IgnoreTarget", 1)[0]
        self.assertIn("if (!isRtiTarget && !escortAttacker)", npc_branch)
        self.assertLess(npc_branch.index("!InCombat("), npc_branch.index("bool const escortAttacker"))
        self.assertIn("creature->IsInEvadeMode()", npc_branch)
        for check in (
            "target->GetVictim()",
            "PlayerbotAI::IsTank(playerToCheckAgainst)",
            "HasEscortState(STATE_ESCORT_ESCORTING)",
            "IsRealPlayer(lead)",
            "npc->IsFriendlyTo(lead)",
            "DungeonPlanSnapshot()->IsNearbyEscort",
            "IsNonRaidDungeon()",
            "BotLedRunLeadOfParty(playerToCheckAgainst).IsEmpty()",
        ):
            self.assertIn(check, npc_branch)
        self.assertIn('AI_VALUE(std::list<ObjectGuid>, "attackers")', ATTACK_TARGETS)
        find_target = TANK_TARGET.split("Unit* TargetValue::FindTarget(", 1)[1].split("\n}", 1)[0]
        self.assertIn('"possible attack targets"', find_target)


if __name__ == "__main__":
    unittest.main()
