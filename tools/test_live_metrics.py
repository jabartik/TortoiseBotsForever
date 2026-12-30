"""Offline checks for the evening metrics judge."""

import contextlib
import importlib.util
import io
import json
from pathlib import Path
import tempfile
import unittest
from urllib.parse import quote

SPEC = importlib.util.spec_from_file_location(
    "metrics", Path(__file__).resolve().parent / "live-checks" / "metrics.py")

CLASSES = "warrior paladin hunter rogue priest shaman mage warlock druid".split()
TRAPS = {
    "explosive": (13813, 13812, "spell_damage"),
    "immolation": (13795, 13797, "spell_periodic_damage"),
    "frost": (13809, 13810, "spell_aura_applied"),
    "freezing": (1499, 3355, "spell_aura_applied"),
}


def spellcheck(verdict):
    lines = []
    for i, cls in enumerate(CLASSES, 1):
        bot = f"PREFIX{i}"
        fail = i == 1 and verdict == "FAIL"
        skip = i == 9 and verdict == "NOT SEEN"
        if skip:
            lines.append("[SPELLCHECK] SKIP class=druid reason=no-free-bot")
            continue
        lines.append(f"spellcheck all bot={bot} class={cls} slot=1")
        if fail:
            lines.append(f"[SPELLCHECK] FAIL data: coefficient 0.857 -> 0.429 (reference core X) "
                         f"bot={bot} spell=80 name=Test")
        else:
            lines.append(f"[SPELLCHECK] PASS bot={bot} spell=80 name=Test casts=5 misses=0 crits=0 "
                         "hits=5 avg=40.0 expect=40.0 range=38.0-42.0 coef=1.000 power=30")
        lines.append(f"[SPELLCHECK] done bot={bot} pass={int(not fail)} fail={int(fail)} skip=0 "
                     "no-reference=0 untested=0 ended=finished")
    lines.append(f"[SPELLCHECK] all done ended=finished pass={9 - int(verdict != 'PASS')} "
                 f"fail={int(verdict == 'FAIL')} skip=0 no-reference=0")
    return lines


def evidence(box, verdict):
    spell = spellcheck(verdict if box == "spellcheck" else "PASS")
    ms = 11000 if (box, verdict) == ("interrupt", "FAIL") else 250
    no_interrupt = (box, verdict) == ("interrupt", "NOT SEEN")
    kick = (f"[REACTION] interrupt role=dps n=1 mean={ms}.0 max={ms} b50=0 b100=0 b150=0 "
            f"b250={int(ms == 250)} b500=0 gt500={int(ms > 500)} missed=0 seen=100.0")
    inside = 11000 if (box, verdict) == ("hazard", "FAIL") else 1200
    end = "effect-ended" if (box, verdict) == ("hazard", "NOT SEEN") else "out"
    report = f"longest in a harmful effect: dps {inside / 1000:.1f}"
    log = spell + ["TortoiseBots run: PREFIX10 #1 start step=201 leg=1 unit=-1 dire_maul_east",
                   f"[REACTION] hazard stay bot=PREFIX14 role=dps spell=16005 reaction=50 "
                   f"inside={inside} still=100 damage=200 ordered=1 end={end}"]
    if not no_interrupt:
        log.append(kick)
    done = "stopped before step 238 (step 238): the party stays where it stands"
    log += [f"TortoiseBots run: PREFIX10 #3 report step=237 leg=1 unit=-1 {report}",
            f"TortoiseBots run: PREFIX10 #4 done step=237 leg=1 unit=-1 {done}"]
    events = ["run-begin", "event seq=1 t=0 kind=start step=201 leg=1 why=dire_maul_east",
              "event seq=2 t=2 kind=interrupt step=215 leg=1 why=11457%20spell%3D12466",
              f"event seq=3 t=490 kind=report step=237 leg=1 why={quote(report)}",
              f"event seq=4 t=490 kind=done step=237 leg=1 why={quote(done)}",
              "run-end verb=events lead=PREFIX10 oldest=1 last=4"]
    bench = ["bench completed", "time limit", "deaths"]
    bench += [f"PREFIX{i} {key}" for i in range(1, 10) for key in ("result", "damage")]
    run = ["state", "time limit", "wipes", "pauses", "deaths", "why"]
    checks = [{"name": name, "status": "PASS", "checks": [
        {"name": key, "status": "PASS", "detail": "measured"} for key in keys]}
        for name, keys in (("dummy bench", bench), ("dungeon leg", run))]
    if box == "scenarios" and verdict == "NOT SEEN":
        checks.pop()
    if box == "scenarios" and verdict == "FAIL":
        checks[1].update(status="INVALID", checks=[{"name": "scenario", "status": "INVALID", "detail": "refused"}])
    combat = []
    for i, (trap, (cast, effect, kind)) in enumerate(TRAPS.items()):
        hour, minute = 20, i
        for sec, event, spell_id, target in ((0, "spell_go", cast, ""), (4, kind, effect, "0xabc")):
            if trap == box and verdict == "NOT SEEN" and sec:
                continue
            if trap == box and verdict == "FAIL" and sec:
                target = "0xdef"
            combat.append(dict(time=f"2026-01-01T{hour}:{minute:02}:{sec:02}Z", kind=event, spell_id=spell_id,
                               source="PREFIX3", source_guid="0x123", target_guid=target, amount=100,
                               seq=len(combat) + 1))
    return ["\n".join(log) + "\n", "\n".join(events) + "\n", json.dumps({"scenarios": checks}) + "\n",
            "\n".join(map(json.dumps, combat)) + "\n"]


class MetricsTest(unittest.TestCase):
    def run_case(self, box="spellcheck", verdict="PASS", change=None):
        metrics = importlib.util.module_from_spec(SPEC)
        SPEC.loader.exec_module(metrics)
        with tempfile.TemporaryDirectory() as directory:
            paths = [Path(directory) / name for name in ("server.log", "metrics.ev", "summary.json", "traps.jsonl")]
            for path, data in zip(paths, evidence(box, verdict)):
                path.write_text(data, encoding="utf-8")
            if change:
                change(paths)
            output = io.StringIO()
            args = list(map(str, paths[:3])) + ["--trap-combat", str(paths[3]), "--trap-target", "0xabc"]
            with contextlib.redirect_stdout(output):
                code = metrics.main(args)
            return code, output.getvalue()

    def assert_box(self, box, verdict):
        code, output = self.run_case(box, verdict)
        self.assertEqual({"PASS": 0, "FAIL": 1, "NOT SEEN": 3}[verdict], code, output)
        self.assertIn(f"BOX {box} {verdict} ", output)
        self.assertNotIn("PREFIX", output)
        if box == "spellcheck" and verdict == "FAIL":
            self.assertIn("0.857 -> 0.429", output)

    def test_trap_capture_with_a_missing_record_is_not_seen(self):
        def drop_third(paths):
            lines = paths[3].read_text(encoding="utf-8").splitlines(keepends=True)
            paths[3].write_text("".join(lines[:2] + lines[3:]), encoding="utf-8")
        code, output = self.run_case("freezing", "PASS", change=drop_third)
        self.assertEqual(code, 3, output)
        self.assertIn("BOX freezing NOT SEEN empty or cut trap combat capture ", output)

    def test_spellcheck_pass(self):
        self.assert_box("spellcheck", "PASS")

    def test_spellcheck_fail(self):
        self.assert_box("spellcheck", "FAIL")

    def test_spellcheck_not_seen(self):
        self.assert_box("spellcheck", "NOT SEEN")

    def test_missing_input(self):
        code, output = self.run_case(change=lambda paths: paths[1].unlink())
        self.assertEqual(3, code)
        self.assertIn("BOX hazard NOT SEEN", output)
        self.assertIn("missing events", output)

    def test_empty_input(self):
        code, output = self.run_case(change=lambda paths: paths[2].write_text(""))
        self.assertEqual(3, code)
        self.assertIn("empty summary", output)

    def test_duplicate_inputs(self):
        code, output = self.run_case(change=lambda paths: paths[1].write_bytes(paths[0].read_bytes()))
        self.assertEqual(3, code)
        self.assertIn("duplicate", output)
        self.assertNotIn(" PASS ", output)

    def test_cut_input(self):
        code, output = self.run_case(change=lambda paths: paths[1].write_text(paths[1].read_text().rsplit("run-end", 1)[0]))
        self.assertEqual(3, code)
        self.assertIn("BOX interrupt NOT SEEN", output)
        self.assertIn("cut", output)

    def test_wrong_plan(self):
        def change(paths):
            paths[1].write_text(paths[1].read_text().replace("dire_maul_east", "dire_maul_north"))
        code, output = self.run_case(change=change)
        self.assertEqual(3, code)
        self.assertIn("wrong plan", output)
        self.assertIn("BOX hazard NOT SEEN", output)

    def test_wrong_run_group(self):
        def change(paths):
            paths[1].write_text(paths[1].read_text().replace("lead=PREFIX10", "lead=OTHER1"))
        code, output = self.run_case(change=change)
        self.assertEqual(3, code)
        self.assertIn("wrong run group", output)

    def test_wrong_trap_group(self):
        def change(paths):
            paths[3].write_text(paths[3].read_text().replace("PREFIX3", "OTHER3"))
        code, output = self.run_case(change=change)
        self.assertEqual(3, code)
        self.assertIn("BOX frost NOT SEEN", output)


def check_case(box, verdict):
    def test(self):
        self.assert_box(box, verdict)
    return test


for box in (*TRAPS, "interrupt", "hazard", "scenarios"):
    for verdict in ("PASS", "FAIL", "NOT SEEN"):
        setattr(MetricsTest, f"test_{box}_{verdict.lower().replace(' ', '_')}", check_case(box, verdict))

if __name__ == "__main__":
    unittest.main()
