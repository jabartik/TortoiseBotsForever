"""Pins for checking spell approaches in a player's dungeon party."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
REACH = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.h").read_text()
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
RAISE = (ROOT / "ai/playerbot/policy/death/PartyRaisePolicy.h").read_text()


def section(source, start, end):
    begin = source.index(start)
    return source[begin:source.index(end, begin + len(start))]


class SpellReachIdleWiring(unittest.TestCase):
    def test_only_player_party_spell_reach_uses_the_guard(self):
        spell = section(REACH, "class ReachSpellAction", "class RangedSightWalkAction")
        guard = section(spell, "bool CheckSpellReachIdle(Unit* target)", "\n        }")
        for needle in ("ai->InPlayerLedDungeon()", "ai->IsRanged(bot)", "ai->IsHeal(bot)",
                       "sServerFacade.IsHostileTo(bot, target)", "target->GetVictim() == bot",
                       '"explicit attack target")->Get() == target->GetGUID()', "ai::TargetOrderedByPlayer(ai, bot)"):
            self.assertIn(needle, guard)
        self.assertEqual(REACH.count("CheckSpellReachIdle(Unit* target) const override"), 1)

    def test_scope_excludes_active_runs_raids_and_outdoors(self):
        self.assertIn("CheckSpellReachIdle(target)", REACH)
        scope = section(AI, "PlayerbotAI::PlayerPartyRaiseScope()", "bool PlayerbotAI::InPlayerLedOutdoors()")
        self.assertIn("BotInLiveRun(bot)", scope)
        self.assertIn("map->IsDungeon() && !map->IsRaid()", scope)
        self.assertIn("PlayerPartyRaiseScope() == TortoiseBots::partyraise::RaiseScope::Dungeon", scope)
        self.assertIn("inRaid || inBattleground || inLiveRun", RAISE)
        self.assertIn("inFiveManDungeon ? RaiseScope::Dungeon : RaiseScope::Outdoors", RAISE)

    def test_checks_candidates_before_walking_and_continues_search(self):
        path = section(REACH, "bool MoveIntoRangeAlongPath(", "bool WalkIntoSight(")
        los = section(REACH, "bool MoveIntoRangeToLos(", "virtual bool RequiresAttackableTarget()")
        self.assertLess(path.index("SelectClearSpellReachPoint("), path.index("MoveTo(destination.getMapId()"))
        self.assertEqual(los.count("if (!check.Clear(cand))\n                        continue;"), 2)
        self.assertLess(los.index("check.Clear(cand)"), los.index("foundSafe = true;"))
        self.assertIn("ai::WalkWakesIdlePack(bot, WorldPosition(bot), spot, packs)", REACH)

    def test_retry_precedes_pack_read_and_fallback_walks_to_checked_stop(self):
        move = section(REACH, "virtual bool MoveIntoRange(Unit* target, float distance)",
                       "bool MoveIntoRangeAlongPath(")
        self.assertEqual(move.count("CollisionIdlePacksRead("), 1)
        self.assertLess(move.index("SpellReachSearchDue("), move.index("CollisionIdlePacksRead("))
        self.assertLess(move.index("CollisionIdlePacksRead("), move.index("MoveIntoRangeAlongPath("))
        self.assertLess(move.index("MoveIntoRangeToLos("), move.index("SpellReachStopPoint("))
        self.assertLess(move.index("check.Clear(destination)"), move.index("MoveTo(destination.getMapId()"))
        self.assertIn("return NoteReachHeld(ai, MOVE_FAIL_HELD_CLEAR_IDLE);", move)
        self.assertIn("return ChaseTo(target, distance, target ? bot->GetAbsoluteAngle(target) : 0.0f);", move)


if __name__ == "__main__":
    unittest.main()
