"""Offline Scholomance checks with made-up traces and run events."""

import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent / "live-checks"))
import scholomance


def records(group):
    yield {"k": "header", "map": 289, "interval_ms": 500, "caps": ["in_fire", "melee_range", "damage"]}
    yield {"k": "party", "g": "t", "role": "tank"}
    yield {"k": "party", "g": "h", "role": "heal"}
    for t in range(0, 23001, 500):
        healer = {"g": "h", "al": True, "cb": group != "door", "x": 0, "y": 0, "z": 0,
                  "pt": 0, "pw": 10, "mpw": 100, "fr": 17742 if group == "cloud" and t <= 3000 else 0}
        tank = {"g": "t", "al": True, "cb": group != "door", "x": 0, "y": 0, "z": 0, "mr": ["m0"]}
        mobs = [] if group == "door" else [
            {"g": f"m{i}", "cb": True, "tg": "h" if i == 0 and t <= 6000 else "t", "hp": 100}
            for i in range(4)
        ]
        yield {"k": "frame", "t": t, "bots": [tank, healer], "mobs": mobs}
        if t and t % 5000 == 0:
            yield {"k": "event", "ev": "damage", "a": "t", "b": "m0", "t": t}
    yield {"k": "end", "t": 23000, "counters": {}}


class Scholomance(unittest.TestCase):
    def run_case(self, change=lambda group, rows: rows, event=True, missing=False):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            args = []
            for group in ("reach-off", "reach-on", "door", "cloud"):
                trace = root / (group + ".jsonl")
                events = root / (group + ".ev")
                if group != "cloud" or not missing:
                    trace.write_text("".join(json.dumps(r) + "\n" for r in change(group, list(records(group)))),
                                     encoding="utf-8")
                lines = ["event seq=1 t=0 kind=start"]
                if group == "door" and event:
                    lines.append("event seq=2 t=1 kind=step step=64 why=open%20175614:%20door%20reads%20open")
                events.write_text("\n".join(lines), encoding="utf-8")
                args += ["--" + group, str(events), str(trace)]
            stdout = io.StringIO()
            with contextlib.redirect_stdout(stdout):
                code = scholomance.main(args)
            return code, stdout.getvalue()

    def test_exact_limits_pass(self):
        code, output = self.run_case()
        self.assertEqual(code, 0, output)
        self.assertIn("BOX reach-enemy PASS on=5.0s off=5.0s deaths=0/0", output)
        self.assertIn("BOX loose-adds PASS count=0 longest=6.0s", output)
        self.assertIn("BOX doorway PASS longest=0.0s", output)
        self.assertIn("BOX cloud PASS longest=3.0s", output)
        self.assertIn("BOX healer-mana PASS fights=10.0%", output)

    def test_each_box_can_fail(self):
        def change(group, rows):
            for row in rows:
                if row["k"] == "event" and group == "reach-on":
                    continue
                if row["k"] == "frame":
                    tank, healer = row["bots"]
                    if group == "door":
                        healer["x"] = 26
                    if group == "cloud":
                        healer.update(pw=9, fr=17742)
                    if group == "reach-on":
                        row["mobs"][0]["tg"] = "h"
                yield row

        code, output = self.run_case(change)
        self.assertEqual(code, 1, output)
        for box in ("reach-enemy", "loose-adds", "doorway", "cloud", "healer-mana"):
            self.assertIn(f"BOX {box} FAIL", output)
        self.assertIn("count=1 longest=23.0s", output)

    def test_each_box_can_be_unseen(self):
        def change(group, rows):
            for row in rows:
                if row["k"] == "header":
                    row["caps"] = ["in_fire"]
                if row["k"] == "frame":
                    row["mobs"] = []
                    for bot in row["bots"]:
                        bot.update(cb=False, fr=0)
                yield row

        code, output = self.run_case(change, event=False)
        self.assertEqual(code, 3, output)
        self.assertEqual(output.count(" NOT SEEN "), 5)

    def test_missing_trace_does_not_pass(self):
        code, output = self.run_case(missing=True)
        self.assertEqual(code, 3, output)
        self.assertIn("BOX cloud NOT SEEN", output)
        self.assertIn("BOX healer-mana NOT SEEN", output)

    def test_tank_killing_nothing_is_not_inferred_from_a_target(self):
        def change(group, rows):
            for row in rows:
                if row["k"] == "header":
                    row["caps"] = ["in_fire"]
                yield row

        code, output = self.run_case(change)
        self.assertEqual(code, 3, output)
        self.assertIn("BOX reach-enemy NOT SEEN", output)
        self.assertIn("BOX cloud PASS", output)

    def test_death_regression_fails_and_controlled_time_is_excluded(self):
        def change(group, rows):
            for row in rows:
                if row["k"] == "frame" and group == "cloud":
                    row["bots"][1].update(fr=17742, stunned=row["t"] % 3000 == 0)
                if row["k"] == "end" and group == "reach-on":
                    yield {"k": "event", "ev": "death", "a": "h", "t": 22500}
                yield row

        code, output = self.run_case(change)
        self.assertEqual(code, 1, output)
        self.assertIn("BOX reach-enemy FAIL on=5.0s off=5.0s deaths=1/0", output)
        self.assertIn("BOX cloud PASS longest=2.0s", output)

    def test_cloud_from_another_spell_does_not_count(self):
        def change(group, rows):
            for row in rows:
                if row["k"] == "frame":
                    row["bots"][1]["fr"] = 1
                yield row

        code, output = self.run_case(change)
        self.assertEqual(code, 3, output)
        self.assertIn("BOX cloud NOT SEEN", output)

    def test_switching_between_healer_and_damage_dealer_stays_loose(self):
        def change(group, rows):
            for row in rows:
                if row["k"] == "party" and row["g"] == "h" and group == "reach-on":
                    yield {"k": "party", "g": "d", "role": "dps"}
                if row["k"] == "frame" and group == "reach-on":
                    row["bots"].append({"g": "d", "al": True})
                    if 6000 < row["t"] <= 7000:
                        row["mobs"][0]["tg"] = "d"
                yield row

        code, output = self.run_case(change)
        self.assertEqual(code, 1, output)
        self.assertIn("BOX loose-adds FAIL count=1 longest=7.0s", output)


if __name__ == "__main__":
    unittest.main()
