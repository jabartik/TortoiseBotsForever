#!/usr/bin/env python3
"""Judge rest walks in one shipped plan.

Use: rest_walk.py PLAN --off EVENTS TRACE [LEAD_MS] --on EVENTS TRACE [LEAD_MS]
Repeat either arm's option in try order. For the driver's combined .ev file,
repeat its path for each trace in that file, in the same order as the tries.
Full-run event/trace pairs work too. Start the trace just before the run and
supply LEAD_MS if trace time zero precedes run time zero by a known amount.
Run event times have one-second precision. Use the same setup in both arms.

The whole rest includes the walk (row entry to advance or completion). A walk
without a skip event is inferred from the tank approaching the point before
the rest. A successful food or drink action and a nearby live sample show
where a bot sat. For a bot with full health and mana that takes no meal, the
box uses its position at rest entry and the report labels that distance ready.
The trace has no bot stun or fear flag and cannot measure time lost to either.
No individual waiting time is scored. The delay before the first drink uses
the most recent fight-end event before the drink. Rest rows with flag 64
can walk even with the setting at 0.

The box compares total joined enemies, deaths and pauses over equal numbers
of complete tries. For each row it compares the longest measured rest in each
arm. Every row must have a comparable rest in both arms, including seating
distances in the enabled arm. Exit 0 for PASS, 1 for FAIL, or 3 for NOT SEEN.
"""

import argparse
from bisect import bisect_left
from collections import Counter, defaultdict
from dataclasses import dataclass, field
import math
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "forever" / "tools")]
from plan_scout import load_plan_migrations
from run_verdict import parse_event, read_events, sequence_gaps
from trace_score import load_trace

LIMIT = "joins/deaths/pauses <= off, seating <= 15 yd, added rest <= 15 s"
MEALS = {"food", "eat", "drink"}
ENDS = {"done", "until", "stop", "abort"}


@dataclass
class Rest:
    row: int
    walk: str
    members: list
    sip: float | None
    duration: float | None
    joined: set
    trace_covered: bool


@dataclass
class Trial:
    rests: list = field(default_factory=list)
    deaths: int = 0
    pauses: int = 0
    complete: bool = False
    problem: str = ""


def event_tries(path):
    groups = [[]]
    ended = False
    for line in path.read_text(encoding="utf-8").splitlines():
        event = parse_event(line)
        if event and event.seq == 1 and event.kind == "start" and ended:
            groups.append([])
            ended = False
        groups[-1].append(line)
        ended |= bool(event and event.kind in ENDS)
    return [read_events(lines) for lines in groups]


def rest_visits(events, points):
    entered = None
    rest = []
    fight_end = None
    before_row = None
    for event in events:
        if event.kind == "fight-end":
            fight_end = event.t
            if entered is not None:
                rest.append(event)
        if event.kind in {"start", "step"} and not event.why.startswith("not-cleared"):
            if entered is not None and event.step != entered.step:
                if entered.step in points:
                    yield entered, rest, before_row, event
                entered = None
            if entered is None:
                entered, rest, before_row = event, [], fight_end
        if entered is None:
            continue
        if event.kind in ENDS or event.kind == "replan":
            if entered.step in points:
                yield entered, rest, before_row, event
            entered = None
        elif event.step == entered.step and event.kind in {"rest", "rest-walk-skipped"}:
            rest.append(event)
    if entered is not None and entered.step in points:
        yield entered, rest, before_row, None


class Samples:
    def __init__(self, trace):
        self.trace = trace
        self.times = [frame["t"] for frame in trace.frames]
        self.frames = [{bot["g"]: bot for bot in frame["bots"]} for frame in trace.frames]
        self.meals = sorted((a for a in trace.actions if a["res"] == "OK" and a["name"] in MEALS),
                            key=lambda a: a["t"])
        self.meal_times = [action["t"] for action in self.meals]

    def nearby(self, guid, time):
        at = bisect_left(self.times, time)
        candidates = [i for i in (at - 1, at) if 0 <= i < len(self.times)]
        for i in sorted(candidates, key=lambda i: abs(self.times[i] - time)):
            if abs(self.times[i] - time) <= self.trace.interval_ms:
                bot = self.frames[i].get(guid)
                if bot and bot["al"] and not bot["cb"]:
                    return bot
        return None


def position(bot):
    xyz = tuple(float(bot[axis]) for axis in "xyz")
    if not all(map(math.isfinite, xyz)):
        raise ValueError("invalid position")
    return xyz


def ready_to_go(bot):
    return (bot and not bot.get("mv") and bot.get("hp") == bot.get("mhp") and bot.get("mhp", 0) > 0
            and "pt" in bot and (bot["pt"] != 0 or (bot.get("mpw", 0) > 0 and bot.get("pw") == bot["mpw"])))


def skip_reason(event, party):
    reason = " ".join(event.why.split())
    for member in party.values():
        if name := member.get("name"):
            reason = re.sub(re.escape(name), "[member]", reason, flags=re.IGNORECASE)
    return reason or "reason unavailable"


def measure(samples, point, entered, events, fight_end, left, lead_ms, enabled):
    trace = samples.trace
    start = entered.t * 1000 + lead_ms
    end = left.t * 1000 + lead_ms if left else (samples.times[-1] if samples.times else start)
    lo, hi = (bisect_left(samples.times, time) for time in (start, end))
    frames = trace.frames[lo:hi]
    before = trace.frames[max(0, lo - 1):lo]
    already = {mob["g"] for frame in before for mob in frame.get("mobs", ()) if mob["cb"]}
    joined = {mob["g"] for frame in frames for mob in frame.get("mobs", ()) if mob["cb"]} - already
    covered = (bool(frames) and bool(left) and left.kind not in {"stop", "abort", "replan"}
               and samples.times[lo] - start <= trace.interval_ms
               and end - samples.times[hi - 1] <= 1000 + trace.interval_ms
               and all(b - a <= 2 * trace.interval_ms
                       for a, b in zip(samples.times[lo:hi - 1], samples.times[lo + 1:hi]))
               and all(len(frame.get("mobs", ())) < 24 for frame in frames))
    first = next((event for event in events if event.kind == "rest"), None)
    skip = next((event for event in events if event.kind == "rest-walk-skipped"), None)
    if skip:
        walk = f"skipped ({skip_reason(skip, trace.party)})"
    elif not enabled and not point.get("flags", 0) & 64:
        walk = "skipped (setting off)"
    else:
        walk = "walk not seen"

    members, sip = [], None
    if first:
        rest_ms = first.t * 1000 + lead_ms
        meals = samples.meals[bisect_left(samples.meal_times, rest_ms):bisect_left(samples.meal_times, end)]
        first_meal = {}
        fight_ends = [note.t for note in events if note.kind == "fight-end"]
        if fight_end is not None:
            fight_ends.insert(0, fight_end)
        for action in meals:
            if action["g"] not in trace.party:
                continue
            first_meal.setdefault(action["g"], action["t"])
            if sip is None and action["name"] == "drink":
                ends = [t * 1000 + lead_ms for t in fight_ends if t * 1000 + lead_ms <= action["t"]]
                if ends:
                    sip = (action["t"] - max(ends)) / 1000
        xyz = position(point)
        for guid, member in trace.party.items():
            if member.get("t", 0) >= end:
                continue
            at = first_meal.get(guid)
            bot = samples.nearby(guid, at) if at is not None else None
            role = member.get("role")
            evidence = "seats" if bot else "missing"
            if at is None:
                sample = samples.nearby(guid, rest_ms)
                if ready_to_go(sample):
                    bot, evidence = sample, "ready"
            members.append((role if role in {"tank", "heal", "dps"} else "member", evidence,
                            math.dist(xyz, position(bot)) if bot and any(xyz) else None))
        tank = next((g for g, member in trace.party.items() if member.get("role") == "tank"), None)
        if walk == "walk not seen" and tank and any(xyz):
            origin, arrived = samples.nearby(tank, start), samples.nearby(tank, rest_ms)
            if origin and arrived:
                gap = math.dist(position(origin), xyz)
                remaining = math.dist(position(arrived), xyz)
                if gap <= 5:
                    walk = "already within 5 yd"
                elif remaining <= 6 and gap - remaining >= 2:
                    walk = "walked"
    duration = (end - start) / 1000 if first and covered else None
    return Rest(entered.step, walk, members, sip, duration, joined, covered)


def trial(trace_path, event_group, map_id, plan, points, lead_ms, enabled):
    events, last, problems = event_group
    if not events or events[0].kind != "start" or events[0].why != plan:
        return Trial(problem="run start for this plan missing")
    trace = load_trace(trace_path)
    if trace.header.get("map") != map_id or trace.header.get("scope") != "party":
        return Trial(problem="trace map or party scope differs")
    samples = Samples(trace)
    counters = (trace.end or {}).get("counters", {})
    rests = []
    for entered, rest, fight_end, left in rest_visits(events, points):
        measured = measure(samples, points[entered.step], entered, rest, fight_end, left, lead_ms, enabled)
        measured.joined = {(guid, trace.mobs.get(guid, {}).get("entry")) for guid in measured.joined}
        rests.append(measured)
    complete = (not problems and not any(sequence_gaps(events, last)) and events[-1].kind in ENDS
                and not trace.bad_lines and trace.complete and not counters.get("truncated")
                and not counters.get("dropped") and bool(samples.times)
                and samples.times[0] <= lead_ms + trace.interval_ms
                and samples.times[-1] + 1000 + trace.interval_ms >= events[-1].t * 1000 + lead_ms
                and sum(event.kind == "start" for event in events) == 1
                and not any(event.kind == "replan" for event in events))
    return Trial(rests, sum(e.kind == "death" for e in events), sum(e.kind == "pause" for e in events), complete,
                 "" if complete else "incomplete event or trace coverage")


def arms(specs, map_id, plan, points, enabled):
    counts = Counter(Path(spec[0]) for spec in specs)
    groups = {}
    next_try = Counter()
    for spec in specs:
        path, trace = map(Path, spec[:2])
        try:
            if path not in groups:
                groups[path] = event_tries(path)
            if len(groups[path]) != counts[path]:
                attempts = Trial(problem="event file needs one matching trace for each try")
            else:
                lead_ms = int(spec[2]) if len(spec) == 3 else 0
                attempts = trial(trace, groups[path][next_try[path]], map_id, plan, points, lead_ms, enabled)
        except (OSError, ValueError, TypeError, KeyError, AttributeError, IndexError):
            attempts = Trial(problem="event or trace file missing or unreadable")
        next_try[path] += 1
        yield attempts


def value(number):
    return "unknown" if number is None else f"{number:.1f}"


def row_list(rows, keys):
    return ", ".join(f"{i} ({keys[i][0]}/{keys[i][1]})" for i in sorted(rows)) or "none"


def report(plan, keys, points, off, on):
    missing = not points or not off or not on or len(off) != len(on)
    rests = [{row: [] for row in points} for _ in range(2)]
    totals = [Counter(), Counter()]
    for arm, trials in enumerate((off, on)):
        for attempt, result in enumerate(trials, 1):
            if result.problem:
                print(f"arm {arm} try {attempt} {result.problem}")
                missing = True
            totals[arm].update(deaths=result.deaths, pauses=result.pauses)
            for rest in result.rests:
                rests[arm][rest.row].append(rest)
                totals[arm]["joins"] += len(rest.joined)
                seats = ", ".join(f"{role}={value(yd)}" for role, kind, yd in rest.members if kind != "ready")
                ready = ", ".join(f"{role}={value(yd)}" for role, kind, yd in rest.members if kind == "ready")
                enemies = ", ".join(str(entry or "unknown entry") for _, entry in
                                    sorted(rest.joined, key=lambda enemy: str(enemy[0]))) or "none seen"
                row = row_list([rest.row], keys)
                print(f"arm {arm} try {attempt} row {row} {rest.walk} | seats yd {seats or 'unknown'} | "
                      f"ready yd {ready or 'none'} | "
                      f"first sip s {value(rest.sip)} | whole rest s {value(rest.duration)} | joins {enemies}")
    played = {row for row in points if rests[0][row] or rests[1][row]}
    print("| Dungeon | Rows played | Rows not seen |")
    print("| --- | --- | --- |")
    print(f"| {plan} | {row_list(played, keys)} | {row_list(points.keys() - played, keys)} |")

    deltas, distances = [], []
    for row in points:
        disabled, enabled = (arm[row] for arm in rests)
        if (not disabled or not enabled or
                any(not r.trace_covered or r.duration is None for r in disabled + enabled)):
            missing = True
        if disabled and enabled and all(r.duration is not None for r in disabled + enabled):
            deltas.append(max(r.duration for r in enabled) - max(r.duration for r in disabled))
        for rest in enabled:
            if not rest.members or any(yd is None for _, _, yd in rest.members):
                missing = True
            distances.extend(yd for _, _, yd in rest.members if yd is not None)
    max_delta, max_distance = max(deltas, default=None), max(distances, default=None)
    failed = (any(yd > 15 for yd in distances) or any(delta > 15 for delta in deltas))
    if off and len(off) == len(on) and all(attempt.complete for attempt in off + on):
        failed |= any(totals[1][kind] > totals[0][kind] for kind in ("deaths", "pauses"))
        if all(rest.trace_covered for matches in rests[0].values() for rest in matches):
            failed |= totals[1]["joins"] > totals[0]["joins"]
    counts = " ".join(f"{kind}={totals[0][kind]}/{totals[1][kind]}" for kind in ("joins", "deaths", "pauses"))
    status = "FAIL" if failed else "NOT SEEN" if missing else "PASS"
    detail = "no rest rows" if not points else f"{counts}, seat={value(max_distance)} yd, added={value(max_delta)} s"
    print(f"BOX {plan} {status} {detail} | {LIMIT}")
    return 1 if failed else 3 if missing else 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("plan")
    for arm in ("off", "on"):
        parser.add_argument(f"--{arm}", action="append", nargs="+", default=[], metavar="FILE",
                            help="event file, trace file, and optional trace lead time in ms")
    args = parser.parse_args(argv)
    if any(len(spec) not in (2, 3) for spec in args.off + args.on):
        parser.error("an arm needs EVENTS TRACE [LEAD_MS]")
    plan, map_id, rows, _ = load_plan_migrations(args.plan)
    keys = sorted(rows)
    points = {i: rows[key] for i, key in enumerate(keys) if rows[key]["kind"] == "rest"}
    off = list(arms(args.off, map_id, plan, points, False))
    on = list(arms(args.on, map_id, plan, points, True))
    return report(plan, keys, points, off, on)


if __name__ == "__main__":
    sys.exit(main())
