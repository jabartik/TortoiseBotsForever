import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


class BossGatherWiring(unittest.TestCase):
    def test_boss_door_gather_uses_a_tighter_lead_distance(self):
        policy = read("runtime/DungeonRunPolicy.h")
        gather = policy.split("inline bool BossDoorGatherTick(", 1)[1].split("inline void FightStep(", 1)[0]
        self.assertIsNotNone(re.search(r"constexpr float kBossDoorFollowerYd = 3\.5f;", policy))
        self.assertIn("lead ? kExactArriveYd : kBossDoorFollowerYd", gather)
        self.assertIn("f.leadInsideBossDoor, kExactArriveYd", gather)
        self.assertIn("!m.doorWait", gather)

    def test_boss_door_gather_walks_one_still_follower_when_the_lead_is_ready(self):
        policy = read("runtime/DungeonRunPolicy.h")
        gather = policy.split("inline bool BossDoorGatherTick(", 1)[1].split("inline void FightStep(", 1)[0]
        self.assertIsNotNone(re.search(r"constexpr std::uint32_t kBossDoorWalkStillMs = 3000;", policy))
        walk = re.search(r"WithStayRange\(WalkOrder\([^;]+\), 2\.0f\)", gather)
        self.assertIsNotNone(walk)
        self.assertRegex(gather, r"if \(leadReady && [^\n]+\)")
        self.assertLess(gather.index("if (held || !open"), walk.start())
        self.assertLess(gather.index("still->second.ms >= kBossDoorWalkStillMs"), walk.start())
        self.assertLess(gather.index("is in aggro range"), walk.start())

    def test_move_rows_read_the_next_boss_record_and_each_members_door_side(self):
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("BossRecordOf(c.map, bossDoor->entry)", facts)
        self.assertIn("world.OwnBoss(*bossDoor, own)", facts)
        self.assertIn("world.ReadBossDoor(f, *bossDoor, *point);", facts)
        self.assertIn("f.leadInsideBossDoor = inside(f.leadX, f.leadY, f.leadZ);", facts)
        for slot, roster in (("member", "members"), ("player", "players")):
            self.assertRegex(facts, rf"for \(auto& {slot} : f\.{roster}\)\s+"
                             rf"{slot}\.insideBossDoor = inside\({slot}\.x, {slot}\.y, {slot}\.z\);")


if __name__ == "__main__":
    unittest.main()
