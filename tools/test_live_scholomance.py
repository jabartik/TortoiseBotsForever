"""Offline Scholomance checks with made-up traces and run events."""

import contextlib
import io
import json
from pathlib import Path
from shutil import copyfile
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
    def run_case(self, change=lambda group, rows: rows, event=True, missing=False, inputs=None):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            args = []
            for group, start, end in (("reach-off", 86, 90), ("reach-on", 86, 90),
                                      ("door", 60, 68), ("cloud", 248, 262)):
                events = root / (group + ".ev")
                args += ["--" + group, str(events)]
                lines = []
                for n in range(1, 4):
                    run = f"scholomance-{group}-{n}"
                    trace = root / (run + ".jsonl")
                    args.append(str(trace))
                    instance = 1000 + len(args)
                    start_unix = 1700000000 + len(args) * 30
                    rows = [dict(row, run=run) for row in records(group)]
                    rows[0].update(instance=instance, start_unix=start_unix)
                    if group != "cloud" or not missing:
                        trace.write_text("".join(json.dumps(r) + "\n" for r in change(group, rows)),
                                         encoding="utf-8")
                    lines += [
                        f"try run={run} start_unix={start_unix} instance={instance} tank_takes_reach_enemy="
                        f"{int(group == 'reach-on')}",
                        f"event seq=1 t=0 kind=start step={start} why=scholomance",
                    ]
                    if group == "door" and event:
                        lines.append("event seq=2 t=1 kind=step step=64 why=open%20175614:%20door%20reads%20open")
                    seq = 3 if group == "door" and event else 2
                    lines += [f"event seq={seq} t=22 kind=done step={end} why=stopped%20before%20step%20{end + 1}",
                              f"run-end verb=events last={seq}"]
                events.write_text("\n".join(lines) + "\n", encoding="utf-8")
            if inputs:
                inputs(root, args)
            stdout = io.StringIO()
            with contextlib.redirect_stdout(stdout):
                code = scholomance.main(args)
            return code, stdout.getvalue()

    def assert_invalid(self, result, reason):
        code, output = result
        self.assertEqual(code, 3, output)
        self.assertEqual(output.count(" NOT SEEN "), 5, output)
        self.assertIn(reason, output)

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
        self.assertIn("count=3 longest=23.0s", output)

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
                    yield {"k": "event", "ev": "death", "a": "h", "t": 22500, "run": row["run"]}
                yield row

        code, output = self.run_case(change)
        self.assertEqual(code, 1, output)
        self.assertIn("BOX reach-enemy FAIL on=5.0s off=5.0s deaths=3/0", output)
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
                    yield {"k": "party", "g": "d", "role": "dps", "run": row["run"]}
                if row["k"] == "frame" and group == "reach-on":
                    row["bots"].append({"g": "d", "al": True})
                    if 6000 < row["t"] <= 7000:
                        row["mobs"][0]["tg"] = "d"
                yield row

        code, output = self.run_case(change)
        self.assertEqual(code, 1, output)
        self.assertIn("BOX loose-adds FAIL count=3 longest=7.0s", output)

    def test_one_trace_across_all_groups(self):
        def inputs(root, args):
            for group in ("reach-off", "reach-on", "door", "cloud"):
                args[args.index("--" + group) + 2] = str(root / "scholomance-cloud-1.jsonl")

        self.assert_invalid(self.run_case(inputs=inputs), "same trace twice")

    def test_empty_trace(self):
        def inputs(root, args):
            (root / "scholomance-cloud-1.jsonl").write_text("")

        self.assert_invalid(self.run_case(inputs=inputs), "empty trace file")

    def test_empty_event_file(self):
        def inputs(root, args):
            (root / "cloud.ev").write_text("")

        self.assert_invalid(self.run_case(inputs=inputs), "empty event file")

    def test_cut_trace(self):
        def change(group, rows):
            return (row for row in rows if group != "cloud" or row["k"] != "end")

        self.assert_invalid(self.run_case(change), "cut trace")

    def test_wrong_map(self):
        def change(group, rows):
            for row in rows:
                if group == "cloud" and row["k"] == "header":
                    row["map"] = 230
                yield row

        self.assert_invalid(self.run_case(change), "wrong trace map")

    def test_wrong_plan(self):
        def inputs(root, args):
            path = root / "door.ev"
            path.write_text(path.read_text().replace("why=scholomance", "why=stratholme_live"))

        self.assert_invalid(self.run_case(inputs=inputs), "wrong event plan")

    def test_trace_and_events_disagree_on_instance(self):
        def change(group, rows):
            for row in rows:
                if group == "cloud" and row["k"] == "header":
                    row["instance"] = 10
                yield row

        self.assert_invalid(self.run_case(change), "trace and events disagree")

    def test_same_trace_for_both_reach_settings(self):
        def inputs(root, args):
            copyfile(root / "scholomance-reach-off-1.jsonl", root / "scholomance-reach-on-1.jsonl")

        self.assert_invalid(self.run_case(inputs=inputs), "same trace twice")

    def test_cloud_trace_given_three_times(self):
        def inputs(root, args):
            args[-2:] = [args[-3], args[-3]]

        self.assert_invalid(self.run_case(inputs=inputs), "same trace twice")

    def test_duplicate_run_id_with_different_content(self):
        def change(group, rows):
            for row in rows:
                if row["run"] == "scholomance-cloud-2":
                    row["run"] = "scholomance-cloud-1"
                yield row

        self.assert_invalid(self.run_case(change), "same trace twice")

    def test_duplicate_event_file(self):
        def inputs(root, args):
            copyfile(root / "reach-off.ev", root / "reach-on.ev")

        self.assert_invalid(self.run_case(inputs=inputs), "same event file twice")

    def test_wrong_trace_group(self):
        def inputs(root, args):
            door, cloud = args.index("--door"), args.index("--cloud")
            args[door + 2], args[cloud + 2] = args[cloud + 2], args[door + 2]

        self.assert_invalid(self.run_case(inputs=inputs), "wrong trace group")

    def test_wrong_reach_value(self):
        def inputs(root, args):
            path = root / "reach-on.ev"
            path.write_text(path.read_text().replace("tank_takes_reach_enemy=1", "tank_takes_reach_enemy=0"))

        self.assert_invalid(self.run_case(inputs=inputs), "wrong reach setting")

    def test_wrong_event_rows(self):
        def inputs(root, args):
            path = root / "door.ev"
            path.write_text(path.read_text().replace("kind=start step=60", "kind=start step=248"))

        self.assert_invalid(self.run_case(inputs=inputs), "wrong starting row")

    def test_wrong_event_time(self):
        def inputs(root, args):
            path = root / "door.ev"
            path.write_text(path.read_text().replace("t=22 kind=done", "t=24 kind=done"))

        self.assert_invalid(self.run_case(inputs=inputs), "events outside trace time")

    def test_cut_event_file(self):
        def inputs(root, args):
            path = root / "door.ev"
            path.write_text(path.read_text().replace("run-end verb=events last=3", ""))

        self.assert_invalid(self.run_case(inputs=inputs), "cut events")

    def test_trace_without_run_id(self):
        def change(group, rows):
            for row in rows:
                if group == "cloud":
                    del row["run"]
                yield row

        self.assert_invalid(self.run_case(change), "missing trace run id")

    def test_one_try_per_group(self):
        def inputs(root, args):
            for group in ("cloud", "door", "reach-on", "reach-off"):
                index = args.index("--" + group)
                del args[index + 3:index + 5]

        self.assert_invalid(self.run_case(inputs=inputs), "expected three traces")

    def test_one_cloud_try_has_fight_evidence(self):
        def change(group, rows):
            for row in rows:
                if group == "cloud" and not row["run"].endswith("-1") and row["k"] == "frame":
                    row["mobs"] = []
                    for bot in row["bots"]:
                        bot.update(cb=False, fr=0)
                yield row

        code, output = self.run_case(change)
        self.assertEqual(code, 3, output)
        self.assertIn("BOX cloud NOT SEEN longest=3.0s hazard-notes=0 tries=1/3", output)
        self.assertIn("BOX healer-mana NOT SEEN fights=10.0% peak-attackers=4 tries=1/3", output)


if __name__ == "__main__":
    unittest.main()
