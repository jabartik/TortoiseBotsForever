"""Offline rest walk checks with made-up events and frames."""

import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent / "live-checks"))
import rest_walk
from live_evidence import event_batches
from run_verdict import read_events

ROWS = {(0, 0): {"kind": "pull"}, (0, 1): {"kind": "rest", "x": 10, "y": 0, "z": 0}}
EVENTS = [
    (0, "start", 0, "example"), (2, "fight-end", 0, ""), (2, "step", 1, ""),
    (4, "rest", 1, ""), (8, "done", None, ""),
]


class RestWalkTests(unittest.TestCase):
    def trial(self, directory, tag, *, x=10, events=EVENTS, meals=True, enemy_at=(), ready=False):
        event_path = directory / f"{tag}.ev"
        trace_path = directory / f"{tag}-1.jsonl"
        lines = [f"capture run={tag} map=1 plan=example"]
        for seq, (time, kind, step, why) in enumerate(events, 1):
            step = "" if step is None else f" step={step}"
            lines.append(f"event seq={seq} t={time} kind={kind}{step} why={why}")
        event_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
        records = [
            {"k": "header", "schema": "bt-trace", "map": 1, "scope": "party", "interval_ms": 500},
            {"k": "party", "g": "tank", "role": "tank", "name": "private-tank", "t": 0},
            {"k": "party", "g": "heal", "role": "heal", "name": "private-healer", "t": 0},
            {"k": "mobs", "g": "enemy", "entry": 123, "name": "private-enemy"},
        ]
        if meals:
            records.extend({"k": "action", "t": 5100, "g": guid, "name": action, "res": "OK"}
                           for guid, action in (("tank", "food"), ("heal", "drink")))
        end = events[-1][0] * 1000
        for time in range(0, end + 1, 500):
            records.append({
                "k": "frame", "t": time,
                "bots": [{"g": guid, "al": True, "cb": False, "x": x if time >= 3500 else 0, "y": 0, "z": 0,
                          "hp": 100 if ready else 90, "mhp": 100, "pt": 0, "pw": 100, "mpw": 100}
                         for guid in ("tank", "heal")],
                "mobs": [{"g": "enemy", "cb": True}] if time in enemy_at else [],
            })
        records.append({"k": "end", "t": end, "counters": {}})
        payload = "".join(json.dumps(dict(run=tag, **record)) + "\n" for record in records)
        trace_path.write_text(payload, encoding="utf-8")
        arm = "on" if tag == "on" else "off"
        note = dict(run=tag, arm=arm, conf=f"TortoiseBots.Run.RestWalksToPoint = {int(arm == 'on')}")
        trace_path.with_suffix(".arm.json").write_text(json.dumps(note), encoding="utf-8")
        return str(event_path), str(trace_path)

    def verdict(self, off=None, on=None, rows=ROWS, *, on_extra=()):
        with tempfile.TemporaryDirectory() as folder:
            directory = Path(folder)
            off = self.trial(directory, "off", **(off or {}))
            on = self.trial(directory, "on", **(on or {}))
            output = io.StringIO()
            with patch.object(rest_walk, "load_plan_migrations", return_value=("example", 1, rows, [])):
                with contextlib.redirect_stdout(output):
                    code = rest_walk.main(["example", "--off", *off, "--on", *on, *on_extra])
        return code, output.getvalue()

    def test_pass_reports_roles_times_and_coverage(self):
        code, output = self.verdict(off={"x": 0})
        self.assertEqual(code, 0, output)
        self.assertIn("BOX example PASS", output)
        self.assertIn("walked", output)
        self.assertIn("tank=0.0", output)
        self.assertIn("3.1", output)
        self.assertIn("6.0", output)
        self.assertIn("| 1 (0/1) | none |", output)
        self.assertNotIn("private-", output)

    def test_fail_reports_skip_distance_and_enemy(self):
        skip = (3, "rest-walk-skipped", 1, "no%20path%20reaches%20the%20rest%20point")
        code, output = self.verdict(on={"x": 26, "events": EVENTS[:3] + [skip] + EVENTS[3:], "enemy_at": (3500,)})
        self.assertEqual(code, 1, output)
        self.assertIn("BOX example FAIL", output)
        self.assertIn("no path reaches the rest point", output)
        self.assertIn("16.0", output)
        self.assertIn("123", output)

    def test_fail_on_extra_death_and_pause(self):
        incidents = [(6, "death", 1, "private-healer"), (7, "pause", 1, "test")]
        code, output = self.verdict(on={"events": EVENTS[:-1] + incidents + EVENTS[-1:]})
        self.assertEqual(code, 1, output)
        self.assertIn("deaths=0/1", output)
        self.assertIn("pauses=0/1", output)
        self.assertNotIn("private-", output)

    def test_join_after_rest_starts_counts_once_and_resets_sip_delay(self):
        refight = (5, "fight-end", 1, "")
        code, output = self.verdict(on={"events": EVENTS[:-1] + [refight] + EVENTS[-1:], "enemy_at": (4500, 5000)})
        self.assertEqual(code, 1, output)
        self.assertIn("first sip s 0.1", output)
        self.assertIn("joins=0/1", output)

    def test_fail_on_longer_rest(self):
        code, output = self.verdict(off={"events": EVENTS[:-1] + [(5, "done", None, "")]},
                                    on={"events": EVENTS[:-1] + [(23, "done", None, "")]})
        self.assertEqual(code, 1, output)
        self.assertIn("18.0", output)

    def test_not_seen_when_a_row_or_meals_are_missing(self):
        rows = {**ROWS, (0, 2): ROWS[(0, 1)]}
        for kwargs in ({"rows": rows}, {"on": {"meals": False}}):
            with self.subTest(kwargs=kwargs):
                code, output = self.verdict(**kwargs)
                self.assertEqual(code, 3, output)
                self.assertIn("BOX example NOT SEEN", output)

    def test_full_members_can_stand_near_the_rest(self):
        code, output = self.verdict(on={"meals": False, "ready": True})
        self.assertEqual(code, 0, output)
        self.assertIn("ready yd tank=0.0", output)
        self.assertIn("seats yd unknown", output)

    def test_no_rest_rows_stays_not_seen(self):
        code, output = self.verdict(rows={(0, 0): ROWS[(0, 0)]})
        self.assertEqual(code, 3, output)
        self.assertIn("no rest rows", output)

    def test_missing_input(self):
        code, output = self.verdict(on_extra=("--on", "missing.ev", "missing.jsonl"))
        self.assertEqual(code, 3, output)
        self.assertIn("missing or unreadable", output)

    def test_combined_driver_events_keep_attempts_separate(self):
        with tempfile.TemporaryDirectory() as folder:
            directory = Path(folder)
            first, _ = self.trial(directory, "first")
            second, _ = self.trial(directory, "second", events=EVENTS[:-1] + [(10, "done", None, "")])
            path = directory / "combined.ev"
            path.write_text(Path(first).read_text() + "\n" + Path(second).read_text(), encoding="utf-8")
            groups = [read_events(batch.decode().splitlines()) for batch in event_batches(path)]
        self.assertEqual([events[-1].t for events, _, _ in groups], [8, 10])


if __name__ == "__main__":
    unittest.main()
