import argparse
import csv
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sampler  # noqa: E402
import score  # noqa: E402

MEMBERS = ["Atank", "Ahealer", "Amage"]
BOSSES = ["Oggleflint", "Taragaman", "Jergosh", "Bazzalan"]


def write_csv(path, rows, members=MEMBERS, bosses=BOSSES):
    head = ["time_utc", "elapsed_s", "map", "tag"]
    for m in members:
        for f in ("x", "y", "z", "alive", "combat"):
            head.append(f"{m}_{f}")
    for b in bosses:
        head.append(f"{b}_alive")
    with open(path, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=head)
        w.writeheader()
        for r in rows:
            w.writerow(r)


def base_row(t, tank_x=10.0, tank_y=10.0, combat=0, alive=1, map_id=389, boss_alive=1):
    row = {"time_utc": "2026-12-03T00:00:00Z", "elapsed_s": t, "map": map_id, "tag": "test"}
    for m in MEMBERS:
        row.update({f"{m}_x": tank_x, f"{m}_y": tank_y, f"{m}_z": 0.0,
                    f"{m}_alive": alive, f"{m}_combat": combat})
    for b in BOSSES:
        row[f"{b}_alive"] = boss_alive
    return row


class SamplerParsers(unittest.TestCase):
    def test_parse_a_where(self):
        text = ("TortoiseBots: Atank level 16 map 389 at -12.5 33.25 -4.0, health 120/200, "
                "in combat, victim Oggleflint (health 90).")
        v = sampler.parse_a_where(text, "Atank")
        self.assertEqual(v, {"map": 389, "x": -12.5, "y": 33.25, "z": -4.0, "alive": 1, "combat": 1})
        dead = text.replace("120/200", "0/200").replace("in combat", "out of combat")
        v = sampler.parse_a_where(dead, "Atank")
        self.assertEqual((v["alive"], v["combat"]), (0, 0))
        self.assertIsNone(sampler.parse_a_where(text, "Other"))

    def test_parse_b_inspect(self):
        text = """BotId      : 4
Name       : Dungtank
State      : Combat
HP         : 321/900 (35%)
Position   : (-231.7, 2111.8, 76.9) map=33
InCombat   : True  Mounted: False  Indoors: True  PvP: False
"""
        v = sampler.parse_b_inspect(text, "Dungtank")
        self.assertEqual((v["map"], v["alive"], v["combat"]), (33, 1, 1))
        self.assertAlmostEqual(v["x"], -231.7)
        self.assertIsNone(sampler.parse_b_inspect(text, "Dungtank "))
        dead = text.replace("HP         : 321/900 (35%)", "HP         : 0/900 (0%)").replace("InCombat   : True", "InCombat   : False")
        v = sampler.parse_b_inspect(dead, "Dungtank")
        self.assertEqual((v["alive"], v["combat"]), (0, 0))

    def test_parse_boss_state(self):
        self.assertEqual(sampler.parse_boss_state("Boss state of encounter 0 is 3 (DONE)"), 0)
        self.assertEqual(sampler.parse_boss_state("Boss state of encounter 2 is 1 (IN_PROGRESS)"), 1)
        self.assertEqual(sampler.parse_boss_state("Boss state of encounter 2 is 0 (NOT_STARTED)"), 1)
        self.assertEqual(sampler.parse_boss_state("Character not found"), -1)

    def test_tables_and_header(self):
        self.assertEqual([b[0] for b in sampler.DUNGEONS["wc"]["bosses"]][:3], ["Anacondra", "Cobrahn", "Kresh"])
        self.assertEqual([b[0] for b in sampler.DUNGEONS["sfk"]["bosses"]][-1], "Arugal")
        head = sampler.make_header(MEMBERS, BOSSES)
        self.assertEqual(head[:5], ["time_utc", "elapsed_s", "map", "tag", "Atank_x"])
        self.assertEqual(head[-1], "Bazzalan_alive")


class Scorer(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()

    def tearDown(self):
        self.tmp.cleanup()

    def path(self, name):
        return os.path.join(self.tmp.name, name)

    def test_clear_time_and_per_minute(self):
        rows = [base_row(t) for t in range(0, 620, 20)]
        for r in rows:
            t = r["elapsed_s"]
            for b, kt in zip(BOSSES, (120, 240, 360, 480)):
                r[f"{b}_alive"] = 0 if t >= kt else 1
        p = self.path("run.csv")
        write_csv(p, rows)
        res = score.score(p, "rfc")
        self.assertEqual(res["bosses_killed"], 4)
        self.assertEqual(res["clear_time_s"], 480)
        self.assertEqual(res["deaths"], 0)
        self.assertEqual(res["wipes"], [])
        self.assertTrue(res["pauses"])       # stationary and out of combat from t=0
        self.assertIsNone(res["stop_flag"])  # a boss dies inside every 10 min window
        self.assertEqual(res["per_minute"][0], {"minute": 1, "killed": 0})
        self.assertEqual(res["per_minute"][1], {"minute": 2, "killed": 1})

    def test_deaths_and_wipe(self):
        rows = [base_row(t) for t in range(0, 400, 20)]
        for r in rows:
            t = r["elapsed_s"]
            if t == 200:
                r["Atank_alive"] = 0
            if t == 220:
                r["Atank_alive"] = 0
                r["Ahealer_alive"] = 0
                r["Amage_alive"] = 0
            if t == 240:
                r["Atank_alive"] = 0
                r["Ahealer_alive"] = 0
                r["Amage_alive"] = 0
        p = self.path("wipe.csv")
        write_csv(p, rows)
        res = score.score(p, "rfc")
        self.assertEqual(res["deaths"], 3)
        self.assertEqual(len(res["wipes"]), 1)
        self.assertEqual(res["wipes"][0]["deaths"], 3)

    def test_no_pause_while_in_combat(self):
        rows = [base_row(t, combat=1) for t in range(0, 400, 20)]
        p = self.path("combat.csv")
        write_csv(p, rows)
        res = score.score(p, "rfc")
        self.assertEqual(res["pauses"], [])
        self.assertIsNone(res["stop_flag"])

    def test_pause_place(self):
        rows = [base_row(t) for t in range(0, 400, 20)]
        for r in rows:
            if 100 <= r["elapsed_s"] <= 180:
                for m in MEMBERS:
                    r[f"{m}_x"], r[f"{m}_y"] = 55.0, -4.0
        p = self.path("pause.csv")
        write_csv(p, rows)
        res = score.score(p, "rfc")
        self.assertEqual(res["pauses"][0]["start"], 0)
        self.assertAlmostEqual(res["pauses"][0]["x"], 10.0)

    def test_stop_flag_ten_minutes(self):
        rows = [base_row(t) for t in range(0, 700, 20)]
        p = self.path("stop.csv")
        write_csv(p, rows)
        res = score.score(p, "rfc")
        self.assertIsNotNone(res["stop_flag"])
        self.assertAlmostEqual(res["stop_flag"]["t"], 600.0)


class ReviewFixes(unittest.TestCase):
    """Regression tests for the adversarial self-review findings."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()

    def tearDown(self):
        self.tmp.cleanup()

    def test_redirects_are_not_followed(self):
        # a 3xx reply must not be followed, or the Authorization header goes to another host
        self.assertIsNone(sampler._NoRedirect().redirect_request(
            None, None, 302, "Found", {}, "http://elsewhere.invalid/"))
        t = sampler.Transport("http://127.0.0.1:1/", "u", "p")
        self.assertTrue(any(isinstance(h, sampler._NoRedirect) for h in t._opener.handlers))

    def test_environment_proxy_is_not_used(self):
        old = os.environ.get("HTTP_PROXY")
        os.environ["HTTP_PROXY"] = "http://127.0.0.1:9/"
        try:
            t = sampler.Transport("http://127.0.0.1:1/", "u", "p")
        finally:
            if old is None:
                del os.environ["HTTP_PROXY"]
            else:
                os.environ["HTTP_PROXY"] = old
        # the environment proxy must not be installed in the opener
        self.assertFalse(any(type(h).__name__ == "ProxyHandler" for h in t._opener.handlers))

    def test_off_map_time_is_not_a_stop_or_pause(self):
        rows = [base_row(t) for t in range(0, 900, 20)]
        for r in rows:
            if r["elapsed_s"] >= 200:
                r["map"] = 0  # the tank has left the dungeon; these samples are not dungeon time
        p = os.path.join(self.tmp.name, "offmap.csv")
        write_csv(p, rows)
        res = score.score(p, "rfc")
        self.assertIsNone(res["stop_flag"])
        self.assertTrue(all(pz["end"] <= 200 for pz in res["pauses"]))

    def test_clear_is_the_last_death_not_the_last_table_entry(self):
        # kills in swapped order: the table's last boss (Bazzalan) dies before Jergosh
        kill_at = {"Oggleflint": 120, "Taragaman": 240, "Bazzalan": 360, "Jergosh": 480}
        rows = [base_row(t) for t in range(0, 620, 20)]
        for r in rows:
            for b, kt in kill_at.items():
                r[f"{b}_alive"] = 0 if r["elapsed_s"] >= kt else 1
        p = os.path.join(self.tmp.name, "swapped.csv")
        write_csv(p, rows)
        res = score.score(p, "rfc")
        self.assertTrue(res["cleared"])
        self.assertEqual(res["clear_time_s"], 480)

    def test_partial_run_has_no_clear_time(self):
        rows = [base_row(t) for t in range(0, 320, 20)]
        for r in rows:
            r["Oggleflint_alive"] = 0 if r["elapsed_s"] >= 100 else 1
        p = os.path.join(self.tmp.name, "partial.csv")
        write_csv(p, rows)
        res = score.score(p, "rfc")
        self.assertFalse(res["cleared"])
        self.assertIsNone(res["clear_time_s"])
        self.assertIsNone(res["clear_time_min"])
        self.assertEqual(res["bosses_killed"], 1)

    def test_endpoint_must_be_https_or_loopback(self):
        self.assertTrue(sampler.endpoint_ok("https://soap.example/"))
        self.assertTrue(sampler.endpoint_ok("http://127.0.0.1:7878/"))
        self.assertFalse(sampler.endpoint_ok("http://soap.example/"))
        self.assertFalse(sampler.endpoint_ok("ftp://127.0.0.1/"))

    def test_unusable_reply_is_a_failed_sample(self):
        class Silent:
            def command(self, cmd):
                return ""

        args = argparse.Namespace(side="a", dungeon="rfc", members="Atank,Ahealer,Amage",
                                  tank="Atank", tag="")
        _row, errors = sampler.sample(args, Silent(), 0.0)
        self.assertTrue(errors)

    def test_capture_without_the_dungeon_map_is_rejected(self):
        rows = [base_row(t) for t in range(0, 400, 20)]
        for r in rows:
            r["map"] = 1
        p = os.path.join(self.tmp.name, "othermap.csv")
        write_csv(p, rows)
        self.assertIn("error", score.score(p, "rfc"))

    def test_existing_out_file_is_refused(self):
        p = os.path.join(self.tmp.name, "run.csv")
        with open(p, "w", encoding="utf-8") as f:
            f.write("elapsed_s\n0\n")
        rc = sampler.main(["--side", "a", "--dungeon", "rfc", "--out", p,
                           "--members", "Atank,Ahealer,Amage", "--tank", "Atank"])
        self.assertEqual(rc, 2)
        with open(p, encoding="utf-8") as f:
            self.assertEqual(f.read(), "elapsed_s\n0\n")

    def test_failed_poll_keeps_last_known_state(self):
        rows = [{"_t": 0.0, "Atank_alive": 1}, {"_t": 20.0, "Atank_alive": -1},
                {"_t": 40.0, "Atank_alive": 0}]
        self.assertEqual(len(score.deaths_of(rows, ["Atank"], 0.0)), 1)

    def test_pause_survives_polling_jitter(self):
        rows = []
        for k in range(8):
            t = round(k * 20.1, 1)
            rows.append({"_t": t, "Atank_combat": 0, "Atank_alive": 1,
                         "Atank_x": 10.0, "Atank_y": 0.0, "Atank_z": 0.0})
        found = score.pauses(rows, "Atank")
        self.assertEqual(len(found), 1)
        self.assertAlmostEqual(found[0]["start"], 0.0)

    def test_wipe_slides_over_all_deaths(self):
        deaths = [{"t": t, "member": "m"} for t in (0.0, 25.0, 35.0, 45.0)]
        wp = score.wipes(deaths)
        self.assertEqual(len(wp), 1)
        self.assertEqual(len(wp[0]["events"]), 3)


if __name__ == "__main__":
    unittest.main()
