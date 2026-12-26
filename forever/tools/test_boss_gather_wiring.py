import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


class BossGatherWiring(unittest.TestCase):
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
