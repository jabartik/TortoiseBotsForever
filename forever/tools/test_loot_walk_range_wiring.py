"""#1265, Uldaman's Baelog chest: the run's walk to a loot object ended its walk by the core's use rule
(GameObject::IsWithinDistInMap(player), which for a locked chest is the opening spell's range), while the loot
code opens only inside INTERACTION_DISTANCE (LootObject::IsInLootRange). Between the two nobody walked and the
open was refused too-far. The walk now ends only where the loot code will open."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
TASKS = (ROOT / "forever/src/host/run/TbRunTasks.cpp").read_text()
LOOT = (ROOT / "ai/playerbot/LootObjectStack.cpp").read_text()


class LootWalkEndsInLootRange(unittest.TestCase):
    def test_the_loot_code_opens_objects_inside_interaction_distance(self):
        body = LOOT.split("bool LootObject::IsInLootRange(", 1)[1].split("\n}", 1)[0]
        self.assertIn("wo->IsWithinDistInMap(bot, INTERACTION_DISTANCE, true)", body)

    def test_a_loot_object_is_in_reach_only_inside_the_loot_range_too(self):
        look = TASKS.split("else if (WorldObject* object = target.object())", 1)[1].split("else if (target.npc)", 1)[0]
        self.assertIn("o.inRange = target.go->IsWithinDistInMap(bot) &&", look)
        self.assertIn("(!task.rec.lootLike || target.go->IsWithinDistInMap(bot, INTERACTION_DISTANCE, true));", look)

    def test_the_walk_to_a_loot_object_does_not_stop_a_follow_range_short(self):
        walk = TASKS.split("bool OrderWalk(", 1)[1].split("h3::QueueOrder", 1)[0]
        self.assertIn("task.rec.lootLike && task.goTarget", walk)
        self.assertIn("spec.stayRangeYd = 1.0f;", walk)


if __name__ == "__main__":
    unittest.main()
