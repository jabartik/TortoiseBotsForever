"""Exercise the scenario CLI with a fake command program and a virtual clock."""
import contextlib
import io
import json
import shlex
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[1]
FAKE = """\
import os
import signal
import sys
from contextlib import nullcontext
from pathlib import Path

folder, mode = sys.argv[1:]
folder = Path(folder)
command = sys.stdin.read()
assert command.endswith('\\n') and command.count('\\n') == 1
command = command.strip()
with (folder / 'calls').open('a') as calls:
    print(command, file=calls)

def reply(kind, rows, end):
    print(kind + '-begin')
    for row in rows:
        print(row)
    print(f'{kind}-end count={len(rows)} records={len(rows)} {end}')

if command.startswith('.tb gearup '):
    reply('gearup', ['gearup bot=Testtank slot=0 result=kept'], 'refused=0')
elif command == '.tb arena group Testtank,Testdamage dummy 10':
    print('TortoiseBots: arena queued group bots=2 slot=3')
    with nullcontext(sys.stdout) if mode == 'stdout' else (folder / 'Server.log').open('a') as log:
        print('INFO [BENCH] group start bots=2 slot=3 secs=10', file=log)
        print('INFO [BENCH] result bot=Testtank outcome=done dmg=100 slot=3', file=log)
        if mode != 'missing':
            outcome = 'died' if mode == 'death' else 'done'
            damage = 199 if mode == 'low' else 200
            print(f'INFO [BENCH] result bot=Testdamage outcome={outcome} dmg={damage} slot=3', file=log)
        reason = 'bot-died' if mode == 'death' else 'done'
        if mode != 'late':
            print(f'INFO [BENCH] group end slot=3 reason={reason}', file=log)
elif command.startswith('.tb run '):
    _, _, verb, leader, *args = command.split()
    polls = (folder / 'calls').read_text().splitlines().count(f'.tb run status {leader}')
    if verb == 'start' and mode == 'refuse':
        print('error code=already-running cmd=run')
    elif verb == 'start' and mode.startswith('start-timeout'):
        if mode != 'start-timeout-empty':
            (folder / 'active').touch()
    elif verb == 'status' and mode.startswith('start-timeout') and not (folder / 'active').exists():
        print('error code=no-run cmd=run')
    elif verb == 'status' and mode == 'status-refused':
        print('error code=no-run cmd=run')
    elif verb == 'status' and mode == 'dead':
        sys.exit(7)
    elif verb == 'status' and (mode == 'unknown' or (mode in ('start-timeout-retry', 'status-lost') and polls == 1)
                               or (mode == 'status-lost-again' and polls in (1, 3))):
        print('unexpected reply')
    elif verb == 'stop' and (folder / 'done').exists():
        print('error code=not-running cmd=run msg=the%20run%20of%20Testtank%20has%20ended%20already%20%28done%29')
    elif verb == 'events':
        reply('run', ['event seq=1 kind=start why=plan'], f'verb=events lead={leader}')
    else:
        if verb == 'start' and mode == 'interrupt':
            os.kill(os.getppid(), signal.SIGINT)
        if verb == 'stop':
            state = 'stopped'
        elif verb == 'status' and (mode in ('normal', 'bad-run', 'late-run', 'status-lost')
                                   or (mode == 'status-lost-again' and polls == 4)):
            state = 'done'
            (folder / 'done').touch()
        elif verb == 'status' and mode == 'start-timeout-retry':
            state = 'paused'
        else:
            state = 'running'
        why = ' why=unexpected' if state == 'done' and mode == 'bad-run' else ''
        wipes = 1 if why else 0
        deaths = 2 if why else 0
        elapsed = 7 if mode == 'late-run' else 3 if state == 'done' else 0
        if verb == 'status' and mode.startswith('start-timeout'):
            elapsed = {'start-timeout-old': 18, 'start-timeout-retry': 32}.get(mode, 17)
        if verb == 'status' and mode == 'wrong-leader':
            leader += '-other'
        plan = 'other' if verb == 'status' and mode == 'wrong-plan' else 'ragefire_chasm'
        run_id = 10 if verb == 'status' and mode == 'other-run' else 9
        row = f'run lead={leader} plan={plan} run={run_id} state={state} wipes={wipes} pauses=0 deaths={deaths}'
        reply('run', [f'{row} elapsed={elapsed}{why}'], f'verb={verb}')
else:
    sys.exit('unexpected command')
"""


def dummy():
    return {
        "name": "dummy", "kind": "dummy", "bots": ["Testtank", "Testdamage"],
        "setup": [".tb gearup Testtank 16 tank"], "max_seconds": 60, "seconds": 10,
        "checks": {"roles": {"Testtank": "tank", "Testdamage": "dps"}, "min_damage": {"tank": 100, "dps": 200}},
    }


def run():
    return {
        "name": "first leg", "kind": "run", "bots": ["Testtank", "Testdamage"], "setup": [], "max_seconds": 31,
        "leader": "Testtank", "plan": "ragefire_chasm", "from": "leg tunnel", "until": "leg tunnel_end",
        "checks": {"wipes": 0, "pauses": 0, "deaths": 0},
    }


class ServerScenariosTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory(dir=ROOT, prefix="scenario-test-")
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.program = self.folder / "fake sender.py"
        self.program.write_text(FAKE, encoding="utf-8")
        self.scenarios = self.folder / "cases.json"
        self.log = self.folder / "Server.log"
        self.log.write_text("INFO [BENCH] result bot=Testdamage outcome=done dmg=999 slot=3\n", encoding="utf-8")

    def args(self, cases, mode):
        self.scenarios.write_text(json.dumps(cases), encoding="utf-8")
        sender = shlex.join([sys.executable, str(self.program), str(self.folder), mode])
        args = ["--scenarios", str(self.scenarios), "--send", sender, "--out", str(self.folder)]
        if mode != "stdout":
            args += ["--log", str(self.log)]
        return args

    def invoke(self, cases, mode="normal", only=None):
        sys.path.insert(0, str(ROOT / "tools"))
        try:
            import server_scenarios as runner
        finally:
            sys.path.pop(0)
        clock = [0]
        output = io.StringIO()
        self.status_calls = []
        run_program = subprocess.run

        def sleep(seconds):
            clock[0] += seconds
            if mode == "late" and clock[0] == 3:
                with self.log.open("a", encoding="utf-8") as log:
                    print("INFO [BENCH] group end slot=3 reason=done", file=log)

        def send_command(argv, *, input, timeout, **options):
            result = run_program(argv, input=input, timeout=timeout, **options)
            if input.startswith(".tb run start ") and mode.startswith("start-timeout"):
                clock[0] += timeout
                raise subprocess.TimeoutExpired(argv, timeout)
            if input.startswith(".tb run status "):
                self.status_calls.append((clock[0], timeout))
            return result

        args = self.args(cases, mode) + (["--only", only] if only is not None else [])
        with (patch.object(runner, "monotonic", lambda: clock[0]), patch.object(runner, "sleep", sleep),
              patch.object(runner.subprocess, "run", send_command)):
            with contextlib.redirect_stdout(output):
                code = runner.main(args)
        return code, output.getvalue(), clock[0]

    def calls(self):
        path = self.folder / "calls"
        return path.read_text(encoding="utf-8").splitlines() if path.exists() else []

    def summary(self):
        return json.loads((self.folder / "summary.json").read_text(encoding="utf-8"))["scenarios"]

    def test_both_kinds_pass(self):
        code, output, _ = self.invoke([dummy(), run()])
        self.assertEqual(code, 0, output)
        self.assertIn("SCENARIO dummy PASS", output)
        self.assertIn("SCENARIO first leg PASS", output)
        self.assertEqual([item["status"] for item in self.summary()], ["PASS", "PASS"])
        self.assertEqual(self.calls(), [
            ".tb gearup Testtank 16 tank", ".tb arena group Testtank,Testdamage dummy 10",
            ".tb run start Testtank ragefire_chasm from leg tunnel until leg tunnel_end",
            ".tb run status Testtank", ".tb run stop Testtank", ".tb run events Testtank",
        ])

    def test_damage_below_threshold(self):
        code, output, _ = self.invoke([dummy()], "low")
        self.assertEqual(code, 1, output)
        self.assertIn("CHECK Testdamage damage FAIL", output)
        self.assertIn("SCENARIO dummy FAIL", output)

    def test_missing_result_ignores_old_log_lines(self):
        code, output, _ = self.invoke([dummy()], "missing")
        self.assertEqual(code, 1, output)
        self.assertIn("CHECK Testdamage result FAIL", output)

    def test_death_fails(self):
        code, output, _ = self.invoke([dummy()], "death")
        self.assertEqual(code, 1, output)
        self.assertIn("CHECK deaths FAIL", output)

    def test_dummy_can_read_bench_records_from_stdout(self):
        code, output, _ = self.invoke([dummy()], "stdout")
        self.assertEqual(code, 0, output)

    def test_dummy_waits_until_group_end_after_time_limit(self):
        case = dummy()
        case["max_seconds"] = 2
        code, output, elapsed = self.invoke([case], "late")
        self.assertEqual(code, 1, output)
        self.assertEqual(elapsed, 3)
        self.assertIn("CHECK time limit FAIL", output)
        self.assertNotIn(".tb run stop", "\n".join(self.calls()))

    def test_run_checks_wipes_deaths_and_why(self):
        code, output, _ = self.invoke([run()], "bad-run")
        self.assertEqual(code, 1, output)
        for check in ("wipes", "deaths", "why"):
            self.assertIn(f"CHECK {check} FAIL", output)

    def test_refused_start_does_not_stop_someone_elses_run(self):
        code, output, _ = self.invoke([run()], "refuse")
        self.assertEqual(code, 3, output)
        self.assertIn("already-running", output)
        self.assertEqual(len(self.calls()), 1)

    def test_start_timeout_stops_recent_run(self):
        code, output, _ = self.invoke([run()], "start-timeout")
        self.assertEqual(code, 3, output)
        self.assertIn("command program timed out", output)
        self.assertIn("the run was stopped", output)
        self.assertEqual(self.calls()[1:], [".tb run status Testtank", ".tb run stop Testtank"])

    def test_start_timeout_without_run(self):
        code, output, _ = self.invoke([run()], "start-timeout-empty")
        self.assertEqual(code, 3, output)
        self.assertIn("no run was stopped", output)
        self.assertEqual(self.calls()[1:], [".tb run status Testtank"])

    def test_start_timeout_leaves_older_run_alone(self):
        code, output, _ = self.invoke([run()], "start-timeout-old")
        self.assertEqual(code, 3, output)
        self.assertIn("no run was stopped", output)
        self.assertEqual(self.calls()[1:], [".tb run status Testtank"])

    def test_start_timeout_retries_lost_status_before_deadline(self):
        code, output, _ = self.invoke([run()], "start-timeout-retry")
        self.assertEqual(code, 3, output)
        self.assertIn("the run was stopped", output)
        self.assertEqual(self.status_calls, [(15, 15), (30, 1)])
        self.assertEqual(self.calls()[-1], ".tb run stop Testtank")

    def test_lost_status_then_good_status_passes(self):
        code, output, _ = self.invoke([run()], "status-lost")
        self.assertEqual(code, 0, output)
        self.assertEqual(self.status_calls, [(15, 15), (30, 1)])

    def test_good_status_resets_failure_count(self):
        case = run()
        case["max_seconds"] = 61
        code, output, _ = self.invoke([case], "status-lost-again")
        self.assertEqual(code, 0, output)
        self.assertEqual(self.status_calls, [(15, 15), (30, 15), (45, 15), (60, 1)])

    def test_status_retry_needs_time_before_deadline(self):
        case = run()
        case["max_seconds"] = 30
        code, output, _ = self.invoke([case], "status-lost")
        self.assertEqual(code, 3, output)
        self.assertEqual(self.status_calls, [(15, 15)])
        self.assertEqual(self.calls()[-1], ".tb run stop Testtank")

    def test_status_refusal_or_wrong_run_does_not_retry(self):
        for mode in ("status-refused", "wrong-leader", "wrong-plan", "other-run"):
            with self.subTest(mode=mode):
                call_count = len(self.calls())
                code, output, _ = self.invoke([run()], mode)
                self.assertEqual(code, 3, output)
                self.assertEqual(self.status_calls, [(15, 15)])
                expected = [".tb run status Testtank"]
                if mode != "other-run":
                    expected.append(".tb run stop Testtank")
                self.assertEqual(self.calls()[call_count + 1:], expected)

    def test_dead_program_still_attempts_cleanup(self):
        code, output, _ = self.invoke([run()], "dead")
        self.assertEqual(code, 3, output)
        self.assertEqual(self.calls()[-1], ".tb run stop Testtank")

    def test_two_lost_status_replies_are_invalid_and_stop_run(self):
        code, output, _ = self.invoke([run()], "unknown")
        self.assertEqual(code, 3, output)
        self.assertEqual(self.status_calls, [(15, 15), (30, 1)])
        self.assertEqual(self.calls()[-1], ".tb run stop Testtank")

    def test_time_over_stops_run(self):
        code, output, elapsed = self.invoke([run()], "timeout")
        self.assertEqual(code, 1, output)
        self.assertEqual(elapsed, 31)
        self.assertIn("CHECK state FAIL", output)
        self.assertEqual(self.calls()[1:], [".tb run status Testtank"] * 3 + [
            ".tb run stop Testtank", ".tb run events Testtank",
        ])

    def test_deadline_checks_completion_before_the_first_regular_poll(self):
        case = run()
        case["max_seconds"] = 5
        code, output, elapsed = self.invoke([case])
        self.assertEqual(code, 0, output)
        self.assertEqual(elapsed, 5)

    def test_completion_after_deadline_fails(self):
        case = run()
        case["max_seconds"] = 5
        code, output, _ = self.invoke([case], "late-run")
        self.assertEqual(code, 1, output)
        self.assertIn("CHECK time limit FAIL", output)

    def test_interrupt_during_start_still_stops_confirmed_run(self):
        cli = [sys.executable, str(ROOT / "tools/server_scenarios.py")]
        result = subprocess.run(cli + self.args([run()], "interrupt"), capture_output=True, text=True, timeout=5)
        self.assertEqual(result.returncode, 3, result.stdout + result.stderr)
        self.assertIn("SCENARIO first leg INVALID", result.stdout)
        self.assertEqual(self.calls()[-1], ".tb run stop Testtank")

    def test_forbidden_setup_sends_nothing(self):
        for command in (".server shutdown 0", ".tb run stop Testtank", ".tb gearup Testtank\n.server shutdown 0"):
            with self.subTest(command=command):
                case = dummy()
                case["setup"].append(command)
                code, output, _ = self.invoke([case])
                self.assertEqual(code, 3, output)
                self.assertEqual(self.calls(), [])

    def test_only_runs_selected_scenario(self):
        code, output, _ = self.invoke([dummy(), run()], only="first leg")
        self.assertEqual(code, 0, output)
        self.assertEqual([item["name"] for item in self.summary()], ["first leg"])
        self.assertEqual(len(self.calls()), 4)


if __name__ == "__main__":
    unittest.main()
