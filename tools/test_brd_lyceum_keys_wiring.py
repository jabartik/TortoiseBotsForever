#!/usr/bin/env python3
"""Wiring pins for the Lyceum-leg keys (DeferredOpenAnyStep, TorchBodyMarginYd, RespawnedPackClears, PullStepCapSec; DeferredOpenAnyStep on since 1.0, the others off).

The policy is tested in tools/test_dungeon_run_policy.cpp (TestBrdLyceum*); this file pins the loader lines, the conf.dist
entries, the docs rows and the host read of the deferred opens.

Run: python3 -m unittest tools/test_brd_lyceum_keys_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def text(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


KEYS = {"DeferredOpenAnyStep": "1", "TorchBodyMarginYd": "8", "RespawnedPackClears": "0", "PullStepCapSec": "0"}


class KeyWiring(unittest.TestCase):
    def test_loader_reads_every_key(self):
        loader = text("forever/src/host/run/TbRunTuning.cpp")
        for key in KEYS:
            self.assertIn(f"TortoiseBots.Run.{key}", loader)

    def test_conf_dist_docs_and_wiring_defaults(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        docs = text("docs/server/configuration.md")
        wiring = text("forever/tools/test_run_tuning_wiring.py")
        for key, default in KEYS.items():
            self.assertIn(f"TortoiseBots.Run.{key} = {default}\n", conf)
            self.assertIn(f"| `TortoiseBots.Run.{key}` | `{default}` |", docs)
            self.assertIn(f'"{key}": "{default}"', wiring)

    def test_host_reads_deferred_opens_only_with_the_key(self):
        pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("ReadDeferredOpenFacts(f, run, lead, w);", pure)
        self.assertIn("if (!Tuning().deferredOpenAnyStep", pure)

    def test_respawn_delay_is_read_only_with_the_key(self):
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertEqual(facts.count("Tuning().respawnedPackClears ? creature->GetRespawnDelay() : 0"), 2)

    def test_an_absent_patrol_cannot_skip_a_needed_loot_source(self):
        policy = text("runtime/DungeonRunPolicy.h")
        wait = policy.split("inline bool WaitForAbsentPatroller(", 1)[1].split("\n}", 1)[0]
        timeout = wait[wait.index("if (r.patrolWaitMs >= capMs)"):]
        skip = timeout.index("NextStep(")
        self.assertIn("StepSpawnRequiredLootSource(r, f, &s, spawn)", timeout[:skip])
        self.assertIn("StepPackSpawnHolds(r, spawn)", timeout[:skip])
        self.assertIn("return false;", timeout[:skip])


if __name__ == "__main__":
    unittest.main()
