"""Issue #718: a direct step's followers take the lead bot's line, pinned where the glue lives.

Real story (forever-agent Wailing Caverns run, 2026-12-01): the Serpentis hop on map 43 is a 3.9 yd gap with no floor. The plan marks the crossing as
one direct step, and the run gathered the party on the foot and sent `move <point> direct`. The executor tested every follower for a complete navmesh path
to the landing, which the hole makes impossible, and refused `too-far`: the run summoned (the host refuses `summon`) and paused. TortoiseBots walks this hop
with the lead bot's own line.

(a) The facts glue reads the direct-step test while the policy asks for it, one row per living member, and says it read it (directJoinRead) or not.
(b) The executor judges each follower by that test (path to the lead bot's spot / straight beside it / its own line), never by a path to the landing.
(c) A follower is walked the lead bot's line in one queued movement: to its spot on the navmesh, then straight across the hole, and follows again after.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
FACTS = (ROOT / "forever/src/host/run/TbRunFacts.cpp").read_text()
DIRECT_JOIN = (ROOT / "forever/src/host/run/TbRunDirectJoin.cpp").read_text()
ORDERS = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
ORDERS_API = (ROOT / "forever/src/host/TbOrdersApi.h").read_text()
RUN_ORDERS = (ROOT / "forever/src/host/run/TbRunOrders.cpp").read_text()
RUN_ORDERS_PURE = (ROOT / "forever/src/host/run/TbRunOrdersPure.h").read_text()


def body(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class DirectFollowJoinWiringTest(unittest.TestCase):
    def test_the_facts_read_the_test_while_the_policy_asks(self):
        self.assertIn("DungeonRun::DirectJoinWanted(c.rec->run, joinX, joinY, joinZ)", FACTS)
        self.assertIn("f.directJoinSupported = true;", FACTS)
        self.assertIn("f.directJoinRead = joinWanted;", FACTS)
        # One row per living member (the lead bot's own row stays "with the lead"), and the join chosen by the shared rule.
        self.assertIn("if (joinWanted && !e.isLead)", FACTS)
        self.assertIn("bool const across = joinRow != static_cast<std::size_t>(-1) && !m.offPlanMap && !m.otherCopy &&", FACTS)
        self.assertIn("DungeonRun::HopChainAcross(c.rec->run.plan, joinRow, f.pointFloorZ", FACTS)
        self.assertIn("m.withLead = across || RemoteCommander::ChooseDirectJoin(join.horizontalToLead, join.verticalToLead, join.seesLead,",
            FACTS)

    def test_the_follower_read_is_the_tortoisebots_one(self):
        self.assertIn("follower->FindMap() != map", DIRECT_JOIN)
        self.assertIn("(end.x - lx) * (end.x - lx)", DIRECT_JOIN)              # the path ends on the lead bot's spot
        self.assertIn("endOffset <= 2.0f", DIRECT_JOIN)
        self.assertIn("RemoteCommander::kDirectNearLead", DIRECT_JOIN)
        self.assertIn("RemoteCommander::kDirectNearLeadVertical", DIRECT_JOIN)
        self.assertIn("RemoteCommander::OwnDirectLineFits(", DIRECT_JOIN)

    def test_the_executor_judges_joins_not_paths_to_the_landing(self):
        direct = body(RUN_ORDERS, "if (p.direct)", "\n    h3::OrderSpec leadComeSpec;")
        self.assertIn("directjoin::ReadFollower(bot, lead, lead->GetMap(), p.x, p.y, p.z, ground)", direct)
        self.assertIn("f.pathComplete = join.pathComplete;", direct)
        self.assertIn("od::JudgeDirect(", direct)
        # The followers get the lead bot's line, not a plain `follow` (which would have to path across the hole).
        follow_batch = direct[direct.index("Batch batch(ctx.fromRun);"):]
        self.assertIn('batch.Add(bot, "move-direct", false, true, true);', follow_batch)
        self.assertNotIn('batch.Add(bot, "follow", false, false);', follow_batch)
        self.assertIn("od::PlanDirectFollower(true, follower && follower->landed,", follow_batch)
        self.assertIn("plan.walk = FollowerWalk(plan.join, leadX, leadY, leadZ, x, y, z);", RUN_ORDERS_PURE)
        self.assertIn("batch.Back().directJoin = join == RemoteCommander::DirectJoin::Path ? h3::DirectJoinPath", follow_batch)
        self.assertIn("batch.Back().launchX = walk.launchX;", follow_batch)
        # The whole living party must cross: the order is the run's, every slot must succeed.
        self.assertIn('batch.Add(lead, "move-direct", false, true, true);', follow_batch)

    def test_the_executor_holds_landed_followers_out_of_the_crossing(self):
        # A follower already on the landing (its position within kArriveYd of the point on the lead's map) is held out of the
        # crossing batch with a stay, never judged for a join (a denied one included) and never given the lead bot's crossing route.
        self.assertIn("f.landed = bot->FindMap() == lead->GetMap() &&", RUN_ORDERS)
        self.assertIn("od::DirectFollowerLanded(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), p.x, p.y, p.z, DungeonRun::kArriveYd, ground)",
            RUN_ORDERS)
        self.assertIn("if (!f.landed && !f.across)", RUN_ORDERS)
        self.assertIn("DungeonRun::HopChainAcross(ctx.runRec->run.plan, dropRow, placeFloor", RUN_ORDERS)
        self.assertIn("if (follower && follower->across)", RUN_ORDERS)
        self.assertIn("if (plan.hold)", RUN_ORDERS)
        self.assertIn('batch.Add(bot, "stay", false, true, true);', RUN_ORDERS)
        pure = RUN_ORDERS_PURE
        self.assertIn("inline bool DirectFollowerLanded(", pure)
        self.assertIn("inline DirectFollowerPlan PlanDirectFollower(", pure)
        judge = body(pure, "inline Judged JudgeDirect(", "\n}\n")
        self.assertIn("if (f.landed || f.across || f.acrossPlain)", judge)
        self.assertIn("plan.hold = true;", pure)
        self.assertIn("RemoteCommander::DirectLandedOnGround(fx, fy, fz, x, y, z, arriveYd, true, groundZ)", pure)
        rcp = (ROOT / "runtime/RemoteCommanderPolicy.h").read_text()
        self.assertIn("dx * dx + dy * dy <= arriveYd * arriveYd && std::fabs(dz) <= kDirectLandingFloorYd", rcp)

    def test_the_refusal_is_the_tortoisebots_wording(self):
        judge = body(RUN_ORDERS_PURE, "inline Judged JudgeDirect(", "\n}\n")
        self.assertIn('" yd to its spot, and not within "', judge)
        self.assertIn('" yd of it on its floor in its sight). A direct step takes the lead bot\'s line: gather the party on it first."', judge)
        self.assertIn("RemoteCommander::ChooseDirectJoin(f.horizontalToLead, f.verticalToLead, f.seesLead,", judge)
        # A dead follower is named first when the step is refused for a living one (as T names it).
        self.assertIn("refusedDead = true;", judge)
        self.assertIn('(refusedDead ? " (dead)" : "")', judge)

    def test_the_launch_route_is_one_queued_movement(self):
        self.assertIn("uint8 directJoin = DirectJoinNone;", ORDERS_API)
        self.assertIn("DirectJoinPath = 1,", ORDERS_API)
        move = body(ORDERS, 'if (o.verb == "move-direct")', 'if (o.verb == "pullback")')
        self.assertIn("if (o.directJoin != DirectJoinNone)", move)
        self.assertIn("MoveSplineInitCompat init(*bot, \"move-direct\");", move)
        self.assertIn("init.MovebyPath(route);", move)
        self.assertIn('act("follow chat shortcut"', move)        # the party follows the lead bot again after the crossing
        self.assertIn("PathCalculateCompat(path, from, launch, false)", move)
        # The admitted join is read again where it is walked: the path must still reach the launch within its bound, and a straight
        # approach still beside it on its floor in its sight; the straight leg to the point is liquid-checked.
        self.assertIn("PathLengthCompat(path) <= RemoteCommander::kDirectMaxGatherPath", move)
        self.assertIn("IsInLineOfSightCompat(map, from.x, from.y, from.z + h, launch.x, launch.y, launch.z + h)", move)
        self.assertIn("SegmentPrefixRefusedOnMap(map, lineFrom.x, lineFrom.y, lineFrom.z, landing.x, landing.y, landing.z)", move)
        # The lead's own straight walk keeps its stay branch.
        self.assertIn("ai->SetMovementStrategy(\"stay\");", move)

    def test_the_executor_rechecks_a_queued_landing_decision(self):
        # Review r5 H2: the landing coordinates and instance travel with the queued order; the stay and the crossing
        # both re-check landing where they run, before holding or building a route back to the launch.
        self.assertIn("bool directHold = false;", ORDERS_API)
        direct = body(RUN_ORDERS, "if (p.direct)", "\n    h3::OrderSpec leadComeSpec;")
        hold = direct[direct.index("if (plan.hold)"):direct.index("od::DirectWalk const& walk")]
        self.assertIn('batch.Add(bot, "stay", false, true, true);', hold)
        self.assertIn("batch.Back().directHold = true;", hold)
        self.assertIn("batch.Back().x = p.x;", hold)
        self.assertIn("batch.Back().y = p.y;", hold)
        self.assertIn("batch.Back().z = ground;", hold)
        self.assertIn("batch.Back().map = lead->GetMapId();", hold)
        self.assertIn("batch.Back().instance = lead->GetInstanceId();", hold)
        stay = body(ORDERS, 'if (o.verb == "stay")', 'if (o.verb == "come"')
        self.assertIn("if (o.directHold)", stay)
        self.assertIn("PointOnBotMap(o.map, o.instance, bot->GetMapId(), bot->GetInstanceId())", stay)
        self.assertIn("DirectFollowerOnLanding(", stay)
        self.assertIn("DirectFollowerExecution(true, onLanding)", stay)
        self.assertIn('return "fail:not-landed";', stay)
        self.assertLess(stay.index('return "fail:not-landed";'), stay.index('act("stay chat shortcut"'))
        move = body(ORDERS, 'if (o.verb == "move-direct")', 'if (o.verb == "pullback")')
        branch = move[move.index("if (o.directJoin != DirectJoinNone)"):
                      move.index("if (run::liquid::SegmentPrefixRefusedOnMap(map")]
        self.assertIn("DirectFollowerOnLanding(", branch)
        self.assertIn("DirectFollowerExecution(false, landed)", branch)
        # Review r7: the landed-while-queued follower is held like one landed at dispatch (queued movement dropped, a stay
        # recorded as the run's hold), never left under its old follow or movement order.
        self.assertIn("DirectFollowerPlacesHold(", branch)
        held = branch[branch.index("DirectFollowerPlacesHold("):branch.index("G3D::Vector3 const from(")]
        self.assertIn("ai->DropQueuedMovementOrders();", held)
        self.assertIn('act("stay chat shortcut"', held)
        self.assertIn("NoteRunHold(bot, ai, hold);", held)
        self.assertIn('hold.verb = "stay";', held)
        self.assertIn('return stayed ? "ok" : "fail:stay";', held)
        self.assertLess(branch.index("DirectFollowerOnLanding("), move.index("PathGenerator path"))
        self.assertLess(branch.index("DirectFollowerOnLanding("), move.index("SegmentPrefixRefusedOnMap(map"))
        self.assertIn("order.directHold = spec.directHold;", ORDERS)
        self.assertIn("hold.spec.directHold = run::LiftedHoldReplayDirectHold(o.directHold);", ORDERS)
        self.assertIn("inline bool DirectFollowerOnLanding(", RUN_ORDERS_PURE)
        self.assertIn("inline DirectFollowerExec DirectFollowerExecution(", RUN_ORDERS_PURE)
        self.assertIn('if (result == "fail:not-landed")', RUN_ORDERS_PURE)
        policy = (ROOT / "runtime/DungeonRunPolicy.h").read_text()
        self.assertIn('answer.compare(0, 11, "not-landed:") == 0', policy)


if __name__ == "__main__":
    unittest.main()
