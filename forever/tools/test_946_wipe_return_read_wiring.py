"""Wiring pin for the full wipe's return read (#946, Maraudon live run 13).

After a wipe the party is revived where it fell, so the lead bot stands within kSeeYd of the step's point (Facts::seen). The
glue skipped the rescue read for an unapproved approach skip whose point is in sight, and a wipe return is an approach skip
(Run::strandApproach with Run::strandWipe) that is never approved first: every point the return asked about went unread, each
counted as held, and the run paused "wipe return refused: every recent point is held by hostiles". The policy drops only a
non-wipe skip in sight (StrandedTeleportTick: `!WipeSkip(r)`); the glue's read gate must leave a wipe return out the same way.

Run: python3 -m unittest forever/tools/test_946_wipe_return_read_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


class WipeReturnIsRead(unittest.TestCase):
    def test_the_rescue_read_gate_leaves_a_wipe_return_out_of_the_in_sight_drop(self):
        facts = (ROOT / "forever" / "src" / "host" / "run" / "TbRunFacts.cpp").read_text()
        at = facts.index("if (rec.run.rescueScanWanted &&")
        gate = facts[at:facts.index("ReadRescueFacts(c,", at)]
        self.assertIn("!(rec.run.strandApproach && !rec.run.strandWipe && !rec.run.skipApproved && f.seen)", gate)

    def test_the_policy_drops_only_a_non_wipe_skip_in_sight(self):
        policy = (ROOT / "runtime" / "DungeonRunPolicy.h").read_text()
        self.assertIn("if (r.strandApproach && !r.skipApproved && f.seen && !WipeSkip(r) && !r.strandPartial)", policy)

    def test_the_partial_stall_skip_keeps_its_read_and_arming_in_sight(self):
        facts = (ROOT / "forever" / "src" / "host" / "run" / "TbRunFacts.cpp").read_text()
        at = facts.index("if (rec.run.rescueScanWanted &&")
        gate = facts[at:facts.index("ReadRescueFacts(c,", at)]
        self.assertIn("rec.run.strandPartial", gate)


if __name__ == "__main__":
    unittest.main()
