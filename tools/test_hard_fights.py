"""Offline hard-fight reports from made-up dungeon runs."""

import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
from urllib.parse import quote

sys.path.insert(0, str(Path(__file__).resolve().parent))
import hard_fights


ROWS = {
    (0, 10): {"kind": "pull", "entries": "100,101", "comment": "First pack"},
    (0, 20): {"kind": "wait_clear", "comment": "Wave"},
    (1, 10): {"kind": "pull", "entry": 200, "comment": "Later pack"},
    (1, 20): {"kind": "pull", "entry": 300, "comment": "Last pack"},
}
UNITS = [
    {"leg": 0, "seq": 10, "entry": 100},
    {"leg": 0, "seq": 10, "entry": 100},
    {"leg": 0, "seq": 10, "entry": 101},
]
START = (0, "start", 0, "example")
WAVE = (10, "step", 1, "pack cleared")
FINISH = [(20, "step", 2, ""), (30, "step", 3, ""), (40, "done", None, "plan done")]
SKIP = "pack skipped, not cleared: 101 left alive"


def fight(t, step, hp, kills, engaged="100 0% victim", record=""):
    why = f"engaged {engaged}; party min {hp}%; kills {kills}"
    return (t, "fight-end", step, why + (f"; record {record}" if record else ""))


def events(*items, rows=ROWS, count=None, unit=None, status=True):
    lines = []
    for seq, (t, kind, step, why) in enumerate(items, 1):
        line = f"event seq={seq} t={t} kind={kind}"
        if step is not None:
            leg, _ = sorted(rows)[step]
            line += f" step={step} leg={leg}"
        if unit is not None and kind == "pull":
            line += f" unit={unit}"
        lines.append(f"{line} why={quote(why)}")
    lines.append(f"run-end verb=events oldest=1 last={len(items)}")
    if status:
        count = len(rows) if count is None else count
        lines.append(f"run lead=unused plan=example state=done step={count} steps={count} ev={len(items)}")
    return lines


class HardFights(unittest.TestCase):
    def run_case(self, runs, *options, rows=ROWS, as_json=True):
        with tempfile.TemporaryDirectory() as directory:
            args = ["--plan", "example", *options]
            for index, lines in enumerate(runs):
                path = Path(directory) / f"run{index + 1}.txt"
                path.write_text("".join(line + "\n" for line in lines), encoding="utf-8")
                args.append(str(path))
            if as_json:
                args.append("--json")
            output = io.StringIO()
            with patch.object(hard_fights, "load_plan_migrations", return_value=("example", 1, rows, UNITS)):
                with contextlib.redirect_stdout(output):
                    code = hard_fights.main(args)
            return code, json.loads(output.getvalue()) if as_json else output.getvalue()

    def test_two_fights_use_their_pull_even_after_a_step_change(self):
        run = events(START, (1, "pull", 0, ""), fight(4, 0, 48, 2), (5, "stand-pull-order", 0, ""),
                     WAVE, fight(11, 1, 36, 3), *FINISH, status=False)
        code, report = self.run_case([run])
        self.assertEqual(code, 0)
        row = report["rows"][0]
        self.assertEqual((row["leg"], row["seq"], row["comment"]), (0, 10, "First pack"))
        self.assertEqual(row["units"], [100, 100, 101])
        self.assertEqual(row["runs"], [{"min_hp": 36, "fights": 2, "kills": 5, "extra": 2}])
        self.assertEqual(report["rows"][1]["runs"][0]["fights"], 0)
        self.assertEqual(row["row_questions"], [])

    def test_unordered_fight_at_transition_shows_both_rows(self):
        run = events(START, WAVE, fight(10, 1, 35, 1), *FINISH)
        code, output = self.run_case([run], as_json=False)
        self.assertEqual(code, 0)
        self.assertIn("row? 0/10 or 0/20", output)

    def test_skipped_pack_lists_later_rows_per_fight(self):
        run = events(START, (1, "pull", 0, ""), fight(3, 0, 85, 1, "200 0% victim, 101 4% fled"),
                     (5, "pull", 0, ""), fight(8, 0, 90, 1, "300 0%"), (10, "step", 1, SKIP),
                     fight(13, 1, 10, 5, "400 0%"), *FINISH)
        code, report = self.run_case([run])
        self.assertEqual(code, 0)
        skipped, wave = report["rows"][:2]
        self.assertEqual(skipped["skipped_runs"], [1])
        self.assertEqual([f["entries"] for f in skipped["skipped_fights"]], [[200], [300]])
        self.assertEqual([f["later_row"] for f in skipped["skipped_fights"]], [[1, 10], [1, 20]])
        self.assertEqual(wave["runs"], [{"min_hp": 10, "fights": 1, "kills": 5, "extra": 5}])

    def test_again_uses_run_minima_and_sorts_by_mean(self):
        runs = [events(START, (1, "pull", 0, ""), fight(5, 0, first, 1), WAVE,
                       fight(13, 1, second, 0, "400 hp?"), *FINISH)
                for first, second in ((45, 30), (50, 55), (90, 55))]
        code, report = self.run_case(runs, "--below", "55")
        self.assertEqual(code, 0)
        self.assertEqual([row["seq"] for row in report["rows"][:2]], [20, 10])
        wave, first = report["rows"][:2]
        self.assertFalse(wave["again"])
        self.assertTrue(first["again"])
        self.assertAlmostEqual(first["mean_hp"], (45 + 50 + 90) / 3)

    def test_shared_later_entries_do_not_name_a_row(self):
        rows = {**ROWS, (1, 20): {"kind": "pull", "entries": "200,300"}}
        run = events(START, (1, "pull", 0, ""),
                     fight(4, 0, 75, 1, "200 0%", "200 0x100 dead, 101 0x200 alive 80% holds"),
                     (5, "pull", 0, ""), fight(8, 0, 80, 1, "101 80%", "300 0x300 dead, 200 0x100 dead"),
                     (10, "step", 1, SKIP), *FINISH, rows=rows)
        code, report = self.run_case([run], rows=rows)
        self.assertEqual(code, 0)
        shared, unique = report["rows"][0]["skipped_fights"]
        self.assertEqual(shared["entries"], [200])
        self.assertEqual(shared["later_entries"], [200])
        self.assertIsNone(shared["later_row"])
        self.assertEqual(unique["entries"], [300])
        self.assertEqual(unique["later_row"], [1, 20])

    def test_other_plan_versions_are_excluded_by_count_and_row_contents(self):
        valid = events(START, (1, "pull", 0, ""), fight(3, 0, 40, 1), WAVE, *FINISH, unit=100)
        wrong_count = events(START, WAVE, *FINISH, count=5)
        wrong_unit = events(START, (1, "pull", 0, ""), WAVE, *FINISH, unit=999)
        code, report = self.run_case([valid, wrong_count, wrong_unit])
        self.assertEqual(code, 0)
        self.assertEqual(len(report["runs"]), 1)
        self.assertIn("5 rows", report["excluded"][0]["reason"])
        self.assertIn("entry 999", report["excluded"][1]["reason"])

    def test_empty_cut_and_doubled_files_exit_two(self):
        full = events(START, WAVE, *FINISH)
        cut_in_fight = events(START, fight(3, 0, 40, 1)[:3] + ("engaged 100 0%; party min",), WAVE, *FINISH)
        for lines, reason in (([], "no events"), (full[:3], "end event missing"),
                              (full[:1] + full[2:], "missing seq"), (full + full, "repeated seq"),
                              (cut_in_fight, "incomplete fight-end")):
            with self.subTest(reason=reason):
                code, report = self.run_case([lines])
                self.assertEqual(code, 2)
                self.assertIn(reason, report["excluded"][0]["reason"])

    def test_no_fights_and_final_skip(self):
        run = events(START, WAVE, *FINISH[:-1], (40, "done", None, "plan done"), status=False)
        code, report = self.run_case([run])
        self.assertEqual(code, 0)
        self.assertEqual(len(report["rows"]), 4)
        self.assertEqual(report["rows"][0]["runs"], [{"min_hp": None, "fights": 0, "kills": 0, "extra": 0}])
        run = events(START, WAVE, *FINISH[:-1], (40, "done", None, SKIP), status=False)
        code, report = self.run_case([run])
        self.assertEqual(code, 0)
        self.assertEqual(report["rows"][0]["seq"], 20)
        self.assertEqual(report["rows"][0]["skipped_runs"], [1])

    def test_same_recording_under_two_names_counts_once(self):
        run = events(START, (1, "pull", 0, ""), fight(3, 0, 40, 1), WAVE, *FINISH)
        code, report = self.run_case([run, run])
        self.assertEqual(code, 2)
        self.assertEqual(len(report["runs"]), 1)
        self.assertEqual(report["excluded"][0]["reason"], f'same recording as {report["runs"][0]}')
        self.assertFalse(report["rows"][0]["again"])

    def test_pull_without_fight_end_warns(self):
        run = events(START, (1, "pull", 0, ""), WAVE, *FINISH)
        code, report = self.run_case([run])
        self.assertEqual(code, 0)
        self.assertEqual(report["warnings"], [{"file": report["runs"][0], "reason": "pull events but no fight-end"}])
        code, output = self.run_case([run], as_json=False)
        self.assertEqual(code, 0)
        self.assertIn("pull events but no fight-end", output)

    def test_final_pull_skip_uses_the_row_in_the_note(self):
        run = events(START, WAVE, *FINISH[:-1], (35, "pull-skipped", None, "entry=300 step=3 distance=12 yd"),
                     FINISH[-1])
        code, report = self.run_case([run])
        self.assertEqual(code, 0)
        self.assertEqual((report["rows"][0]["leg"], report["rows"][0]["seq"]), (1, 20))
        self.assertEqual(report["rows"][0]["skipped_runs"], [1])

    def test_wave_with_listed_entries_and_untallied_corpses(self):
        rows = {**ROWS, (0, 20): {"kind": "wait_clear", "entries": "400,401", "comment": "Wave"}}
        run = events(START, WAVE, fight(13, 1, 22, 5, "400 0%"), *FINISH, rows=rows)
        code, report = self.run_case([run], rows=rows)
        self.assertEqual(code, 0)
        self.assertEqual(report["rows"][0]["units"], [400, 401])
        self.assertEqual(report["rows"][0]["runs"][0]["extra"], 3)

    def test_text_cap_and_all(self):
        rows = {(0, i): {"kind": "move"} for i in range(45)}
        run = events(START, *((i, "step", i, "") for i in range(1, 45)), (46, "done", None, "plan done"), rows=rows)
        code, output = self.run_case([run], rows=rows, as_json=False)
        self.assertEqual(code, 0)
        self.assertEqual(len(output.splitlines()), 40)
        self.assertIn("--all", output)
        code, output = self.run_case([run], "--all", rows=rows, as_json=False)
        self.assertEqual(code, 0)
        self.assertEqual(len(output.splitlines()), 45)


if __name__ == "__main__":
    unittest.main()
