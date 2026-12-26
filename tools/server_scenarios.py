#!/usr/bin/env python3
"""Run bot scenarios through a caller-provided command program."""
import argparse
import json
import re
import shlex
import signal
import subprocess
import sys
from contextlib import contextmanager, nullcontext
from itertools import chain
from pathlib import Path
from time import monotonic, sleep
from urllib.parse import unquote


POLL_SECONDS = 15
SEND_TIMEOUT = 15
BENCH_STAGING_SECONDS = 35
RUN_STATES = {"running", "paused", "done", "stopped"}
SETUP_RECORDS = {
    "gearup": {"gearup": ("result", {"equipped", "kept", "none"})},
    "party": {"party": ("member", None), "party-join": ("status", {"joined"})},
    "role": {"role": ("status", {"queued", "stored"})},
    "tele": {"tele": ("status", {"started"})},
}


class Invalid(Exception):
    pass


class Refused(Invalid):
    def __init__(self, fields):
        self.fields = fields
        super().__init__(f"server refused the command ({fields['code']})")


class WrongRun(Invalid):
    pass


def require(condition, message):
    if not condition:
        raise Invalid(message)


def integer(value, label, minimum=0):
    require(type(value) is int and value >= minimum, f"{label} must be an integer of at least {minimum}")
    return value


def validate(case):
    bots = case.get("bots")
    require(isinstance(bots, list) and bots and all(isinstance(bot, str) and re.fullmatch(r"[\w-]+", bot) for bot in bots),
            "bots must be a list of names")
    require(len({bot.casefold() for bot in bots}) == len(bots), "bot names must be distinct")
    setup = case.get("setup")
    require(isinstance(setup, list), "setup must be a list of commands")
    for command in setup:
        require(isinstance(command, str) and command.isprintable() and ";" not in command
                and re.match(r"^\.tb [a-z]+ +\S", command)
                and command.split()[1] in SETUP_RECORDS, "forbidden setup command")
    integer(case.get("max_seconds"), "max_seconds", 1)
    checks = case.get("checks")
    require(isinstance(checks, dict), "checks must be an object")
    if case.get("kind") == "dummy":
        seconds = integer(case.get("seconds"), "seconds", 10)
        require(seconds <= 600 and 2 <= len(bots) <= 10, "dummy needs 2 to 10 bots and 10 to 600 seconds")
        roles, limits = checks.get("roles"), checks.get("min_damage")
        require(isinstance(roles, dict) and set(roles) == set(bots)
                and all(isinstance(role, str) and role for role in roles.values()), "assign a role to every dummy bot")
        require(set(checks) == {"roles", "min_damage"} and isinstance(limits, dict) and set(limits) == set(roles.values()),
                "provide one min_damage threshold per role")
        for limit in limits.values():
            integer(limit, "min_damage")
    else:
        require(case.get("kind") == "run", "kind must be dummy or run")
        leader = case.get("leader")
        require(leader in bots and leader.casefold() != "all", "leader must name a bot in the scenario")
        for key, pattern in (("plan", r"[\w.-]+"), ("from", r"step [0-9]+|leg [\w-]+"),
                             ("until", r"boss|step [0-9]+|leg [\w-]+")):
            value = case.get(key)
            require(isinstance(value, str) and re.fullmatch(pattern, value), f"invalid {key}")
        require(set(checks) == {"wipes", "pauses", "deaths"}, "run checks need wipes, pauses and deaths limits")
        for key, limit in checks.items():
            integer(limit, key)


def send(argv, command, timeout=SEND_TIMEOUT):
    try:
        result = subprocess.run(argv, input=command + "\n", capture_output=True, encoding="utf-8",
                                timeout=timeout, start_new_session=True)
    except subprocess.TimeoutExpired:
        raise Invalid("command program timed out") from None
    except (OSError, UnicodeError, ValueError):
        raise Invalid("could not run the command program or read its UTF-8 reply") from None
    require(result.returncode == 0, f"command program exited with status {result.returncode}")
    return [line.strip() for line in result.stdout.splitlines() if line.strip()]


def read_fields(words):
    fields = {}
    for word in words:
        key, sep, value = word.partition("=")
        require(sep and re.fullmatch(r"[a-z][a-z0-9_]*", key) and key not in fields, "malformed reply fields")
        fields[key] = value
    return fields


def number(fields, key):
    value = fields.get(key, "")
    require(re.fullmatch(r"[0-9]{1,20}", value), f"missing or invalid {key} in reply")
    return int(value)


def frame(lines, kind, record_kinds, token=None):
    records = []
    for line in lines:
        label, *words = line.split()
        if token:
            require(words and words.pop() == token, f"wrong token in {kind} reply")
        data = read_fields(words)
        if label == "error":
            require(data.get("code") and data.get("cmd") == kind, f"unknown {kind} error reply")
            raise Refused(data)
        records.append((label, data))
    require(len(records) >= 2 and records[0] == (kind + "-begin", {}) and records[-1][0] == kind + "-end",
            f"unknown or incomplete {kind} reply")
    end = records[-1][1]
    rows = []
    for label, data in records[1:-1]:
        if label.endswith("+") and rows and rows[-1][0] == label[:-1]:
            rows[-1][1].update((key, value) for key, value in data.items() if key not in rows[-1][1])
        else:
            require(label in record_kinds, f"unknown {kind} record")
            rows.append((label, data))
    require(number(end, "count") == len(records) - 2 and number(end, "records") == len(rows),
            f"incomplete {kind} reply")
    return rows, end


def prepare(argv, command):
    words = command.split()
    kind = words[1]
    token = words[-1] if words[-1].startswith("#") else None
    expected = SETUP_RECORDS[kind]
    rows, end = frame(send(argv, command), kind, expected, token)
    require(rows, f"empty {kind} reply")
    for label, row in rows:
        field, accepted = expected[label]
        value = row.get(field)
        if value == "refused":
            raise Invalid(f"server refused part of {kind} ({row.get('code', row.get('why', 'refused'))})")
        require(value and (accepted is None or value in accepted), f"unknown {kind} result")
    if kind in {"gearup", "tele"}:
        require(number(end, "refused") == 0, f"server refused part of {kind}")


@contextmanager
def defer_interrupt():
    # Read the start acknowledgement and record ownership before acting on Ctrl-C.
    interrupted = False

    def interrupt(_signum, _frame):
        nonlocal interrupted
        interrupted = True

    previous = signal.signal(signal.SIGINT, interrupt)
    try:
        yield
    finally:
        signal.signal(signal.SIGINT, previous)
        if interrupted:
            raise KeyboardInterrupt


def run_reply(argv, case, verb, arguments="", timeout=SEND_TIMEOUT):
    lines = send(argv, f".tb run {verb} {case['leader']}{arguments}", timeout)
    rows, end = frame(lines, "run", {"event" if verb == "events" else "run"})
    require(end.get("verb") == verb, f"wrong verb in run {verb} reply")
    if verb == "events":
        require(unquote(end.get("lead", "")).casefold() == case["leader"].casefold(), "wrong leader in events reply")
        for _, event in rows:
            number(event, "seq")
            require(event.get("kind"), "missing event kind")
        return
    require(len(rows) == 1, f"expected one run record from {verb}")
    row = rows[0][1]
    require(row.get("lead") and row.get("plan"), f"missing leader or plan in {verb} reply")
    if (unquote(row["lead"]).casefold() != case["leader"].casefold()
            or unquote(row["plan"]).casefold() != case["plan"].casefold()):
        raise WrongRun(f"wrong run in {verb} reply")
    return row


def validate_run_progress(row):
    require(row.get("state") in RUN_STATES, "unknown run state")
    for key in ("wipes", "pauses", "deaths"):
        number(row, key)
    if row["state"] == "done":
        number(row, "elapsed")


def poll_run_status(argv, case, timeout, deadline, run_id=None):
    def read(timeout):
        polled_at = monotonic()
        row = run_reply(argv, case, "status", timeout=timeout)
        found_id = number(row, "run")
        if run_id is None:
            require(row.get("state") in RUN_STATES, "unknown run state")
            number(row, "elapsed")
        elif found_id == run_id:
            validate_run_progress(row)
        return row, polled_at

    try:
        return read(timeout)
    except (Refused, WrongRun):
        raise
    except Invalid:
        if monotonic() + POLL_SECONDS >= deadline:
            raise
        sleep(POLL_SECONDS)
        remaining = deadline - monotonic()
        if remaining <= 0:
            raise
        return read(min(SEND_TIMEOUT, remaining))


def check(checks, name, passed, detail):
    checks.append({"name": name, "status": "PASS" if passed else "FAIL", "detail": detail})


def stop_run(argv, case, latest):
    try:
        stopped = run_reply(argv, case, "stop")
    except Refused as refusal:
        # The server reports an already ended run through its error record.
        state = latest.get("state")
        ended = f"the run of {case['leader']} has ended already ({state})"
        if (state in {"done", "stopped"} and refusal.fields["code"] == "not-running"
                and unquote(refusal.fields.get("msg", "")).casefold() == ended.casefold()):
            return
        raise
    require(stopped.get("state") == "stopped" and number(stopped, "run") == number(latest, "run"),
            "stop did not confirm the scenario run")


def cleanup_run(argv, case, latest, checks):
    try:
        stop_run(argv, case, latest)
    except Invalid as error:
        checks.append({"name": "cleanup", "status": "INVALID", "detail": str(error)})
        return False
    return True


def run_scenario(argv, case, checks):
    latest = None
    owns_run = False
    started = monotonic()
    deadline = started + case["max_seconds"]
    try:
        with defer_interrupt():
            try:
                latest = run_reply(argv, case, "start", f" {case['plan']} from {case['from']} until {case['until']}")
                run_id = number(latest, "run")
                validate_run_progress(latest)
            except Refused:
                raise
            except Invalid as error:
                stopped = False
                try:
                    candidate, _ = poll_run_status(argv, case, SEND_TIMEOUT, deadline)
                except Invalid:
                    pass
                else:
                    if (candidate["state"] in {"running", "paused"}
                            and number(candidate, "elapsed") <= monotonic() - started + 2):
                        stopped = cleanup_run(argv, case, candidate, checks)
                detail = "the run was stopped" if stopped else "no run was stopped"
                raise Invalid(f"{error}. {detail}") from None
            owns_run = True
        next_poll = started + POLL_SECONDS
        final_poll = False
        while True:
            state = latest["state"]
            if state in {"done", "stopped"} or final_poll:
                break
            sleep(max(0, min(next_poll, deadline) - monotonic()))
            remaining = deadline - monotonic()
            final_poll = next_poll >= deadline or remaining <= 0
            timeout = SEND_TIMEOUT if final_poll else min(SEND_TIMEOUT, remaining)
            current, polled_at = poll_run_status(argv, case, timeout, deadline, run_id)
            if number(current, "run") != run_id:
                owns_run = False
                raise Invalid("another run replaced the scenario run")
            latest = current
            next_poll = polled_at + POLL_SECONDS
        detail = f"observed {state}, expected done"
        if state in {"running", "paused"}:
            detail += " before the time limit"
        check(checks, "state", state == "done", detail)
        if state == "done":
            elapsed = number(latest, "elapsed")
            limit = case["max_seconds"]
            check(checks, "time limit", elapsed <= limit, f"run took {elapsed} seconds, limit {limit}")
        for key in ("wipes", "pauses", "deaths"):
            actual, limit = number(latest, key), case["checks"][key]
            check(checks, key, actual <= limit, f"observed {actual}, limit {limit}")
        check(checks, "why", "why" not in latest, "run status must have no why field")
    finally:
        if owns_run:
            with defer_interrupt():
                cleanup_run(argv, case, latest, checks)
    run_reply(argv, case, "events")


def new_log_lines(log):
    if log is None:
        return
    while True:
        offset = log.tell()
        line = log.readline()
        if not line.endswith(b"\n"):
            log.seek(offset)
            return
        yield line.decode("utf-8", errors="replace")


def bench_results(lines, log, slot, deadline, wait_until, bots):
    rows = {}
    refused = False
    while True:
        for line in chain(lines, new_log_lines(log)):
            _, marker, record = line.partition("[BENCH] ")
            if not marker:
                continue
            if record.startswith("group refused "):
                refused = True
            elif record.startswith("result "):
                result = read_fields(record.split()[1:])
                bot = result.get("bot", "").casefold()
                if result.get("slot") == slot and bot in bots:
                    require(bot not in rows or rows[bot] == result, "conflicting bench results")
                    rows[bot] = result
            elif record.startswith("group end "):
                end = read_fields(record.split()[2:])
                if end.get("slot") == slot:
                    require(not refused and end.get("reason") != "refused", "server refused the group bench")
                    require(end.get("reason") in {"done", "dummy-gone", "bot-not-in-world", "bot-left-the-arena",
                                                  "bot-died", "server-stop"}, "unknown group bench end reason")
                    return rows, end["reason"], monotonic() <= deadline
        remaining = wait_until - monotonic()
        require(remaining > 0, "no group bench end was observed")
        lines = []
        sleep(min(1, remaining))


def dummy_scenario(argv, case, checks, log_path):
    bots = case["bots"]
    seconds = case["seconds"]
    with log_path.open("rb") if log_path else nullcontext() as log:
        if log is not None:
            log.seek(0, 2)
        started = monotonic()
        deadline = started + case["max_seconds"]
        bench_budget = seconds + BENCH_STAGING_SECONDS
        with defer_interrupt():
            timeout = SEND_TIMEOUT if log is not None else max(case["max_seconds"], bench_budget)
            lines = send(argv, f".tb arena group {','.join(bots)} dummy {seconds}", timeout)
            for line in lines:
                if line.startswith("TortoiseBots: arena refused "):
                    raise Invalid("server refused the group bench (" + line.rsplit("reason=", 1)[-1] + ")")
            slots = [re.fullmatch(rf"TortoiseBots: arena queued group bots={len(bots)} slot=([0-9]+)", line)
                     for line in lines]
            slots = [match[1] for match in slots if match]
            require(len(slots) == 1, "unknown group bench reply")
            rows, reason, on_time = bench_results(lines if log is None else [], log, slots[0], deadline,
                                                  max(deadline, started + bench_budget),
                                                  {bot.casefold() for bot in bots})
    check(checks, "bench completed", reason == "done", f"group bench ended with {reason}")
    check(checks, "time limit", on_time, f"group bench must end within {case['max_seconds']} seconds")
    deaths = 0
    for bot in bots:
        row = rows.get(bot.casefold())
        check(checks, f"{bot} result", row is not None, "expected a bench result")
        if row is None:
            check(checks, f"{bot} damage", False, "no result to measure")
            continue
        require(row.get("outcome") in {"done", "died", "gone", "won"}, "unknown bench result outcome")
        deaths += row["outcome"] == "died"
        role = case["checks"]["roles"][bot]
        limit = case["checks"]["min_damage"][role]
        damage = number(row, "dmg")
        check(checks, f"{bot} damage", damage >= limit, f"{role} dealt {damage}, minimum {limit}")
    check(checks, "deaths", deaths == 0 and len(rows) == len(bots), f"{deaths} deaths in {len(rows)} of {len(bots)} results")


def load_cases(path, only):
    cases = json.loads(path.read_text(encoding="utf-8"))
    require(isinstance(cases, list) and cases, "scenarios must be a nonempty JSON array")
    names = set()
    for case in cases:
        name = case.get("name") if isinstance(case, dict) else None
        require(isinstance(name, str) and name and name.isprintable() and name.strip() == name and name not in names,
                "scenarios need distinct, nonempty names")
        names.add(name)
    if only is not None:
        cases = [case for case in cases if case["name"] == only]
        require(cases, "no scenario matches --only")
    return cases


def report(name, checks):
    states = {item["status"] for item in checks}
    status = "INVALID" if "INVALID" in states else "FAIL" if "FAIL" in states else "PASS"
    for item in checks:
        print(f"CHECK {item['name']} {item['status']} - {item['detail']}")
    print(f"SCENARIO {name} {status}", flush=True)
    return {"name": name, "status": status, "checks": checks}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--scenarios", required=True, type=Path)
    parser.add_argument("--send", required=True, help="program and arguments for sending one command")
    parser.add_argument("--log", type=Path)
    parser.add_argument("--out", type=Path, default=Path("."))
    parser.add_argument("--only")
    try:
        args = parser.parse_args(argv)
    except SystemExit as result:
        return 3 if result.code else 0
    summary = []
    try:
        args.out.mkdir(parents=True, exist_ok=True)
        try:
            sender = shlex.split(args.send)
            require(sender, "--send must name a program")
            cases = load_cases(args.scenarios, args.only)
        except (Invalid, OSError, ValueError) as error:
            summary.append(report(args.only or "input", [{"name": "input", "status": "INVALID", "detail": str(error)}]))
            cases = []
        for case in cases:
            checks = []
            interrupted = False
            try:
                validate(case)
                for command in case["setup"]:
                    prepare(sender, command)
                if case["kind"] == "dummy":
                    dummy_scenario(sender, case, checks, args.log)
                else:
                    run_scenario(sender, case, checks)
            except (Invalid, OSError) as error:
                checks.append({"name": "scenario", "status": "INVALID", "detail": str(error)})
            except KeyboardInterrupt:
                checks.append({"name": "scenario", "status": "INVALID", "detail": "interrupted"})
                interrupted = True
            summary.append(report(case["name"], checks))
            if interrupted:
                break
        (args.out / "summary.json").write_text(json.dumps({"scenarios": summary}, indent=2) + "\n", encoding="utf-8")
    except OSError as error:
        print(f"could not write summary.json: {error}", file=sys.stderr)
        return 3
    states = {item["status"] for item in summary}
    return 3 if "INVALID" in states else 1 if "FAIL" in states else 0


if __name__ == "__main__":
    sys.exit(main())
