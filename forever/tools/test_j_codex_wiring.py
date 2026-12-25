#!/usr/bin/env python3
"""Findings of an outside review on the 1.0 batch: what the host must do, pinned in its source."""
import pathlib
import unittest

SRC = pathlib.Path(__file__).resolve().parents[1] / "src"
ROOT = SRC.parents[1]


def text(path):
    return (ROOT / path).read_text(encoding="utf-8")


class Review(unittest.TestCase):
    def test_a_living_player_is_no_wipe(self):
        run = text("forever/src/host/run/TbRun.cpp")
        self.assertIn("uint32(f->alive) - uint32(spirit.size()), playerAlive);", run)   # a Spirit of Redemption is dead
        self.assertIn("f->players.begin(), f->players.end()", run)

    def test_a_resume_by_hand_restarts_the_death_watch(self):
        run = text("forever/src/host/run/TbRun.cpp")
        at = run.index("if (!DungeonRun::ResumeChecked(rec.run, spot, refusal, doorRead))")
        self.assertIn("stoppolicy::LeadWatchOnResume(rec.leadWatch);", run[at:at + 300])

    def test_a_raid_run_keeps_its_kill_order(self):
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("f.lowKillFirstPct = fx::LowKillFirstPct(f.lowKillFirstPct, rec.raid);", facts)
        self.assertLess(facts.index("fx::ApplyConfig(f, cfg);"), facts.index("fx::LowKillFirstPct(f.lowKillFirstPct"))


if __name__ == "__main__":
    unittest.main()
