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
        dict(k="header", t=0, interval_ms=500),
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
    def judge(self, off, on):
        with tempfile.TemporaryDirectory() as tmp:
            paths = [Path(tmp) / name for name in ("off.jsonl", "on.jsonl")]
            for path, records in zip(paths, (off, on)):
                if records is not None:
                    path.write_text("".join(json.dumps(rec) + "\n" for rec in records))
            result = subprocess.run(
                [sys.executable, str(JUDGE), "--off", str(paths[0]), "--on", str(paths[1])],
                capture_output=True, text=True,
            )
        self.assertNotIn("PRIVATE", result.stdout + result.stderr)
        return result

    def boxes(self, result, status):
        for box in ("circling", "own-side", "target-turns", "area-spell"):
            self.assertIn(f"BOX {box} {status} ", result.stdout)

    def test_pass(self):
        result = self.judge(trace(), trace())
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        self.boxes(result, "PASS")
        self.assertIn("mage off=", result.stdout)
        self.assertIn("healer off=", result.stdout)

    def test_fail(self):
        result = self.judge(trace(end=1000), trace(walk=3, far=True, end=1000))
        self.assertEqual(result.returncode, 1, result.stderr + result.stdout)
        self.boxes(result, "FAIL")

    def test_not_seen(self):
        result = self.judge(trace(turn=False, channels=False, legacy=True),
                            trace(turn=False, channels=False, legacy=True))
        self.assertEqual(result.returncode, 3, result.stderr + result.stdout)
        self.boxes(result, "NOT SEEN")

    def test_hazard_and_enemy_interrupt_do_not_fail(self):
        records = trace(walk=3)
        records.extend([
            dict(k="event", ev="reaction_step", t=200, a="mage", s="avoid aoe", s2="to -10 3 0"),
            dict(k="event", ev="channel_start", t=500, a="hunter", n=1510),
            dict(k="event", ev="channel_end", t=1000, a="hunter", n=1510, s="enemy"),
        ])
        result = self.judge(records, records)
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        self.boxes(result, "PASS")
        self.assertIn("off/volley start=1 end=1 good=0 short=0 enemy=1", result.stdout)

    def test_short_channel_after_pack_dies(self):
        records = trace(end=1500)
        for frame in records:
            if frame["k"] == "frame" and frame["t"] >= 1500:
                del frame["mobs"][1:]
        self.boxes(self.judge(records, records), "PASS")

    def test_stock_samples_show_unattributed_end(self):
        records = trace(channels=False, legacy=True)
        for frame in records:
            if frame["k"] == "frame" and 500 <= frame["t"] <= 2000:
                frame["bots"][1]["cs"] = 10
        result = self.judge(records, records)
        self.boxes(result, "NOT SEEN")
        self.assertIn("sample-start=1 sample-end=1", result.stdout)

    def test_missing_input(self):
        result = self.judge(None, trace(turn=False, channels=False, legacy=True))
        self.assertEqual(result.returncode, 3, result.stderr + result.stdout)
        self.assertIn("input unavailable", result.stderr)
        self.boxes(result, "NOT SEEN")


if __name__ == "__main__":
    unittest.main()
