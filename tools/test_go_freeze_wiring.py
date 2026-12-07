"""The stale-combat rescue's two homes (order-bot freeze, w11).

The decision is pure (ai/playerbot/policy/combat/CombatIdlePolicy.h,
tools/test_combat_idle_policy.cpp). This pins where it runs and what feeds it:
the AI tick ends a core flag that outlived its fight, and self-defence answers
a hostile fighting the bot's totem/pet, because the core puts neither in the
bot's attacker set (Earthblade: 21:16-21:41 in Silithus, combat flag set,
engine non-combat, no target, 100% hp).
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
POLICY = (ROOT / "ai/playerbot/policy/combat/CombatIdlePolicy.h").read_text()
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
HEADER = (ROOT / "ai/playerbot/PlayerbotAI.h").read_text()
TRIGGERS = (ROOT / "ai/playerbot/strategy/triggers/GenericTriggers.cpp").read_text()


class GoFreezeWiring(unittest.TestCase):
    def test_the_tick_drops_the_stale_flag(self):
        self.assertIn('#include "playerbot/policy/combat/CombatIdlePolicy.h"', AI)
        self.assertIn("StaleCombatFlagDropDue(sServerFacade.IsInCombat(bot),\n                    IsStateActive(BotState::BOT_STATE_COMBAT), realFight, combatHeld, staleSeconds)", AI)
        self.assertIn("staleCombatSinceMs_", HEADER)
        # The drop is the core combat end, not a target reset.
        block = AI[AI.index("StaleCombatFlagDropDue(sServerFacade.IsInCombat(bot),"):]
        self.assertIn("bot->CombatStop();", block[:300])
        # The engine must have left combat on its own; the flag is what remains.
        self.assertIn("BOT_STATE_NON_COMBAT] && sServerFacade.IsInCombat(bot)", AI)

    def test_a_real_fight_vetoes_the_drop(self):
        self.assertIn("SelfDefenceTarget() != nullptr", AI)
        self.assertIn("IsGroupMemberNearInCombat()", AI)
        self.assertIn("bot->IsInFlight()", AI)
        self.assertIn("IsDungeon()", AI)
        self.assertIn("InBattleground()", AI)
        self.assertIn("bot->duel && bot->duel->Opponent", AI)

    def test_self_defence_sees_a_fight_on_a_controlled_unit(self):
        self.assertIn('#include "host/TbGridHelpers.h"', AI)
        self.assertIn("TortoiseBots::units::ForEachControlledUnit(bot", AI)
        self.assertIn("controlled->getAttackers()", AI)
        self.assertIn("creature->IsInEvadeMode() || creature->CanNotReachTarget()", AI)
        self.assertIn("sPlayerbotAIConfig.reactDistance", AI)

    def test_an_unreachable_held_target_no_longer_vetoes_the_answer(self):
        block = TRIGGERS[TRIGGERS.index("auto fightingElsewhere"):]
        self.assertIn("creature->IsInEvadeMode() || creature->CanNotReachTarget()", block[:900])

    def test_the_windows(self):
        self.assertIn("STALE_COMBAT_FLAG_DROP_SECONDS = 15", POLICY)
        self.assertIn("COMBAT_IDLE_EXIT_SECONDS = 30", POLICY)


if __name__ == "__main__":
    unittest.main()
