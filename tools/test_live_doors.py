"""Offline door verdicts from short runs with made-up events and frames."""

import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from urllib.parse import quote

sys.path.insert(0, str(Path(__file__).resolve().parent / "live-checks"))
import doors

BOXES = ("key-yes", "key-no", "entrance", "uldaman", "shadowfang")


class LiveDoors(unittest.TestCase):
    def recording(self, root, box, outcome, change=None):
        states, leaf = root / f"{box}.states", root / f"{box}.leaf"
        lines = []

        def event(kind, t=0, step=0, why=""):
            lines.append(f"event seq={len(lines) + 1} t={t} kind={kind} step={step} why={quote(why)}")

        entry, map_id, end_step = {
            "key-yes": (104591, 189, 31), "key-no": (104591, 189, 31),
            "uldaman": (141869, 70, 141), "shadowfang": (18895, 33, 22),
            "entrance": (0, 34, 0),
        }[box]
        plan = {"key-yes": "scarlet_cathedral", "key-no": "scarlet_cathedral", "uldaman": "uldaman",
                "shadowfang": "shadowfang_keep", "entrance": "stormwind_stockade"}[box]
        header = {"k": "header", "schema": "bt-trace", "scope": "party", "map": map_id, "interval_ms": 500}
        count = 4 if box in ("key-yes", "key-no", "entrance") else 5
        party = [{"k": "party", "g": str(i), "role": "dps", "class": "mage", "name": "private"}
                 for i in range(1, count + 1)]
        if box == "entrance":
            if outcome != "NOT SEEN":
                event("player-entered")
            if change == "clock":
                event("bot-unavailable", 10, why="4")
                event("bot-available", 14, why="4")
            for slot in range(1, 5):
                if outcome == "FAIL" and slot == 4:
                    event("bot-outside", 21, why=str(slot))
                    event("entry-refused", 21, why=f"{slot} timeout")
                else:
                    event("bot-entered", 23 if change == "clock" and slot == 4 else 19, why=str(slot))
            event("done", 24)
            frame_end = 24000
        else:
            event("start", step={"uldaman": 134, "shadowfang": 0}.get(box, 24), why=plan)
            if box.startswith("key-") and outcome != "NOT SEEN":
                event("pause", 1, 26, "door to leg: the way is locked (object 104591)")
                event("step", 3, 27, "skipped step 26" if box == "key-no" else "arrived")
                event("resume", 3, 27)
            if box == "uldaman" and outcome != "NOT SEEN":
                event("step", 1, 138)
                event("step", 3, 140)
            if change == "event":
                event("door-walked-through", 2, why=f"door {entry} private step 1: seen (shut, 0.2 yd)")
            if change == "veto":
                event("door-veto", 2, why=f"door {entry} lead step 1: vetoed (move, 10.0 yd)")
            event("done", 4, end_step, "stopped before step 23 (step 23)" if box == "shadowfang" else "plan done")
            frame_end = 4000
            if box == "uldaman":
                values = ["open", "open", "shut", "shut", "shut"]
            elif box == "key-yes":
                values = ["shut", "shut", "shut", "open", "open"]
            else:
                values = ["shut"] * 5
            if box == "shadowfang" and outcome == "NOT SEEN":
                values = ["open"] * 5
            states.write_text("".join(f"{i} {state}\n" for i, state in enumerate(values)), encoding="utf-8")
            leaf.write_text("0 -2 0 0 2 0 4\n", encoding="utf-8")

        if box.startswith("key-") and outcome != "NOT SEEN":
            warning = "The bots will stop at the door for you to open it."
            lines.insert(0, "end verb=start warn=" + quote("This run needs The Scarlet Key (item 7146). " + warning))
        if change == "gap":
            states.write_text("0 shut\n4 shut\n", encoding="utf-8")
        rows = [header, *party]
        for t in range(0, frame_end + 1, 500):
            crossed = (outcome == "FAIL" or change == "stun") and change != "event" and t >= 3000
            x = 1 if crossed else -1.3
            if change == "veto":
                x = -10
            if box == "key-yes" and outcome == "FAIL" and t >= 1500:
                x = 1
            rows.append({"k": "frame", "t": t, "bots": [
                {"g": p["g"], "al": True, "x": x, "y": 0, "z": 1, "stun": change == "stun"}
                for p in party
            ], "mobs": []})
        rows.append({"k": "end", "t": frame_end, "counters": {}})
        args = []
        for index in range(5 if box == "shadowfang" else 1):
            run = f"{box}-{index}"
            events, trace = root / f"{run}.ev", root / f"{run}.jsonl"
            if change != "missing":
                trace.write_text("".join(json.dumps(dict(run=run, **row)) + "\n" for row in rows), encoding="utf-8")
            captured = [f"capture run={run} map={map_id} plan={plan}", *lines]
            events.write_text("\n".join(captured) + "\n", encoding="utf-8")
            if box.startswith("key-"):
                proof = dict(run=run, arm=box, conf=f"item 7146 count = {int(box == 'key-yes')}")
                trace.with_suffix(".arm.json").write_text(json.dumps(proof), encoding="utf-8")
            if box == "entrance":
                args += ["--entrance", str(events), str(trace)]
            else:
                args += ["--door", box, str(events), str(trace), str(states), str(leaf)]
        return args

    def score(self, box, outcome, change=None):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            args = self.recording(root, box, outcome, change)
            if box.startswith("key-"):
                other = "key-no" if box == "key-yes" else "key-yes"
                args += self.recording(root, other, "PASS")
            output = io.StringIO()
            with contextlib.redirect_stdout(output):
                code = doors.main(args)
            expected = 1 if outcome == "FAIL" else 3
            self.assertEqual(code, expected, output.getvalue())
            self.assertIn(f"BOX {box} {outcome} ", output.getvalue())
            self.assertNotIn("private", output.getvalue())
            self.assertEqual(len(output.getvalue().splitlines()), 5)
            return output.getvalue()

    def test_every_box(self):
        for box in BOXES:
            for outcome in ("PASS", "FAIL", "NOT SEEN"):
                with self.subTest(box=box, outcome=outcome):
                    self.score(box, outcome)

    def test_native_crossing_event(self):
        self.score("shadowfang", "FAIL", "event")

    def test_lead_veto_counts_as_approach_evidence(self):
        self.score("shadowfang", "PASS", "veto")

    def test_unavailable_time_does_not_count(self):
        self.score("uldaman", "PASS", "stun")
        self.score("entrance", "PASS", "clock")

    def test_missing_trace_and_state_gap(self):
        self.score("uldaman", "NOT SEEN", "missing")
        self.score("key-yes", "NOT SEEN", "gap")


if __name__ == "__main__":
    unittest.main()
