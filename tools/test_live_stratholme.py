"""Made-up Stratholme events, frames and setup observations."""
import contextlib
import io
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent / "live-checks"))
import stratholme as check

from run_verdict import Event
from trace_score import Trace

PATROLS = {"instance": 1, "patrol_guids": {"20053676": "first", "20053650": "second"}}


def events(first, *changes):
    return [Event(i, time, kind, step, "") for i, (time, kind, step) in
            enumerate([(0, "start", first), *changes], 1)]


def mob(entry, guid=None, combat=True, x=4):
    return {"g": guid or str(entry), "entry": entry, "hp": 90, "cb": combat,
            "tg": "tank" if combat else "", "x": x, "y": 0, "z": 0}


def trace(seconds, mobs=lambda t: [], fighting=lambda t: False, dead=lambda t: False):
    record = Trace()
    record.header = {"map": 329, "instance": 1, "interval_ms": 500}
    record.party = {"tank": {"role": "tank"}, "heal": {"role": "heal"}}
    for at in range(0, seconds * 1000 + 1, 500):
        bots = [{"g": guid, "al": not (dead(at) and guid == "tank"), "cb": fighting(at),
                 "pw": 25, "mpw": 100, "pt": 0, "x": 0, "y": 0, "z": 0}
                for guid in record.party]
        enemies = mobs(at)
        for enemy in enemies:
            record.mobs[enemy["g"]] = {"entry": enemy["entry"], "rank": 1}
        record.frames.append({"t": at, "bots": bots, "mobs": enemies})
    record.end = {"t": seconds * 1000, "counters": {}}
    return record


class Stratholme(unittest.TestCase):
    def test_bait_seen_late_and_missing(self):
        run = events(180, (150, "until", 181))
        for start, expected in [(120000, "PASS"), (120500, "FAIL"), (None, "FAIL")]:
            with self.subTest(start=start):
                samples = trace(150, lambda t: [mob(10411)] if start == t else [])
                self.assertEqual(check.bait(run, samples)[0], expected)
        self.assertEqual(check.bait(run, trace(119))[0], "NOT SEEN")

    def test_bait_excludes_disabled_time(self):
        run = events(180, (150, "until", 181))
        samples = trace(150, lambda t: [mob(10411)] if t == 125000 else [])
        self.assertEqual(check.bait(run, samples, {"disabled_ms": [[10000, 15000]]})[0], "PASS")

    def test_double_names_reports_each_revisit(self):
        run = events(72, (3, "step", 74), (4, "step", 77), (8, "step", 79), (10, "step", 82), (14, "until", 84))
        for again, expected in [(None, "PASS"), (11000, "FAIL")]:
            def patrols(t):
                if t == 1000:
                    return [mob(10405, "first"), mob(10405, "second")]
                if t == 11000:
                    return [mob(10405, "second" if t == again else "unlisted")]
                return []
            status, detail = check.double_names(run, trace(15, patrols), PATROLS)
            self.assertEqual(status, expected)
            self.assertIn("77=empty", detail)
            self.assertIn("82=" + ("empty" if again is None else "fought"), detail)
        self.assertEqual(check.double_names(run, trace(9), PATROLS)[0], "NOT SEEN")
        self.assertEqual(check.double_names(run, trace(15))[0], "NOT SEEN")

    def test_double_names_catches_instant_empty_revisits(self):
        run = events(72, (3, "step", 74), (4, "step", 77), (4, "step", 79), (10, "step", 82), (10, "step", 84))
        samples = trace(11, lambda t: [mob(10405, "first")] if t == 1000 else [])
        self.assertEqual(check.double_names(run, samples, PATROLS), ("PASS", "77=empty 82=empty"))

    def test_courtyard_measures_overlap_and_refuses_prekills(self):
        run = events(412, (2, "step", 419))
        run.append(Event(3, 270, "done", 422, "stopped before step 423 (rest): the party stays where it stands"))
        setup = {"instance": 1, "alive_spawns": sorted(check.ABOMINATIONS)}
        for gap, expected in [(20000, "PASS"), (19500, "FAIL")]:
            def waves(at):
                starts = [3000, *(3000 + gap + i * 20000 for i in range(12))]
                return [mob(10416 if i < 4 else 10417, str(i)) for i, start in enumerate(starts)
                        if start <= at < start + 23000]
            status, detail = check.courtyard(run, trace(270, waves), setup)
            self.assertEqual(status, expected)
            self.assertIn("elites=2", detail)
            self.assertIn("healer_mana=25.0%", detail)
        bad = dict(setup, alive_spawns=setup["alive_spawns"][:-1])
        status, detail = check.courtyard(run, trace(60), bad)
        self.assertEqual(status, "FAIL")
        self.assertIn("refused", detail)
        self.assertEqual(check.courtyard(run, trace(60), {})[0], "NOT SEEN")

    def test_courtyard_wipe_and_tank_death(self):
        setup = {"instance": 1, "alive_spawns": sorted(check.ABOMINATIONS)}
        samples = trace(5, lambda t: [mob(10417)] if t else [], dead=lambda t: t == 3000)
        self.assertEqual(check.courtyard(events(419, (5, "until", 422)), samples, setup)[0], "FAIL")
        run = events(419, (3, "wipe", 421), (5, "stop", 421))
        self.assertEqual(check.courtyard(run, trace(5), setup)[0], "FAIL")

    def test_knockback_requires_a_landing_and_checks_who_joined(self):
        run = events(39, (5, "step", 40), (14, "until", 41))
        nearby = {"g": "next", "row": 44, "x": 25, "y": 0, "z": 0}
        observation = {"instance": 1, "landings": [{"t": 2000, "nearby": [nearby]}]}
        for joins, expected in [(False, "PASS"), (True, "FAIL")]:
            sample = trace(14, lambda t: [mob(10381, "next", True, 25)] if joins and t == 3000 else [])
            self.assertEqual(check.knockback(run, sample, observation)[0], expected)
        self.assertEqual(check.knockback(run, trace(14), {})[0], "NOT SEEN")
        self.assertEqual(check.knockback(run, trace(3), observation)[0], "NOT SEEN")

    def test_riflemen_require_death_fight_and_full_deadline(self):
        run = events(258, (5, "step", 259), (15, "done", 260))
        for clear, expected in [(65000, "PASS"), (65500, "FAIL"), (5000, "PASS")]:
            sample = trace(66, lambda t: [mob(11054)] if 1000 <= t < clear else [],
                           fighting=lambda t: 1000 <= t < clear)
            sample.events = [{"ev": "boss_kill", "n": 10997, "t": 5000}]
            self.assertEqual(check.riflemen(run, sample)[0], expected)
        sample = trace(64, lambda t: [mob(11054)] if t == 1000 else [])
        sample.events = [{"ev": "boss_kill", "n": 10997, "t": 5000}]
        self.assertEqual(check.riflemen(run, sample)[0], "NOT SEEN")
        self.assertEqual(check.riflemen(run, trace(66))[0], "NOT SEEN")

    def test_missing_input_prints_five_boxes_and_returns_three(self):
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            code = check.main(["--bait", "missing-input"])
        self.assertEqual(code, 3)
        self.assertEqual(output.getvalue().count("NOT SEEN"), 5)
        self.assertTrue(all(line.startswith("BOX ") for line in output.getvalue().splitlines()))


if __name__ == "__main__":
    unittest.main()
