"""Pins for checking spell approaches in a player's dungeon party."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
REACH = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.h").read_text()
MOVE = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
RAISE = (ROOT / "ai/playerbot/policy/death/PartyRaisePolicy.h").read_text()


def section(source, start, end):
    begin = source.index(start)
    return source[begin:source.index(end, begin + len(start))]


class SpellReachIdleWiring(unittest.TestCase):
    def test_step_down_checks_the_legs_the_bot_will_walk(self):
        self.assertRegex(REACH, r"StepDownOffLedge\(target,[^;]+CheckSpellReachIdle\(target\)\)")
        step = section(MOVE, "bool MovementAction::StepDownOffLedge(", "bool MovementAction::")
        self.assertIn("CollisionIdlePacksRead(ai, bot,", step)
        self.assertIn("WalkWakesIdlePack(bot, {{from.x, from.y, from.z}, {edge.x, edge.y, edge.z}", step)
        self.assertIn("{point.x, point.y, point.z}}, packs)", step)
        self.assertIn("pathFromLanding, wakes)", step)

    def test_both_reaches_pass_the_configured_chase_angle(self):
        reach = section(REACH, "virtual bool MoveIntoRange(Unit* target, float distance)", "bool MoveIntoRangeAlongPath(")
        pull = section(REACH, "class ReachPullAction", "class ReachPartyMemberToResurrectAction")
        angle = "ReachChaseAngle(bot, target, sPlayerbotAIConfig.chaseKeepsSide)"
        for source, distance in ((reach, "distance"), (pull, "runTank ? 0.0f : distance")):
            with self.subTest(distance=distance):
                call = rf"ChaseTo\(target, {re.escape(distance)},\s*{re.escape(angle)}\);"
                self.assertIsNotNone(re.search(call, source), "ChaseTo must use the configured angle")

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
        self.assertIn("return ChaseTo(target, distance,", move)

    def test_hunter_without_a_refused_walk_keeps_the_melee_fallback(self):
        los = section(REACH, "bool MoveIntoRangeToLos(", "virtual bool RequiresAttackableTarget()")
        self.assertNotIn("check.packs.empty()", los)
        self.assertEqual(los.count("isRangedHunter && !check.refused"), 3)
        self.assertIn("return !check.refused && (isRangedHunter || (map->IsDungeon() && bot->GetGroup()));", los)

    def test_hidden_chase_checks_its_actual_destination(self):
        move = section(REACH, "virtual bool MoveIntoRange(Unit* target, float distance)",
                       "bool MoveIntoRangeAlongPath(")
        self.assertIn("if (handOff)\n                    chase = !check.refused && check.Clear(targetPosition);", move)
        self.assertLess(move.index("check.Clear(targetPosition)"), move.index("return ChaseTo(target, distance"))
        self.assertIn("if (chase && !check.refused)", move)

    def test_failed_path_and_fallback_walks_record_the_normal_cooldown(self):
        path = section(REACH, "bool MoveIntoRangeAlongPath(", "bool WalkIntoSight(")
        self.assertIn("if (!choice.valid)\n                    return failApproach();",
                      path[path.index("SelectClearSpellReachPoint("):])
        move = section(REACH, "virtual bool MoveIntoRange(Unit* target, float distance)",
                       "bool MoveIntoRangeAlongPath(")
        self.assertLess(move.index("RangedPathApproachFailCooldownActive("), move.index("MoveIntoRangeAlongPath("))
        self.assertLess(move.index("else if (distance > 0.0f && !pathCooling)"), move.index("MoveTo(destination.getMapId()"))
        self.assertLess(move.index("MoveTo(destination.getMapId()"), move.index("NoteRangedPathApproachResult("))


if __name__ == "__main__":
    unittest.main()
