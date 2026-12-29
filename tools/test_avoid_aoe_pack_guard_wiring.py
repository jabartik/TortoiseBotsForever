#!/usr/bin/env python3
"""Wiring pins for AiPlayerbot.AvoidAoePackGuard (#1265): the step out of a ground effect neither lands by nor walks past a
pack nobody has pulled. The rules are tools/test_avoid_aoe_policy.cpp's; these pin the glue no policy test compiles.

Run: python3 -m unittest tools/test_avoid_aoe_pack_guard_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def text(path):
    return (ROOT / path).read_text()


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


MOVE = text("ai/playerbot/strategy/actions/MovementActions.cpp")
STEP = body(MOVE, "bool AvoidAoeAction::StrafeToSafety(")
SLEEPERS = body(MOVE, "void AvoidAoeAction::PackSleepers(")


class AvoidAoePackGuardWiringTest(unittest.TestCase):
    def test_the_key_is_off_by_default(self):
        self.assertIn('avoidAoePackGuard = config.GetBoolDefault("AiPlayerbot.AvoidAoePackGuard", false);',
                      text("ai/playerbot/PlayerbotAIConfig.cpp"))
        self.assertIn("AiPlayerbot.AvoidAoePackGuard = 0", text("forever/conf/aiplayerbot.conf.dist"))
        self.assertIn("AoePackGuardOn(sPlayerbotAIConfig.avoidAoePackGuard || runRule || corpseCloud,",
                      body(MOVE, "bool AvoidAoeAction::PackGuardOn() const"))
        self.assertIn("bool const packGuard = PackGuardOn();", STEP)

    def test_the_enemy_read_is_the_guards_own_and_no_shared_list_can_switch_it_off(self):
        self.assertNotIn('"possible targets no los"', STEP)
        self.assertIn("if (AoeEnemyReadDue(packEnemiesMs, readNow)", STEP)
        self.assertIn("PackSleepers(sleepers, sleeperUnits);", STEP)
        self.assertIn("bot->GetCreatureListWithEntryInGrid(found, 0, kAoePackReadYd);", STEP)
        self.assertIn("packGuard ? noFlatGuard : AI_VALUE(std::list<ObjectGuid>, \"possible targets\");", STEP)
        self.assertIn("creature->IsInCombat() || creature->GetVictim()", SLEEPERS)
        self.assertIn("AggroWakeRangeYd(creature->GetAttackDistance(bot)", SLEEPERS)
        self.assertIn("creature->CanFly() ? wakeYd + kAoePackMarginYd", SLEEPERS)
        self.assertIn("CREATURE_Z_ATTACK_RANGE + creature->m_CombatDistance + creature->GetCombatReach() + bot->GetCombatReach()", SLEEPERS)

    def test_every_guarded_walk_is_judged_again_at_its_launch(self):
        launch = STEP[STEP.index("LaunchGuard const exitAllowed"):STEP.index("#1265 ledge hold: a landing")]
        self.assertIn("launchGuard = [&](std::vector<G3D::Vector3> const& vertices)", launch)
        self.assertIn("launched = exitAllowed(vertices);", launch)
        self.assertIn("AoeLaunchAllowed(", launch)
        self.assertIn("CollectDamagingTrapHazardsAt(ai, bot, end.x, end.y, end.z,", launch)
        self.assertIn("CollectDamagingDynObjHazardsAt(ai, bot, end.x, end.y, end.z,", launch)
        self.assertIn("launchGuard = nullptr;", launch)
        self.assertIn("return moved && launched;", launch)
        # anchored, ordinary, ring, member and trail all walk through it
        self.assertEqual(STEP.count("guardedMove("), 5)
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertIn("!launchGuard && !movePath.GetPath().empty()", dispatch)
        self.assertEqual(dispatch.count("!launchGuard(pointPath)"), 1)
        final_guard = dispatch.index("if (launchGuard && !launchGuard(pointPath))")
        self.assertLess(dispatch.index("pointPath.swap(doorPrefix)"), final_guard)
        self.assertLess(final_guard, dispatch.index("if (fixedSpline || approachingDoor || groundLeader)"))
        self.assertRegex(dispatch, r"if \(launchGuard && !launchGuard\(pointPath\)\)[^{]*\{[^}]*return false;")
        land = body(MOVE, "bool MovementAction::LaunchLandWalk(")
        land_guard = land.index("if (launchGuard && !(*launchGuard)(points))")
        self.assertEqual(land.count("!(*launchGuard)(points)"), 1)
        self.assertLess(land.index("points = std::move(*replacement);"), land_guard)
        self.assertLess(land_guard, land.index("bot->GetMotionMaster()->Add("))
        self.assertLess(land_guard, land.index("init.MovebyPath(points);"))
        self.assertRegex(land, r"if \(launchGuard && !\(\*launchGuard\)\(points\)\)\s*return false;")
        escape = body(MOVE, "std::optional<bool> MeshHoleEscape(")
        self.assertLess(escape.index("!(*launchGuard)(points)"), escape.index("init.MovebyPath(points);"))

    def test_a_member_far_off_is_read_for_the_effects_round_him(self):
        member = STEP[STEP.index("auto toMember = [&]()"):STEP.index("auto noMargin = [&]()")]
        self.assertIn("CollectDamagingTrapHazardsAt(ai, bot, m.pos.x, m.pos.y, m.pos.z,", member)
        self.assertIn("CollectDamagingDynObjHazardsAt(ai, bot, m.pos.x, m.pos.y, m.pos.z,", member)

    def test_a_queued_single_point_move_is_no_launch_under_the_guard(self):
        launch = STEP[STEP.index("auto guardedMove = ["):STEP.index("#1265 ledge hold: a landing")]
        self.assertLess(launch.index("if (route.size() < 2)\n            return false;"), launch.index("MoveTo2("))
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        single = dispatch.index("if (!generatePath && launchGuard)")
        self.assertLess(single, dispatch.index("ai::RunDoorPoint(ai, bot, movePosition.GetMapId(),"))
        self.assertIn("return false;", dispatch[single:single + 250])

    def test_cloud_exit_with_ledge_hold_off_keeps_the_resumable_point_generator(self):
        launch = STEP[STEP.index("auto guardedMove = ["):STEP.index("#1265 ledge hold: a landing")]
        self.assertIn("&route);", launch)
        self.assertNotIn("fixedSpline", launch)
        self.assertIn("bool fixedSpline = false", text("ai/playerbot/strategy/actions/MovementActions.h"))
        move = body(MOVE, "bool MovementAction::MoveTo2(")
        self.assertRegex(move, r"DispatchMovement\([^;]+clouds, leadTrackPath, "
                               r"fixedSpline \|\| playerDungeonDoor, swimLeg,\s*"
                               r"readDetour \? followLeader : nullptr, followTarget, allowShortDetour, partLeader\)")
        self.assertIn("if (!fixedSpline && !playerDungeonDoor && FlyDirect(", move)
        self.assertIn("if (!fixedSpline && !(followWalk && ai::GroundFollowLeader(ai, bot, followTarget)))\n"
                      "            TryPlaceUnstick(lastMove);", move)
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertIn("if (path.size() < 2 && (!singlePointMove || fixedSpline))", dispatch)
        exit_check = dispatch.index("if (ai::PathCrossesExit(bot, pointPath)")
        self.assertLess(dispatch.index("pointPath.swap(doorPrefix)"), exit_check)
        branch = dispatch[exit_check:dispatch.index("init.MovebyPath(pointPath);", exit_check)]
        self.assertRegex(branch, r"if \(fixedSpline \|\| approachingDoor \|\| groundLeader\)\s*\{[\s\S]+?mm\.MoveIdle\(\);[\s\S]+?else\s+\{[^}]+"
                                 r"mm\.Add\(new DispatchedPathPointGenerator\(")

    def test_a_guarded_walk_breaks_a_cast_only_once_it_launched(self):
        move = body(MOVE, "bool MovementAction::MoveTo2(")
        self.assertIn("bool const castCutWaits = supportWalkRouteGuard || ledgeStep || "
                      "static_cast<bool>(launchGuard) || clouds || swimLeg;", move)
        self.assertRegex(move, r"if \(!dispatchLaunched &&\s+\(swimLeg \|\| ledgeStep \|\| launchGuard \|\|")
        self.assertIn("if (castCutWaits && dispatchLaunched && bot == mover", move)

    def test_the_trail_is_tried_before_it_stays_and_every_branch_is_named(self):
        self.assertLess(STEP.index("AoeRingSearch("), STEP.index("AoeTrailBack("))
        self.assertLess(STEP.index("AoeTrailBack("), STEP.index('NotePackStep("stays"'))
        for branch in ("ordinary", "member", "trail", "stays"):
            self.assertIn(f'NotePackStep("{branch}"', STEP)
        self.assertIn('char const* ringBranch = "ring";', STEP)
        self.assertIn("NotePackStep(ringBranch,", STEP)
        note = body(MOVE, "void AvoidAoeAction::NotePackStep(")
        self.assertIn("TortoiseBots::run::NoteCloudStep(bot, why);", note)
        self.assertIn("NoteReactionStep(", note)
        run = text("forever/src/host/run/TbRun.cpp")
        self.assertIn('"cloud-step"', body(run, "void DrainCloudStepNotes()"))
        self.assertIn("DrainCloudStepNotes();", run)

    def test_the_last_resort_walks_to_a_member_drops_the_margin_then_stays(self):
        self.assertIn("AoeLastResortRun(bot->IsInCombat(), toMember, noMargin, alongTrail)", STEP)
        self.assertIn("int const at = AoePickMember(members, AoePoint{ botPos.getX(), botPos.getY(), botPos.getZ() },", STEP)
        self.assertIn("packMarginYd = 0.0f;", STEP)
        self.assertIn("packMarginYd = kAoePackMarginYd;", STEP)
        self.assertIn('ringBranch = "no-margin";', STEP)

    def test_the_walk_to_a_member_judges_the_whole_way_and_stops_where_it_is_clear(self):
        member = STEP[STEP.index("auto toMember = [&]()"):STEP.index("auto noMargin = [&]()")]
        self.assertLess(member.index("wakesPack(way)"), member.index("AoeFirstClearOnWay(way, clearThere, stop)"))
        self.assertIn("return guardedMove(stop.x, stop.y, stop.z, botPos.getPathTo(part, bot));", member)
        self.assertNotIn("walkTo(", member)

    def test_a_bot_that_stays_keeps_its_cast_and_looks_again_after_a_second(self):
        header = text("ai/playerbot/strategy/actions/MovementActions.h")
        cls = header[header.index("class AvoidAoeAction"):header.index("enum class AoeStepOutcome")]
        self.assertIn("virtual bool ReactionExemptFromStandDown() const override;", cls)
        for name in ("ReactionExemptFromStandDown", "ReactionDefersCastBreak"):
            self.assertIn("PackGuardOn()", body(MOVE, f"bool AvoidAoeAction::{name}() const"))
        useful = body(MOVE, "bool AvoidAoeAction::isUseful()")
        self.assertIn("return !PackSearchBackedOff();", useful)
        self.assertNotIn("return true;", useful)
        self.assertNotIn("kAoePackRetryMs", STEP)
        self.assertIn("kAoePackRetryMs", body(MOVE, "bool AvoidAoeAction::PackSearchBackedOff() const"))

    def test_passive_hostiles_and_totems_are_no_pack(self):
        self.assertIn("creature->IsTotem() || creature->HasReactState(REACT_PASSIVE)", SLEEPERS)

    def test_the_own_trail_is_kept_only_with_the_key(self):
        trail = body(text("ai/playerbot/PlayerbotAI.cpp"), "void PlayerbotAI::UpdateOwnTrail()")
        self.assertIn("!sPlayerbotAIConfig.avoidAoePackGuard", trail)
        self.assertIn("FollowTrailRecord(ownTrail", trail)


if __name__ == "__main__":
    unittest.main()
