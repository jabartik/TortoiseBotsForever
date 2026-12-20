#!/usr/bin/env python3
"""Wiring checks for loot-ahead on death (TortoiseBots.Run.LootAheadOnDeath, off by default).

The behaviour is tested in C++ (tools/test_dungeon_run_policy.cpp TestLootAheadOnDeath, forever/tools/test_run_facts.cpp T19);
this file pins the pieces that connect it: the config key read by the glue, its default in the shipped conf, its docs row,
the glue's dead-body override (no static container), the facts reader called from ReadStepFacts, the promotion ordered before the
loot-ahead tick, the key-off branch that keeps today's loop, and the generated headers being up to date.

No compiler is needed: `python3 -m unittest tools/test_lootahead_on_death_wiring.py`
"""
import re
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.LootAheadOnDeath"


def text(rel):
    return (ROOT / rel).read_text()


def function_body(source, signature_regex):
    m = re.search(signature_regex, source)
    assert m, f"function not found: {signature_regex}"
    start = m.end() - 1 if source[m.end() - 1] == "{" else source.index("{", m.end())
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class KeyIsReadAndDefaultsOff(unittest.TestCase):
    def test_glue_reads_the_key_with_default_false(self):
        glue = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn(f'c.lootAheadOnDeath = sConfigMgr->GetBoolDefault("{KEY}", false);', glue)

    def test_pure_config_copies_the_key_into_facts(self):
        pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("bool lootAheadOnDeath = false;", pure)
        self.assertIn("f.lootAheadOnDeath = c.lootAheadOnDeath;", pure)

    def test_shipped_conf_default_is_zero(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 0$")

    def test_docs_row_present(self):
        docs = text("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `0` |", docs)


class GlueOverride(unittest.TestCase):
    def setUp(self):
        self.glue = text("forever/src/host/run/TbRunFacts.cpp")
        self.body = function_body(self.glue, r"bool LootAheadBodies\(std::uint32_t entry")

    def test_override_is_declared_inside_the_core_step_world(self):
        cls = self.glue.index("class CoreStepWorld : public fx::StepWorld")
        override = self.glue.index("bool LootAheadBodies(std::uint32_t entry")
        self.assertLess(cls, override)
        signature = self.glue[override:self.glue.index("{", override)]
        self.assertIn("override", signature)

    def test_one_grid_search_and_a_counted_scan(self):
        self.assertIn("GetCreatureListWithEntryInGrid(bodies, entry, range)", self.body)
        self.assertIn("++_c.R().gridScans;", self.body)

    def test_no_static_container_and_no_path_query(self):
        self.assertNotIn("static", self.body)
        self.assertNotIn("QueryPath", self.body)

    def test_only_dead_bodies_are_listed(self):
        self.assertIn("if (!body || body->IsAlive())", self.body)

    def test_a_fully_looted_view_still_counts_as_read(self):
        # Codex r1: lootRead is set before the isLooted skip, so a body every view has taken is read (no item), not unknown.
        read = self.body.index("d.lootRead = true;")
        looted = self.body.index("if (loot->isLooted())")
        self.assertLess(read, looted)


class PureReaderWiring(unittest.TestCase):
    def setUp(self):
        self.pure = text("forever/src/host/run/TbRunFactsPure.h")

    def test_read_is_called_from_read_step_facts(self):
        body = function_body(self.pure, r"inline void ReadStepFacts\(")
        self.assertIn("ReadLootAheadDeadFacts(f, run, w);", body)

    def test_reader_gated_by_the_key_and_by_need(self):
        body = function_body(self.pure, r"inline void ReadLootAheadDeadFacts\(")
        self.assertIn("!f.lootAheadOnDeath", body)
        self.assertIn("run.lootAheadDeaths.empty()", body)
        self.assertIn("DungeonRun::LootAheadDeathWants(run)", body)

    def test_world_hook_defaults_to_not_read(self):
        self.assertIn("virtual bool LootAheadBodies(", self.pure)
        self.assertRegex(self.pure, r"LootAheadBodies\([^)]*\)\s*\{\s*return false;\s*\}")

    def test_looter_read_allows_roll_initiation(self):
        self.assertIn("inline bool LootAheadSlotEligible(bool allowLoot, bool owner, bool rollOngoing)", self.pure)
        glue = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("fx::LootAheadSlotEligible", glue)
        self.assertIn("LOOT_SLOT_TYPE_ROLL_ONGOING", glue)


class PolicyWiring(unittest.TestCase):
    def setUp(self):
        self.policy = text("runtime/DungeonRunPolicy.h")
        # the definition (the header's forward declaration ends in ';', not in a brace)
        self.tick = function_body(self.policy, r"inline std::string TickBody\(Run& r, const Facts& f, std::uint32_t dt,"
                                  r" const RestLines& lines, bool combatForRounds\)\n\{")

    def test_promotion_runs_before_the_loot_ahead_tick(self):
        promote = self.tick.index("PromoteLootAheadDeath(r, f)")
        tick = self.tick.index("LootAheadTick(r, f, order, dt)")
        self.assertLess(promote, tick)
        self.assertIn("if (f.lootAheadOnDeath)\n    {\n        if (PromoteLootAheadDeath(r, f))\n            return order;", self.tick)

    def test_promotion_spends_its_tick(self):
        # Codex r1 (P1): the new body's facts come on the next tick; the promotion tick returns before the loot tick.
        self.assertIn("if (PromoteLootAheadDeath(r, f))\n            return order;", self.tick)

    def test_key_off_retires_the_death_state(self):
        tick = function_body(self.policy, r"TB_RUN_FN std::string Tick\(Run& r, const Facts& raw,")
        self.assertIn("RetireLootAheadOnDeathState(r);", tick)
        self.assertIn("HasLootAheadOnDeathState(r)", tick)
        self.assertLess(tick.index("RetireLootAheadOnDeathState(r);"), tick.index("TickBody(r,"))

    def test_death_mark_is_held_by_a_regroup_before_the_loot_tick(self):
        self.assertIn("bool const deathHeld = r.lootAhead.fromDeath && !r.lootAhead.ordered && (r.regroup || r.walkBack);",
                      self.tick)
        self.assertIn("if (!deathHeld && LootAheadTick(r, f, order, dt))", self.tick)

    def test_key_off_keeps_the_old_death_loop(self):
        self.assertIn("else if (f.ownFightRead)", self.tick)
        self.assertIn("NoteLootAheadDeath(r, f, u);", self.tick)

    def test_resets_clear_the_records(self):
        end_run = function_body(self.policy, r"TB_RUN_FN void EndRunEarly\(Run& r, const std::string& note\)")
        wipe = function_body(self.policy, r"inline void WipeReturnLanded\(Run& r, std::size_t target,")
        self.assertIn("ForgetLootAheadDeaths(r);", end_run)
        self.assertIn("ForgetLootAheadDeaths(r);", wipe)

    def test_constants_live_in_the_api_header(self):
        api = text("runtime/DungeonRunApi.h")
        for name in ("kLootAheadDeathScanYd", "kLootAheadOnDeathLeadYd", "kLootAheadDeathRecordsMax",
                     "kLootAheadDeathEntriesMax", "kLootAheadDeathMaxAgeMs"):
            self.assertIn(name, api)


class GeneratedHeadersAreCurrent(unittest.TestCase):
    def test_decision_capture_header_is_current(self):
        r = subprocess.run([sys.executable, "tools/gen_decision_capture.py", "--check"], cwd=ROOT,
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)

    def test_run_policy_api_header_is_current(self):
        r = subprocess.run([sys.executable, "tools/gen_run_policy_api.py", "--check"], cwd=ROOT,
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)


class FactsTableRows(unittest.TestCase):
    def test_script_and_tsv_name_the_new_fields(self):
        script = text("forever/tools/facts_f6_table.py")
        tsv = text("forever/docs/RUN-S6-F-FIELDS.tsv")
        self.assertIn('put("lootAheadOnDeath", C,', script)
        self.assertIn('put("lootAheadDeadRead lootAheadDead", F,', script)
        for field in ("lootAheadOnDeath", "lootAheadDeadRead", "lootAheadDead"):
            self.assertRegex(tsv, rf"(?m)^{field}\t")


if __name__ == "__main__":
    unittest.main()
