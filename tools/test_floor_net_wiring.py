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
THROWN = (ROOT / "forever/src/host/TbThrown.cpp").read_text()
CONF = (ROOT / "forever/conf/tortoisebots.conf.dist").read_text()
POLICY = (ROOT / "runtime/DungeonRunPolicy.h").read_text()


def body(text, head):
    start = text.index(head)
    return text[start:text.index("\n}\n", start)]


class FloorNetWiring(unittest.TestCase):
    def test_tether_walk_takes_its_own_floor(self):
        sup = body(REACH, "bool ai::FightTetherSupervise(")
        self.assertIn("ai::FightTetherWalkFloor(tether, m, wx, wy, wz, ownFloor)", sup)
        floor = sup.index("ai::FightTetherWalkFloor(")
        # after the last thing that moves the point, before the ring veto and the hold read the final point
        self.assertGreater(floor, sup.rindex("ShortenOutOfHazards("))
        self.assertGreater(floor, sup.rindex("pickIdleRing()"))
        self.assertLess(floor, sup.index("ai::StandLeashEndKeepout(ai, wx, wy, wz)"))
        self.assertIn("!bot->IsInWater()", sup)

    def test_hold_row_takes_its_own_floor(self):
        row = POLICY[POLICY.index("inline std::vector<HoldStand> HoldStands("):POLICY.index("inline bool SameStandNames(")]
        self.assertIn("f.pointFloorZ(s.x + dx, s.y + dy, s.z)", row)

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
                       "InWaterAt(bot)", "bot->GetTransport() != nullptr", "bot->IsInFlight()", "map->GetStaticHeight(",
                       "engine::NavPolyAt(bot, x, y, floor,", "TeleportTo(bot->GetMapId(), x, y, floorZ"):
            self.assertIn(needle, net)

    def test_key_shipped_on(self):
        self.assertIn("\nTortoiseBots.Run.ThrownFloorNet = 1\n", CONF)


if __name__ == "__main__":
    unittest.main()
