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


if __name__ == "__main__":
    unittest.main()
