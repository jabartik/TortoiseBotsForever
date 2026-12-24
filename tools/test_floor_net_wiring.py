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
        self.assertIn("point.isInWater() || point.isUnderWater()", sup)

    def test_leash_walk_ends_take_their_own_floor(self):
        floor = body(REACH, "bool LeashWalkFloor(")
        self.assertIn("ai::FightTetherLineFloor(l.x, l.y, l.z, farX, farY, farZ, wx, wy, wz, wet, endFloor)", floor)
        self.assertIn("end.isInWater() || end.isUnderWater()", floor)
        # every reach verdict is read on the floored point, before the sight and ring checks
        for head in ("int ai::StandPullLeashVerdict(", "bool ai::StandPullLeashHoldsTarget("):
            fn = body(REACH, head)
            self.assertEqual(fn.count("StandPullLeashReach(leash, facts, wx, wy, wz)"), 2)
            self.assertEqual(fn.count("LeashReachOnFloor(bot, leash, facts, verdict, wx, wy, wz)"), 2)
            self.assertLess(fn.index("LeashReachOnFloor("), fn.index("StandPullPointSees(bot, target,"))
        sup = body(REACH, "bool ai::StandPullLeashSupervise(")
        walk = sup.index("LeashWalkFloor(bot, leash, reach.bx, reach.by, reach.bz, wx, wy, wz)")
        self.assertGreater(walk, sup.index("StandPullLeashWalkBack(leash, facts, wx, wy, wz)"))
        self.assertLess(walk, sup.index("StandPullWalkEntersMineRing(bot, wx, wy, wz)"))
        judge = body(REACH, "ai::StandLeashMoveVerdict ai::StandLeashJudgeDestination(")
        self.assertLess(judge.index("LeashEdgeOnFloor(bot, leash, f, v)"), judge.index("StandLeashEndRinged(ai, placed.x"))
        self.assertIn("return placed;", judge)

    def test_cloud_step_stop_on_the_way_takes_its_own_floor(self):
        member = MOVE[MOVE.index("auto toMember = [&]()"):MOVE.index("auto noMargin = [&]()")]
        floor = member.index("ai::FightTetherFloorNear(stop.z, ai::kWalkFloorLineBandYd,")
        self.assertGreater(floor, member.index("AoeFirstClearOnWay(way, clearThere, stop)"))
        self.assertLess(floor, member.index("guardedMove(stop.x, stop.y, stop.z,"))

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
        for needle in ('"TortoiseBots.Run.ThrownFloorNet", true', "IsBot()", "map->IsDungeon()", "PartyOnMap(bot)",
                       "InWaterAt(bot) || WaterAt(bot, map, x, y, z)", "bot->GetTransport() != nullptr", "bot->IsInFlight()", "map->GetStaticHeight(",
                       "engine::NavPolyAt(bot, x, y, floor,", "TeleportTo(bot->GetMapId(), x, y, floorZ"):
            self.assertIn(needle, net)

    def test_key_shipped_on(self):
        self.assertIn("\nTortoiseBots.Run.ThrownFloorNet = 1\n", CONF)


if __name__ == "__main__":
    unittest.main()
