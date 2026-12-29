#!/usr/bin/env python3
"""Wiring checks for loot-ahead on death (TortoiseBots.Run.LootAheadOnDeath, on by default since 1.0).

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
KEY_IN_COMBAT = "TortoiseBots.Run.LootAheadInCombat"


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


class KeyIsReadAndDefaultsOn(unittest.TestCase):
    def test_glue_reads_the_key_with_default_true(self):
        glue = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("c.lootAheadOnDeath = tbhost::livekeys::Get().lootAheadOnDeath;", glue)
        # read at config load (TbLiveKeys.cpp); it ships on
        self.assertIn('flag("TortoiseBots.Run.LootAheadOnDeath", true)', (ROOT / "forever/src/host/TbLiveKeys.cpp").read_text(encoding="utf-8"))

    def test_pure_config_copies_the_key_into_facts(self):
        pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("bool lootAheadOnDeath = false;", pure)
        self.assertIn("f.lootAheadOnDeath = c.lootAheadOnDeath;", pure)

    def test_shipped_conf_default_is_one(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 1$")

    def test_docs_row_present(self):
        docs = text("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `1` |", docs)

    def test_in_combat_key_is_read_copied_shipped_and_documented(self):
        glue = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("c.lootAheadInCombat = tbhost::livekeys::Get().lootAheadInCombat;", glue)
        # read at config load (TbLiveKeys.cpp); it ships on
        self.assertIn('flag("TortoiseBots.Run.LootAheadInCombat", true)', (ROOT / "forever/src/host/TbLiveKeys.cpp").read_text(encoding="utf-8"))
        pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("bool lootAheadInCombat = false;", pure)
        self.assertIn("f.lootAheadInCombat = c.lootAheadInCombat;", pure)
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY_IN_COMBAT)} = 1$")
        docs = text("docs/server/configuration.md")
        self.assertIn(f"| `{KEY_IN_COMBAT}` | `1` |", docs)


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
        self.assertLess(tick.index("RetireLootAheadOnDeathState(r);"), tick.index("TickBodyGuarded(r,"))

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
                     "kLootAheadDeathEntriesMax", "kLootAheadDeathMaxAgeMs",
                     "kLootAheadInCombatLeadYd", "kLootAheadInCombatHostileYd", "kLootAheadInCombatRemainSec",
                     "kLootAheadInCombatAgeMs", "kLootAheadInCombatOrderCapMs"):
            self.assertIn(name, api)

    def test_in_combat_tick_is_wired_and_the_host_allows_its_loot_task(self):
        self.assertIn("LootAheadInCombatTick(r, f, dt, order)", self.tick)
        self.assertIn("LootAheadInCombatAllows(runRec->run", text("forever/src/host/run/TbRunTasks.cpp"))
        self.assertIn("TB_RUN_FN bool LootAheadInCombatAllows(", self.policy)

    def test_in_combat_state_runs_every_tick_and_the_loot_walk_is_combat_capable(self):
        self.assertIn("LootAheadInCombatMaintenance(r, f, dt);", self.tick)
        self.assertIn("TB_RUN_FN bool LootAheadInCombatWalkLive(", self.policy)
        tasks = text("forever/src/host/run/TbRunTasks.cpp")
        walk = function_body(tasks, r"bool OrderWalk\(RunTasks& rt, Task& task")
        self.assertIn("spec.placed = combatLootGuid != 0;", walk)
        self.assertIn("spec.combatLootGuid = combatLootGuid;", walk)
        look = function_body(tasks, r"bool Look\(ObjectGuid owner, RunTasks& rt")
        self.assertIn('"The looter came under attack."', look)
        self.assertIn("OrderWalk(rt, task, bot, target.object(), code, detail, combatLootGuid, true, runRec)", look)
        orders = text("forever/src/host/TbOrders.cpp")
        lift = function_body(orders, r"void LiftRunHoldInFight\(Player\* bot, PlayerbotAI\* ai\)")
        self.assertIn("CombatLootWalkLiveFor(bot, runHold->second.spec.combatLootGuid)", lift)
        self.assertIn("SuperviseCombatLootHold(bot, ai);", orders)
        self.assertIn("o.keepCombatStay || o.combatLootGuid != 0", orders)

    def test_dead_turn_holder_is_never_asked(self):
        self.assertIn("!LootAheadMemberDead(f, m.name)", self.policy)
        self.assertIn("turn holder ", self.policy)

    def test_loot_ahead_outcomes_are_queued_as_run_events(self):
        self.assertIn('out.name = "loot-ahead";', self.policy)
        self.assertIn("r.runEvents.push_back(std::move(out));", self.policy)
        self.assertIn("TakeRunEvents(run)", text("forever/src/host/run/TbRun.cpp"))
        self.assertNotIn("seenLootAheadNote", text("forever/src/host/run/TbRun.h"))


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
        self.assertIn('put("lootAheadInCombat", C,', script)
        self.assertIn('put("lootAheadDeadRead lootAheadDead", F,', script)
        for field in ("lootAheadOnDeath", "lootAheadInCombat", "lootAheadDeadRead", "lootAheadDead",
                      "lootAheadInCombatRead", "lootAheadInCombatItemHeld", "lootAheadInCombatHolder",
                      "lootAheadInCombatLootersRead", "lootAheadInCombatLooters", "lootAheadInCombatReply",
                      "lootAheadInCombatText", "lootAheadInCombatLost"):
            self.assertRegex(tsv, rf"(?m)^{field}\t")


if __name__ == "__main__":
    unittest.main()
