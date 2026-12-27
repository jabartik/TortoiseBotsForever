#!/usr/bin/env python3
"""Wiring pins: no walk ends under its own floor, and the net under a bot thrown from under one (Stratholme step 36).

The decisions are pure (FightTetherWalkFloor, kb::FloorToPutBack; tested by tools/test_fight_tether_policy.cpp,
forever/tools/test_thrown.cpp and tools/test_dungeon_run_policy.cpp).
  python3 -m unittest tools/test_floor_net_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
REACH = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
MOVE = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
THROWN = (ROOT / "forever/src/host/TbThrown.cpp").read_text()
CONF = (ROOT / "forever/conf/tortoisebots.conf.dist").read_text()
POLICY = (ROOT / "runtime/DungeonRunPolicy.h").read_text()


def body(text, head):
    start = text.index(head)
    return text[start:text.index("\n}\n", start)]


class FloorNetWiring(unittest.TestCase):
    def test_tether_walk_takes_its_own_floor(self):
        sup = body(REACH, "bool ai::FightTetherSupervise(")
        first = sup.index("ai::FightTetherWalkFloor(tether, m, wx, wy, wz, wetEnd(), endFloor)")
        # resolved before anything is asked about the point, so that the checks read the floor the walk ends on
        self.assertGreater(first, sup.index("FightTetherWalkBack("))
        self.assertLess(first, sup.index("FightTetherHazardNear(ai, bot, wx, wy, wz"))
        self.assertLess(first, sup.index("FightTetherWalkWakesIdle("))
        # a refusal counts as no headway
        self.assertGreater(sup.index("if (!floored)"), sup.index("FightTetherNoteWalkHeadway("))
        # again only after the shortening, wanted at the height the point had; a ring pick keeps its own
        again = sup.index("ai::FightTetherFloorNear(wz, ai::kWalkFloorLineBandYd, wetEnd(), endFloor, wz)")
        self.assertGreater(again, sup.index("ShortenOutOfHazards("))
        self.assertLess(again, sup.rindex("FightTetherWalkWakesIdle("))
        # one floor read for every walk, and only swim-depth water keeps a height (no plain "is wet" read)
        self.assertIn("auto wetEnd = [&] { return WalkEndSwims(bot, wx, wy, wz); };", sup)
        self.assertIn("return WalkEndFloorAt(bot, wx, wy, probeZ, z);", sup)
        swims = body(REACH, "static bool WalkEndSwims(")
        self.assertIn("ai::FightTetherSwimEnd(", swims)
        self.assertIn("liquid.level, liquid.depth_level", swims)
        self.assertNotIn("IsInWater()", swims + sup[:first])

    def test_stand_leash_walks_take_their_own_floor(self):
        # every reach read goes through the floored one, before the sight and keep-out checks read its point
        self.assertEqual(REACH.count("StandPullLeashReach("), 1)
        self.assertEqual(REACH.count("StandPullReachOnFloor(bot, leash, facts, wx, wy, wz)"), 4)
        walk = body(REACH, "bool ai::StandPullLeashSupervise(")
        floored = walk.index("StandPullWalkFloored(bot, leash.z, reach.bz, wx, wy, wz)")
        self.assertGreater(floored, walk.index("StandPullLeashWalkBack("))
        self.assertLess(floored, walk.index("StandPullWalkEntersMineRing("))
        self.assertLess(floored, walk.index("StandPullPointSees("))
        judge = body(REACH, "ai::StandLeashMoveVerdict ai::StandLeashJudgeDestination(")
        floored = judge.index("StandPullWalkFloored(bot, leash.z,")
        self.assertGreater(floored, judge.index("StandLeashJudgeMove("))
        self.assertLess(floored, judge.rindex("StandLeashEndRinged("))
        self.assertGreater(judge.index("ai::StandPullLeashDistance(f.bx, f.by, f.bz, v.x, v.y, v.z)"), floored)
        self.assertIn("return ai::StandPullLeashNoFloor(leash, r);", body(REACH, "static ai::StandPullReach StandPullReachOnFloor("))
        intercept = POLICY[POLICY.index("inline bool StandHoldTargetPoint("):POLICY.index("inline void StandTankHoldTick(")]
        self.assertLess(intercept.index("ai::WalkEndFloor("), intercept.index("r.standHoldInterceptOn = true;"))

    def test_leash_walk_ends_take_their_own_floor(self):
        # the fallback landing's point takes its own floor before its sight check; only swim-depth water keeps a height
        fallback = body(REACH, "bool ai::StandLeashFallbackLandingAllowed(")
        self.assertLess(fallback.index("StandPullWalkFloored(bot, leash.z,"),
                        fallback.index("rf.pointSees = StandPullPointSees(bot, unit, px, py, pz)"))
        floored = body(REACH, "static bool StandPullWalkFloored(")
        self.assertIn("ai::WalkEndFloor(wz, standZ, ownZ, WalkEndSwims(bot, wx, wy, wz), floorAt, wz)", floored)
        self.assertNotIn("IsInWater()", REACH[:REACH.index("static ai::StandPullReach StandPullReachOnFloor(")])

    def test_cloud_step_stop_on_the_way_takes_its_own_floor(self):
        member = MOVE[MOVE.index("auto toMember = [&]()"):MOVE.index("auto noMargin = [&]()")]
        floor = member.index("ai::FightTetherFloorNear(stop.z, ai::kWalkFloorLineBandYd,")
        self.assertGreater(floor, member.index("AoeFirstClearOnWay(way, clearThere, stop)"))
        self.assertLess(floor, member.index("guardedMove(stop.x, stop.y, stop.z,"))
        # only water the bot swims in keeps the stop's height, never a plain in-water read
        self.assertIn("ai::FightTetherSwimEnd(status != LIQUID_MAP_NO_WATER, stop.z, liquid.level, liquid.depth_level)", member)
        self.assertNotIn("IsInWater()", member)

    def test_hold_row_takes_its_own_floor(self):
        built = POLICY[POLICY.index("inline std::vector<HoldStand> HoldStands("):POLICY.index("inline void HoldStandsOnFloor(")]
        self.assertNotIn("pointFloorZ", built)
        self.assertIn("HoldStandsOnFloor(f, s, stands);\n            r.holdStands = std::move(stands);", POLICY)

    def test_thrown_net_at_start_and_landing(self):
        update = body(THROWN, "void Update(Player* bot, engine::Brain* brain)")
        start = update[update.index("case Kind::Start:"):update.index("case Kind::Flying:")]
        land = update[update.index("case Kind::Land:"):update.index("case Kind::None:")]
        self.assertIn("PutBackOnFloor(bot, record, from.x, from.y, from.z,", start)
        self.assertIn("kb::ThrownThrough(from.z, bot->movespline->FinalDestination().z)", start)
        self.assertLess(start.index("PutBackOnFloor("), start.index("engine::NoteThrown("))
        self.assertLess(land.index("PutBackOnFloor("), land.index("DecideNow(bot,"))
        self.assertIn("step.chargesFall && !record.groundFall", land)
        self.assertIn("UNIT_STATE_JUMPING | UNIT_STATE_CHARGING", update)

    def test_thrown_net_guards_and_move(self):
        net = body(THROWN, "bool PutBackOnFloor(")
        for needle in ('tbhost::livekeys::Get().thrownFloorNet', "IsBot()", "map->IsDungeon()", "PartyOnMap(bot)",
                       "InWaterAt(bot) || WaterAt(bot, map, x, y, z)", "bot->GetTransport() != nullptr", "bot->IsInFlight()", "map->GetStaticHeight(",
                       "engine::NavPolyAt(bot, x, y, floor,", "TeleportTo(bot->GetMapId(), x, y, floorZ"):
            self.assertIn(needle, net)

    def test_key_shipped_on(self):
        self.assertIn('flag("TortoiseBots.Run.ThrownFloorNet", true)', (ROOT / "forever/src/host/TbLiveKeys.cpp").read_text())
        self.assertIn("\nTortoiseBots.Run.ThrownFloorNet = 1\n", CONF)


if __name__ == "__main__":
    unittest.main()
