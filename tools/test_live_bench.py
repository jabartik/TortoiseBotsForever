#!/usr/bin/env python3
"""Exercise the offline dummy and arena judge with synthetic records."""

import csv
from contextlib import redirect_stdout
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent / "live-checks"))
import bench

DAMAGE = {"SUB": "rogue-subtlety", "FUR": "fury", "DEM": "demonology", "DES": "destruction"}
ROTATION = {"RET": "retribution", "ENH": "enhancement", "CASTER": "mana-witness"}
CASES = {
    "retribution": ("rotation", "full_ms=90000 command_ms=65000 low_ms=10000 wisdom_low=1 wisdom_outside=0",
                    "full_ms=90000 command_ms=45000 low_ms=10000 wisdom_low=1 wisdom_outside=0"),
    "enhancement": ("rotation", "active_ms=170000 idle_ms=20000 ready=4 bolts=4 min_mana_pct=38",
                    "active_ms=170000 idle_ms=25500 ready=4 bolts=3 min_mana_pct=38"),
    "mana-tide-auto": ("mana-tide-auto", "eligible_ms=10000 tide_ms=4000 average_pct=55 lowest_pct=42 low_pct=15",
                      "eligible_ms=10000 tide_ms=4000 average_pct=60 lowest_pct=42 low_pct=15"),
    "mana-tide-none": ("mana-tide-none", "eligible_ms=10000 all_water_casts=0",
                       "eligible_ms=10000 all_water_casts=1"),
    "shield-block-hurt": ("shield-block-hurt", "hp_pct=79 attackers=1 block_ms=0 sunder_ms=1000",
                          "hp_pct=79 attackers=1 block_ms=1200 sunder_ms=1000"),
    "shield-block-two": ("shield-block-two", "hp_pct=100 attackers=2 block_ms=100 sunder_ms=-1",
                         "hp_pct=100 attackers=2 block_ms=-1 sunder_ms=100"),
    "hired-shaman": ("hired-shaman", "items=4 relogs=0 totems=1", "items=3 relogs=0 totems=0"),
    "fortitude": ("utility", "fortitude_ms=1000 other_ms=2000", "fortitude_ms=2200 other_ms=2000"),
    "shield-bash": ("utility", "eligible=2 interrupts=2 rage_spends=0", "eligible=2 interrupts=1 rage_spends=1"),
    "dispel": ("utility", "eligible=2 walks=0", "eligible=2 walks=1"),
    "first-heal": ("utility", "heal_ms=1700 other_ms=-1", "heal_ms=-1 other_ms=2900"),
    "mana-potion": ("mana-potion", "combat_ms=205000 eligible_ms=16000 potions=1",
                    "combat_ms=205000 eligible_ms=16000 potions=0"),
}


class LiveBenchTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory(dir=Path(__file__).resolve().parents[1])
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.current = self.root / "current"
        self.old = self.root / "old"
        self.current.mkdir()
        self.old.mkdir()
        self.scenarios = self.root / "bench.json"
        cases = []
        for prefix, roster in (("damage", DAMAGE), ("rotation", ROTATION)):
            for trial in range(1, 4):
                cases.append(dict(name=f"{prefix}-{trial}", kind="dummy", seconds=180, max_seconds=220,
                                  bots=list(roster), setup=[],
                                  checks={"roles": roster, "min_damage": dict.fromkeys(roster.values(), 0)}))
        self.scenarios.write_text(json.dumps(cases), encoding="utf-8")
        for trial in range(1, 4):
            for folder, dps in ((self.current, 200.0), (self.old, 175.0)):
                self.group(folder, f"damage-{trial}", DAMAGE, dps)
                self.snapshot(folder / f"damage-{trial}.snapshot")
            self.group(self.current, f"rotation-{trial}", ROTATION, 100.0)
            for entry, prefix in enumerate(("mana-tide-auto", "mana-tide-none", "shield-block-hurt",
                                            "shield-block-two", "utility"), 1):
                self.arena_log(f"{prefix}-{trial}", entry)
            self.dummy_log(f"hired-shaman-{trial}", 180)
            self.potion_log(trial)
            self.events(trial)
            with (self.current / f"damage-{trial}.csv").open("w", newline="", encoding="utf-8") as handle:
                csv.writer(handle).writerow(
                    [f"time-{trial}", "SUB", "Cast", "POINT(...)", 1, 4, 60, "Backstab", 53,
                     "rank=8 target=enemy combat=1", "role=dps spec=subtlety", "count=8"])

    def group(self, folder, name, roster, dps):
        revision = "a123456789" if folder == self.current else "b123456789"
        log = [f"TortoiseBots: version: 1.0 (commit {revision}, core c123456789)",
               f"INFO [BENCH] group start bots={len(roster)} slot=3 secs=180"]
        for bot in roster:
            log.append(f"INFO [BENCH] result bot={bot} outcome=done resets=0 secs=180.0 "
                       f"level=60 moblevel=63 armor=3700 entry=1 fightback=0 slot=3 dps={dps} spells={int(bot == 'RET')}")
            if bot == "RET":
                log.append("INFO [BENCH] spell bot=RET name=Judgement_of_Command dmg=123")
        log.append("INFO [BENCH] group end slot=3 reason=done")
        timestamp = f"2026-01-0{1 if folder == self.current else 2} 12:0{name[-1]}:00"
        (folder / f"{name}.log").write_text(
            "\n".join(f"{timestamp} {row}" for row in log), encoding="utf-8")

    def arena_log(self, name, entry, seconds=60, outcome="won"):
        (self.current / f"{name}.log").write_text(
            f"2026-01-01 12:0{name[-1]}:00 [ARENA] result bot=TANK level=60 entry={entry} "
            f"outcome={outcome} secs={seconds}\n", encoding="utf-8")

    def dummy_log(self, name, seconds):
        (self.current / f"{name}.log").write_text(
            f"2026-01-01 12:0{name[-1]}:00 [BENCH] result bot=HEAL outcome=done secs={seconds}.0 "
            "level=60 resets=0 fightback=1\n", encoding="utf-8")

    def potion_log(self, trial):
        self.dummy_log(f"mana-potion-{trial}", 210)

    def snapshot(self, path, rogue_spec="subtlety"):
        lines = []
        for bot, spec in DAMAGE.items():
            spec = rogue_spec if bot == "SUB" else spec
            lines.extend(["snapshot-begin", f"bot name={bot} spec={spec} level=60 talents=1 items=1",
                          f"talent bot={bot} id=1 kind=talent spell=100 rank=3 name=Test%20Talent",
                          f"item bot={bot} slot=15 item=200 enchant=0 temp=0 bonus=0 stats=4:1",
                          "snapshot-end count=3 records=3 trunc=no"])
        path.write_text("\n".join(lines), encoding="utf-8")

    def events(self, trial, change=None, bad=False):
        logs = {}
        for kind, (prefix, good, failure) in CASES.items():
            if kind == change and not bad:
                continue
            lines = logs.setdefault(prefix, [])
            values = failure if kind == change else good
            lines.append(f"2026-01-01 12:0{trial}:00 event seq={len(lines) + 1} t=0 "
                         f"kind={kind} why={values.replace(' ', '%20')}")
        for prefix in {values[0] for values in CASES.values()}:
            (self.current / f"{prefix}-{trial}.ev").write_text("\n".join(logs.get(prefix, [])), encoding="utf-8")

    def run_judge(self, old=True, extra=()):
        output = io.StringIO()
        args = [str(self.current), "--scenarios", str(self.scenarios)]
        if old:
            args += ["--old", str(self.old)]
        with redirect_stdout(output):
            status = bench.main(args + list(extra))
        return status, output.getvalue()

    def test_all_boxes_pass_and_rogue_lists_casts_and_kit(self):
        status, output = self.run_judge()
        self.assertEqual(status, 0, output)
        self.assertEqual(output.count(" PASS "), 9)
        self.assertEqual(output.count("(by hand)"), 7)
        for text in ("Backstab [53] x24", "Test Talent", "slot 15=200", "old=260", "old=157", "old=184"):
            self.assertIn(text, output)
        self.assertNotIn("bot=", output)

    def test_each_event_can_fail_or_be_unseen(self):
        for kind in CASES:
            box = next((prefix for prefix in ("mana-tide", "shield-block") if kind.startswith(prefix)),
                       "utility" if CASES[kind][0] == "utility" else kind)
            for bad, code, expected in ((True, 1, "FAIL"), (False, 3, "NOT SEEN")):
                with self.subTest(kind=kind, expected=expected):
                    self.events(1, kind, bad)
                    status, output = self.run_judge()
                    self.assertEqual(status, code, output)
                    self.assertIn(f"BOX {box} {expected} ", output)

    def test_rogue_wrong_spec_and_missing_cast_csv(self):
        self.snapshot(self.current / "damage-1.snapshot", "combat")
        status, output = self.run_judge()
        self.assertEqual(status, 1)
        self.assertIn("BOX rogue-subtlety FAIL ", output)
        self.snapshot(self.current / "damage-1.snapshot")
        (self.current / "damage-1.csv").unlink()
        status, output = self.run_judge()
        self.assertEqual(status, 3)
        self.assertIn("BOX rogue-subtlety NOT SEEN ", output)

    def test_dps_needs_a_matched_old_build_for_better(self):
        status, output = self.run_judge(old=False)
        self.assertEqual(status, 3)
        self.assertIn("BOX damage NOT SEEN ", output)
        self.assertIn("fury new=200.0 old=260", output)
        self.group(self.old, "damage-1", DAMAGE, 300.0)
        status, output = self.run_judge()
        self.assertEqual(status, 1)
        self.assertIn("BOX damage FAIL ", output)

    def test_explicit_wisdom_violation_fails_even_without_low_mana(self):
        path = self.current / "rotation-1.ev"
        rows = path.read_text(encoding="utf-8").replace(
            "low_ms=10000%20wisdom_low=1%20wisdom_outside=0", "low_ms=0%20wisdom_low=0%20wisdom_outside=1")
        path.write_text(rows, encoding="utf-8")
        status, output = self.run_judge()
        self.assertEqual(status, 1)
        self.assertIn("BOX retribution FAIL ", output)

    def test_partial_snapshot_cannot_validate_the_rogue_kit(self):
        path = self.current / "damage-1.snapshot"
        rows = path.read_text(encoding="utf-8").splitlines()
        del rows[4]
        path.write_text("\n".join(rows), encoding="utf-8")
        status, output = self.run_judge()
        self.assertEqual(status, 3)
        self.assertIn("BOX rogue-subtlety NOT SEEN ", output)

    def test_one_group_member_reset_discards_the_entire_trial(self):
        path = self.current / "damage-1.log"
        path.write_text(path.read_text(encoding="utf-8").replace("resets=0", "resets=1", 1), encoding="utf-8")
        status, output = self.run_judge()
        self.assertEqual(status, 3)
        self.assertIn("BOX damage NOT SEEN fury new=200.0 (2/3)", output)
        self.assertIn("BOX rogue-subtlety NOT SEEN ", output)

    def test_copied_fight_rows_do_not_count_twice(self):
        for first, second, box in (
            (self.current / "rotation-1.log", self.current / "rotation-2.log", "retribution"),
            (self.current / "utility-1.ev", self.current / "utility-2.ev", "utility"),
            (self.current / "damage-1.csv", self.current / "damage-2.csv", "rogue-subtlety"),
            (self.current / "damage-1.log", self.old / "damage-2.log", "damage"),
        ):
            with self.subTest(file=second.name):
                original = second.read_text(encoding="utf-8")
                copied = first.read_text(encoding="utf-8")
                if box == "damage":
                    copied = copied.replace("a123456789", "b123456789")
                second.write_text(copied + "\n\n", encoding="utf-8")
                try:
                    status, output = self.run_judge()
                    self.assertEqual(status, 3, output)
                    self.assertIn(f"BOX {box} NOT SEEN ", output)
                    self.assertIn("same file twice", output)
                finally:
                    second.write_text(original, encoding="utf-8")

    def test_damage_requires_distinct_build_labels(self):
        for replacement in ("", "a123456789"):
            with self.subTest(old_build=replacement):
                for trial in range(1, 4):
                    path = self.old / f"damage-{trial}.log"
                    rows = path.read_text(encoding="utf-8").splitlines()
                    rows = [row for row in rows if "TortoiseBots: version:" not in row]
                    if replacement:
                        rows.insert(0, f"TortoiseBots: version: 1.0 (commit {replacement}, core c123456789)")
                    path.write_text("\n".join(rows), encoding="utf-8")
                status, output = self.run_judge()
                self.assertEqual(status, 3, output)
                self.assertIn("BOX damage NOT SEEN ", output)
                if not replacement:
                    status, output = self.run_judge(extra=("--old-build", "b123456789"))
                    self.assertEqual(status, 0, output)
                    self.assertRegex(output, r"BOX damage PASS .*a123456789.*b123456789")
        self.old = self.current
        status, output = self.run_judge()
        self.assertEqual(status, 3, output)
        self.assertIn("BOX damage NOT SEEN ", output)
        self.assertIn("BOX retribution PASS ", output)

    def test_events_need_three_finished_logs_of_at_least_sixty_seconds(self):
        for prefix, box in (("mana-tide-auto", "mana-tide"), ("shield-block-two", "shield-block"),
                            ("hired-shaman", "hired-shaman"), ("utility", "utility")):
            name = f"{prefix}-1.log"
            path = self.current / name
            original = path.read_text(encoding="utf-8")
            for invalid in (None, original.replace("secs=60", "secs=59.9").replace("secs=180.0", "secs=59.9"),
                            original.replace(" result ", " start ")):
                with self.subTest(log=name, invalid=invalid):
                    if invalid is None:
                        path.unlink()
                    else:
                        path.write_text(invalid, encoding="utf-8")
                    status, output = self.run_judge()
                    self.assertEqual(status, 3, output)
                    self.assertRegex(output, rf"BOX {box} NOT SEEN .*{name}")
            path.write_text(original, encoding="utf-8")

    def test_observation_windows_need_enough_time(self):
        for prefix, box, windows in (
            ("rotation", "retribution", (("90000", "1"), ("65000", "1"))),
            ("rotation", "retribution", (("10000", "1"),)),
            ("rotation", "enhancement", (("170000", "1"), ("20000", "0"))),
            ("mana-tide-auto", "mana-tide", (("10000", "1"), ("tide_ms=4000", "tide_ms=1"))),
            ("mana-tide-none", "mana-tide", (("10000", "1"),)),
            ("mana-potion", "mana-potion", (("16000", "1"),)),
        ):
            with self.subTest(prefix=prefix, box=box):
                path = self.current / f"{prefix}-1.ev"
                original = path.read_text(encoding="utf-8")
                updated = original
                for old, new in windows:
                    updated = updated.replace(old, new)
                path.write_text(updated, encoding="utf-8")
                try:
                    status, output = self.run_judge()
                    self.assertEqual(status, 3, output)
                    self.assertRegex(output, rf"BOX {box} NOT SEEN .*1 ms")
                finally:
                    path.write_text(original, encoding="utf-8")


if __name__ == "__main__":
    unittest.main()
