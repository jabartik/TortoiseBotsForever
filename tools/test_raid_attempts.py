"""Offline raid attempts from made-up traces."""

import contextlib
import gzip
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import raid_attempts
import trace_score


def trace(count=20, fire=True):
    records = [{"k": "header", "scope": "party", "t": 0, "interval_ms": 1000, "caps": ["in_fire"] if fire else []}]
    records += [
        {"k": "party", "t": 0, "g": f"0x{i:x}", "name": f"private-{i}",
         "role": "tank" if i == 1 else "heal" if i <= 5 else "dps"}
        for i in range(1, count + 1)
    ]
    records.extend({"k": "mobs", "t": 0, "g": guid, "entry": entry, "name": name, "boss": boss}
                   for guid, entry, name, boss in (
                       ("0xa1", 101, "First Boss", True), ("0xa2", 102, "Second Boss", True),
                       ("0xa3", 103, "Add", False)))
    return records


def frame(second, *mobs, count=20, dead=(), combat=True, mana=80, fire=()):
    return {
        "k": "frame", "t": second * 1000,
        "bots": [
            {"g": f"0x{i:x}", "al": i not in dead, "cb": combat and i not in dead,
             "x": i * 3, "y": 0, "z": 0, **({"pt": 1} if i == 1 else {}),
             **({"pt": 0, "pw": mana, "mpw": 100} if mana is not None and i != 1 else {}),
             **({"fr": 77} if i in fire else {})}
            for i in range(1, count + 1)
        ],
        "mobs": [{"g": guid, "hp": hp, "cb": cb, **({"tg": target} if target else {})}
                 for guid, hp, cb, target in mobs],
    }


def first(hp, combat=True, target="0x1"):
    return ("0xa1", hp, combat, target)


def end(second, reason="stop", **counters):
    return {"k": "end", "t": second * 1000, "reason": reason, "counters": counters}


class RaidAttempts(unittest.TestCase):
    def run_case(self, records, *flags, events=None, zipped=False, tail=""):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / ("trace.jsonl.gz" if zipped else "trace.jsonl")
            opener = gzip.open if zipped else open
            with opener(path, "wt", encoding="utf-8") as handle:
                for row in records:
                    print(json.dumps({"run": "example", "v": 1, "src": "server", **row}), file=handle)
                handle.write(tail)
            args = [str(path), *flags]
            if events:
                path = Path(directory) / "events.txt"
                path.write_text(events, encoding="utf-8")
                args += ["--events", str(path)]
            out = io.StringIO()
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
                status = raid_attempts.main(args)
        return status, out.getvalue()

    def report(self, records, *flags, **kwargs):
        status, output = self.run_case(records, "--json", *flags, **kwargs)
        self.assertEqual(status, 0, output)
        self.assertNotIn("private-", output)
        return json.loads(output)

    def test_readers_accept_64_hostiles_in_one_frame(self):
        hostiles = [first(100), ("0xa2", 100, True, "0x1")]
        hostiles.extend((f"0x{i:x}", 100, True, None) for i in range(256, 318))
        records = trace() + [frame(0, *hostiles), end(0, frames=1)]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "trace.jsonl"
            path.write_text("".join(json.dumps({"run": "example", "v": 1, **row}) + "\n" for row in records),
                            encoding="utf-8")
            frames = raid_attempts.load_trace(path)[5]
            self.assertEqual(list(frames[0][1]), [mob[0] for mob in hostiles])
            scored = trace_score.load_trace(path)
            self.assertEqual(scored.bad_lines, 0)
            self.assertEqual(scored.frames[0]["mobs"], records[-2]["mobs"])

    def test_kill_wipe_reset_and_comparison(self):
        records = trace() + [
            frame(0, first(100)), frame(1, first(30, target="0x2"), dead=(2,), mana=60),
            frame(2, first(25), dead=range(1, 21), mana=20),
            frame(3, first(100, False), combat=False),
            frame(4, first(100)), frame(5, first(60), dead=(3,)),
            *(frame(s, first(100, False), dead=(3,), combat=False) for s in range(6, 17)),
            frame(17, first(95)), frame(18, first(10), mana=40),
            {"k": "event", "t": 19000, "ev": "boss_kill", "a": "0xa1", "n": 101},
            frame(19, mana=10, combat=False), end(19),
        ]
        events = ("event seq=1 t=1 kind=death why=private-2%20killed%20by%20private-killer%20"
                  "%28entry%20103%2C%20guid%200xa3%29%20at%203.0%204.0%205.0\n"
                  "#2 t=5 death why=private-3 killed by private-killer (entry 103, guid 0xa3) at unknown\n")
        report = self.report(records, events=events, zipped=True)
        self.assertIn("cannot tell", report["notes"][0])
        wipe, reset, kill = report["attempts"]
        self.assertEqual([(a["result"], a["length_s"]) for a in (wipe, reset, kill)],
                         [("WIPE", 2), ("RESET", 12), ("KILL", 2)])
        self.assertEqual((wipe["start_members"]["alive"], wipe["end_members"]["alive"]), (20, 0))
        self.assertEqual(wipe["deaths"][0]["member"], "healer 1")
        self.assertEqual(wipe["deaths"][0]["place"], [3, 4, 5])
        self.assertEqual(len(wipe["deaths"]), 5)
        self.assertEqual(kill["mana"], {"healers": [80, 40, 10], "other": [80, 40, 10]})
        self.assertEqual(kill["bosses"][0]["lowest_health_pct"], 0)
        self.assertEqual(report["comparisons"][0]["attempts"], [3, 1, 2])
        self.assertEqual(report["comparisons"][0]["first_death"],
                         {"role": "healer", "cause": "entry 103", "count": 2})
        status, output = self.run_case(records, events=events)
        self.assertEqual(status, 0, output)
        self.assertNotIn("private-", output)
        self.assertIn("Compare First Boss", output)
        for section in output.split("Attempt ")[1:]:
            self.assertLessEqual(len(section.splitlines()), 25)

    def test_event_pairing(self):
        samples = [frame(t, first(100), dead=(2,) if t >= 6 else ()) for t in range(15)]
        for time, guid in [(5, "0xa3"), (8, "0xa2"), (11, "0xa3"), (14, "0xa2")]:
            samples[time]["mobs"].append({"g": guid, "hp": 100, "cb": True})
        records = trace() + samples + [end(14)]
        short_events = ("event seq=1 t=0 kind=pull unit=101\n"
                        "event seq=2 t=3 kind=pull unit=103\n"
                        "event seq=3 t=4 kind=death why=private-2%20killed%20by%20the%20environment%20at%201%202%203\n")
        events = short_events + ("event seq=4 t=6 kind=pull unit=102\n"
                                 "event seq=5 t=9 kind=pull unit=103\n"
                                 "event seq=6 t=12 kind=pull unit=102\n")
        report = self.report(records, "--events-offset", "2", events=events)
        self.assertEqual(report["attempts"][0]["deaths"][0]["place"], [1, 2, 3])
        self.assertIn("shift used: 2 s", report["notes"][0])
        report = self.report(records, "--events-offset", "2", events=short_events)
        self.assertIn("cannot tell", report["notes"][0])
        self.assertIn("shift used: 2 s", report["notes"][0])
        status, output = self.run_case(records, "--json", events=events.replace("unit=103", "unit=999", 1))
        self.assertEqual(status, 2)
        self.assertIn("other run", output)
        self.assertEqual(len(output.splitlines()), 1)

    def test_two_bosses_add_phase_and_no_tank_alive(self):
        second = ("0xa2", 80, True, "0x2")
        add = ("0xa3", 80, True, "0x2")
        rows = trace() + [
            frame(0, first(100), second),
            frame(1, first(0, False, None), second, dead=(1,), fire=(2, 3)),
            *(frame(s, add, dead=(1,)) for s in range(2, 14)),
            frame(14, second, dead=(1,), fire=(2,)),
            frame(15, second, dead=(1, 2)),
            frame(16, ("0xa2", 0, False, None), dead=(1, 2), combat=False),
            end(16),
        ]
        attempt, = self.report(rows)["attempts"]
        self.assertEqual((attempt["result"], attempt["length_s"]), ("KILL", 16))
        self.assertEqual([b["entry"] for b in attempt["bosses"]], [101, 102])
        self.assertEqual([b["non_tank_target_s"] for b in attempt["bosses"]], [0, 4])
        self.assertEqual(attempt["ground_s"], {"tank": 0, "healer": 3, "dps": 0})
        self.assertEqual(attempt["deaths"][1]["tank_distance_yd"], "not recorded")
        self.assertEqual(attempt["deaths"][1]["boss_targets"][1], "healer 1")

    def test_killing_blow_events_and_missing_fields(self):
        rows = trace(fire=False) + [
            frame(0, first(100), mana=None),
            {"k": "event", "t": 1000, "ev": "death", "a": "0x2", "b": "0xa1"},
            frame(1, first(55, target="0x2"), dead=(2,), mana=None),
            frame(2, first(0, False, None), dead=(2,), mana=None), end(2),
        ]
        rows[-3]["bots"][1].pop("x")
        attempt, = self.report(rows)["attempts"]
        self.assertEqual(attempt["mana"], {"healers": ["not recorded"] * 3, "other": ["not recorded"] * 3})
        self.assertTrue(all(seconds == "not recorded" for seconds in attempt["ground_s"].values()))
        death, = attempt["deaths"]
        self.assertEqual(death["fr"], "not recorded")
        self.assertEqual(death["place"], "not recorded")
        self.assertEqual(death["tank_distance_yd"], "not recorded")
        self.assertEqual(death["cause"], "last attacker entry 101")

    def test_size_cap_keeps_observed_attempt(self):
        rows = trace() + [frame(0, first(100)), frame(1, first(30)), end(2, "size_cap", truncated=True)]
        report = self.report(rows)
        self.assertEqual(report["size_cap_s"], 2)
        self.assertEqual(report["attempts"][0]["result"], "not recorded")
        self.assertEqual(report["attempts"][0]["length_s"], 1)
        self.assertIn("size cap at 2", self.run_case(rows)[1])

    def test_empty_cut_and_doubled_file(self):
        complete = trace() + [frame(0, first(100)), end(0)]
        for rows, tail, reason in (
            ([], "", "empty"), (complete[:-1], "", "missing end"),
            (complete[:-1], '{"k":', "invalid JSON"), (complete * 2, "", "doubled"),
            (complete[:-1] + [end(0, records=len(complete))], "", "missing records"),
            (complete[:-1] + [end(0, "size_cap", records=len(complete))], "", "missing records"),
        ):
            with self.subTest(reason=reason):
                status, output = self.run_case(rows, tail=tail)
                self.assertEqual(status, 2, output)
                self.assertIn(reason, output)

    def test_separate_pulls_in_one_sample(self):
        second = ("0xa2", 100, True, "0x1")
        rows = trace() + [
            frame(0, first(100)),
            {"k": "event", "t": 1000, "ev": "boss_kill", "a": "0xa1", "n": 101},
            frame(1, second), frame(2, ("0xa2", 0, False, None)), end(2),
        ]
        attempts = self.report(rows)["attempts"]
        self.assertEqual([(a["start_s"], a["result"], [b["entry"] for b in a["bosses"]]) for a in attempts],
                         [(0, "KILL", [101]), (1, "KILL", [102])])

    def test_unknown_target_role_is_not_a_zero(self):
        rows = trace() + [
            frame(0, first(100, target="0xff")),
            frame(1, first(70)), frame(2, first(0, False, None)), end(2),
        ]
        attempt, = self.report(rows)["attempts"]
        self.assertEqual(attempt["bosses"][0]["non_tank_target_s"], "not recorded")

    def test_zero_health_while_evading_is_not_a_kill(self):
        rows = trace() + [frame(0, first(1))]
        rows += [frame(s, first(0, False), combat=False) for s in range(1, 12)]
        for row in rows[-11:]:
            row["mobs"][0]["ev"] = True
        attempt, = self.report(rows + [end(11)])["attempts"]
        self.assertEqual((attempt["result"], attempt["length_s"]), ("RESET", 11))

    def test_cap_between_death_event_and_frame(self):
        rows = trace() + [
            frame(0, first(100)),
            {"k": "event", "t": 1000, "ev": "death", "a": "0x2", "b": "0xa1"},
            end(2, "size_cap", truncated=True),
        ]
        death, = self.report(rows)["attempts"][0]["deaths"]
        self.assertEqual(death["second"], 1)
        self.assertEqual(death["place"], "not recorded")
        self.assertEqual(death["tank_distance_yd"], "not recorded")
        self.assertEqual(death["boss_targets"], ["not recorded"])

    def test_reset_needs_ten_continuous_seconds(self):
        rows = trace() + [frame(0, first(100))]
        rows += [frame(s, first(60, s == 10), combat=s == 10) for s in range(1, 21)]
        rows += [frame(21, first(100, False), combat=False), end(21)]
        attempt, = self.report(rows)["attempts"]
        self.assertEqual((attempt["result"], attempt["length_s"]), ("RESET", 21))

    def test_new_members_and_nearest_living_tank(self):
        rows = trace() + [frame(0, first(100), count=19),
                          frame(1, first(70), dead=(2,)),
                          frame(2, first(0, False, None), dead=(2,), count=19), end(2)]
        rows[2]["role"] = "tank"
        rows[3]["role"] = "tank"
        rows[-3]["bots"][0]["al"] = False
        rows[-3]["bots"][0]["x"] = 6
        attempt, = self.report(rows)["attempts"]
        self.assertEqual((attempt["start_members"]["total"], attempt["end_members"]["total"]), (19, 19))
        self.assertEqual(attempt["deaths"][1]["member"], "tank 2")
        self.assertEqual(attempt["deaths"][1]["tank_distance_yd"], 3)


if __name__ == "__main__":
    unittest.main()
