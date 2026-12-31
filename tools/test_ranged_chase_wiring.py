"""Ranged reaches with AiPlayerbot.RangedChaseOwnSide and the legacy chase slot floor check.

    python3 tools/test_ranged_chase_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


MOVES = read("ai/playerbot/strategy/actions/MovementActions.cpp")
CHASE = MOVES[MOVES.index("bool MovementAction::ChaseTo("):MOVES.index("float MovementAction::MoveDelay(")]
REACH_H = read("ai/playerbot/strategy/actions/ReachTargetActions.h")
REACH_CPP = read("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
SPELL_H = read("ai/playerbot/strategy/actions/GenericSpellActions.h")


class OwnSideReviewRegressions(unittest.TestCase):
    def test_01_dead_zone_only_holds_in_sight(self):
        self.assertIn("*belowMinRange = distance < minRange;", SPELL_H)
        self.assertIn("SpellInCastReach(ai, bot, target, spellName, range, info, belowMinRange)", REACH_H)
        self.assertIn("(ownSide || waterSupport) ? IsWithinReach(target, &belowMinRange)", REACH_H)
        self.assertIn("OwnSideReachStepFor(ownSide, inLos, inRange, belowMinRange)", REACH_H)
        self.assertIn("if (ownSideStep == OwnSideReachStep::Hold)", REACH_H)
        self.assertIn("walks = step == OwnSideReachStep::Walk || step == OwnSideReachStep::NormalChase;", REACH_H)
        self.assertIn("ownSideStep != OwnSideReachStep::NormalChase", REACH_H)

    def test_02_walk_stops_inside_the_casting_range(self):
        own_watch = REACH_CPP.split("if (lm.reachWalkOwnSide)", 1)[1].split("\n    else", 1)[0]
        self.assertIn("RangedApproachInPosition(dist, lm.reachWalkRange, true)", own_watch)
        self.assertIn("ReachTargetInRange(", own_watch)

    def test_03_hazard_dodge_runs_before_the_fixed_walk(self):
        dodge = CHASE.index("HazardPosition hazardPosition;")
        fixed_walk = CHASE.index('false, false, false, false, "move_reach");')
        self.assertLess(dodge, fixed_walk)
        block = CHASE[dodge:fixed_walk]
        self.assertIn("OwnSideDodgeFromBot(endPoint.x, endPoint.y, hazardPoint.x, hazardPoint.y)", block)
        self.assertLess(block.index("hazardRangeOffset, true"), block.index("hazardRangeOffset, false"))
        self.assertIn("bool const rightClear = !leftClear && readDodge(false, right);", block)
        self.assertIn("OwnSideDodgeFor(left, leftClear, right, rightClear)", block)
        self.assertIn("IsValidPosition(WorldPosition(bot->GetMapId(), point.x, point.y, point.z), botPosition)", block)
        self.assertIn("if (!endValid || !endPosition.isValid())\n            return false;", block)

    def test_dodge_validation_checks_all_known_hazards(self):
        valid = MOVES.split("bool MovementAction::IsValidPosition(", 1)[1].split("\n}", 1)[0]
        hazard = MOVES.split("bool MovementAction::IsHazardNearPosition(", 1)[1].split("\n}", 1)[0]
        self.assertIn("!IsHazardNearPosition(position)", valid)
        self.assertIn("for (const HazardPosition& hazard : hazards)", hazard)
        self.assertIn("if (distance <= hazardRange)", hazard)

    def test_04_floor_rule_reads_the_fixed_slot_before_walking(self):
        start = CHASE.index("ai::MagmaPoint const radial")
        pick = CHASE[start:CHASE.index("WorldPosition endPosition", start)]
        self.assertIn("ai::ApproachPoint slot{endPoint.x, endPoint.y, endPoint.z};", pick)
        self.assertIn("if (targetChaseFloorSinks() || chaseSlotSinks(target, slot))", pick)
        self.assertIn("chaseFloorWalkGoal(slot, target)", pick)
        self.assertEqual(CHASE.count("ai::ChaseSlotSinks(target.z, slot.z, kMaxWaypointDrop,"), 1)

    def test_05_outdoor_magma_hold_runs_before_the_fixed_walk(self):
        self.assertIn("if (ownSide && !bot->GetMap()->IsDungeon() &&\n"
                      "        HoldChaseOutOfMagma(obj, distance, angle) == ChaseMagmaResult::Handled)", CHASE)
        self.assertLess(CHASE.index("if (ownSide && !bot->GetMap()->IsDungeon()"),
                        CHASE.index("return MoveTo(targetPosition.GetMapId(), farX, farY, farZ);"))


class RangedChaseWiring(unittest.TestCase):
    def test_turn_and_walk_cannot_move_a_checked_slot_into_lava(self):
        self.assertIn("bool const ownSide = UsesOwnSideReach(distance);", CHASE)
        start = CHASE.index("ai::MagmaPoint const radial")
        bearing = CHASE[start:CHASE.index("endPoint =", start)]
        self.assertIn("obj->GetAbsoluteAngle(bot)", bearing)
        self.assertNotIn("GetOrientation()", bearing)
        walk = CHASE[CHASE.rindex("if (ownSide)"):CHASE.index("MotionMaster& mm")]
        self.assertIn('return MoveTo(obj->GetMapId(), x, y, z, false, false, false, false, "move_reach");', walk)
        point = MOVES[MOVES.index("bool MovementAction::MoveTo2("):MOVES.index("bool MovementAction::MoveTo(uint32")]
        checked = point[point.index("RouteEntersMagma(bot, startPos, movePath, magmaAt)"):
                        point.index("if (!DispatchMovement(")]
        self.assertIn('RefuseMagmaMove(bot, lastMove, endPos, magmaAt, &startPos, "route");\n        return false;', checked)
        start = CHASE.index("if (ownSide)")
        guards = CHASE[start:CHASE.index("// dmn-r10", start)]
        self.assertIn("SideRoomWalkRefused(ai, bot,", guards)
        self.assertIn("LedgeHoldWalkRefused(ai, bot,", guards)
        self.assertIn("FightTetherAllowsPoint(ai, bot, x, y, z)", walk)

    def test_castable_reach_does_not_walk_to_the_inner_stop_band(self):
        self.assertIn("if (rangedReach && UsesOwnSideReach(range))", REACH_H)
        self.assertIn("bool const inRange = IsWithinReach(target, &belowMinRange);", REACH_H)
        self.assertIn("OwnSideReachStepFor(true, inLos, inRange, belowMinRange)", REACH_H)
        self.assertIn("ownSideStep == OwnSideReachStep::Stop", REACH_H)

    def test_key_off_by_default(self):
        self.assertIn('rangedChaseOwnSide = config.GetBoolDefault("AiPlayerbot.RangedChaseOwnSide", false);',
                      read("ai/playerbot/PlayerbotAIConfig.cpp"))
        self.assertIn("bool rangedChaseOwnSide = false;", read("ai/playerbot/PlayerbotAIConfig.h"))
        self.assertIn("AiPlayerbot.RangedChaseOwnSide = 0", read("forever/conf/aiplayerbot.conf.dist"))

    def test_scope(self):
        scope = MOVES[MOVES.index("bool MovementAction::UsesOwnSideReach("):MOVES.index("bool MovementAction::ChaseTo(")]
        guard = scope.index("if (!sPlayerbotAIConfig.rangedChaseOwnSide || !(distance > 0.0f))\n        return false;")
        roles = scope.index("rangedOrHealer = ai->IsRanged(bot) || ai->IsHeal(bot)")
        tank = scope.index("tank = rangedOrHealer && ai->IsTank(bot)")
        behind = scope.index('behind = rangedOrHealer && !tank && ai->HasStrategy("behind", BotState::BOT_STATE_COMBAT)')
        self.assertTrue(guard < roles < tank < behind)
        self.assertIn("OwnSideReachEligible(rangedOrHealer, tank, behind)", scope)
        self.assertLess(CHASE.index("HoldChaseOutsideKeepout(obj, distance)"), CHASE.index("if (ownSide)"))

    def test_core_walks_to_the_slot_the_guards_judged(self):
        self.assertNotIn("ChaseRange(", CHASE)
        self.assertIn("angle = GetBehindChaseAngle();", CHASE)
        pick = CHASE.index("angle = GetBehindChaseAngle();")
        self.assertNotIn("GetOrientation()", CHASE[pick:CHASE.index("if (angle > 20)")])
        for check in ("CloudWalkVerdict(clouds, x, y, z, chased)", "StandLeashCoreChaseHeld(",
                      "chaseSlotSinks =", "SideRoomWalkRefused(ai, bot, slotX, slotY, slotZ)",
                      "LedgeHoldWalkRefused(ai, bot, slotX, slotY, slotZ)",
                      "destZ = chaseFloorWalkGoal(", "GuardedChase(chased, distance, angle, behind)"):
            self.assertGreater(CHASE.index(check), pick)
        self.assertIn("HoldChaseOutOfMagma(obj, distance, angle, behind, rearSlot)", CHASE)

    def test_behind_chase_yields_to_the_targets_victim(self):
        self.assertIn("chased->GetVictim() != bot", CHASE)
        before = CHASE[:CHASE.index("angle = GetBehindChaseAngle();")]
        self.assertIn("if (!behind)\n        stopRearChase();", before)
        self.assertIn("ai->StopMoving();", before)

    def test_melee_behind_chase_passes_an_angle_to_the_core(self):
        self.assertIn("ChaseNearTarget(chased, kBehindMeleeChaseDistance, angle,", CHASE)
        launch = MOVES.split("bool MovementAction::GuardedChase(", 1)[1].split("\n}", 1)[0]
        self.assertIn("ChaseAngle(angle, kBehindChaseTolerance)", launch)
        self.assertIn("MoveChaseCompat(*bot->GetMotionMaster(), target, distance, angle)", launch)
        slots = MOVES.split("float MovementAction::GetBehindChaseAngle()", 1)[1].split("\n}", 1)[0]
        self.assertIn("BehindChaseAngle(index, slots.size())", slots)
        self.assertIn("BehindChaseAngle(0, 1)", slots)

    def test_refused_rear_slot_retries_normal_melee_in_the_same_action(self):
        signature = "bool MovementAction::ChaseNearTarget("
        self.assertIn(signature, CHASE)
        entry, attempt = CHASE.split(signature, 1)
        self.assertRegex(entry, r"if \(ChaseNearTarget\(chased, kBehindMeleeChaseDistance, angle,[^\n]+\)\)\s+return true;")
        self.assertRegex(entry, r"distance = 0\.0f;\s+angle = 0\.0f;\s+behind = false;")
        self.assertIn("return ChaseNearTarget(chased, distance, angle,", entry)
        self.assertNotIn("ChaseNearTarget(", attempt)
        self.assertNotIn("return ChaseTo(", attempt)
        for refusal in ("SideRoomWalkRefused(ai, bot, slotX, slotY, slotZ)",
                        "LedgeHoldWalkRefused(ai, bot, slotX, slotY, slotZ)",
                        "if (magma == ChaseMagmaResult::RearSlotRefused)",
                        "if (!ClampMoveToBossAnchor(ai, bot, endX, endY, endZ))",
                        "dodgeX, dodgeY, accept) < 0)", "chase path crosses shaft, held",
                        "hazard path leaves the boss anchor, held", "if (holdForHazard)"):
            with self.subTest(refusal=refusal):
                i = attempt.index(refusal)
                self.assertIn("return false;", attempt[i:i + 250])
        magma = MOVES.split("MovementAction::HoldChaseOutOfMagma(", 1)[1].split("\n}", 1)[0]
        self.assertIn("if (!(distance > 0.0f))\n        return HoldMeleeChaseOutOfMagma(target)", magma)
        self.assertIn("if (rearSlot)\n        return ChaseMagmaResult::RearSlotRefused;", magma)
        ring = MOVES.split("bool MovementAction::HoldMeleeChaseOutOfMagma(", 1)[1].split("\n}", 1)[0]
        hold = ring.split("if (plan.step == ai::MeleeRingStep::Hold)", 1)[1].split("\n    }", 1)[0]
        self.assertRegex(hold, r'ai->StopMoving\(\);\s+LogMagmaRefusal\([^\n]+\);\s+return true;')
        self.assertIn("GuardedChase(chased, offset, chaseAngle)", ring)

    def test_old_chase_is_cleared_before_an_own_side_walk(self):
        start = CHASE.index("if (ownSide && bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE")
        stop = CHASE.index("ai->StopMoving();", start)
        far = CHASE.index("return MoveTo(targetPosition.GetMapId(), farX, farY, farZ);")
        self.assertLess(stop, far)
        self.assertLess(far, CHASE.index("if (ownSide)"))

    def test_walk_ends_on_arrival(self):
        start = REACH_CPP.index("void ai::RangedReachWalkSupervise(")
        watch = REACH_CPP[start:REACH_CPP.index("\n}", start)]
        own = watch.index("if (lm.reachWalkOwnSide)")
        self.assertIn("lm.reachWalkOwnSide = ownSideWalk;", REACH_H)
        self.assertLess(watch.index("bot->movespline->GetId() != lm.reachWalkSplineId"), own)
        self.assertIn("ReachTargetInRange(ai, bot, target, lm.reachWalkSpell, lm.reachWalkRange)", watch[own:])
        self.assertIn("dist < shotMin", watch[own:])
        self.assertIn("inSight = inRange && bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS)", watch[own:])
        self.assertIn("OwnSideReachStepFor(true, inSight, inRange, belowMinRange) != OwnSideReachStep::Stop", watch[own:])
        self.assertIn("ai->StopMoving();", watch[own:])
        self.assertNotIn("MoveChase", watch)

    def test_out_of_sight_walk_reads_no_angle(self):
        start = CHASE.index("if (distanceToTarget > sPlayerbotAIConfig.sightDistance ||")
        far = CHASE[start:CHASE.index("return MoveTo(targetPosition.GetMapId(), farX, farY, farZ);", start)]
        self.assertNotIn("angle", far)
        self.assertNotIn("ownSide", far)


class ChaseSlotFloorWiring(unittest.TestCase):
    """TortoiseBots.Run.ChaseSlotFloor: the slot and ring are read before MoveChase, and a sinking read returns a walk."""

    KEY = "TortoiseBots.Run.ChaseSlotFloor"

    def setUp(self):
        self.start = CHASE.index("if (chaseSlotSinks(target, slot))")
        self.launch = CHASE.index("GuardedChase(chased, distance, angle, behind)")
        self.block = CHASE[self.start:self.launch]
        start = CHASE.index("auto const chaseSlotSinks")
        self.rule = CHASE[start:CHASE.index("const G3D::Vector3 directionToTarget", start)]

    def test_key_off_by_default_and_read_at_config_load(self):
        tuning = read("forever/src/host/run/TbRunTuning.cpp")
        self.assertIn('chaseSlotFloor = sConfigMgr->GetBoolDefault("%s", false, true);' % self.KEY, tuning)
        self.assertIn("bool chaseSlotFloor = false;", tuning)
        self.assertIn("bool ChaseSlotFloorOn();", read("forever/src/host/run/TbRunTuning.h"))
        self.assertIn("\n%s = 0\n" % self.KEY, read("forever/conf/tortoisebots.conf.dist"))
        self.assertIn("| `%s` | `0` |" % self.KEY, read("docs/server/configuration.md"))

    def test_the_read_is_before_the_core_chase_and_after_a_running_one(self):
        running = CHASE.index("sServerFacade.GetChaseTarget(bot) == obj")
        self.assertLess(running, self.start)
        self.assertLess(CHASE.index("if (!rearSlot && keepChasing())"), self.start)
        self.assertGreater(CHASE.index("if (rearSlot && keepChasing())"), self.start)
        self.assertLess(self.start, self.launch)

    def test_scope(self):
        for fact in ("tuning::ChaseSlotFloorOn()", "bot->GetMap()->IsDungeon()", "chaseFloorExempt",
                     "run::BotInLiveRun(bot)", "playerOrdered", "ai->IsRealPlayer()", "distance"):
            self.assertIn(fact, self.rule)

    def test_slot_and_ring_are_the_cores_own_near_points(self):
        self.assertIn("getChaseSlot(slot.x, slot.y, slot.z);", self.rule)
        slot = CHASE[CHASE.index("float slotX"):CHASE.index("auto const* clouds")]
        near_point = "obj->GetNearPoint(bot, slotX, slotY, slotZ, distance, obj->ToAbsoluteAngle(angle));"
        self.assertEqual(slot.count(near_point), 1)
        self.assertIn("obj->GetNearPoint(bot, x, y, z, distance, bearing);", self.rule)
        self.assertIn("ai::ChaseSlotSinks(target.z, slot.z, kMaxWaypointDrop,", self.rule)

    def test_a_sinking_read_walks_and_returns(self):
        self.assertIn("SameLevelFloorHeight(bot->GetMap(), slot.x, slot.y, fallback.z, levelZ)", self.rule)
        level = self.block.index("chaseFloorWalkGoal(slot, target)")
        walk = self.block.index("if (MoveTo(obj->GetMapId(), goal.x, goal.y, goal.z))")
        self.assertLess(level, walk)
        for word in ("MoveChase", "unreachable", "TeleportTo", "NearTeleportTo", "DropAttackTarget"):
            self.assertNotIn(word, self.block)

    def test_a_refused_walk_ends_an_older_chase(self):
        # An idle chase left alive takes a new slot by itself when the target moves or turns, and sinks after all.
        walk = self.block.index("if (MoveTo(obj->GetMapId(), goal.x, goal.y, goal.z))")
        refused = self.block[walk:]
        ask = refused.index("if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE)")
        stop = refused.index("ai->StopMoving();")
        self.assertLess(ask, stop)
        self.assertLess(stop, refused.index("return false;"))

    def test_a_good_walk_under_way_is_kept(self):
        keep = self.block.index("ai::ChaseSlotKeepWalk(")
        self.assertLess(self.block.index("chaseSlotSinks(target, slot)"), keep)
        self.assertLess(keep, self.block.index("MoveTo(obj->GetMapId()"))
        self.assertIn("GetCurrentMovementGeneratorType() != CHASE_MOTION_TYPE", self.block)

    def test_the_rule_writes_one_run_event(self):
        note = self.rule.index("TortoiseBots::run::BotRunNoteChaseFloor(bot, targetUnit, slot.z);")
        self.assertLess(self.rule.index("ai::ChaseSlotSinks("), note)
        self.assertIn("void BotRunNoteChaseFloor(Player* member, Unit const* target, float slotZ);",
                      read("forever/src/host/run/TbRunHooks.h"))
        run = read("forever/src/host/run/TbRun.cpp")
        queue = run[run.index("void BotRunNoteChaseFloor(Player* member"):]
        self.assertIn("ai::ChaseSlotEventDue(", queue[:queue.index("push_back")])
        self.assertIn('"chase-floor"', run[run.index("void DrainChaseFloorNotes()"):])
        self.assertIn("        DrainChaseFloorNotes();\n", run)
        self.assertIn("`chase-floor`", read("docs/server/configuration.md"))


class HunterMeleeHandoffWiring(unittest.TestCase):
    def test_switch_ends_the_active_ranged_walk_or_chase(self):
        combat = read("ai/playerbot/strategy/actions/CombatActions.cpp")
        melee = combat.split("bool SwitchToMeleeAction::Execute", 1)[1].split("bool SwitchToRangedAction::isUseful", 1)[0]
        self.assertRegex(melee, r'if \(changed && state && !ai->HasStrategy\("ranged", BotState::BOT_STATE_COMBAT\)\)')
        self.assertIn("!bot->movespline->Finalized()", melee)
        self.assertIn("bot->movespline->GetId() == lm.reachWalkSplineId", melee)
        self.assertIn("(!lm.reachWalkSight || lm.reachWalkHostile)", melee)
        self.assertIn("GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE", melee)
        self.assertIn("sServerFacade.GetChaseTarget(bot) == target", melee)
        self.assertRegex(melee, r"if \(rangedWalk \|\| chasingTarget\)\s*\{[^}]*ai->StopMoving\(\);")

    def test_melee_kit_blocks_queued_hostile_ranged_reaches(self):
        reach = REACH_H.split("class ReachTargetAction", 1)[1].split("class CastReachTargetSpellAction", 1)[0]
        self.assertIn("bool HunterMeleeBlocksRangedReach", reach)
        gate = reach.split("bool HunterMeleeBlocksRangedReach", 1)[1].split("\n        }", 1)[0]
        for condition in (
            "CLASS_HUNTER", "range > ATTACK_DISTANCE", "!RequiresAttackableTarget()",
            "!sServerFacade.IsFriendlyTo(bot, target)", '!ai->HasStrategy("ranged", BotState::BOT_STATE_COMBAT)',
        ):
            self.assertIn(condition, gate)
        execute = reach.split("bool Execute(Event& event) final", 1)[1].split("protected:", 1)[0]
        self.assertRegex(execute, r"if \(HunterMeleeBlocksRangedReach\(target\)\)\s*return false;")
        self.assertLess(execute.index("HunterMeleeBlocksRangedReach(target)"), execute.index("ExecuteReach(event)"))
        useful = reach.split("virtual bool isUseful() override", 1)[1]
        self.assertIn("HunterMeleeBlocksRangedReach(target)", useful)


if __name__ == "__main__":
    unittest.main()
