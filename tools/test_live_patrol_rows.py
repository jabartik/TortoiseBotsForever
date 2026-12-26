"""Short patrol checks with made-up console events and trace frames."""

from contextlib import redirect_stdout
import io
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from urllib.parse import quote

sys.path.insert(0, str(Path(__file__).resolve().parent / "live-checks"))
import patrol_rows

ROWS = {(0, 0): {"kind": "pull", "x": 0, "y": 0, "z": 0},
        (0, 1): {"kind": "pull", "x": 20, "y": 0, "z": 0}}
GUID = "0xcafe"


def event(seq, secs, kind, step, why):
    return f"event seq={seq} t={secs} kind={kind} step={step} why={quote(why, safe='')}"


def frame(t, combat=False, distance=40):
    return {"k": "frame", "t": t, "bots": [],
            "mobs": [{"g": GUID, "cb": combat, "x": distance, "y": 0, "z": 0, "hp": 100}]}


class PatrolRows(unittest.TestCase):
    def run_case(self, notes=(), frames=(), clear="pack cleared", trace=True, tries=1, linked=True):
        with TemporaryDirectory() as directory:
            root = Path(directory)
            events = root / "try.ev"
            if not notes:
                notes = [event(2, 1, "hold", 0, "start: pack-spawns 9 spawn 17"), event(3, 2, "hold", 0, "end")]
            lines = [event(1, 0, "start", 0, "example"), *notes,
                     event(4, 4, "step", 1, clear), event(5, 7, "done", 2, "until step 3")]
            events.write_text("capture run=try map=1 plan=example\n" + "\n".join(lines) + "\n", encoding="utf-8")
            capture = root / "try-1.jsonl"
            samples = {f["t"]: f for f in frames}
            records = [{"k": "header", "schema": "bt-trace", "scope": "party", "map": 1, "interval_ms": 500},
                       *(samples.get(t, {"k": "frame", "t": t, "bots": [], "mobs": []}) for t in range(0, 7001, 500)),
                       {"k": "end", "t": 7000, "counters": {}}]
            if trace:
                capture.write_text("".join(json.dumps(dict(run="try", **row)) + "\n" for row in records), encoding="utf-8")
            output = io.StringIO()
            with patch.object(patrol_rows, "load_plan_migrations", return_value=("example", 1, ROWS, [])):
                with redirect_stdout(output):
                    args = ["--plan", "example", "--row", "0:17", "--events", str(events),
                            "--traces", str(capture), "--tries", str(tries)]
                    if linked:
                        args.extend(("--guid", f"1:17:{GUID}"))
                    code = patrol_rows.main(args)
            return code, output.getvalue()

    def test_met_at_its_row(self):
        notes = [event(2, 2, "pull", 0, ""), event(3, 3, "fight-end", 0, f"engaged 9 0%; record 9 {GUID} dead")]
        code, text = self.run_case(notes, [frame(2500, True, 7)])
        self.assertEqual(code, 0, text)
        self.assertIn("met here wait=2.5s", text)
        self.assertIn("BOX row-0 PASS", text)

    def test_came_later(self):
        notes = [event(2, 1, "hold", 0, "start: pack-spawns 9 spawn 17"), event(3, 2, "hold", 0, "end")]
        code, text = self.run_case(notes, [frame(5500, True)])
        self.assertEqual(code, 1, text)
        self.assertIn("came later at row 1 wait=4s", text)
        self.assertIn("BOX row-0 FAIL", text)

    def test_never_met_but_alive_at_clear(self):
        notes = [event(2, 1, "hold", 0, "start: pack-spawns 9 spawn 17"), event(3, 2, "hold", 0, "end")]
        clear = "pack cleared; of its 1 listed: 0 dead, 1 alive (9 spawn 17 43 yd from the row)"
        code, text = self.run_case(notes, clear=clear)
        self.assertEqual(code, 1, text)
        self.assertIn("never wait=4s clear=43.0yd", text)

    def test_no_sighting_and_missing_trace(self):
        for trace in (True, False):
            with self.subTest(trace=trace):
                code, text = self.run_case(trace=trace)
                self.assertEqual(code, 3, text)
                self.assertIn("BOX row-0 NOT SEEN", text)

    def test_spawn_id_in_event_links_the_trace(self):
        notes = [event(2, 2, "body-pull-outsider", 0, f"9 {GUID} spawn 17 joined the body pull"),
                 event(3, 3, "fight-end", 0, f"engaged 9 0%; record 9 {GUID} dead")]
        code, text = self.run_case(notes, [frame(2500, True, 7)], linked=False)
        self.assertEqual(code, 0, text)

    def test_same_second_as_clear_cannot_assign_the_fight_to_a_row(self):
        code, text = self.run_case(frames=[frame(4500, True, 39)])
        self.assertEqual(code, 3, text)
        self.assertIn("clear=39.0yd", text)

    def test_missing_expected_try(self):
        notes = [event(2, 2, "pull", 0, ""), event(3, 3, "fight-end", 0, f"engaged 9 0%; record 9 {GUID} dead")]
        code, text = self.run_case(notes, [frame(2500, True)], tries=2)
        self.assertEqual(code, 3, text)

    def test_check_points_rejects_floor_and_horizontal_gaps(self):
        points = [(0, 0, 0)]
        self.assertTrue(patrol_rows.known_point((1.5, 0, 3), points))
        self.assertFalse(patrol_rows.known_point((0, 0, -3.1), points))
        self.assertFalse(patrol_rows.known_point((1.6, 0, 0), points))


class PatrolConfigs(unittest.TestCase):
    def check(self, config, row="1:17", units=(), another=None):
        steps = {**ROWS, (0, 2): dict(ROWS[0, 1], x=30)}
        spawns = [dict(ROWS[0, 0], entry=9, guid=17)]

        def load(plan):
            if plan != "example":
                raise SystemExit("unknown plan in shipped migrations: " + plan)
            return plan, 1, steps, units

        with TemporaryDirectory() as directory:
            paths = []
            for index, data in enumerate((config,) if another is None else (config, another)):
                path = Path(directory) / f"try-{index}.json"
                path.write_text(json.dumps(data), encoding="utf-8")
                paths.append(str(path))
            output = io.StringIO()
            with (patch.object(patrol_rows, "load_plan_migrations", side_effect=load),
                  patch.object(patrol_rows, "read_spawns_tsv", return_value=spawns),
                  redirect_stdout(output)):
                code = patrol_rows.main(["--check-config", *paths, "--row", row])
        return code, output.getvalue()

    def config(self, **changes):
        return dict({"plan": "example", "map": 1, "from": 1, "until": 3, "start": [0, 0, 25],
                     "must_be_dead": [], "allow_alive": [17]}, **changes)

    def assert_fault(self, expected, config, **kwargs):
        code, text = self.check(config, **kwargs)
        self.assertEqual(code, 1, text)
        self.assertIn("try-0.json", text)
        self.assertIn(expected, text)

    def test_good_config(self):
        code, text = self.check(self.config())
        self.assertEqual(code, 0, text)
        self.assertIn("try-0.json: OK", text)

    def test_spawn_must_be_dead(self):
        self.assert_fault("spawn 17 is in must_be_dead", self.config(must_be_dead=[17]))

    def test_spawn_missing_from_allow_alive(self):
        self.assert_fault("spawn 17 is missing from allow_alive", self.config(allow_alive=[]))

    def test_spawn_listed_before_from(self):
        units = [dict(ROWS[0, 0], entry=9, leg=0, seq=0, idx=0, x=4),
                 dict(ROWS[0, 0], entry=9, leg=0, seq=1, idx=0)]
        self.assert_fault("spawn 17 is listed at earlier row 0", self.config(), units=units)

    def test_row_outside_window(self):
        for row in ("0:17", "2:17"):
            with self.subTest(row=row):
                self.assert_fault("is outside the run window", self.config(), row=row)

    def test_unknown_plan(self):
        self.assert_fault("unknown plan", self.config(plan="missing"))

    def test_unknown_map(self):
        self.assert_fault("map 2 does not match", self.config(map=2))

    def test_start_far_from_previous_row(self):
        self.assert_fault("start is 26.0 yd from row 0", self.config(start=[0, 0, 26]))

    def test_old_config(self):
        config = {"plan": "blackfathom_deeps", "map": 48, "from": 286, "until": 292,
                  "start": [-622.35, -10.35, -22.78], "must_be_dead": [20026319], "allow_alive": []}
        with TemporaryDirectory() as directory:
            path = Path(directory) / "old.json"
            path.write_text(json.dumps(config), encoding="utf-8")
            output = io.StringIO()
            with redirect_stdout(output):
                code = patrol_rows.main(["--check-config", str(path), "--row", "287:20026319"])
        self.assertEqual(code, 1, output.getvalue())
        self.assertIn("spawn 20026319 is in must_be_dead", output.getvalue())

    def test_batch_reports_files_after_a_fault(self):
        code, text = self.check(self.config(plan="missing"), another=self.config())
        self.assertEqual(code, 1, text)
        self.assertIn("unknown plan", text)
        self.assertIn("try-1.json: OK", text)


if __name__ == "__main__":
    unittest.main()
