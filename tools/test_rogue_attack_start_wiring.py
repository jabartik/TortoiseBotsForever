"""Regression checks for the ordered rogue's first attack and fishing cleanup."""

import pathlib
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]
AI = ROOT / "ai/playerbot"
ACTIONS = AI / "strategy/actions"


def block(path, start, end="\n}"):
    source = path.read_text()
    if start not in source:
        return ""
    begin = source.index(start)
    return source[begin:source.index(end, begin + len(start))]


class RogueAttackStartTest(unittest.TestCase):
    def test_attack_ends_fishing_before_relying_on_core_combat(self):
        attack = block(ACTIONS / "AttackAction.cpp", "bool AttackAction::Attack(")
        self.assertIn("if (acceptCurrentVictim && tbhost::fishing::StopForCombat(ai))", attack)
        self.assertLess(attack.index("StopForCombat(ai)"), attack.index("bot->Attack(target, meleeEval)"))
        self.assertIn("ai->ClearActionClock()", attack)

    def test_fishing_cleanup_cancels_cast_and_recovers_a_pole_without_an_errand(self):
        fishing = ROOT / "forever/src/host/TbHostFishing.cpp"
        stop = block(fishing, "bool StopForCombat(")
        self.assertIn("CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL", stop)
        self.assertIn("IsFishingSpell(bot->GetCurrentSpell(slot))", stop)
        self.assertIn("Finish(bot, it->second, \"combat\")", stop)
        self.assertIn("EndIdleSession(bot, \"combat\")", stop)
        self.assertIn("RepairPoleInHand(bot)", stop)

    def test_fishing_restores_the_displaced_off_hand(self):
        fishing = ROOT / "forever/src/host/TbHostFishing.cpp"
        self.assertIn("errand.previousOffHand = offHand->GetGUID()", fishing.read_text())
        restore = block(fishing, "void RestoreWeapon(")
        self.assertIn("bot->GetItemByGuid(errand.previousOffHand)", restore)
        self.assertIn("EQUIPMENT_SLOT_OFFHAND", restore)

    def test_failed_opener_has_a_deadline_shared_by_attack_actions(self):
        attack = block(ACTIONS / "AttackAction.cpp", "bool AttackAction::Attack(")
        self.assertIn("ai->BeginOrderedRogueOpener(guid)", attack)
        self.assertIn("ai->OrderedRogueOpenerExpired(guid)", attack)
        begin = block(AI / "PlayerbotAI.cpp", "void PlayerbotAI::BeginOrderedRogueOpener(")
        self.assertIn("orderedRogueOpenerTarget_ == target", begin)
        expired = block(AI / "PlayerbotAI.cpp", "bool PlayerbotAI::OrderedRogueOpenerExpired(")
        self.assertIn("ai::kStealthHoldTimeoutMs", expired)

    def test_position_wait_cannot_starve_the_openers_fallback_swing(self):
        update = (AI / "PlayerbotAI.cpp").read_text()
        self.assertIn("UpdateOrderedRogueOpener();", update)
        self.assertLess(update.index("UpdateOrderedRogueOpener();"), update.index("&& CanUpdateAIInternal())"))
        fallback = block(AI / "PlayerbotAI.cpp", "void PlayerbotAI::UpdateOrderedRogueOpener(")
        self.assertIn("OrderedRogueOpenerExpired", fallback)
        self.assertIn("WaitForAttackStrategy::ShouldWait(this)", fallback)
        self.assertIn("MeleeAction attack(this)", fallback)
        self.assertIn("attack.Execute(event)", fallback)

    def test_auto_stealth_leaves_an_armed_order_alone_while_the_core_is_quiet(self):
        triggers = AI / "strategy/rogue/RogueTriggers.h"
        stealth = block(triggers, "class StealthTrigger :", "\n    };")
        self.assertIn("bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING)", stealth)
        self.assertIn("ai->IsOrderedRogueTarget(bot->GetVictim())", stealth)

    def test_qualified_melee_reach_keeps_the_core_melee_stop_distance(self):
        reach = ACTIONS / "ReachTargetActions.h"
        melee = block(reach, "class ReachMeleeAction :", "\n    class Reach")
        self.assertIn("ReachTargetAction::Qualify(qualifier)", melee)
        self.assertIn("range = 0.0f", melee)
        self.assertIn("if (meleeFallback)\n            return bot->IsWithinMeleeRange(target);", reach.read_text())

    def test_unreachable_rear_slot_falls_back_to_a_plain_melee_chase(self):
        chase = block(ACTIONS / "MovementActions.cpp", "bool MovementAction::ChaseNearTarget(")
        self.assertIn("if (rearSlot && (path.empty() ||", chase)
        self.assertIn("targetPosition.distance(path.back()) >= bot->GetMeleeRange(chased)", chase)

    def test_repeating_a_melee_chase_preserves_the_ordered_rogues_swing(self):
        chase = block(ACTIONS / "MovementActions.cpp", "bool MovementAction::ChaseNearTarget(")
        self.assertIn("ai->IsOrderedRogueTarget(chased)", chase)
        self.assertIn("bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING)", chase)
        self.assertEqual(chase.count("keepChaseVictim();"), 2)

    def test_enemy_path_failure_does_not_drop_an_ordered_enemy_in_melee(self):
        invalid = (AI / "strategy/values/InvalidTargetValue.cpp").read_text()
        self.assertIn("creature->CanNotReachTarget() &&", invalid)
        self.assertIn("!ai->OrderedRogueTargetInReach(target)", invalid)
        engaged = block(AI / "strategy/triggers/BotStateTriggers.cpp", "bool CombatOrderEngaged(", "\n    }")
        self.assertLess(engaged.index("creature->IsInEvadeMode()"), engaged.index("OrderedRogueTargetInReach(target)"))
        self.assertLess(engaged.index("OrderedRogueTargetInReach(target)"), engaged.index("creature->CanNotReachTarget()"))


if __name__ == "__main__":
    unittest.main()
