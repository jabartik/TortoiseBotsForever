"""BRD carrier brazier walk (#1265 step 829): the Open of the distinct brazier 174744 walks to its stand point
precisely, not to the 4 yd stay deadband, so the bot ends inside the core's GO interaction range."""
from pathlib import Path
import unittest

SRC = Path(__file__).resolve().parents[1] / "src"


def walk_body():
    text = (SRC / "host/run/TbRunTasks.cpp").read_text()
    return text.split("bool OrderWalk(", 1)[1].split("h3::QueueOrder", 1)[0]


class CarrierOpenIsPrecise(unittest.TestCase):
    def test_open_of_174744_sets_precise_point_after_stand_point(self):
        body = walk_body()
        stand = body.index("StandPoint(bot, object, spec.x, spec.y, spec.z)")
        after = body[stand:]
        self.assertIn("task.verb == Verb::Open", after)
        self.assertIn("kCarrierBrazierEntry", after)
        self.assertIn("spec.precisePoint = true", after)
        self.assertRegex(after, r"task\.verb == Verb::Open && task\.entry == kCarrierBrazierEntry\)\s*spec\.precisePoint = true;")

    def test_entry_is_the_plan_brazier(self):
        text = (SRC / "host/run/TbRunTasks.cpp").read_text()
        self.assertRegex(text, r"kCarrierBrazierEntry\s*=\s*174744u?;")

    def test_other_opens_stay_on_the_normal_stay(self):
        # the generalisation is not made: the item-point branch and the carrier brazier are the only precise walks
        body = walk_body()
        self.assertEqual(body.count("precisePoint = true"), 2)

    def test_a_failed_carrier_open_logs_request_actual_and_range_verdict(self):
        text = (SRC / "host/run/TbRunTasks.cpp").read_text()
        fail = text.split("case Do::Fail:", 1)[1].split("Finish(owner", 1)[0]
        self.assertIn("kCarrierBrazierEntry", fail)
        for needle in ("task.walkX", "bot->GetPositionX()", "IsWithinDistInMap(bot, INTERACTION_DISTANCE)"):
            self.assertIn(needle, fail)


if __name__ == "__main__":
    unittest.main()
