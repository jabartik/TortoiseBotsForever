#!/usr/bin/env python3
"""A boss this run fought before his own row, and that the instance holds as killed, is down though no body lies there."""
import pathlib
import unittest

RUN = pathlib.Path(__file__).resolve().parents[1] / "src" / "host" / "run"


class BossAlreadyDead(unittest.TestCase):
    def test_the_host_asks_the_instance_for_a_boss_fought_early(self):
        facts = (RUN / "TbRunFacts.cpp").read_text(encoding="utf-8")
        at = facts.index("fx::BossFoughtBeforeHisRow(run, *bossRow) && BossRecordOf(c.map, bossRow->entry) == midbind::BossRecord::Done")
        self.assertIn("c.lead->FindMap() == c.map", facts[at - 200:at])          # this run's own instance
        self.assertIn("f.bossOwnDead = true;", facts[at:at + 250])

    def test_the_record_is_shared_with_the_mid_bind_read(self):
        self.assertIn("midbind::BossRecord BossRecordOf(Map* map, std::uint32_t entry);",
                      (RUN / "TbRunMidBind.h").read_text(encoding="utf-8"))

    def test_the_slice_build_holds_the_real_body(self):
        code = (RUN / "TbRunMidBind.cpp").read_text(encoding="utf-8")
        real, stubs = code.split("\n#else\n")           # the module is built with TORTOISEBOTS_SLICE1: the first half
        self.assertIn("script->GetBossState(boss)", real)
        self.assertNotIn("GetBossState", stubs)
        self.assertIn("BossRecordOf(Map*, std::uint32_t)", stubs)
        after = real[real.index("midbind::BossRecord BossRecordOf(Map* map"):]
        self.assertNotIn("namespace\n{", after)         # outside the file's own anonymous namespace

    def test_a_later_loot_row_keeps_the_body_search(self):
        pure = (RUN / "TbRunFactsPure.h").read_text(encoding="utf-8")
        rule = pure[pure.index("inline bool BossFoughtBeforeHisRow"):]
        self.assertIn("PlanStepKind::Loot : DungeonRun::PlanStepKind::Boss", rule[:900])


if __name__ == "__main__":
    unittest.main()
