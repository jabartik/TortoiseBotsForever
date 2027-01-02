"""Wiring checks for rogue strike recovery and its run trace."""

import pathlib
import re
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


class RogueStrikeRecoveryWiring(unittest.TestCase):
    def test_actual_cast_and_landed_white_swing_feed_the_recovery(self):
        spells = read("ai/playerbot/PlayerbotAISpells.cpp")
        self.assertTrue(
            re.search(r"spellSuccess = spell->prepare\(targets\);\s+if .*CLASS_ROGUE.*\s+NoteRogueStrike", spells),
            "The strike recovery needs the result of the real cast preparation",
        )
        script = read("forever/src/TbScripts.cpp")
        self.assertIn("if (!spellId && landed && outcome != HIT_OUTCOME_OTHER)", script)
        self.assertIn("NoteDungeonPullHit(attacker, victim, tbhost::botai::DungeonPullHit::Melee)", script)
        feed = read("forever/src/host/TbHostBehaviourFeed.cpp")
        self.assertIn("ai->rogueStrike.whiteHit = {victim->GetGUID(), WorldTimer::getMSTime()}", feed)

    def test_streak_and_move_respect_hit_target_timers_and_holds(self):
        feed = read("forever/src/host/TbHostBehaviourFeed.cpp")
        recovery = feed.partition("void PlayerbotAI::NoteRogueStrike(")[2].partition("\n}\n")[0]
        self.assertTrue(recovery, "Strike recovery needs an implementation")
        for check in ("SPELL_FAILED_NO_POWER", "SPELL_FAILED_NOT_READY", "bot->GetVictim() != target",
                      "whiteHit.first != victim", "now - *first < 3000", "now - *strikeMoveMs < 5000",
                      "RunHoldActive()", 'HasStrategy("stay", GetState())', "!CanMove()", "move.launchGuard",
                      "move.MoveNear("):
            self.assertIn(check, recovery)
        self.assertLess(recovery.index("strikeMoveMs = now"), recovery.index("move.MoveNear("))
        movement = read("ai/playerbot/strategy/actions/MovementActions.cpp")
        chooser = movement.split("bool MovementAction::MoveNear(WorldObject*")[1].split("\n}\n", 1)[0]
        self.assertLess(chooser.index("SameLevelFloorHeight("), chooser.index("MoveTo("))

    def test_core_code_is_traced_once_and_resets_when_combat_ends(self):
        feed = read("forever/src/host/TbHostBehaviourFeed.cpp")
        self.assertIn("if (!std::exchange(traced, true))", feed)
        self.assertIn('logEvent(this, "rogue_strike_refused", std::to_string(spell), std::to_string(result))', feed)
        self.assertIn('eventName == "rogue_strike_refused"', read("runtime/RunTrace.cpp"))
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertRegex(ai, r"void PlayerbotAI::OnCombatEnded\(\)\s+\{\s+rogueStrike = \{\};")


if __name__ == "__main__":
    unittest.main()
