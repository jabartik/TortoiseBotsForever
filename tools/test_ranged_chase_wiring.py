"""The ranged chase without a fixed angle (AiPlayerbot.RangedChaseOwnSide): the glue in ChaseTo.

    python3 tools/test_ranged_chase_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


MOVES = read("ai/playerbot/strategy/actions/MovementActions.cpp")
CHASE = MOVES[MOVES.index("bool MovementAction::ChaseTo("):MOVES.index("float MovementAction::MoveDelay(")]


class RangedChaseWiring(unittest.TestCase):
    def test_key_off_by_default(self):
        self.assertIn('rangedChaseOwnSide = config.GetBoolDefault("AiPlayerbot.RangedChaseOwnSide", false);',
                      read("ai/playerbot/PlayerbotAIConfig.cpp"))
        self.assertIn("bool rangedChaseOwnSide = false;", read("ai/playerbot/PlayerbotAIConfig.h"))
        self.assertIn("AiPlayerbot.RangedChaseOwnSide = 0", read("forever/conf/aiplayerbot.conf.dist"))

    def test_only_the_key_changes_the_angle(self):
        ask = CHASE.index("if (sPlayerbotAIConfig.rangedChaseOwnSide)")
        self.assertIn("ai::ChooseChaseBearing(ai->IsRanged(bot) || ai->IsHeal(bot), ai->IsTank(bot),", CHASE[ask:])
        self.assertIn("behind, distance, angle, obj->GetRelativeAngle(bot));", CHASE[ask:])
        # The stay-behind rule is settled first, and the guards plan against the angle chosen here.
        self.assertLess(CHASE.index("angle = GetFollowAngle() / 3 + obj->GetOrientation() + M_PI;"), ask)
        self.assertLess(ask, CHASE.index("HoldChaseOutsideKeepout(obj, distance)"))
        self.assertLess(ask, CHASE.index("obj->ToAbsoluteAngle(angle)"))

    def test_core_walks_to_the_slot_the_guards_judged(self):
        # One `angle` for the leash gate, the magma guard and the core chase: no launch without it at a distance.
        self.assertNotIn("ChaseRange(", CHASE)
        self.assertIn("if (distance <= 0.0f) mm.MoveChase((Unit*)obj); else mm.MoveChase((Unit*)obj, distance, angle);", CHASE)
        self.assertEqual(CHASE.count("angle = bearing.relative;"), 1)

    def test_no_walk_starts_in_range(self):
        stay = CHASE.index("ai::ChooseChaseLaunch(ownSide, bot->GetDistance(obj), distance, true) == ai::ChaseLaunch::Stay")
        self.assertLess(stay, CHASE.index("mm.MoveChase((Unit*)obj, distance, angle);"))
        # Before the sinking-floor walk too, which would step out to the slot.
        self.assertLess(stay, CHASE.index("clampedTargetZ"))

    def test_walk_ends_on_arrival(self):
        reach = read("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        start = reach.index("void ai::RangedReachWalkSupervise(")
        watch = reach[start:reach.index("if (!lm.reachWalkSplineId)", start)]
        self.assertIn("ai::ChooseChaseLaunch(true, bot->GetDistance(chased), lm.ownSideChaseRange, true)", watch)
        self.assertIn("sServerFacade.GetChaseTarget(bot) != chased", watch)
        self.assertIn("ai->StopMoving();", watch)
        self.assertNotIn("MoveChase", watch)
        self.assertIn("chaseState.ownSideChaseTarget = ownSide ? obj->GetGUID() : ObjectGuid();", CHASE)

    def test_out_of_sight_walk_reads_no_angle(self):
        start = CHASE.index("if (distanceToTarget > sPlayerbotAIConfig.sightDistance ||")
        far = CHASE[start:CHASE.index("return MoveTo(targetPosition.GetMapId(), farX, farY, farZ);", start)]
        self.assertNotIn("angle", far)
        self.assertNotIn("ownSide", far)


class ChaseSlotFloorWiring(unittest.TestCase):
    """TortoiseBots.Run.ChaseSlotFloor: the slot and ring are read before MoveChase, and a sinking read returns a walk."""

    KEY = "TortoiseBots.Run.ChaseSlotFloor"

    def setUp(self):
        start = CHASE.index("ai::ChaseSlotFacts facts;")
        self.start = start
        self.launch = CHASE.index("if (distance <= 0.0f) mm.MoveChase((Unit*)obj);")
        self.block = CHASE[start:CHASE.index("chaseState.ownSideChaseTarget = ownSide ?", start)]

    def test_key_off_by_default_and_read_at_config_load(self):
        tuning = read("forever/src/host/run/TbRunTuning.cpp")
        self.assertIn('chaseSlotFloor = sConfigMgr->GetBoolDefault("%s", false);' % self.KEY, tuning)
        self.assertIn("bool chaseSlotFloor = false;", tuning)
        self.assertIn("bool ChaseSlotFloorOn();", read("forever/src/host/run/TbRunTuning.h"))
        self.assertIn("\n%s = 0\n" % self.KEY, read("forever/conf/tortoisebots.conf.dist"))
        self.assertIn("| `%s` | `0` |" % self.KEY, read("docs/server/configuration.md"))

    def test_the_read_is_before_the_core_chase_and_after_a_running_one(self):
        running = CHASE.index("sServerFacade.GetChaseTarget(bot) == obj")
        self.assertLess(running, self.start)
        self.assertLess(self.start, self.launch)

    def test_scope(self):
        for fact in ("tuning::ChaseSlotFloorOn()", "bot->GetMap()->IsDungeon()", "chaseFloorExempt",
                     "run::BotInLiveRun(bot)", "playerOrdered", "ai->IsRealPlayer()", "distance"):
            self.assertIn(fact, self.block)

    def test_slot_and_ring_are_the_cores_own_near_points(self):
        self.assertIn("obj->GetNearPoint(bot, slot.x, slot.y, slot.z, distance, obj->ToAbsoluteAngle(angle));", self.block)
        self.assertIn("obj->GetNearPoint(bot, x, y, z, distance, bearing);", self.block)
        self.assertIn("ai::ChaseSlotSinks(target.z, slot.z, kMaxWaypointDrop,", self.block)

    def test_a_sinking_read_walks_and_returns(self):
        level = self.block.index("SameLevelFloorHeight(bot->GetMap(), slot.x, slot.y, target.z, levelZ)")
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
        self.assertLess(self.block.index("ai::ChaseSlotSinks("), keep)
        self.assertLess(keep, self.block.index("MoveTo(obj->GetMapId()"))
        self.assertIn("GetCurrentMovementGeneratorType() != CHASE_MOTION_TYPE", self.block)

    def test_the_rule_writes_one_run_event(self):
        note = self.block.index("TortoiseBots::run::BotRunNoteChaseFloor(bot, targetUnit, slot.z);")
        self.assertLess(self.block.index("ai::ChaseSlotSinks("), note)
        self.assertIn("void BotRunNoteChaseFloor(Player* member, Unit const* target, float slotZ);",
                      read("forever/src/host/run/TbRunHooks.h"))
        run = read("forever/src/host/run/TbRun.cpp")
        queue = run[run.index("void BotRunNoteChaseFloor(Player* member"):]
        self.assertIn("ai::ChaseSlotEventDue(", queue[:queue.index("push_back")])
        self.assertIn('"chase-floor"', run[run.index("void DrainChaseFloorNotes()"):])
        self.assertIn("        DrainChaseFloorNotes();\n", run)
        self.assertIn("`chase-floor`", read("docs/server/configuration.md"))


if __name__ == "__main__":
    unittest.main()
