"""Offline dungeon verdicts from short runs with made-up events and frames."""

import contextlib
import gzip
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
from urllib.parse import quote

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_verdict


START = "event seq=1 t=0 kind=start step=0 leg=0 why=example"
STEP = "event seq=2 t=1 kind=step step=1 leg=0 why=arrived"
DEATH = "event seq=3 t=2 kind=death step=1 leg=0 why="
DONE = "event seq=4 t=3 kind=done why=plan%20done"
STATUS = ("run lead=unused plan=example state=done step=3 steps=3 boss=123:dead "
          "deaths=1 member_deaths=1 wipes=0 pauses=0 elapsed=3 ev=4")
ROWS = {(0, 0): {"kind": "move"}, (0, 1): {"kind": "move"}, (0, 2): {"kind": "boss", "entry": 123}}
NEAREST = ("nearest of its units left: 634 0x000c 32.5 yd from the centre, 33.0 yd in 3D, "
           "5.7 yd above (outside the 32.0 yd band)")
SKIPPED = "pack skipped, not cleared: 8892, 8896 left alive"
EXTRA = "; 123 spawn 456 did not hold: not hostile"


def frames(change=None, times=range(0, 3001, 500), map_id=1, end=3000):
    records = [{"k": "header", "scope": "party", "map": map_id, "interval_ms": 500, "t": 0}]
    for t in times:
        bot = {"g": "0x1", "al": True, "x": 0, "y": 0, "z": 0}
        if change:
            bot.update(change(t))
        records.append({"k": "frame", "t": t, "bots": [bot]})
    records.append({"k": "end", "t": end, "counters": {}})
    return records


class RunVerdict(unittest.TestCase):
    def run_case(self, events=(START, STEP, DEATH, DONE), status=STATUS, trace=True, rows=ROWS, json_output=False):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            event_path = root / "events.txt"
            event_path.write_text("\n".join(events) + "\n", encoding="utf-8")
            args = [str(event_path)]
            if status is not None:
                status_path = root / "status.txt"
                status_path.write_text(status + "\n", encoding="utf-8")
                args += ["--status", str(status_path)]
            if trace:
                parts = [frames()] if trace is True else trace
                for i, records in enumerate(parts):
                    trace_path = root / ("move.jsonl" if i == 0 else f"move{i}.jsonl.gz")
                    opener = gzip.open if i else open
                    with opener(trace_path, "wt", encoding="utf-8") as handle:
                        for record in records:
                            print(json.dumps(record), file=handle)
                    args += ["--trace", str(trace_path)]
            if json_output:
                args += ["--json"]
            output = io.StringIO()
            with patch.object(run_verdict, "load_plan_migrations", return_value=("example", 1, rows, [])):
                with contextlib.redirect_stdout(output):
                    code = run_verdict.main(args)
            return code, output.getvalue()

    def assert_verdict(self, result, code, verdict):
        actual, output = result
        self.assertEqual(actual, code, output)
        self.assertTrue(output.splitlines()[-1].startswith(f"RUN-VERDICT {verdict} "), output)
        return output

    def test_clean_run_counts_deaths_once(self):
        output = self.assert_verdict(self.run_case(), 0, "PASS")
        self.assertEqual(output.splitlines()[-1], "RUN-VERDICT PASS plan=example steps=3 deaths=1 secs=3")
        self.assertEqual(output.splitlines()[-2], "6 PASS steps with enemies left")
        self.assertEqual(len(output.splitlines()), 7)

    def test_nearest_units_are_grouped_as_look_and_keep_the_run_passing(self):
        first = STEP.replace("arrived", quote("pack cleared; " + NEAREST + EXTRA))
        nearest = "nearest of its units left: 635 0x..0d 10.0 yd from the centre (other floor)"
        second = DEATH + quote(nearest + EXTRA)
        events = (START, first, second, DONE)
        output = self.assert_verdict(self.run_case(events=events), 0, "PASS")
        looks = [line for line in output.splitlines() if line.startswith("LOOK ")]
        reason = "2 notes: entry 634 32.5 yd (outside the 32.0 yd band); entry 635 10.0 yd (other floor)"
        self.assertEqual(looks, [f"LOOK t=1 step=1 reason={reason}"])
        code, output = self.run_case(events=events, json_output=True)
        self.assertEqual(code, 0)
        self.assertEqual(json.loads(output)["rules"][-1], {
            "number": 6, "name": "steps with enemies left", "verdict": "PASS",
            "places": [{"t": 1, "step": 1, "reason": "LOOK " + reason}],
        })

    def test_dead_pack_and_another_formation_do_not_get_a_look(self):
        for note in (NEAREST.replace("units left", "entries left, another formation's"),
                     "the row's own pack is dead (formation 0x0030); " + NEAREST):
            with self.subTest(note=note):
                event = STEP.replace("arrived", quote("pack cleared; " + note + EXTRA))
                output = self.assert_verdict(self.run_case(events=(START, event, DEATH, DONE)), 0, "PASS")
                self.assertNotIn("LOOK", output)

    def test_skipped_packs_fail_once_per_step_and_name_entries_and_times(self):
        first = STEP.replace("arrived", quote(SKIPPED + EXTRA))
        second = DEATH + quote("hold ended; pack skipped, not cleared: 8897 left alive" + EXTRA)
        output = self.assert_verdict(self.run_case(events=(START, first, second, DONE)), 1, "FAIL")
        failure = next(line for line in output.splitlines() if line.startswith("6 FAIL"))
        self.assertIn("t=1 step=1 reason=2 notes: " + SKIPPED, failure)
        self.assertIn("t=2: pack skipped, not cleared: 8897 left alive", failure)
        self.assertEqual(failure.count("step=1"), 1)
        self.assertNotIn("did not hold", failure)

    def test_pack_failure_still_shows_a_look_in_the_same_event(self):
        event = STEP.replace("arrived", quote(SKIPPED + "; " + NEAREST + EXTRA))
        output = self.assert_verdict(self.run_case(events=(START, event, DEATH, DONE)), 1, "FAIL")
        self.assertIn(f"6 FAIL steps with enemies left | t=1 step=1 reason={SKIPPED}\n", output)
        self.assertIn("LOOK t=1 step=1 reason=entry 634 32.5 yd (outside the 32.0 yd band)\n", output)

    def test_unreachable_pack_retry_fails(self):
        note = "pack at 1.0 -2.0 3.0 skipped, not cleared: still not reachable from this floor on its retry (no stand)"
        event = STEP.replace("arrived", quote(note + EXTRA))
        output = self.assert_verdict(self.run_case(events=(START, event, DEATH, DONE)), 1, "FAIL")
        self.assertIn(f"6 FAIL steps with enemies left | t=1 step=1 reason={note}\n", output)

    def test_deferred_pack_left_at_end_of_leg_fails(self):
        note = "the end of leg 2: the deferred pack of step 1 at 1.0 -2.0 3.0 was never within reach: skipped, not cleared"
        event = STEP.replace("arrived", quote("pack cleared; " + note + EXTRA))
        output = self.assert_verdict(self.run_case(events=(START, event, DEATH, DONE)), 1, "FAIL")
        self.assertIn(f"6 FAIL steps with enemies left | t=1 step=1 reason={note}\n", output)

    def test_deferred_packs_in_done_note_fail(self):
        for report in ("1 pack left alive", "2 packs left alive"):
            with self.subTest(report=report):
                note = report + " (deferred, not reachable from this floor): step 2 at 1.0 -2.0 3.0"
                if report.startswith("2"):
                    note += ", step 3 at 2.0 -3.0 4.0"
                done = DONE + quote(" (" + note + EXTRA + ")")
                output = self.assert_verdict(self.run_case(events=(START, STEP, DEATH, done)), 1, "FAIL")
                self.assertIn(f"6 FAIL steps with enemies left | t=3 step=- reason={note}\n", output)

    def test_out_of_reach_residue_lists_entries_as_look(self):
        note = "2 left within 32.0 yd out of the party's reach (8892 0x000c: unreachable, 8896 0x000d: unreachable)"
        event = STEP.replace("arrived", quote("pack cleared; " + note + EXTRA))
        output = self.assert_verdict(self.run_case(events=(START, event, DEATH, DONE)), 0, "PASS")
        self.assertIn(f"LOOK t=1 step=1 reason={note}\n", output)

    def test_unmatched_spawn_and_left_patroller_are_grouped_as_look(self):
        unmatched = "not-cleared: no member of the step matched a spawn of this map"
        patroller = "pack not cleared: left patroller 8892 0x000c alive 24.0 yd from the pull after 60 s"
        first = STEP.replace("arrived", quote(unmatched + EXTRA))
        second = DEATH + quote(patroller + EXTRA)
        output = self.assert_verdict(self.run_case(events=(START, first, second, DONE)), 0, "PASS")
        self.assertIn(f"LOOK t=1 step=1 reason=2 notes: {unmatched}; {patroller}\n", output)

    def test_one_unit_out_of_reach_after_three_pulls_is_look_but_two_fail(self):
        for n, code, verdict in ((1, 0, "PASS"), (2, 1, "FAIL")):
            with self.subTest(n=n):
                note = f"pack skipped, not cleared: {n} units out of reach after 3 pulls that killed nothing"
                event = STEP.replace("arrived", quote(note + EXTRA))
                output = self.assert_verdict(self.run_case(events=(START, event, DEATH, DONE)), code, verdict)
                prefix = "LOOK" if n == 1 else "6 FAIL steps with enemies left |"
                self.assertIn(f"{prefix} t=1 step=1 reason={note}\n", output)

    def test_boss_10435_walking_away_is_look_and_later_boss_step_still_counts(self):
        note = ("boss 10435 is alive at 1.0 -2.0 3.0, 32.0 yd from his spot (an instance search after 60 s), "
                "42.0 yd from the lead bot (2.0 yd above it): skipped, not cleared "
                "(he stays alive elsewhere after his wait)")
        event = STEP.replace("arrived", quote(note + EXTRA))
        rows = {**ROWS, (0, 0): {"kind": "boss", "entry": 10435}, (0, 2): {"kind": "boss", "entry": 10435}}
        for state, code, verdict in (("dead", 0, "PASS"), ("alive", 1, "FAIL"), ("waived", 1, "FAIL")):
            with self.subTest(state=state):
                waivers = "boss 10435 (step 1, waived: still alive)"
                if state == "waived":
                    waivers += ", boss 10435 (step 3, waived: still alive)"
                done = DONE + quote(" (boss skipped, not seen killed: " + waivers + ")")
                status = STATUS.replace("123:dead", f"10435:{'dead' if state == 'waived' else state}")
                output = self.assert_verdict(
                    self.run_case(events=(START, event, DEATH, done), status=status, rows=rows), code, verdict)
                self.assertIn(f"LOOK t=1 step=1 reason={note}\n", output)
                self.assertIn("6 PASS steps with enemies left\n", output)
                if code:
                    self.assertIn(f"4 FAIL bosses | t=3 step=2 reason=boss 10435 {state}\n", output)

    def test_enemy_failures_count_omitted_steps(self):
        events = [run_verdict.Event(i + 1, i, "step", i, SKIPPED) for i in range(5)]
        events.append(run_verdict.Event(6, 5, "step", 4, SKIPPED))
        result = run_verdict.enemies_left(events, [])
        self.assertEqual([p["step"] for p in result["places"]], [0, 1, 2])
        self.assertIn("2 more failing steps", result["places"][-1]["reason"])

    def test_plan_allowed_stand_pull_skip_is_look(self):
        note = ("the tank has no ranged pull for a stand pull: skipped, not cleared "
                "(the plan marks him out of reach)")
        event = STEP.replace("arrived", quote(note + EXTRA))
        output = self.assert_verdict(self.run_case(events=(START, event, DEATH, DONE)), 0, "PASS")
        self.assertIn(f"LOOK t=1 step=1 reason={note}\n", output)

    def test_shared_pack_left_alive_fails(self):
        note = ("shared pack not cleared: stand pull: 8892 0x000c cannot be shot from the stand (out of shot); "
                ".bot run resume waits another lap at the stand for it, or .bot run skip, 34.5 yd from the lead")
        event = STEP.replace("arrived", quote(note + EXTRA))
        output = self.assert_verdict(self.run_case(events=(START, event, DEATH, DONE)), 1, "FAIL")
        self.assertIn(f"6 FAIL steps with enemies left | t=1 step=1 reason={note}\n", output)

    def test_fight_record_left_alive_lists_entries_as_look(self):
        note = ("its fight record left alive: 8892 0x000c last 14% (fled; let go after 12 s: the map does not find it), "
                "8896 0x000d 42% (out of the party's reach at the water's surface (released))")
        event = STEP.replace("arrived", quote("pack cleared; " + note + EXTRA))
        output = self.assert_verdict(self.run_case(events=(START, event, DEATH, DONE)), 0, "PASS")
        self.assertIn(f"LOOK t=1 step=1 reason={note}\n", output)

    def test_unknown_step_reasons_get_look(self):
        for note in ("the group was not cleared", "a guard was left alive", "the row was skipped"):
            with self.subTest(note=note):
                event = STEP.replace("arrived", quote(note))
                output = self.assert_verdict(self.run_case(events=(START, event, DEATH + quote(note), DONE)),
                                             0, "PASS")
                looks = [line for line in output.splitlines() if line.startswith("LOOK ")]
                self.assertEqual(looks, [f"LOOK t=1 step=1 reason=unknown text: {note}"])

    def test_not_cleared_marker_is_not_a_second_pack_report_or_a_jump_transition(self):
        skipped = DEATH.replace("kind=death", "kind=step").replace("step=1", "step=2")
        skipped += quote("not-cleared: its shared spawn 8892 was alive when the row ended")
        trace = [frames(lambda t: {"z": 7 if t >= 2000 else 0})]
        rows = {**ROWS, (0, 1): {"kind": "ride"}}
        output = self.assert_verdict(self.run_case(events=(START, STEP, skipped, DONE), trace=trace, rows=rows),
                                     0, "PASS")
        self.assertIn("explained by ride", output)
        self.assertIn("6 PASS steps with enemies left\n", output)
        self.assertNotIn("LOOK", output)

    def test_placed_start_and_until_stop_fail_rule_one(self):
        output = self.assert_verdict(self.run_case(events=(START.replace("step=0", "step=1"), STEP, DEATH, DONE)),
                                     1, "FAIL")
        self.assertIn("1 FAIL", output)
        early = DONE.replace("why=plan%20done", "step=2 why=stopped%20before%20step%203%20%28until%20step%203%29")
        output = self.assert_verdict(self.run_case(events=(START, STEP, DEATH, early)), 1, "FAIL")
        self.assertIn("t=3 step=2", output)
        self.assertIn("stopped before step 3 (until step 3)", output)

    def test_wipe_or_pause_fails_rule_two(self):
        for kind in ("wipe", "pause"):
            with self.subTest(kind=kind):
                event = DEATH.replace("kind=death", f"kind={kind}")
                output = self.assert_verdict(self.run_case(events=(START, STEP, event, DONE)), 1, "FAIL")
                self.assertIn("2 FAIL", output)
                self.assertIn(f"t=2 step=1 reason={kind}", output)

    def test_help_or_skip_fails_rule_three(self):
        for kind in ("bring", "member-floor-rescue", "door-walked-through", "self-recover", "help", "wipe-return",
                     "move-skip", "rescue-teleport", "place-unstick", "ride-place", "catch-up"):
            with self.subTest(kind=kind):
                event = DEATH.replace("kind=death", f"kind={kind}")
                output = self.assert_verdict(self.run_case(events=(START, STEP, event, DONE)), 1, "FAIL")
                self.assertIn("3 FAIL", output)
                self.assertIn(f"t=2 step=1 reason={kind}", output)
        output = self.assert_verdict(self.run_case(status=STATUS + " skips=1"), 1, "FAIL")
        self.assertIn("t=3 step=3 reason=skips=1", output)

    def test_unknown_event_kind_leaves_help_unseen(self):
        for kind in ("new-kind", "skip", "replan"):
            with self.subTest(kind=kind):
                event = DEATH.replace("kind=death", f"kind={kind}")
                output = self.assert_verdict(self.run_case(events=(START, STEP, event, DONE)), 3, "INCOMPLETE")
                self.assertIn(f"3 NOT SEEN help and skips | t=2 step=1 reason=unknown event kind {kind}", output)
        event = DEATH.replace("kind=death", "kind=zero-match")
        self.assert_verdict(self.run_case(events=(START, STEP, event, DONE)), 0, "PASS")

    def test_rest_walk_stop_refused_is_informational(self):
        event = "event seq=3 t=2 kind=rest-walk-stop-refused step=1 leg=0 why=tries%3D5"
        self.assert_verdict(self.run_case(events=(START, STEP, event, DONE)), 0, "PASS")

    def test_door_open_given_up_is_informational(self):
        event = DEATH.replace("kind=death", "kind=door-open-given-up")
        output = self.assert_verdict(self.run_case(events=(START, STEP, event, DONE)), 0, "PASS")
        self.assertIn("3 PASS help and skips", output)

    def test_portal_bring_needs_a_crossing_on_its_step(self):
        portal = DEATH.replace("kind=death", "kind=portal-bring")
        events = (START, STEP, portal, DONE)
        output = self.assert_verdict(self.run_case(events=events), 1, "FAIL")
        self.assertIn("3 FAIL", output)
        rows = {**ROWS, (0, 1): {"kind": "portal"}}
        trace = [frames(lambda t: {"z": 7 if t >= 2000 else 0})]
        self.assert_verdict(self.run_case(events=events, rows=rows, trace=trace), 0, "PASS")

    def test_revive_teleport_fails_only_when_it_put_the_bot_beside_the_lead(self):
        teleport = DEATH.replace("kind=death", "kind=revive-teleport")
        for reason in ("put beside the lead", "sample is put beside the lead", "teleport refused (unreachable)",
                       "teleport held back, the party is in combat"):
            with self.subTest(reason=reason):
                moved = "put beside" in reason
                events = (START, STEP, teleport + reason.replace(" ", "%20"), DONE)
                self.assert_verdict(self.run_case(events=events), 1 if moved else 0, "FAIL" if moved else "PASS")

    def test_revive_only_fails_when_the_run_teleports_a_member(self):
        revive = DEATH.replace("kind=death", "kind=revive")
        for reason in ("teleported dead to the lead bot", "raised by the teleport beside the lead",
                       "ghost teleported to the instance entrance"):
            with self.subTest(reason=reason):
                event = revive + reason.replace(" ", "%20")
                output = self.assert_verdict(self.run_case(events=(START, STEP, event, DONE)), 1, "FAIL")
                self.assertIn(f"3 FAIL help and skips | t=2 step=1 reason=revive: {reason}", output)
        self.assert_verdict(self.run_case(events=(START, STEP, revive + "revive%20ordered", DONE)), 0, "PASS")

    def test_combat_drop_notes_only_units_the_party_cannot_kill(self):
        drop = DEATH.replace("kind=death", "kind=combat-drop")
        unattackable = "entry 10000 (cannot be attacked)"
        held = "entry 4444 (held at low health)"
        left_alone = "entry 4444 (left alone)"
        for units, expected in ((f"{held}, {unattackable}", "PASS"), (held, "PASS"),
                                (unattackable, "PASS"), (f"{unattackable}, entry 123 (attackable)", "FAIL"),
                                (left_alone, "FAIL"), (f"{unattackable}, {left_alone}", "FAIL"),
                                (f"entry 123, {held}", "FAIL"), ("the units the group cannot finish", "FAIL")):
            with self.subTest(units=units):
                reason = f"the party's combat with {units} is dropped (the run goes on)"
                event = drop + quote(reason)
                output = self.assert_verdict(self.run_case(events=(START, STEP, event, DONE)),
                                              int(expected == "FAIL"), expected)
                self.assertIn(f"3 {expected} help and skips | t=2 step=1 reason=combat-drop: {reason}", output)
        for event in (drop, drop.replace("kind=combat-drop", "kind=far-combat-dropped")):
            output = self.assert_verdict(self.run_case(events=(START, STEP, event, DONE)), 1, "FAIL")
            self.assertIn("3 FAIL", output)
        compact = drop + quote("10000 (cannot be attacked)")
        self.assert_verdict(self.run_case(events=(START, STEP, compact, DONE)), 0, "PASS")

    def test_two_tank_deaths_must_be_on_the_same_step(self):
        death = DEATH + "sample%20killed%20by%20unknown"
        again = death.replace("seq=3", "seq=4")
        end = DONE.replace("seq=4", "seq=5")
        status = STATUS.replace("lead=unused", "lead=sample").replace("ev=4", "ev=5")
        output = self.assert_verdict(self.run_case(events=(START, STEP, death, again, end), status=status), 1, "FAIL")
        self.assertIn("2 FAIL", output)
        self.assertIn("tank died twice at this step", output)
        self.assertIn("deaths=2", output.splitlines()[-1])
        events = (START, STEP, death, again.replace("step=1", "step=2"), end)
        output = self.assert_verdict(self.run_case(events=events, status=status), 0, "PASS")
        self.assertIn("tank deaths=2", output)

    def test_lead_dead_note_does_not_duplicate_the_member_death(self):
        death = DEATH + "sample%20killed%20by%20unknown"
        notice = "event seq=4 t=3 kind=lead-dead step=1 why=the%20lead%20bot%20sample%20has%20been%20dead%20for%201%20s"
        status = STATUS.replace("lead=unused", "lead=sample").replace("ev=4", "ev=5")
        for step in (1, 2):
            with self.subTest(step=step):
                events = (START, STEP, death, notice.replace("step=1", f"step={step}"), DONE.replace("seq=4", "seq=5"))
                output = self.assert_verdict(self.run_case(events=events, status=status), 0, "PASS")
                self.assertIn("tank deaths=1, lead-dead notices=1", output)

    def test_traced_tank_deaths_use_a_trace_from_the_plan_map(self):
        death = DEATH + "sample%20killed%20by%20unknown"
        events = (START, STEP, death, death.replace("seq=3", "seq=4"), DONE.replace("seq=4", "seq=5"))
        status = STATUS.replace("ev=4", "ev=5")
        trace = frames()
        trace.insert(1, {"k": "party", "g": "0x1", "name": "sample", "role": "tank"})
        output = self.assert_verdict(self.run_case(events=events, status=status, trace=[trace]), 1, "FAIL")
        self.assertIn("2 FAIL", output)
        trace[0]["map"] = 2
        output = self.assert_verdict(self.run_case(events=events, status=status, trace=[trace]), 3, "INCOMPLETE")
        self.assertIn("2 PASS", output)

    def test_living_or_unread_boss_fails_rule_four(self):
        for boss in ("123:alive", ""):
            with self.subTest(boss=boss):
                output = self.assert_verdict(self.run_case(status=STATUS.replace("123:dead", boss)), 1, "FAIL")
                self.assertIn("4 FAIL", output)
                self.assertIn("t=3 step=2 reason=boss 123", output)

    def test_only_a_boss_waived_by_its_plan_row_is_optional(self):
        rows = {**ROWS, (0, 0): {"kind": "boss", "entry": 456, "flags": 4096}}
        output = self.assert_verdict(self.run_case(rows=rows), 0, "PASS")
        self.assertIn("optional boss 456", output)

    def test_done_note_waiver_fails_even_if_status_says_dead(self):
        done = DONE + "%20%28boss%20skipped%2C%20not%20seen%20killed%3A%20boss%20123%20%28step%203%2C%20waived%29%29"
        events = (START, STEP, DEATH, done)
        output = self.assert_verdict(self.run_case(events=events), 1, "FAIL")
        self.assertIn("boss 123 waived", output)
        rows = {**ROWS, (0, 2): {"kind": "boss", "entry": 123, "flags": 4096}}
        output = self.assert_verdict(self.run_case(events=events, rows=rows), 0, "PASS")
        self.assertIn("optional boss 123 waived", output)

    def test_plan_without_boss_rows_has_incomplete_boss_proof(self):
        rows = {**ROWS, (0, 2): {"kind": "hold", "entry": 1}}
        output = self.assert_verdict(self.run_case(rows=rows), 3, "INCOMPLETE")
        self.assertIn("shipped plan has no boss rows", output)

    def test_plan_can_explicitly_leave_an_unavailable_summon(self):
        rows = {**ROWS, (0, 0): {"kind": "boss", "entry": 456,
                                "comment": "boss cannot be summoned here, so the run waits and goes on"}}
        output = self.assert_verdict(self.run_case(rows=rows), 0, "PASS")
        self.assertIn("optional boss 456", output)

    def test_plan_waiver_for_an_absent_boss_does_not_cover_a_living_boss(self):
        rows = {**ROWS, (0, 2): {"kind": "boss", "entry": 123, "comment": "waived when absent after 30 s"}}
        done = DONE + "%20%28boss%20123%20%28step%203%2C%20waived%3A%20"
        for why, code, verdict in (("not%20found", 0, "PASS"), ("still%20alive", 1, "FAIL")):
            with self.subTest(why=why):
                events = (START, STEP, DEATH, done + why + "%29%29")
                self.assert_verdict(self.run_case(events=events, rows=rows), code, verdict)

    def test_jump_fails_rule_five_unless_the_step_explains_it(self):
        for kind in ("move", "move_direct", "move_hop_exact", "ride", "lift"):
            with self.subTest(kind=kind):
                rows = {**ROWS, (0, 1): {"kind": kind}}
                trace = [frames(lambda t: {"z": 7 if t >= 2000 else 0})]
                explained = kind in ("move_hop_exact", "ride", "lift")
                output = self.assert_verdict(self.run_case(trace=trace, rows=rows),
                                              0 if explained else 1, "PASS" if explained else "FAIL")
                if explained:
                    self.assertIn("explained", output)
                else:
                    self.assertIn("5 FAIL", output)
                self.assertIn("t=2 step=1", output)

    def test_jump_can_finish_the_marked_hop_step(self):
        rows = {**ROWS, (0, 0): {"kind": "move_hop_exact"}}
        trace = [frames(lambda t: {"x": 13 if t >= 1000 else 0})]
        output = self.assert_verdict(self.run_case(trace=trace, rows=rows), 0, "PASS")
        self.assertIn("t=1 step=0", output)

    def test_ride_placement_fails_even_when_the_step_explains_the_jump(self):
        trace = frames(lambda t: {"z": 7 if t >= 2000 else 0})
        ride = "event seq=3 t=2 kind=ride-place step=1 leg=0 why=sample%20from%200%200%200%20to%200%200%207"
        rows = {**ROWS, (0, 1): {"kind": "ride"}}
        output = self.assert_verdict(self.run_case(events=(START, STEP, ride, DONE), trace=[trace], rows=rows),
                                     1, "FAIL")
        self.assertIn("3 FAIL", output)
        self.assertIn("5 PASS", output)
        self.assertIn("explained by ride", output)

    def test_wrong_map_or_overlong_trace_is_not_evidence(self):
        jump = lambda t: {"z": 7 if t >= 2000 else 0}
        for trace, reason in ((frames(jump, map_id=2), "trace map 2 differs from plan map 1"),
                              (frames(jump, times=range(0, 60001, 500), end=60000), "trace is longer than the run"),
                              (frames(jump, end=60000), "trace is longer than the run")):
            with self.subTest(reason=reason, frames=len(trace)):
                output = self.assert_verdict(self.run_case(trace=[trace]), 3, "INCOMPLETE")
                self.assertIn("5 NOT SEEN", output)
                self.assertIn(reason, output)

    def test_trace_without_a_map_is_not_evidence(self):
        trace = frames(lambda t: {"z": 7 if t >= 2000 else 0})
        del trace[0]["map"]
        for records in (trace, trace[1:]):
            with self.subTest(header=records[0]["k"] == "header"):
                output = self.assert_verdict(self.run_case(trace=[records]), 3, "INCOMPLETE")
                self.assertIn("5 NOT SEEN jumps | t=- step=- reason=trace map missing or invalid", output)

    def test_window_compares_samples_up_to_one_and_a_half_seconds_apart(self):
        trace = [frames(lambda t: {"x": 5 * max(0, t - 1000) / 500})]
        output = self.assert_verdict(self.run_case(trace=trace), 1, "FAIL")
        self.assertIn("t=2.5 step=1", output)

    def test_ramp_to_row_point_is_walked(self):
        positions = [(-295.0, 2304.0, 84.2), (-292.3, 2305.0, 86.3),
                     (-289.6, 2304.0, 88.4), (-287.0, 2305.0, 90.6)]
        trace = frames(lambda t: dict(zip("xyz", positions[min(t // 500, 3)])))
        output = self.assert_verdict(self.run_case(trace=[trace]), 0, "PASS")
        self.assertIn("5 PASS jumps\n", output)

    def test_forty_five_degree_ramp_at_run_speed_is_walked(self):
        trace = frames(lambda t: dict.fromkeys("xz", min(t, 1500) * 7 / (1000 * 2**0.5)))
        output = self.assert_verdict(self.run_case(trace=[trace]), 0, "PASS")
        self.assertIn("5 PASS jumps\n", output)

    def test_boosted_steep_climb_is_a_jump_with_or_without_run_speed(self):
        for extra in ({}, {"run_speed": 9}):
            with self.subTest(extra=extra):
                trace = frames(lambda t: {"x": 5 * min(t, 1500) / 1500, "z": 11 * min(t, 1500) / 1500,
                                          "speed_boost": True, **extra}, times=(0, 500, 750, 1500, 2000, 2500, 3000))
                output = self.assert_verdict(self.run_case(trace=[trace]), 1, "FAIL")
                self.assertIn("jump 5.0 yd flat, +11.0 yd up in 1.5 s", output)

    def test_walk_requires_a_gentle_slope_for_each_pair_and_the_whole_window(self):
        for positions in ([(0, 0), (2, 3), (5, 5), (8, 8)], [(0, 0), (3, 3), (6, 6), (3, 9)]):
            with self.subTest(positions=positions):
                trace = frames(lambda t: {**dict(zip("xz", positions[min(t // 500, 3)])),
                                          "speed_boost": True, "run_speed": 10})
                output = self.assert_verdict(self.run_case(trace=[trace]), 1, "FAIL")
                self.assertIn("5 FAIL jumps | t=1.5", output)

    def test_blinks_and_falls_keep_the_existing_jump_thresholds(self):
        for x, z, expected in ((20, 0, "FAIL"), (9, 0, "PASS"), (0, 9, "FAIL"),
                               (0, -20, "PASS"), (13, -20, "FAIL")):
            with self.subTest(x=x, z=z):
                trace = frames(lambda t: {"x": x if t >= 2000 else 0, "z": z if t >= 2000 else 0})
                output = self.assert_verdict(self.run_case(trace=[trace]), int(expected == "FAIL"), expected)
                self.assertIn(f"5 {expected} jumps", output)

    def test_mount_speed_boost_explains_only_walked_windows(self):
        for boost, times, expected in ((True, range(0, 3001, 500), "PASS"),
                                       (False, range(0, 3001, 500), "FAIL"),
                                       (True, (0, 1500, 3000), "FAIL")):
            with self.subTest(boost=boost, times=times):
                trace = frames(lambda t: {"x": min(t, 1500) / 100, "speed_boost": boost}, times=times)
                output = self.assert_verdict(self.run_case(trace=[trace]), int(expected == "FAIL"), expected)
                self.assertIn(f"5 {expected} jumps", output)

    def test_recorded_run_speed_overrides_the_old_boost_limit(self):
        for run_speed, yards, expected in ((14, 21, "PASS"), (8, 15, "FAIL")):
            with self.subTest(run_speed=run_speed):
                trace = frames(lambda t: {"x": yards * min(t, 1500) / 1500,
                                          "speed_boost": True, "run_speed": run_speed})
                output = self.assert_verdict(self.run_case(trace=[trace]), int(expected == "FAIL"), expected)
                self.assertIn(f"5 {expected} jumps", output)

    def test_bad_run_speed_leaves_movement_unverified(self):
        for speed in (0, -1, float("nan"), float("inf"), None, "bad", True):
            with self.subTest(speed=speed):
                trace = frames(lambda _: {"run_speed": speed, "speed_boost": True})
                output = self.assert_verdict(self.run_case(trace=[trace]), 3, "INCOMPLETE")
                self.assertIn("5 NOT SEEN jumps", output)
                self.assertIn("reason=bad run speed", output)

    def test_jump_uses_the_known_plan_row_even_with_an_event_gap(self):
        trace = frames(lambda t: {"x": 20 if t >= 2000 else 0})
        for kind, expected in (("move", "FAIL"), ("ride", "PASS")):
            with self.subTest(kind=kind):
                rows = {**ROWS, (0, 1): {"kind": kind}}
                code, output = self.run_case(events=(START, STEP, DONE), rows=rows, trace=[trace])
                self.assertEqual(code, 1 if expected == "FAIL" else 3, output)
                self.assertIn(f"5 {expected} jumps", output)

    def test_jump_without_a_matching_plan_row_says_which_step_is_missing(self):
        trace = frames(lambda t: {"x": 20 if t >= 2000 else 0})
        step = STEP.replace("step=1", "step=9")
        result = self.run_case(events=(START, step, DEATH, DONE), trace=[trace])
        output = self.assert_verdict(result, 3, "INCOMPLETE")
        self.assertIn("step=9 reason=jump 20.0 yd flat, +0.0 yd up in 1.5 s, step 9 is outside the shipped plan", output)

    def test_jumps_include_dead_bots_and_transitions_into_or_out_of_death(self):
        for alive in (lambda t: False, lambda t: t != 1500, lambda t: t < 2000):
            with self.subTest(alive_at_jump=alive(2000), alive_before_jump=alive(1500)):
                trace = [frames(lambda t: {"x": 40 if t >= 2000 else 0, "al": alive(t)})]
                output = self.assert_verdict(self.run_case(trace=trace), 1, "FAIL")
                self.assertIn("5 FAIL", output)
                self.assertIn("t=2 step=1", output)

    def test_only_the_walk_of_a_released_ghost_is_exempt(self):
        walk = frames(lambda t: {"x": min(t, 2500) / 100, "al": False, "ghost": True,
                                 "ghost_speed": 10, "mv": 0 < t < 2500})
        self.assert_verdict(self.run_case(trace=[walk]), 0, "PASS")
        for ghost, moving in ((True, False), (False, True), (True, True)):
            with self.subTest(ghost=ghost, moving=moving):
                jump = frames(lambda t: {"z": 7 if t >= 2000 else 0, "al": False, "ghost": ghost,
                                         "ghost_speed": 10, "mv": moving})
                output = self.assert_verdict(self.run_case(trace=[jump]), 1, "FAIL")
                self.assertIn("5 FAIL", output)

    def test_missing_status_and_short_trace_leave_only_the_affected_rules_unseen(self):
        output = self.assert_verdict(self.run_case(status=None, trace=[frames(times=(0, 500))]), 3, "INCOMPLETE")
        self.assertIn("1 PASS", output)
        self.assertIn("2 PASS", output)
        for rule in (3, 4, 5):
            self.assertIn(f"{rule} NOT SEEN", output)
        last = output.splitlines()[-1]
        self.assertIn("not_seen=3(complete events and final --status), 4(shipped --plan and final --status),", last)
        self.assertIn("5(party --trace with AiPlayerbot.RunTrace.Enabled and matching events and --plan)", last)

    def test_ring_that_lost_its_start_and_missing_status_or_trace(self):
        output = self.assert_verdict(self.run_case(events=(STEP, DEATH, DONE), status=None, trace=False),
                                      3, "INCOMPLETE")
        for rule in range(1, 6):
            self.assertIn(f"{rule} NOT SEEN", output)

    def test_internal_sequence_gap_and_missing_tail(self):
        output = self.assert_verdict(self.run_case(events=(START, DEATH, DONE)), 3, "INCOMPLETE")
        self.assertIn("2 NOT SEEN", output)
        self.assertIn("3 NOT SEEN", output)
        output = self.assert_verdict(self.run_case(status=STATUS.replace("ev=4", "ev=5")), 3, "INCOMPLETE")
        self.assertIn("3 NOT SEEN", output)

    def test_status_requires_final_state_event_number_and_matching_elapsed(self):
        for field in (" ev=4", " state=done", " elapsed=3"):
            with self.subTest(field=field):
                output = self.assert_verdict(self.run_case(status=STATUS.replace(field, "")), 3, "INCOMPLETE")
                self.assertIn("3 NOT SEEN", output)
                self.assertIn("4 NOT SEEN", output)
        self.assert_verdict(self.run_case(status=STATUS.replace("elapsed=3", "elapsed=9999")), 3, "INCOMPLETE")

    def test_damaged_line_cannot_hide_an_event(self):
        damaged = "event seq=5 t=4 ki"
        output = self.assert_verdict(self.run_case(events=(START, STEP, DEATH, DONE, damaged)), 3, "INCOMPLETE")
        self.assertIn("damaged event", output)
        self.assert_verdict(self.run_case(events=(START, "event seq=2 t=1 ki", STEP, DEATH, DONE)), 0, "PASS")

    def test_two_runs_with_continuing_sequence_do_not_pass(self):
        stop = STEP.replace("kind=step", "kind=stop")
        restart = START.replace("seq=1 t=0", "seq=3 t=2").replace("step=0", "step=2")
        output = self.assert_verdict(self.run_case(events=(START, stop, restart, DONE)), 1, "FAIL")
        self.assertIn("1 FAIL", output)
        self.assertIn("multiple start events", output)

    def test_overlapping_reads_with_clock_and_old_print_form(self):
        events = ("run-begin", "12:00:03 " + DONE, DEATH, "run-end last=4",
                  "12:00:00 " + START, "#2 t=1 step step=1 leg=0 why=arrived at point", STEP, DEATH, DONE)
        output = self.assert_verdict(self.run_case(events=events), 0, "PASS")
        self.assertIn("deaths=1", output.splitlines()[-1])
        old_help = "12:00:02 #3 t=2 help step=1 leg=0 why=manual help at point"
        output = self.assert_verdict(self.run_case(events=(START, STEP, old_help, DONE)), 1, "FAIL")
        self.assertIn("manual help at point", output)

    def test_json_and_gzip(self):
        records = frames()
        result, output = self.run_case(trace=[records[:4], records[3:]], json_output=True)
        self.assertEqual(result, 0)
        report = json.loads(output)
        self.assertEqual(report["verdict"], "PASS")
        self.assertEqual(report["deaths"], 1)
        self.assertEqual([rule["number"] for rule in report["rules"]], list(range(1, 7)))


if __name__ == "__main__":
    unittest.main()
