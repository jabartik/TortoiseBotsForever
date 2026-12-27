"""Run the same recording faults through every live judge."""

from contextlib import redirect_stdout
import io
import json
from shutil import copyfile
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent / "live-checks"))
import doors
import patrol_rows
import player_tank
import rest_walk
import stratholme

import test_live_doors
from test_live_patrol_rows import ROWS as PULL_ROWS
import test_live_rest_walk
from test_live_stratholme import mob, trace as strat_trace


def write_trace(path, records):
    path.write_text("".join(json.dumps(record) + "\n" for record in records), encoding="utf-8")


class LiveEvidence(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)

    def pair(self, tag, map_id, plan, events, frames, *, party=(), mobs=(), end=None):
        event_path, trace_path = (self.root / f"{tag}.{suffix}" for suffix in ("ev", "jsonl"))
        end = frames[-1]["t"] if end is None else end
        lines = [f"capture run={tag} map={map_id} plan={plan}", *events]
        event_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
        records = [dict(k="header", schema="bt-trace", scope="party", map=map_id, instance=1,
                        start_unix=1760000000, interval_ms=500), *party, *mobs, *frames,
                   dict(k="end", t=end, counters={"frames": len(frames)})]
        write_trace(trace_path, [dict(run=tag, **record) for record in records])
        return event_path, trace_path

    @staticmethod
    def event(seq, t, kind, step=0, why=""):
        return f"event seq={seq} t={t} kind={kind} step={step} why={why}"

    def entrance(self, fault=False):
        party = [dict(k="party", g=str(slot)) for slot in range(1, 5)]
        frames = [dict(k="frame", t=t, bots=[], mobs=[]) for t in range(0, 22001, 500)]
        events = [self.event(1, 0, "player-entered"),
                  *(self.event(i + 1, 21 if fault and i == 4 else 19, "bot-entered", why=str(i))
                    for i in range(1, 5)),
                  self.event(6, 22, "done")]
        pair = self.pair("entrance", 34, "stormwind_stockade", events, frames, party=party)
        return doors, ["--entrance", *map(str, pair)], pair, None

    def patrol(self, fault=False):
        frames = [dict(k="frame", t=t, bots=[], mobs=[]) for t in range(0, 7001, 500)]
        if fault:
            why = ("pack%20cleared;%20of%20its%201%20listed:%200%20dead,%201%20alive"
                   "%20(9%20spawn%2017%2043%20yd%20from%20the%20row)")
            fight = self.event(2, 3, "hold")
        else:
            why = "pack%20cleared"
            fight = self.event(2, 3, "fight-end", why="record%209%200xcafe%20dead")
            frames[5]["mobs"] = [dict(g="0xcafe", cb=True, x=7, y=0, z=0, hp=100)]
        events = [self.event(1, 0, "start", why="example"), fight,
                  self.event(3, 4, "step", 1, why), self.event(4, 7, "done", 2)]
        pair = self.pair("patrol", 1, "example", events, frames)
        args = ["--plan", "example", "--row", "0:17", "--events", str(pair[0]), "--traces", str(pair[1]), "--tries", "1"]
        return patrol_rows, [*args, "--guid", "1:17:0xcafe"], pair, ("example", 1, PULL_ROWS, [])

    def rest(self, fault=False):
        fixture = test_live_rest_walk.RestWalkTests()
        off = fixture.trial(self.root, "off", x=0)
        on = fixture.trial(self.root, "on", x=26 if fault else 10)
        plan = ("example", 1, test_live_rest_walk.ROWS, [])
        return rest_walk, ["example", "--off", *off, "--on", *on], tuple(map(Path, on)), plan

    def tank(self, fault=False):
        frames = [dict(k="frame", t=t, bots=[], mobs=[]) for t in range(0, 25001, 500)]
        pair = self.pair("tank", 129, "razorfen_downs", self.tank_events(), frames)
        args = ["--trace", str(pair[1]), "--events", f"doors={pair[0]}"]
        for label in player_tank.END_REASONS:
            events, trace = self.pair(label, 129, "razorfen_downs", events=self.tank_events(), frames=frames)
            args += ["--trace", f"{label}={trace}", "--events", f"{label}={events}"]
        chat = "TortoiseBots: next: pull Pack, 2 of them (step 1), 9 yd N."
        messages = f"1 {chat}\n" + (f"2 {chat}\n" if fault else "")
        for name, content in (("points", "0 chat\n25 chat-end\n"), ("client", ""), ("combat", ""), ("chat", messages)):
            path = self.root / name
            path.write_text(content, encoding="utf-8")
            args += [f"--{name}", str(path)]
        return player_tank, args, pair, None

    def tank_events(self):
        return [self.event(1, 0, "start", why="razorfen_downs%20(player-tank%20guide:%20slot)"),
                self.event(2, 25, "stop")]

    def strat(self, fault=False):
        samples = strat_trace(125, lambda t: [mob(10411)] if t == (121000 if fault else 1000) else [])
        events = [self.event(1, 0, "start", 180, "stratholme_undead"), self.event(2, 125, "until", 181)]
        pair = self.pair("strat", 329, "stratholme_undead", events,
                         [dict(k="frame", **f) for f in samples.frames],
                         party=[dict(k="party", g=g, **r) for g, r in samples.party.items()],
                         mobs=[dict(k="mobs", g=g, **r) for g, r in samples.mobs.items()])
        return stratholme, ["--bait", str(pair[0].with_suffix(""))], pair, None

    def verdict(self, judge, args, plan):
        output = io.StringIO()
        with redirect_stdout(output):
            if plan:
                with patch.object(judge, "load_plan_migrations", return_value=plan):
                    code = judge.main(args)
            else:
                code = judge.main(args)
        return code, output.getvalue()

    def not_seen(self, result, reason):
        code, output = result
        self.assertEqual(code, 3, output)
        self.assertIn(reason, output)
        self.assertIn(" NOT SEEN ", output)
        self.assertNotRegex(output, r"BOX .* (PASS|FAIL) ")

    def test_bad_recordings_are_not_seen(self):
        faults = {
            "empty": "trace empty or cut",
            "cut": "trace empty or cut",
            "no trace end": "trace header or end record missing",
            "no event end": "event recording empty or missing its end",
            "gap": "trace has a gap",
            "no map": "trace map missing or wrong",
            "wrong map": "trace map missing or wrong",
            "no plan": "event plan missing or wrong",
            "wrong plan": "event plan missing or wrong",
            "no id": "run id or fallback identity missing",
            "different runs": "events and trace are from different runs",
        }
        for build in (self.entrance, self.patrol, self.rest, self.tank, self.strat):
            for fault, reason in faults.items():
                with self.subTest(judge=build.__name__, fault=fault):
                    judge, args, (events, path), plan = build(fault=True)
                    if fault in ("no plan", "wrong plan", "no event end"):
                        content = events.read_text(encoding="utf-8")
                        if fault == "no event end":
                            content = content.rsplit("\n", 2)[0] + "\n"
                        else:
                            actual = content.splitlines()[0].split(" plan=")[1]
                            content = content.replace(actual, "" if fault == "no plan" else "other")
                        events.write_text(content, encoding="utf-8")
                    else:
                        self.damage_trace(path, fault)
                        if fault == "no id":
                            lines = events.read_text(encoding="utf-8").splitlines(keepends=True)
                            events.write_text("".join(lines[1:]), encoding="utf-8")
                            if build == self.entrance:
                                capture = "capture map=34 plan=stormwind_stockade\n"
                                events.write_text(capture + "".join(lines[1:]), encoding="utf-8")
                    self.not_seen(self.verdict(judge, args, plan), reason)

    def damage_trace(self, path, fault):
        rows = [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]
        if fault == "empty":
            rows = []
        elif fault in ("cut", "no trace end"):
            rows.pop()
        elif fault == "gap":
            rows = [r for r in rows if r["k"] != "frame" or not 1000 <= r["t"] <= 2000]
            rows[-1]["counters"]["frames"] = sum(row["k"] == "frame" for row in rows)
        elif fault in ("no map", "wrong map"):
            rows[0].pop("map")
            if fault == "wrong map":
                rows[0]["map"] = 900
        elif fault == "no id":
            for row in rows:
                row.pop("run")
        elif fault == "different runs":
            for row in rows:
                row["run"] = "different"
        write_trace(path, rows)
        if fault == "cut":
            with path.open("a", encoding="utf-8") as stream:
                stream.write('{"k": "end"')

    def test_complete_recordings_distinguish_a_fault(self):
        cases = ((self.entrance, "entrance", 3), (self.patrol, "row-0", 0), (self.rest, "example", 0),
                 (self.tank, "chat", 3), (self.strat, "bait", 3))
        for build, box, good_exit in cases:
            for fault, expected, expected_exit in ((False, "PASS", good_exit), (True, "FAIL", 1)):
                with self.subTest(judge=build.__name__, fault=fault):
                    judge, args, _, plan = build(fault=fault)
                    code, output = self.verdict(judge, args, plan)
                    self.assertEqual(code, expected_exit, output)
                    self.assertIn(f"BOX {box} {expected} ", output)

    def test_native_run_status_can_bind_the_event_batch(self):
        judge, args, (events, path), plan = self.patrol()
        lines = events.read_text(encoding="utf-8").splitlines(keepends=True)
        events.write_text("run lead=slot plan=example run=42 state=running\n" + "".join(lines[1:]), encoding="utf-8")
        records = [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]
        write_trace(path, [dict(row, run="42") for row in records])
        code, output = self.verdict(judge, args, plan)
        self.assertEqual(code, 0, output)
        self.assertIn("BOX row-0 PASS ", output)

    def test_fallback_matches_instance_start_and_party(self):
        judge, args, (events, path), plan = self.entrance()
        self.damage_trace(path, "no id")
        lines = events.read_text(encoding="utf-8").splitlines()
        for party, expected in (("4,3,2,1", "BOX entrance PASS"), ("1,2,3,9", "different runs")):
            lines[0] = f"capture map=34 plan=stormwind_stockade instance=1 start_unix=1760000000 party={party}"
            events.write_text("\n".join(lines) + "\n", encoding="utf-8")
            code, output = self.verdict(judge, args, plan)
            self.assertEqual(code, 3, output)
            self.assertIn(expected, output)

    def test_rest_arms_need_proof_and_distinct_recordings(self):
        for fault in ("missing", "copied proof", "wrong setting", "copied input", "too few"):
            with self.subTest(fault=fault):
                judge, args, (events, path), plan = self.rest()
                note = path.with_suffix(".arm.json")
                if fault == "missing":
                    note.unlink()
                    reason = "arm proof missing"
                elif fault == "copied proof":
                    copyfile(Path(args[3]).with_suffix(".arm.json"), note)
                    reason = "arm proof differs"
                elif fault == "wrong setting":
                    note.write_text(json.dumps(dict(run="on", arm="on", conf="TortoiseBots.Run.RestWalksToPoint = 0")),
                                    encoding="utf-8")
                    reason = "setting does not prove this arm"
                elif fault == "copied input":
                    copyfile(args[2], events)
                    copyfile(args[3], path)
                    reason = "recording content used twice"
                else:
                    args = args[:4]
                    reason = "0 tries supplied, 1 required"
                self.not_seen(self.verdict(judge, args, plan), reason)

    def test_patrol_rejects_a_copied_try_and_too_few_tries(self):
        judge, args, (events, trace), plan = self.patrol()
        args[args.index("--tries") + 1] = "2"
        self.not_seen(self.verdict(judge, args, plan), "1 try supplied, 2 required")
        duplicate_events, duplicate_trace = self.root / "copy.ev", self.root / "copy.jsonl"
        copyfile(events, duplicate_events)
        copyfile(trace, duplicate_trace)
        args.insert(args.index("--traces"), str(duplicate_events))
        args.insert(args.index("--tries"), str(duplicate_trace))
        self.not_seen(self.verdict(judge, args, plan), "recording content used twice")

    def test_cathedral_rejects_one_arm_and_accepts_recorded_proof(self):
        fixture = test_live_doors.LiveDoors()
        yes = fixture.recording(self.root, "key-yes", "PASS")
        no = fixture.recording(self.root, "key-no", "PASS")
        self.not_seen(self.verdict(doors, yes, None), "both Cathedral key arms are required")

        yes_trace = Path(yes[3])
        note = yes_trace.with_suffix(".arm.json")
        proof = json.loads(note.read_text(encoding="utf-8"))
        note.unlink()
        records = [json.loads(line) for line in yes_trace.read_text(encoding="utf-8").splitlines()]
        records[0].update(proof)
        write_trace(yes_trace, records)
        code, output = self.verdict(doors, yes + no, None)
        self.assertEqual(code, 3, output)
        self.assertIn("BOX key-yes PASS ", output)
        self.assertIn("BOX key-no PASS ", output)

        copyfile(yes[3], no[3])
        self.not_seen(self.verdict(doors, yes + no, None), "recording content used twice")


if __name__ == "__main__":
    unittest.main()
