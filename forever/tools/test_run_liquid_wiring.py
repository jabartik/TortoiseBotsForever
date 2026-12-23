"""Both wade reads of the run (the point and the sampled line) go through the one read with the second look."""
from pathlib import Path
import unittest

SRC = (Path(__file__).resolve().parents[1] / "src/host/run/TbRunLiquid.cpp").read_text()


def body(start, end):
    return SRC.split(start, 1)[1].split(end, 1)[0]


class WadeReads(unittest.TestCase):
    def test_both_wade_reads_judge_a_refused_sample_on_the_floor_above(self):
        for start, end in (("WadeWay WadePointOnMap(", "bool SegmentWadeRefusedOnMap("),
                           ("bool SegmentWadeTraceOnMap(", "bool SegmentRefusedOnMap(")):
            with self.subTest(read=start):
                self.assertIn("ReadWadeSample(map, terrain,", body(start, end))
                self.assertNotIn("WadePointOf(", body(start, end))
        shared = body("WadeWay ReadWadeSample(", "bool PointRefusedOnMap(")
        self.assertIn("return WadeSampleOf(", shared)
        # The floor window is asked of the map itself, not through the helper that searches without limit.
        self.assertIn("map->GetHeight(", shared)
        self.assertNotIn("GetHeightCompat(map", shared)


if __name__ == "__main__":
    unittest.main()
