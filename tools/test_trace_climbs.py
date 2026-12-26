"""Offline climb reports from made-up traces and run events."""

import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import trace_climbs


def frames(points, *, map_id=229, roles=("tank",), times=None, **sample):
    records = [{"k": "header", "map": map_id, "t": 0}]
    records.extend({"k": "party", "g": str(i), "role": role, "name": "private-name"} for i, role in enumerate(roles))
    if times is None:
        times = range(0, 500 * len(points), 500)
    for t, (x, z) in zip(times, points):
        bots = [{"g": str(i), "x": x, "y": i, "z": z, "al": True, **sample} for i in range(len(roles))]
        records.append({"k": "frame", "t": t, "bots": bots})
    records.append({"k": "end", "t": times[-1] if times else 0, "counters": {}})
    return records


LEDGE = [(0, 0), (0.5, 2), (1, 5)]
START = "event seq=1 t=0 kind=start step=4 why=start"
LIFT_END = "event seq=2 t=2 kind=step step=5 why=lift%3A%20reached%20the%20landing"


class TraceClimbs(unittest.TestCase):
    def run_case(self, *traces, events=None, json_output=True, offset=None):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            args = []
            for i, records in enumerate(traces):
                path = root / f"trace{i}.jsonl"
                path.write_text("".join(json.dumps(record) + "\n" for record in records), encoding="utf-8")
                args.append(str(path))
            if events is not None:
                event_path = root / "events.txt"
                if events is not False:
                    event_path.write_text("\n".join(events) + "\n", encoding="utf-8")
                args += ["--events", str(event_path)]
            if offset is not None:
                args += ["--events-offset", str(offset)]
            if json_output:
                args.append("--json")
            output, error = io.StringIO(), io.StringIO()
            with contextlib.redirect_stdout(output), contextlib.redirect_stderr(error):
                code = trace_climbs.main(args)
            return code, output.getvalue(), error.getvalue()

    def report(self, *traces, events=None):
        code, output, error = self.run_case(*traces, events=events)
        self.assertEqual(code, 0, error)
        return json.loads(output)

    def test_stairs(self):
        self.assertEqual(self.report(frames([(i, i) for i in range(11)]))["places"], [])

    def test_ledge(self):
        places = self.report(frames(LEDGE), events=[START])["places"]
        self.assertEqual(places, [{"kind": "CLIMB", "map": 229, "start": [0, 0, 0], "end": [1, 0, 5],
                                   "height": 5, "slope": 5, "count": 1, "roles": ["tank"], "steps": [4]}])

    def test_ledge_next_to_a_gentle_slope(self):
        points = [(0, 0), (3.5, 0.1), (4, 5.1), (7.5, 5.1)]
        places = self.report(frames(points), frames(points[::-1]))["places"]
        self.assertEqual([(p["kind"], p["height"], p["slope"]) for p in places],
                         [("CLIMB", 5, 10), ("DROP", 5, 10)])

    def test_level_pair_inside_a_climb(self):
        places = self.report(frames([(0, 0), (0.3, 2), (0.5, 2), (0.8, 4)]))["places"]
        self.assertEqual([(p["height"], p["slope"]) for p in places], [(4, 5)])

    def test_three_bots_at_one_place(self):
        code, output, error = self.run_case(frames(LEDGE, roles=("tank", "heal", "dps")), json_output=False)
        self.assertEqual(code, 0, error)
        self.assertEqual(len(output.splitlines()), 1)
        self.assertIn("count=3 roles=dps,heal,tank", output)
        self.assertNotIn("private-name", output)

    def test_group_across_traces_by_map_and_location(self):
        traces = [frames(LEDGE), frames([(x + 5, z) for x, z in LEDGE]),
                  frames([(x + 10.1, z) for x, z in LEDGE]), frames(LEDGE, map_id=230)]
        places = self.report(*traces)["places"]
        self.assertEqual([(p["map"], p["count"]) for p in places], [(229, 2), (229, 1), (230, 1)])

    def test_drop(self):
        places = self.report(frames(LEDGE), frames(list(reversed(LEDGE))))["places"]
        self.assertEqual([(p["kind"], p["height"]) for p in places], [("CLIMB", 5), ("DROP", 5)])

    def test_released_ghost(self):
        self.assertEqual(self.report(frames(LEDGE, ghost=True))["places"], [])

    def test_teleport_upward(self):
        self.assertEqual(self.report(frames([(0, 0), (15, 30)]))["places"], [])

    def test_lift_with_and_without_events(self):
        trace = frames(LEDGE, times=[1000, 1500, 2000])
        filtered = self.report(trace, events=[START, LIFT_END])
        self.assertEqual(filtered["places"], [])
        self.assertEqual(len(filtered["notes"]), 2)
        self.assertIn("cannot tell", filtered["notes"][0])
        self.assertEqual(filtered["notes"][1], "Steps excluded by events: 4")
        report = self.report(trace)
        self.assertEqual(len(report["places"]), 1)
        self.assertIn("were not removed", report["notes"][0])

    def test_event_pairing(self):
        pulls = [f"event seq={i + 2} t={t} kind=pull unit={101 + i}" for i, t in enumerate(range(20, 101, 20))]
        events = [START, *pulls]
        onsets = [(t, 101 + i) for i, t in enumerate(range(20, 101, 20))]
        shifted = [(t + 40, entry) for t, entry in onsets]
        close_pulls = [pulls[0], pulls[1].replace("t=40", "t=22"), *pulls[2:]]
        long_onsets = onsets + [(t, 106 + i) for i, t in enumerate(range(120, 201, 20))]
        long_events = [START, *(f"event seq={i + 2} t={t} kind=pull unit={entry}"
                                for i, (t, entry) in enumerate(long_onsets))]
        crowded_events = [*long_events[:2], long_events[2].replace("t=40", "t=21"),
                          long_events[3].replace("t=60", "t=22"), *long_events[4:]]
        short_run = [START.replace("why=start", "why=lower_blackrock_spire map=229"),
                     "event seq=2 t=21 kind=pull unit=101", "event seq=3 t=39 kind=pull unit=102"]
        partial_run = [START, "event seq=2 t=10 kind=pull unit=101", "event seq=3 t=111 kind=pull unit=103"]
        partial_run += [f"event seq={i + 4} t={400 + i * 300} kind=pull unit={104 + i}" for i in range(5)]
        repeated_entry = [START, *(row.rsplit("=", 1)[0] + "=101" for row in pulls)]
        cases = [
            ("fit", onsets, events, None, 0, ""),
            ("missing unit", onsets[:-1], events, None, 2, "other run"),
            ("other map", onsets, [START.replace("why=start", "why=ragefire_chasm"), *pulls], None, 2, "map"),
            ("shift", shifted, events, None, 2, "shifted by 40 s"),
            ("offset", shifted, events, 40, 0, "shift used: 40 s"),
            ("starts late", [(t - 30, entry) for t, entry in long_onsets[1:6]],
             long_events[:7], None, 2, "shifted by -30 s"),
            ("early trace", [(t - 10, entry) for t, entry in onsets], events, None, 2, "shifted by -10 s"),
            ("seven second delay", [(t + 7, entry) for t, entry in onsets], events, None, 2, "shifted by 7 s"),
            ("two runs of the same plan", onsets[:2], short_run, None, 0, "cannot tell"),
            ("four pulls", onsets, events[:-1], None, 0, "cannot tell"),
            ("one pull", onsets, events[:2], None, 0, "cannot tell"),
            ("gaps", onsets, events, None, 0, "cannot tell"),
            ("reversed order", [(20, 102), (22, 101), *onsets[2:]], close_pulls, None, 2, "other run"),
            ("three seconds", [(20, 101), (28, 102), *((t + 3, entry) for t, entry in onsets[2:])],
             close_pulls, None, 2, "shifted by 3 s"),
            ("no constant shift", [(20, 101), (29, 102), *onsets[2:]], close_pulls, None, 2, "other run"),
            ("90 percent", long_onsets[1:], long_events, None, 0, ""),
            ("skip an out of order pull", [(23, 101), (20, 102), (21, 103), *long_onsets[3:]],
             crowded_events, None, 0, ""),
            ("80 percent", long_onsets[2:], long_events, None, 2, "other run"),
            ("90 percent shifted", [(t + 40, entry) for t, entry in long_onsets[1:]],
             long_events, None, 2, "shifted by 40 s"),
            ("two pulls after shifting", [(60, 101), (110, 102), (161, 103)], partial_run, None, 0, "cannot tell"),
            ("two pulls with offset", [(60, 101), (110, 102), (161, 103)], partial_run, 50, 0, "cannot tell"),
            ("several fitting shifts", shifted + [(t + 140, entry) for t, entry in onsets],
             events, None, 2, "other run"),
            ("many offsets", [(t, 101) for t in range(120, 241)], repeated_entry, None, 2, "other run"),
            ("one sighting", [(0, 101)], repeated_entry, None, 2, "other run"),
            ("damaged file", [], ["event seq=1 kind=pull unit=101"], None, 2, "damaged"),
            ("missing file", [], False, None, 2, "cannot read events"),
        ]
        for case, appearances, rows, offset, expected, message in cases:
            with self.subTest(case=case):
                times = range(0, 261000, 500)
                if case == "gaps":
                    times = range(500, 261000, 2000)
                trace = frames([(0, 0)] * len(times), times=times)
                trace[2:2] = [{"k": "mobs", "g": str(i), "entry": entry} for i, (_, entry) in enumerate(appearances)]
                for row in trace:
                    if row["k"] == "frame":
                        row["mobs"] = [{"g": str(i)} for i, (t, _) in enumerate(appearances)
                                       if t * 1000 <= row["t"] < (t + 20) * 1000]
                code, output, error = self.run_case(trace, events=rows, offset=offset)
                self.assertEqual(code, expected, output + error)
                if expected == 2:
                    self.assertEqual(output, "")
                    self.assertEqual(len(error.splitlines()), 1)
                    self.assertIn(message, error)
                else:
                    self.assertEqual(error, "")
                    notes = json.loads(output)["notes"]
                    if message:
                        self.assertEqual(sum(message in note for note in notes), 1)
                    else:
                        self.assertFalse(notes)

    def test_crossing_and_skip_events_are_matched_by_step(self):
        for kind in ("ride-place", "portal-bring", "move-skip"):
            with self.subTest(kind=kind):
                event = f"event seq=2 t=1 kind={kind} step=4 why=placement"
                step = "event seq=3 t=2 kind=step step=459 why=arrived"
                trace = frames(LEDGE + [(1, 5), (1.5, 7), (2, 10)], times=[0, 500, 1000, 2000, 2500, 3000])
                places = self.report(trace, events=[START, event, step])["places"]
                self.assertEqual([p["steps"] for p in places], [[459]])

    def test_frame_gap(self):
        trace = frames(LEDGE, times=[0, 2000, 4000])
        report = self.report(trace)
        self.assertEqual(report["places"], [])
        for time in ("0.000–2.000 s", "2.000–4.000 s"):
            with self.subTest(time=time):
                self.assertTrue(any(time in note and "not judged" in note for note in report["notes"]))
        code, _, error = self.run_case(trace, json_output=False)
        self.assertEqual(code, 0, error)
        self.assertIn("not judged", error)

    def test_dead_bot_breaks_a_climb(self):
        trace = frames([(0, 0), (0, 3), (0, 6)])
        trace[3]["bots"][0]["al"] = False
        self.assertEqual(self.report(trace)["places"], [])

    def test_cut_file(self):
        trace = frames(LEDGE)
        capped = trace[:-1] + [{"k": "end", "t": 1000, "counters": {"truncated": True}}]
        for cut in (trace[:-1], capped):
            with self.subTest(cut=cut[-1]["k"]):
                code, _, error = self.run_case(cut)
                self.assertEqual(code, 2)
                self.assertIn("trace0.jsonl", error)
                self.assertIn("cut", error)

    def test_empty_and_frameless_files(self):
        for records, reason in (([], "empty"), (frames([]), "no frames")):
            with self.subTest(reason=reason):
                code, _, error = self.run_case(records)
                self.assertEqual(code, 2)
                self.assertIn(reason, error)

    def test_duplicate_file_content(self):
        code, _, error = self.run_case(frames(LEDGE), frames(LEDGE))
        self.assertEqual(code, 2)
        self.assertIn("trace1.jsonl", error)
        self.assertIn("duplicate", error)


if __name__ == "__main__":
    unittest.main()
