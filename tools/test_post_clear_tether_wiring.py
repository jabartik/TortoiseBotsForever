#!/usr/bin/env python3
"""Wiring checks for the post-clear stand tether (TortoiseBots.Run.PostClearTetherYd, default 12 since 1.0; #1265).

The behaviour is tested in C++ (tools/test_dungeon_run_policy.cpp and tools/test_fight_tether_policy.cpp). This file pins the
pieces that connect it: the reloadable key read by the loader with its clamp and default, the shipped conf and docs, the
policy fields and pure helpers, the tick's place after StandLeashTick, the arming inside CompletePullRowClear before
NextStep, the tether glue inside !leash.on, and ResetStep leaving the post-clear state alone.

No compiler is needed: `python3 -m unittest tools/test_post_clear_tether_wiring.py`
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.PostClearTetherYd"


def text(rel):
    return (ROOT / rel).read_text()


def function_body(source, signature):
    start_sig = source.index(signature)
    start = source.index("{", start_sig)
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
    def test_loader_reads_the_key_with_default_zero_and_clamp(self):
        loader = text("forever/src/host/run/TbRunTuning.cpp")
        self.assertIn(f'GetFloatDefault("{KEY}", defaults.postClearTetherYd, true)', loader)
        self.assertIn(f'BoundedFloat("{KEY}"', loader)
        body = function_body(loader, "void LoadConfig()")
        self.assertIn(f'BoundedFloat("{KEY}"', body)
        line = body[body.index(f'BoundedFloat("{KEY}"'):]
        self.assertIn("0.0f, 30.0f", line[:500])
        self.assertIn("defaults.postClearTetherYd", line[:500])

    def test_policy_tuning_field_defaults_to_twelve(self):
        tuning = text("runtime/DungeonRunTuning.h")
        self.assertIn("float postClearTetherYd = 12.0f;", tuning)
        self.assertIn("a.postClearTetherYd == b.postClearTetherYd", tuning)
        policy = text("runtime/DungeonRunPolicy.h")
        self.assertIn("static_assert(RunTuning{}.postClearTetherYd == 12.0f", policy)

    def test_shipped_conf_default_is_twelve(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 12$")

    def test_docs_rows_present(self):
        docs = text("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `12` |", docs)
        settings = text("docs/server/settings/dungeons-raids.md")
        self.assertIn(KEY, settings)


class PolicyAndGlue(unittest.TestCase):
    def test_pure_post_clear_tether_is_in_the_policy(self):
        policy = text("ai/playerbot/policy/combat/FightTetherPolicy.h")
        self.assertIn("bool postClear = false;", policy)
        self.assertIn("struct PostClearTether", policy)
        self.assertIn("inline void FightTetherApplyPostClear(", policy)
        applies = function_body(policy, "inline bool FightTetherApplies(")
        self.assertIn("|| t.postClear", applies)

    def test_policy_run_fields_and_helpers_present(self):
        policy = text("runtime/DungeonRunPolicy.h")
        for field in ("bool postClearOn = false;", "std::size_t postClearStep = static_cast<std::size_t>(-1);",
                      "float postClearYd = 0.0f;", "std::uint32_t postClearMs = 0;"):
            self.assertIn(field, policy)
        self.assertIn("inline void ArmPostClearTether(", policy)
        self.assertIn("inline void PostClearTetherTick(", policy)
        self.assertIn("TB_RUN_FN ai::PostClearTether PostClearTetherFor(", policy)
        self.assertIn("inline std::uint32_t PostClearTetherCapMs()", policy)
        self.assertIn("return Tuning().restCapMs + 60000;", policy)
        self.assertIn("Tuning().postClearTetherYd", policy)

    def test_tick_runs_right_after_stand_leash_tick(self):
        policy = text("runtime/DungeonRunPolicy.h")
        m = re.search(r"StandLeashTick\(r, f, dt\);[^\n]*\n([^\n]*)\n", policy)
        self.assertIsNotNone(m)
        self.assertIn("PostClearTetherTick(r, f, dt);", m.group(1))

    def test_arm_is_in_complete_pull_row_clear_before_next_step(self):
        policy = text("runtime/DungeonRunPolicy.h")
        body = function_body(policy, "inline void CompletePullRowClear(")
        self.assertIn("ArmPostClearTether(r, f, s);", body)
        self.assertLess(body.index("ArmPostClearTether(r, f, s);"), body.index("NextStep(r,"))

    def test_tether_glue_reads_post_clear_inside_no_leash(self):
        # The read lives in run::facts::FightTetherRead (the host calls it); the post-clear override sits inside its no-leash branch.
        glue = text("forever/src/host/run/TbRunFactsPure.h")
        body = function_body(glue, "inline bool FightTetherRead(")
        anchor = body.index("if (!leash.on)")
        self.assertIn("DungeonRun::PostClearTetherFor(run)", body[anchor:])
        self.assertIn("ai::FightTetherApplyPostClear(", body[anchor:])
        self.assertLess(body.index("if (!leash.on)"), body.index("DungeonRun::PostClearTetherFor(run)"))

    def test_reset_step_does_not_touch_post_clear(self):
        policy = text("runtime/DungeonRunPolicy.h")
        body = function_body(policy, "TB_RUN_FN void ResetStep(Run& r)")
        self.assertNotIn("postClear", body)


if __name__ == "__main__":
    unittest.main()
