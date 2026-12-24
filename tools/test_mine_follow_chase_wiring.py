"""#1116: a live Gnomeregan mine (AvoidAoePolicy.h kProximityMines) holds native follow and the chase fallback like a keep-out row
(on the bot's own floor), and the stand-pull walk is judged by the path the leash's own MOVE_PATHFINDING walk takes, not only its
straight line. The pure rules are in tools/test_avoid_aoe_policy.cpp; these pins keep the glue the policy cannot see."""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
MOVEMENT = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
REACH = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
KEEPOUT = (ROOT / "ai/playerbot/policy/loot/CreatureAuraKeepoutPolicy.h").read_text()
AVOID = (ROOT / "ai/playerbot/AvoidAoePolicy.h").read_text()


# Every call that starts or continues a movement: nothing of these may run in a lane before its mine guard, except the
# follow lane's listed special branches below.
DISPATCH = re.compile(r"\b(MoveTo2?|MoveFollow|MoveChase|StandLeashGuardedFollow|MovePoint\w*|MoveNear\w*|MoveIdle)\(")


def body(text, start, end="\n}\n"):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class MineFollowChaseWiringTest(unittest.TestCase):
    def test_hold_outside_keepout_uses_the_mine_row(self):
        fn = body(MOVEMENT, "bool MovementAction::HoldOutsideKeepout(")
        self.assertIn("FindProximityMine(unit->GetMapId(), unit->GetEntry())", fn)
        self.assertIn("ProximityMineKeepoutRowAt(*mine, unit->GetCombatReach(), bot->GetCombatReach(),", fn)
        self.assertIn("ProximityMineHoldDz(unit->GetPositionZ(), bot->GetPositionZ(), gz)", fn)
        # The goal's height reaches the hold from both callers: follow and chase pass the target's z.
        self.assertIn("HoldOutsideKeepout(slotX, slotY, target->GetPositionZ(), target->GetPositionX(), target->GetPositionY(),", MOVEMENT)
        self.assertIn("HoldOutsideKeepout(gx, gy, target->GetPositionZ(), gx, gy, keepoutChaseEngaged, CHASE_MOTION_TYPE,", MOVEMENT)
        # Judged on the trigger's own terms, exactly as GenericTriggers.cpp registers the mine's hazard.
        self.assertIn("ProximityMineAvoidedBy(true, sServerFacade.IsAlive(unit), sServerFacade.IsHostileTo(unit, bot),", fn)
        self.assertIn("PlayerbotAI::IsTank(bot), bot->IsInCombat(), armed, armingLeftMs, mineLeadMs)", fn)
        # The listed rows keep their own gate; the mine row bypasses it and skips the tank-chase test (never tank-exempt).
        applies = fn.index("if (!CreatureAuraKeepoutApplies(true, row, true, true, guid == explicitTarget))")
        tank = fn.index("if (tankChase && CreatureAuraChaseExempt(*row, true))")
        self.assertLess(applies, tank)
        self.assertLess(tank, fn.index("PlanCreatureAuraFollow("))

    def test_chase_hold_does_not_skip_a_mine_map_for_a_tank(self):
        fn = body(MOVEMENT, "bool MovementAction::HoldChaseOutsideKeepout(")
        self.assertIn("!ProximityMineMapListed(bot->GetMapId())", fn)
        self.assertIn("inline bool ProximityMineMapListed", AVOID)

    def test_the_mine_row_is_the_ring_and_never_tank_exempt(self):
        fn = body(KEEPOUT, "inline CreatureAuraKeepout ProximityMineKeepoutRow(", "\n    }\n")
        # #1133: the hold's ring is the reach-aware one the step-out uses, never the reach-free trigger plus margin.
        self.assertIn("float const ring = ProximityMineRingYd(mine, mineReach, botReach);", fn)
        self.assertNotIn("ProximityMineRingYd(mine),", fn)

    def test_stand_pull_walk_is_judged_by_its_path(self):
        fn = body(REACH, "bool ai::StandPullWalkEntersMineRing(")
        self.assertIn("return StandPullWalkPathEntersMineRing(bot, walkPath, farYd);", fn)
        helper = body(REACH, "static bool StandPullWalkPathEntersMineRing(")
        self.assertIn("PathEntersAoeHazard", helper)
        # The leash's own MOVE_PATHFINDING walk: one CalculatePath, its GetPath() as-is (it already starts at the bot).
        self.assertIn("PathGenerator path(bot)", fn)
        self.assertIn("path.CalculatePath(x, y, z, false)", fn)
        self.assertIn("PATHFIND_NOPATH", fn)
        self.assertIn("path.GetPath()", fn)
        self.assertNotIn("GetPathTo(", fn)
        # #1248 pin: the scan reaches the farthest path point, so a mine on a detour is found;
        # the farthest distance is measured over every path point, and the straight-line
        # two-point path is the fallback when the navmesh gives no usable path (the old
        # chord-only implementation called WalkEntersAoeHazard on the bot -> goal line).
        self.assertIn("for (G3D::Vector3 const& point : path.GetPath())", fn)
        self.assertIn("if (dist > farYd)", fn)
        self.assertIn("farYd = dist;", fn)
        self.assertIn("ai::ProximityMineScanYd(mine, farYd)", helper)
        self.assertIn("if (walkPath.size() < 2)", fn)
        self.assertIn("walkPath = { { bx, by, bz }, { x, y, z } };", fn)
        self.assertIn("float const dx = x - bx, dy = y - by;", fn)
        self.assertIn("farYd = std::sqrt(dx * dx + dy * dy);", fn)
        self.assertIn("ai::PathEntersAoeHazard(ai::ProximityMineCircle(", helper)
        self.assertNotIn("WalkEntersAoeHazard(", fn)
        self.assertIn("inline bool PathEntersAoeHazard", AVOID)

    def test_both_guards_run_before_the_native_follow_and_chase(self):
        # #1248 pin: the mine eligibility and reach/height ring guards run at the start of
        # each movement lane, before the native follow or chase dispatch, so a live armed
        # mine on map 90 stops both starts and clearing it lets both resume independently.
        follow = body(MOVEMENT, "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        guard = follow.index("if (sPlayerbotAIConfig.avoidCreatureAuras && HoldFollowOutsideKeepout(target, distance, angle))")
        self.assertLess(guard, follow.index("mm.MoveFollow(target, distance, ChaseAngle(angle));"))
        self.assertLess(guard, follow.index("StandLeashGuardedFollow("))
        chase = body(MOVEMENT, "bool MovementAction::ChaseTo(WorldObject* obj, float distance, float angle)")
        chase_guard = chase.index("if (sPlayerbotAIConfig.avoidCreatureAuras && HoldChaseOutsideKeepout(obj, distance))")
        self.assertLess(chase_guard, chase.index("return MoveTo(targetPosition.GetMapId()"))
        self.assertLess(chase_guard, chase.index("mm.MoveChase("))
        self.assertLess(chase_guard, chase.index("MoveTo(obj->GetMapId(), destX, destY, destZ)"))

    FOLLOW_GUARD = "if (sPlayerbotAIConfig.avoidCreatureAuras && HoldFollowOutsideKeepout(target, distance, angle))"
    CHASE_GUARD = "if (sPlayerbotAIConfig.avoidCreatureAuras && HoldChaseOutsideKeepout(obj, distance))"

    def test_each_guard_stops_its_lane_and_nothing_dispatches_first(self):
        # The dispatch of a lane is stopped only when the guard's `return true;` is really the next statement: with the guard
        # returning nothing (a no-op) the native follow / chase below it would start with the mine live.
        follow = body(MOVEMENT, "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        chase = body(MOVEMENT, "bool MovementAction::ChaseTo(WorldObject* obj, float distance, float angle)")
        for lane, guard in ((follow, self.FOLLOW_GUARD), (chase, self.CHASE_GUARD)):
            self.assertEqual(lane.count(guard), 1)
            i = lane.index(guard)
            self.assertRegex(lane[i + len(guard):], r"\A\n        return true;\n")
        # The chase lane dispatches nothing before its guard.
        self.assertEqual(DISPATCH.findall(chase[:chase.index(self.CHASE_GUARD)]), [])
        # The follow lane's only earlier dispatches are its special branches (a lift ride, an unsafe or far or flying target, a
        # corpse, a water transition): a new dispatch added ahead of the guard would start a follow with the mine live.
        pre = follow[:follow.index(self.FOLLOW_GUARD)]
        # Six MoveTo calls and MoveTo2: the far-follow branch asks the real goal (the target or
        # the player's last long move) with the 296 yd leg cap, never a capped straight-line point.
        self.assertEqual(sorted(DISPATCH.findall(pre)), ["MoveTo"] * 6 + ["MoveTo2"])
        for branch in ("MoveToTravelTargetAction::FollowViaLift(ai, target)", "if (!ai->IsSafe(target))",
                       "Move to target corpse if alive.", "tDist > sPlayerbotAIConfig.sightDistance", "// Handle water transition"):
            self.assertIn(branch, pre)

    def test_clearing_the_mine_releases_each_lane_on_its_own(self):
        # A hold that is not re-derived each tick would stay held after the mine is gone. The follow lane returns the hold's own
        # answer; the chase lane returns false (and forgets its set-aside timer) the moment the hold answers false. The two lanes
        # keep their own engaged-state and never read each other's.
        hold_follow = body(MOVEMENT, "bool MovementAction::HoldFollowOutsideKeepout(")
        self.assertIn("return HoldOutsideKeepout(slotX, slotY, target->GetPositionZ(), target->GetPositionX(), target->GetPositionY(),\n"
                      "        keepoutFollowEngaged, FOLLOW_MOTION_TYPE);", hold_follow)
        self.assertNotIn("keepoutChase", hold_follow)
        hold_chase = body(MOVEMENT, "bool MovementAction::HoldChaseOutsideKeepout(")
        released = hold_chase.index("if (!HoldOutsideKeepout(gx, gy, target->GetPositionZ(), gx, gy, keepoutChaseEngaged, CHASE_MOTION_TYPE,")
        self.assertRegex(hold_chase[released:], r"keepoutChaseHoldTarget = ObjectGuid\(\);\n\s+return false;\n\s+\}")
        self.assertNotIn("keepoutFollow", hold_chase)

    def test_the_shared_hold_is_the_scan_transition_the_compiled_test_drives(self):
        # The engage/release transition of the shared hold lives in ScanKeepoutHold, which tools/test_avoid_aoe_policy.cpp drives with
        # a fake scan (held with zero dispatches while the mine stands, released the tick the scan is empty). The hold must return
        # that helper's answer, with every candidate judged inside it, so the compiled test covers the real transition.
        fn = body(MOVEMENT, "bool MovementAction::HoldOutsideKeepout(")
        self.assertIn("return ScanKeepoutHold(candidates, engaged, [&](ObjectGuid const& guid) -> bool", fn)
        self.assertRegex(fn, r"stopNative\(\);\s+return true;\s+\}\);\s*\Z")
        self.assertNotIn("engaged = ObjectGuid();", fn)
        self.assertNotIn("engaged = guid;", fn)
        self.assertNotIn("continue;", fn)
        helper = body(KEEPOUT, "bool ScanKeepoutHold(", "\n    }\n")
        self.assertRegex(helper, r"if \(!holds\(guid\)\)\n\s+continue;\n\s+engaged = guid;\n\s+return true;")
        self.assertRegex(helper, r"engaged = Guid\(\);\n\s+return false;")
        self.assertIn("ScanKeepoutHold(guids, engaged,", (ROOT / "tools/test_avoid_aoe_policy.cpp").read_text())

    def test_the_mine_row_slice_is_taken_at_the_bots_height(self):
        fn = body(KEEPOUT, "inline bool ProximityMineKeepoutRowAt(", "\n    }\n")
        self.assertIn("if (off >= ring)", fn)
        self.assertIn("std::sqrt(ring * ring - off * off)", fn)


if __name__ == "__main__":
    unittest.main()
