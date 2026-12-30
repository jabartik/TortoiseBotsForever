"""An active escort's attacker enters the ordinary group target checks."""

import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ATTACKERS = (ROOT / "ai/playerbot/strategy/values/AttackersValue.cpp").read_text()
ATTACK_TARGETS = (ROOT / "ai/playerbot/strategy/values/PossibleAttackTargetsValue.cpp").read_text()
ATTACKER_COUNT = (ROOT / "ai/playerbot/strategy/values/AttackerCountValues.cpp").read_text()
PLAN_POLICY = (ROOT / "ai/playerbot/DungeonPlanPolicy.h").read_text()
TANK_TARGET = (ROOT / "ai/playerbot/strategy/values/TargetValue.cpp").read_text()


class PlayerLedEscortWiringTest(unittest.TestCase):
    def test_escort_attacker_uses_the_existing_target_path(self):
        valid = ATTACKERS.split("bool AttackersValue::IsValid(", 1)[1]
        npc_branch = valid.split("else if (!enemyPlayer)", 1)[1].split("if (!selfDefence && IgnoreTarget", 1)[0]
        gate = "if (!isRtiTarget && !AttacksPartyEscort(target, playerToCheckAgainst))"
        self.assertIn(gate, npc_branch)
        self.assertLess(npc_branch.index("!InCombat("), npc_branch.index(gate))
        self.assertLess(npc_branch.index(gate), npc_branch.index("creature->IsInEvadeMode()"))
        self.assertNotIn("IsTank", npc_branch)
        self.assertIn('GetValue<std::list<ObjectGuid>>("attackers", 1)', ATTACKER_COUNT)
        self.assertIn('AI_VALUE(std::list<ObjectGuid>, "attackers")', ATTACK_TARGETS)
        find_target = TANK_TARGET.split("Unit* TargetValue::FindTarget(", 1)[1].split("\n}", 1)[0]
        self.assertIn('"possible attack targets"', find_target)

    def test_live_escort_qualifies_with_a_human_tank_and_non_tank_bots(self):
        self.assertIn("bool AttacksPartyEscort(", ATTACKERS)
        escort = ATTACKERS.split("bool AttacksPartyEscort(", 1)[1].split("\n}", 1)[0]
        self.assertNotIn("IsTank", escort)
        self.assertNotIn("DungeonPlanMgr.h", ATTACKERS)
        self.assertNotIn("escortEntries_", PLAN_POLICY)
        self.assertNotIn("IsNearbyEscort", PLAN_POLICY)
        for check in (
            "target->GetVictim()", "victim->ToCreature()", "!npc->IsPet()", "IsNonRaidDungeon()",
            "dynamic_cast<EscortAI*>", "HasEscortState(STATE_ESCORT_ESCORTING)",
            "group->GetLeaderGUID()", "IsRealPlayer(lead)", "!group->isRaidGroup()", "group->GetMembersCount() <= 5",
            "lead->IsInMap(viewer)", "npc->IsInMap(lead)", "npc->IsFriendlyTo(lead)", "lead->GetExactDist(npc)",
            "BotLedRunLeadOfParty(viewer).IsEmpty()",
        ):
            self.assertIn(check, escort)
        self.assertLess(escort.index("victim->ToCreature()"), escort.index("IsNonRaidDungeon()"))
        self.assertLess(escort.index("IsNonRaidDungeon()"), escort.index("dynamic_cast<EscortAI*>"))


if __name__ == "__main__":
    unittest.main()
