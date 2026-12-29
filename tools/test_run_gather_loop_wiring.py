"""Check that direct gathers and route returns use the checked walk order."""

import pathlib
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]
POLICY = (ROOT / "runtime/DungeonRunPolicy.h").read_text()
ORDERS = (ROOT / "forever/src/host/run/TbRunOrders.cpp").read_text()
HOST = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()


class RunGatherLoopWiringTest(unittest.TestCase):
    def assert_contains(self, text, expected):
        self.assertTrue(expected in text, expected)

    def test_direct_gather_uses_a_close_walk_on_both_routes(self):
        self.assert_contains(POLICY, 'GatherBeforeDirectStep(r, f, "walk back: ", order);')
        self.assert_contains(POLICY, 'GatherBeforeDirectStep(r, f, "", order);')
        self.assert_contains(POLICY, "WithStayRange(WalkOrder(close->name, f.leadX, f.leadY, f.leadZ), kHopGatherRangeYd)")
        self.assert_contains(POLICY, "the party did not gather before a direct step: ")
        self.assert_contains(POLICY, "nobody was named, please report this (step ")

    def test_return_uses_the_path_result_and_pauses_before_bringing(self):
        walk = ORDERS.split("OrderAnswer DoWalk(", 1)[1].split("OrderAnswer DoSneak(", 1)[0]
        self.assert_contains(walk, "answer.movePathRead = check.pathRead;")
        self.assert_contains(walk, "answer.movePathType = check.facts.pathType;")
        self.assert_contains(HOST, "DungeonRun::NoteMovePathType(run, order, answer.movePathType);")
        self.assert_contains(POLICY, "if (it->second.partialWalk)")
        self.assert_contains(POLICY, "on an incomplete path")


if __name__ == "__main__":
    unittest.main()
