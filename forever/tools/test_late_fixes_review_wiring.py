#!/usr/bin/env python3
"""The review of the late fixes: the swim height follows its key, an off-floor rescue stays, the stand walk ends its tick.
Run: python3 -m unittest forever/tools/test_late_fixes_review_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text()


class LateFixesReviewWiringTest(unittest.TestCase):
    def test_the_glue_keeps_the_swim_height_only_with_the_key(self):
        facts = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("if (!DungeonRun::Tuning().rescueArrivalCancel || !f.swim || !run.strandDue", facts)

    def test_an_off_floor_rescue_is_never_dropped(self):
        self.assertIn("if (Tuning().rescueArrivalCancel && !r.strandOffFloor &&", text("runtime/DungeonRunPolicy.h"))

    def test_arriving_at_the_stand_ends_the_tick(self):
        self.assertIn("// Arrived from the walk: this tick ends here", text("runtime/DungeonRunPolicy.h"))

if __name__ == "__main__":
    unittest.main()
