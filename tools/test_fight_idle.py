"""Offline combat idle reports from made-up run traces."""

import contextlib
import gzip
import io
import json
from pathlib import Path
import sys
import tempfile
import time
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fight_idle
from test_trace_score import HEAL, MOB, TANK, action, bot, mob, rec


HUNTER = "0x4"
ROGUE = "0x5"
MAGE = "0x6"
PARTY = {
    HUNTER: ("dps", "hunter"), ROGUE: ("dps", "rogue"), HEAL: ("heal", "priest"),
    TANK: ("tank", "warrior"), MAGE: ("dps", "mage"),
}


def trace(samples, *, times=range(0, 20001, 500), actions=(), events=(), mobs=None, **header):
    members = samples(times[0])
    roster = [rec("party", g=b["g"], role=PARTY[b["g"]][0], name="private-member",
                  **{"class": PARTY[b["g"]][1]}) for b in members]
    params = {"schema": "bt-trace", "scope": "party", "map": 289, "interval_ms": 500, **header}
    return [
        rec("header", **params), *roster, rec("mobs", g=MOB, entry=10433, name="private-target"),
        *(rec("frame", t=t, bots=samples(t), mobs=mobs if mobs is not None else [mob(x=6, y=0)]) for t in times),
        *actions, *events, rec("end", t=times[-1], counters={"frames": len(times)}),
    ]


class FightIdle(unittest.TestCase):
    def run_case(self, *traces, options=(), json_output=True):
        with tempfile.TemporaryDirectory(dir=Path.cwd()) as directory:
            args = []
            for index, records in enumerate(traces):
                compressed = isinstance(records, tuple)
                if compressed:
                    records = records[0]
                path = Path(directory) / (f"trace{index}.jsonl" + (".gz" if compressed else ""))
                body = records if isinstance(records, str) else "".join(json.dumps(row) + "\n" for row in records)
                opener = gzip.open if compressed else open
                with opener(path, "wt", encoding="utf-8") as stream:
                    stream.write(body)
                args.append(str(path))
            output, error = io.StringIO(), io.StringIO()
            with contextlib.redirect_stdout(output), contextlib.redirect_stderr(error):
                code = fight_idle.main([*args, *options, *(["--json"] if json_output else [])])
        return code, output.getvalue(), error.getvalue()

    def report(self, *traces, options=()):
        code, output, error = self.run_case(*traces, options=options)
        self.assertEqual(code, 0, error)
        return json.loads(output)

    def test_hunter_in_dead_zone(self):
        actions = [action(HUNTER, name, result, 500, count, 1500) for name, result, count in (
            ("auto shot", "IMPOSSIBLE", 5), ("wing clip", "USELESS", 4),
            ("shoot", "PREREQ", 3), ("sting", "FAILED", 2),
        )]
        records = trace(lambda t: [bot(HUNTER, tg=MOB, y=2)], actions=actions,
                        events=[rec("event", ev="step", step=7)])
        stretch, = self.report(records)["stretches"]
        self.assertEqual((stretch["step"], stretch["role"], stretch["class"]), (7, "dps", "hunter"))
        self.assertEqual((stretch["start_s"], stretch["seconds"], stretch["status"]), (0, 20, "idle"))
        self.assertEqual((stretch["map"], stretch["position"], stretch["target_entry"]), (289, [0, 2, 0], 10433))
        self.assertAlmostEqual(stretch["target_yards"], 40**0.5)
        self.assertEqual(stretch["lowest_health_pct"], 100)
        self.assertEqual([(f["action"], f["result"], f["count"]) for f in stretch["failures"]],
                         [("auto shot", "IMPOSSIBLE", 5), ("wing clip", "USELESS", 4), ("shoot", "PREREQ", 3)])
        code, output, error = self.run_case(records, json_output=False)
        self.assertEqual(code, 0, error)
        self.assertNotIn("private-", output)
        self.assertIn("not recorded", output)

    def test_ok_without_a_yard(self):
        actions = [action(HEAL, "reach party member to heal", "OK", t) for t in range(0, 60001, 500)]
        records = trace(lambda t: [bot(HEAL, mv=True), dict(bot(TANK, cb=False), hp=80)],
                        times=range(0, 60001, 500), actions=actions)
        stretch, = self.report(records)["stretches"]
        self.assertEqual((stretch["seconds"], stretch["status"]), (60, "idle"))

    def test_walk_over_three_yards_breaks_stretch(self):
        records = trace(lambda t: [bot(ROGUE, x=min(t, 10000) / 2500)])
        self.assertEqual(self.report(records)["stretches"], [])
        records = trace(lambda t: [bot(ROGUE, x=3 if t >= 10000 else 0)])
        self.assertEqual(self.report(records)["stretches"][0]["seconds"], 20)

    def test_success_cast_and_hit_break_stretch(self):
        for sample, actions, events in (
            (bot(ROGUE), [action(ROGUE, "sinister strike", "OK", 9750)], []),
            (bot(ROGUE, cs=123), [], []),
            (bot(ROGUE), [], [rec("event", t=9750, ev="hit", a=ROGUE, b=MOB)]),
            (bot(ROGUE), [], [rec("event", t=9750, ev="cast_interrupted", a=ROGUE)]),
        ):
            with self.subTest(sample=sample, actions=actions, events=events):
                records = trace(lambda t: [sample if t == 10000 else bot(ROGUE)], actions=actions, events=events)
                self.assertEqual(self.report(records)["stretches"], [])

    def test_healer_healthy_hurt_and_missing_samples(self):
        for hp, status in ((90, "nothing to heal"), (89, "idle"), (None, "idle")):
            with self.subTest(hp=hp):
                tanks = [dict(bot(TANK, cb=False), hp=hp)] if hp is not None else []
                records = trace(lambda t: [bot(HEAL), *tanks], scope="bot" if hp is None else "party")
                stretch, = self.report(records)["stretches"]
                self.assertEqual(stretch["status"], status)
                if hp is not None:
                    self.assertEqual(stretch["lowest_health_pct"], hp)
        records = trace(lambda t: [bot(HEAL), *([bot(TANK, cb=False)] if t != 500 else [])])
        self.assertEqual(self.report(records)["stretches"][0]["status"], "idle")
        records = trace(lambda t: [bot(HEAL), dict(bot(TANK, cb=False), hp=80 if t == 500 else 100)])
        stretch, = self.report(records)["stretches"]
        self.assertEqual((stretch["status"], stretch["lowest_health_pct"]), ("idle", 80))

    def test_stunned_feared_or_asleep(self):
        for state in ("stunned", "feared", "asleep"):
            with self.subTest(state=state):
                records = trace(lambda t: [dict(bot(TANK), **{state: True})])
                stretch, = self.report(records)["stretches"]
                self.assertEqual((stretch["status"], stretch["reason"]), ("cannot act", state))

    def test_enemy_range_uses_same_map_and_complete_evidence(self):
        samples = lambda t: [dict(bot(ROGUE), map=289)]
        for mobs, caps, status in (
            ([mob(x=61, map=289)], ["nearby_enemies"], "cannot act"),
            ([mob(x=6, map=290), mob(x=60, y=0, map=289)], ["nearby_enemies"], "idle"),
            ([], [], "idle"),
        ):
            with self.subTest(mobs=mobs, caps=caps):
                records = trace(samples, mobs=mobs, caps=caps)
                self.assertEqual(self.report(records)["stretches"][0]["status"], status)

    def test_two_traces_gzip_order_top_and_role_totals(self):
        first = trace(lambda t: [bot(HUNTER)], times=range(0, 16001, 500))
        second = trace(lambda t: [bot(ROGUE), bot(HEAL)])
        report = self.report(first, (second,), options=("--top", "1", "--min-seconds", "16"))
        stretch, = report["stretches"]
        self.assertEqual((stretch["trace"], stretch["seconds"]), (2, 20))
        self.assertEqual(report["roles"]["dps"]["idle"], {"count": 2, "seconds": 36})
        self.assertEqual(report["roles"]["heal"]["nothing to heal"], {"count": 1, "seconds": 20})

    def test_gap_and_death_end_stretch(self):
        gap = [*range(0, 10000, 500), *range(11000, 20001, 500)]
        for records in (trace(lambda t: [bot(ROGUE)], times=gap),
                        trace(lambda t: [bot(ROGUE, al=t != 10000)])):
            self.assertEqual(self.report(records)["stretches"], [])
        exact_gap = [*range(0, 10000, 500), *range(10500, 20001, 500)]
        self.assertEqual(self.report(trace(lambda t: [bot(ROGUE)], times=exact_gap))["stretches"][0]["seconds"], 20)

    def test_frames_without_members_are_rejected(self):
        code, output, error = self.run_case(trace(lambda t: []))
        self.assertEqual((code, output), (2, ""))
        self.assertIn("no member samples", error)

    def test_end_requires_frame_count(self):
        records = trace(lambda t: [bot(HUNTER)])
        for fields in ({}, {"counters": {}}):
            with self.subTest(fields=fields):
                code, output, error = self.run_case(records[:-2] + [rec("end", t=20000, **fields)])
                self.assertEqual((code, output), (2, ""))
                self.assertIn("counters.frames", error)

    def test_combat_coverage_at_30_and_90_percent(self):
        for judged, code in ((6, 3), (18, 0)):
            with self.subTest(judged=judged):
                times = [*range(0, judged * 1000 + 1, 500), 20000]
                records = trace(lambda t: [bot(HUNTER), bot(ROGUE), bot(TANK), bot(HEAL, cb=False)], times=times)
                result, output, error = self.run_case(records)
                self.assertEqual((result, error), (code, ""))
                report = json.loads(output)
                self.assertEqual(report["coverage"], {
                    "combat_seconds": 20, "judged_seconds": judged, "judged_pct": judged * 5,
                    "judged_seconds_by_role": {"dps": judged, "heal": 0, "tank": judged},
                    "combat_gap_count": 1, "combat_gap_seconds": 20 - judged,
                })
                result, output, error = self.run_case(records, json_output=False)
                self.assertEqual((result, error), (code, ""))
                last = output.splitlines()[-1]
                self.assertEqual(last.startswith("NOT JUDGED ENOUGH"), code == 3)
                self.assertIn(f"{judged:.3f}/20.000 s ({judged * 5:.1f}%)", last)
                self.assertIn(f"dps {judged:.3f} s, heal 0.000 s, tank {judged:.3f} s", last)
                self.assertIn(f"combat gaps 1 ({20 - judged:.3f} s)", last)

    def test_slow_combat_frames_and_gap_outside_combat(self):
        records = trace(lambda t: [bot(TANK, cb=20000 <= t <= 24500)],
                        times=[0, 10000, 20000, 21500, 23000, 24500])
        code, output, error = self.run_case(records)
        self.assertEqual((code, error), (3, ""))
        report = json.loads(output)
        self.assertEqual(report["stretches"], [])
        self.assertEqual(report["coverage"]["combat_gap_count"], 3)
        self.assertEqual(report["coverage"]["combat_gap_seconds"], 4.5)

    def test_merged_failures_are_counted_inside_each_stretch(self):
        records = trace(lambda t: [bot(ROGUE, al=t != 20000)], times=range(0, 40001, 500),
                        actions=[action(ROGUE, "attack", "FAILED", 19000, 5, 21000)])
        stretches = self.report(records)["stretches"]
        self.assertEqual([(s["start_s"], s["failures"]) for s in stretches],
                         [(0, [{"action": "attack", "result": "FAILED", "count": 2}]),
                          (20.5, [{"action": "attack", "result": "FAILED", "count": 2}])])

    def test_empty_cut_doubled_and_foreign_files(self):
        records = trace(lambda t: [bot(HUNTER)])
        for bad, reason in (
            ([], "empty"), (records[:-1], "cut"), (records + [rec("action")], "cut"),
            (records + records, "duplicate"), ([{"schema": "something else"}], "not a run trace"),
            (records[:-1] + [rec("end", counters={"truncated": True})], "cut"),
        ):
            with self.subTest(reason=reason):
                code, output, error = self.run_case(bad)
                self.assertEqual((code, output), (2, ""))
                self.assertIn(reason, error)
        code, _, error = self.run_case(records, (records,))
        self.assertEqual(code, 2)
        self.assertIn("duplicate", error)

    def test_hour_with_five_members(self):
        times = range(0, 3600001, 500)
        mobs = [mob(g=f"0xf{i:x}", x=i + 1) for i in range(24)]
        actions = [action(guid, "reach spell", "IMPOSSIBLE", t) for t in times[::2] for guid in PARTY]
        records = trace(lambda t: [bot(guid) for guid in PARTY], times=times, mobs=mobs, actions=actions)
        started = time.monotonic()
        report = self.report(records)
        self.assertLess(time.monotonic() - started, 20)
        self.assertEqual(len(report["stretches"]), 5)
        self.assertEqual(report["stretches"][0]["seconds"], 3600)


if __name__ == "__main__":
    unittest.main()
