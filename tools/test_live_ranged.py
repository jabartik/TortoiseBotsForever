"""Offline ranged checks on small traces."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


JUDGE = Path(__file__).resolve().parent / "live-checks" / "ranged.py"


def member(guid, x, y, **fields):
    return dict(g=guid, al=True, cb=True, x=x, y=y, z=0, mv=False, cc=False, **fields)


def trace(walk=0, far=False, turn=True, channels=True, end=5500, legacy=False):
    records = [
        dict(k="header", t=0, map=230, interval_ms=500),
        dict(k="party", t=0, g="tank", role="tank"),
        dict(k="party", t=0, g="mage", role="dps", **{"class": "mage"}, name="PRIVATE"),
        dict(k="party", t=0, g="heal", role="heal"),
        dict(k="party", t=0, g="hunter", role="dps", **{"class": "hunter"}),
        dict(k="party", t=0, g="warlock", role="dps", **{"class": "warlock"}),
    ]
    for t in range(0, 6000, 500):
        mage = member("mage", (10 if far else -10), walk if t else 0, tg="enemy",
                      in_range=True, los=True)
        mage["mv"] = bool(walk and t == 500)
        healer = member("heal", -12, 0, tg="tank", in_range=True, los=True)
        tank = member("tank", -3, 0)
        mob = dict(g="enemy", hp=90, cb=True, x=0, y=0, z=0,
                   angle=120 if t and turn else 0)
        ranged = [member(role, -14, 0, tg="enemy", in_range=True, los=True) for role in ("hunter", "warlock")]
        bots = [tank, mage, healer, *ranged]
        if legacy:
            for bot in bots:
                for field in ("cc", "in_range", "los"):
                    bot.pop(field, None)
            mob.pop("angle")
        mobs = [mob, dict(mob, g="enemy2"), dict(mob, g="enemy3")]
        records.append(dict(k="frame", t=t, bots=bots, mobs=mobs))
    if not legacy:
        records.append(dict(k="event", ev="first_hit", t=0, b="enemy"))
    if channels:
        records.extend([
            dict(k="event", ev="channel_start", t=0, a="mage", n=10),
            dict(k="event", ev="channel_end", t=end, a="mage", n=10, s="self" if end < 5000 else "complete"),
        ])
    records.append(dict(k="end", t=6000))
    return records


class RangedTests(unittest.TestCase):
    def judge(self, off, on, same_path=False, tries=3):
        with tempfile.TemporaryDirectory() as tmp:
            command = [sys.executable, str(JUDGE)]
            for arm, records in (("off", off), ("on", on)):
                command.append(f"--{arm}")
                for index in range(tries):
                    path = Path(tmp) / f"{arm}-{index}.jsonl"
                    if records is not None:
                        rows = [dict(rec, run=f"{rec['run']}-{index}") if "run" in rec else rec for rec in records]
                        path.write_text("".join(json.dumps(row) + "\n" for row in rows))
                    command.append(str(path.with_name(f"off-{index}.jsonl") if same_path else path))
            result = subprocess.run(command, capture_output=True, text=True)
        self.assertNotIn("PRIVATE", result.stdout + result.stderr)
        return result

    def boxes(self, result, status):
        for box in ("circling", "own-side", "target-turns", "area-spell"):
            self.assertIn(f"BOX {box} {status} ", result.stdout)

    def test_pass(self):
        result = self.judge(*armed_traces(trace()))
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        self.boxes(result, "PASS")
        self.assertIn("mage off=", result.stdout)
        self.assertIn("healer off=", result.stdout)
        self.assertIn("off=3 (switch=0) on=3 (switch=1)", result.stdout)

    def test_too_few_tries(self):
        self.reject(self.judge(*armed_traces(trace()), tries=1), "need at least three tries per arm")

    def test_fail(self):
        off, on = armed_traces(trace(end=1000), trace(walk=3, far=True, end=1000))
        result = self.judge(off, on)
        self.assertEqual(result.returncode, 1, result.stderr + result.stdout)
        self.boxes(result, "FAIL")

    def test_not_seen(self):
        result = self.judge(*armed_traces(trace(turn=False, channels=False, legacy=True)))
        self.assertEqual(result.returncode, 3, result.stderr + result.stdout)
        self.boxes(result, "NOT SEEN")

    def test_hazard_and_enemy_interrupt_do_not_fail(self):
        records = trace(walk=3)
        records.extend([
            dict(k="event", ev="reaction_step", t=200, a="mage", s="avoid aoe", s2="to -10 3 0"),
            dict(k="event", ev="channel_start", t=500, a="hunter", n=1510),
            dict(k="event", ev="channel_end", t=1000, a="hunter", n=1510, s="enemy"),
        ])
        result = self.judge(*armed_traces(records))
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        self.boxes(result, "PASS")
        self.assertIn("off/volley start=3 end=3 good=0 short=0 enemy=3", result.stdout)

    def test_short_channel_after_pack_dies(self):
        records = trace(end=1500)
        for frame in records:
            if frame["k"] == "frame" and frame["t"] >= 1500:
                del frame["mobs"][1:]
        self.boxes(self.judge(*armed_traces(records)), "PASS")

    def test_stock_samples_show_unattributed_end(self):
        records = trace(channels=False, legacy=True)
        for frame in records:
            if frame["k"] == "frame" and 500 <= frame["t"] <= 2000:
                frame["bots"][1]["cs"] = 10
        result = self.judge(*armed_traces(records))
        self.boxes(result, "NOT SEEN")
        self.assertIn("sample-start=3 sample-end=3", result.stdout)

    def test_missing_input(self):
        result = self.judge(None, trace(turn=False, channels=False, legacy=True))
        self.reject(result, "input unavailable")

    def test_wrong_or_missing_map(self):
        for wrong_map in (289, None):
            with self.subTest(wrong_map=wrong_map):
                off, on = armed_traces(trace(walk=3))
                if wrong_map is None:
                    del off[0]["map"]
                else:
                    off[0]["map"] = wrong_map
                self.reject(self.judge(off, on), "wrong map")

    def test_same_path_or_contents(self):
        off, _ = armed_traces(trace())
        for same_path, reason in ((True, "duplicate trace path"), (False, "duplicate trace content")):
            with self.subTest(same_path=same_path):
                self.reject(self.judge(off, off, same_path=same_path), reason)

    def test_same_run_with_different_switch_annotations(self):
        off, on = armed_traces(trace(), same_run=True)
        self.reject(self.judge(off, on), "duplicate trace run")

    def test_missing_run_id(self):
        off, on = armed_traces(trace())
        for records in (off, on):
            for record in records:
                del record["run"]
        self.reject(self.judge(off, on, tries=1), "missing run ID")

    def test_missing_or_unrelated_end(self):
        off, on = armed_traces(trace())
        self.reject(self.judge(off, on[:-1]), "incomplete trace")
        on[-1]["run"] = "other"
        self.reject(self.judge(off, on), "missing end record for run")

    def test_missing_or_wrong_switch(self):
        for switch in (None, 0):
            with self.subTest(switch=switch):
                off, on = armed_traces(trace(), trace(turn=False))
                if switch is None:
                    del on[0]["ranged_chase_own_side"]
                else:
                    on[0]["ranged_chase_own_side"] = switch
                self.reject(self.judge(off, on), "switch")

    def test_frame_gap(self):
        off, on = armed_traces(trace())
        on = [rec for rec in on if rec["k"] != "frame" or not 2000 <= rec["t"] < 5000]
        self.reject(self.judge(off, on), "frame gap")

    def test_leading_frame_gap(self):
        off, on = armed_traces(trace())
        for record in on[1:]:
            record["t"] += 1000
        self.reject(self.judge(off, on), "frame gap from 0 to 1000 ms")

    def test_trailing_frame_gap(self):
        off, on = armed_traces(trace())
        on = [rec for rec in on if rec["k"] != "frame" or rec["t"] <= 2000]
        self.reject(self.judge(off, on), "frame gap from 2000 to 6000 ms")

    def reject(self, result, reason):
        self.assertEqual(result.returncode, 3, result.stderr + result.stdout)
        self.boxes(result, "NOT SEEN")
        self.assertIn(reason, result.stdout)


def armed_traces(off, on=None, same_run=False):
    if on is None:
        on = off
    on_run = "off" if same_run else "on"
    return ([dict(off[0], run="off", ranged_chase_own_side=0), *(dict(rec, run="off") for rec in off[1:])],
            [dict(on[0], run=on_run, ranged_chase_own_side=1), *(dict(rec, run=on_run) for rec in on[1:])])


if __name__ == "__main__":
    unittest.main()
