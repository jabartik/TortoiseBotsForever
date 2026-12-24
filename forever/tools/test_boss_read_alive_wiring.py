#!/usr/bin/env python3
"""A script-summoned boss that lives outside its row's radius (TbRunFactsPure.h ReadStepCreatures): the read keeps that he
lives before the radius filter, and a replayed boss row lists him. The rule is tools/test_dungeon_run_policy.cpp's.
Run: python3 -m unittest forever/tools/test_boss_read_alive_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


class BossReadAlive(unittest.TestCase):
    def test_kept_before_the_radius_filter_and_listed_on_a_replayed_row(self):
        pure = (ROOT / "forever/src/host/run/TbRunFactsPure.h").read_text(encoding="utf-8")
        kept = pure.index("f.bossReadAlive = f.bossReadAlive || bossEntry;")
        skip = pure.index("else if (fromPoint > step.radius && !(bossEntry && run.bossStepsDown.count(run.step)))")
        self.assertLess(kept, skip)

    def test_a_living_boss_read_on_the_row_beats_the_done_record_and_a_taken_body(self):
        facts = (ROOT / "forever/src/host/run/TbRunFacts.cpp").read_text(encoding="utf-8")
        record = facts[facts.index("auto const* bossRow = DungeonRun::FactStep(run);"):facts.index("BossRecordOf(c.map, bossRow->entry)")]
        self.assertIn("bool const lived = f.bossReadAlive || run.bossReadAliveRows.count(run.step);", record)
        self.assertIn("!lived &&", record)
        pure = (ROOT / "forever/src/host/run/TbRunFactsPure.h").read_text(encoding="utf-8")
        self.assertIn("run.bossTakenCorpses.count(c.handle) && run.bossReadAliveRows.count(run.step)", pure)
        commands = (ROOT / "forever/src/host/run/TbRunCommands.cpp").read_text(encoding="utf-8")
        self.assertIn("started.rec->run.bossTakenCorpses = replyRec.run.bossTakenCorpses;", commands)


if __name__ == "__main__":
    unittest.main()
