#!/usr/bin/env python3
"""Judge a Scholomance short-try session on map 289.

Give each option its driver's .ev file followed by that group's .jsonl traces:
    --reach-off EVENTS TRACE ...   rows 86–89, TankTakesReachEnemy=0
    --reach-on  EVENTS TRACE ...   rows 86–89, TankTakesReachEnemy=1
    --door      EVENTS TRACE ...   rows 60–67
    --cloud     EVENTS TRACE ...   rows 248–261
Give each group exactly three traces, in try order. In each .ev file, put this
marker before the final complete `.tb run events ... since=0` reply for each try:
    try run=ID start_unix=SECONDS instance=NUMBER tank_takes_reach_enemy=VALUE
Use the capture's trace header for ID, SECONDS and NUMBER. Record VALUE from the
setting applied for that try (0 for reach-off, door and cloud, 1 for reach-on).
Use trace IDs of the form scholomance-GROUP-N. Keep the reply's run-end line.
Invalid input makes the whole session NOT SEEN. All times are measured within
one try.
Loose-add coverage needs combat in all six reach tries. An enemy that
switches from one non-tank to another remains a loose add.
Doorway needs a gate-open note and uses actual displacement (1 yd), so a
blocked movement generator does not count as moving. Cloud uses combat frames
with the 17742 hazard aura. Run hazard notes can corroborate the spell, but
cannot establish time inside. Mana lists one minimum per fight in trace order
and requires a fight with at least four simultaneous attackers in each cloud try.

Stock bt-trace v1 does not record tank hits or exact melee range. To score that
box, supply traces with header caps melee_range and damage, tank samples with
mr (the GUIDs of hostiles in the tank's actual melee range, even if it targets
something else), and event records with ev=damage, a=source and b=hostile victim
for landed damage. A target or a successful action alone cannot prove a hit.
Dead bots and samples marked cc, stunned or feared are excluded. Stock traces
do not mark bot control, so check control separately when reviewing a failure.

Exit 0 if all five boxes pass, 1 for any failure, or 3 for missing evidence.
"""

import argparse
from bisect import bisect_left, bisect_right
from hashlib import sha256
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from run_verdict import read_events, sequence_gaps
from trace_score import dist3, load_trace


CLOUD = 17742
TRIES = 3
GROUPS = {"reach-off": (86, 90, 0), "reach-on": (86, 90, 1), "door": (60, 68, 0), "cloud": (248, 262, 0)}
BOXES = ("reach-enemy", "loose-adds", "doorway", "cloud", "healer-mana")
TRY_HEADER = re.compile(r"try run=([\w.-]+) start_unix=([0-9]+) instance=([0-9]+) tank_takes_reach_enemy=([01])")


def check_files(groups):
    hashes = set()
    for group, paths in groups.items():
        if len(paths) != TRIES + 1:
            raise ValueError(f"{group}: expected three traces and one event file")
        for index, path in enumerate(paths):
            kind = "trace" if index else "event"
            with open(path, "rb") as handle:
                chunk = handle.read(65536)
                if not chunk:
                    raise ValueError(f"{group}: empty {kind} file")
                digest = sha256(chunk)
                for chunk in iter(lambda: handle.read(65536), b""):
                    digest.update(chunk)
            fingerprint = digest.digest()
            if fingerprint in hashes:
                label = "trace" if index else "event file"
                raise ValueError(f"{group}: same {label} twice")
            hashes.add(fingerprint)


def event_blocks(path):
    with open(path, encoding="utf-8") as handle:
        metadata, lines = None, []
        for line in handle:
            if line.startswith("try "):
                if metadata:
                    yield metadata, lines
                match = TRY_HEADER.fullmatch(line.strip())
                if not match:
                    raise ValueError("invalid event try marker")
                metadata, lines = match.groups(), []
            elif metadata:
                lines.append(line)
            elif line.strip():
                raise ValueError("missing event try marker")
        if metadata:
            yield metadata, lines


def check_events(lines, trace, first, stop):
    events, last, problems = read_events(lines)
    if not events or last != events[-1].seq or problems or next(sequence_gaps(events, last), None):
        raise ValueError("cut events")
    start = events[0]
    if start.kind != "start" or start.t != 0 or any(event.kind == "start" for event in events[1:]):
        raise ValueError("invalid event start")
    if start.why != "scholomance":
        raise ValueError("wrong event plan")
    if start.step != first:
        raise ValueError("wrong starting row")
    ends = [event for event in events if event.kind in ("done", "stop", "until")]
    if not ends:
        raise ValueError("cut events: missing run end")
    if len(ends) != 1 or ends[0].step != stop or not re.match(rf"stopped before step {stop + 1}\b", ends[0].why):
        raise ValueError("wrong stopping row")
    if any(a.t > b.t for a, b in zip(events, events[1:])) or 1000 * events[-1].t > trace.end["t"]:
        raise ValueError("events outside trace time")
    return events


def read_group(group, paths, run_ids):
    first, stop, reach_setting = GROUPS[group]
    traces = {}
    for path in paths[1:]:
        trace = load_trace(path)
        if not trace.complete or not trace.header or not complete(trace):
            raise ValueError("cut trace")
        if trace.header.get("map") != 289:
            raise ValueError("wrong trace map")
        if trace.header.get("plan", "scholomance") != "scholomance":
            raise ValueError("wrong trace plan")
        records = (trace.header, trace.end, *trace.frames, *trace.events, *trace.actions,
                   *trace.party.values(), *trace.mobs.values())
        if not trace.run or any(not record.get("run") for record in records):
            raise ValueError("missing trace run id")
        if any(record["run"] != trace.run for record in records):
            raise ValueError("inconsistent trace run id")
        if trace.run in run_ids:
            raise ValueError("same trace twice")
        run_ids.add(trace.run)
        if not re.fullmatch(rf"scholomance-{group}-[0-9]+", trace.run):
            raise ValueError("wrong trace group")
        traces[trace.run] = trace

    events_by_run = {}
    for (run, start_unix, instance, setting), lines in event_blocks(paths[0]):
        if run in events_by_run:
            raise ValueError("same event run twice")
        trace = traces.get(run)
        if trace is None:
            raise ValueError("wrong event group or unmatched run id")
        if int(setting) != reach_setting:
            raise ValueError("wrong reach setting")
        if trace.header.get("start_unix") != int(start_unix) or trace.header.get("instance") != int(instance):
            raise ValueError("trace and events disagree on start time or instance")
        events_by_run[run] = check_events(lines, trace, first, stop)
    if events_by_run.keys() != traces.keys():
        raise ValueError("missing event try")
    return [(trace, events_by_run[run]) for run, trace in traces.items()]


def complete(trace):
    counters = trace.end.get("counters", {})
    times = [frame.get("t") for frame in trace.frames]
    end = trace.end.get("t")
    interval = 2 * trace.interval_ms
    return (not trace.bad_lines and bool(times)
            and not counters.get("dropped") and not counters.get("truncated")
            and counters.get("frames", len(times)) == len(times)
            and all(type(t) is int and t >= 0 for t in (*times, end))
            and times[0] <= interval
            and all(0 < b - a <= interval for a, b in zip(times, times[1:]))
            and 0 <= end - times[-1] <= interval)


def available(bot):
    return bot.get("al") and not any(bot.get(flag) for flag in ("cc", "stunned", "feared"))


def spans(samples):
    """Yield the endpoints of each consecutive stretch, separately per key."""
    active = {}
    for t, keys in samples:
        for key in active.keys() - keys:
            yield active.pop(key)
        for key in keys:
            active[key] = (active.get(key, (t, t))[0], t)
    yield from active.values()


def longest(samples):
    return max((end - start for start, end in spans(samples)), default=None)


def measure(trace):
    roles = {guid: member.get("role") for guid, member in trace.party.items()}
    tank_id = next((guid for guid, role in roles.items() if role == "tank"), None)
    hits = sorted(e["t"] for e in trace.events if e.get("ev") == "damage" and e.get("a") == tank_id)
    deaths = sum(e.get("ev") == "death" for e in trace.events)
    reach_known = {"melee_range", "damage"} <= set(trace.header.get("caps", []))
    reach, loose, doorway, cloud = [], [], [], []
    anchors = {}
    fights = []
    fight = None
    peak_attackers = 0
    engaged = False
    positions_seen = False
    last = None
    for frame in trace.frames:
        t = frame["t"]
        if last is not None and t - last > 2 * trace.interval_ms:
            for samples in (reach, loose, doorway, cloud):
                samples.append((t, set()))
            anchors.clear()
            fight = None
        last = t
        bots = {bot["g"]: bot for bot in frame.get("bots", [])}
        tank = bots.get(tank_id, {})
        ready = {guid: bot for guid, bot in bots.items() if available(bot)}
        attackers = {mob["g"]: mob["tg"] for mob in frame.get("mobs", [])
                     if mob.get("hp", 100) > 0 and mob.get("cb") and mob.get("tg") in bots
                     and bots[mob["tg"]].get("al") and not mob.get("ev") and not mob.get("cc")}
        engaged |= bool(attackers and tank.get("al") and any(roles.get(g) in ("heal", "dps") for g in ready))
        loose.append((t, {mob for mob, target in attackers.items()
                          if tank.get("al") and target in ready and roles.get(target) in ("heal", "dps")}))
        if available(tank):
            reach_known &= "mr" in tank
        reach.append((t, {True} if available(tank) and attackers.keys() & set(tank.get("mr", [])) else set()))

        separated = {}
        for guid, bot in ready.items():
            if guid == tank_id or not tank.get("al") or not all(axis in unit for unit in (tank, bot) for axis in "xyz"):
                continue
            positions_seen = True
            if dist3(tank, bot) > 25:
                since, anchor = anchors.get(guid, (t, bot))
                if dist3(anchor, bot) >= 1:
                    since, anchor = t, bot
                separated[guid] = (since, anchor)
        anchors = separated
        doorway.append((t, {(guid, since) for guid, (since, _) in anchors.items()}))

        in_combat = bool(attackers) or any(bot.get("cb") and bot.get("al") for bot in bots.values())
        cloud.append((t, {guid for guid, bot in ready.items() if in_combat and bot.get("fr") == CLOUD}))
        if not in_combat:
            fight = None
            continue
        peak_attackers = max(peak_attackers, len(attackers))
        if fight is None:
            fight = len(fights)
            fights.append(None)
        for guid, bot in ready.items():
            if roles.get(guid) == "heal" and bot.get("pt") == 0 and bot.get("mpw", 0) > 0:
                mana = 100 * bot["pw"] / bot["mpw"]
                fights[fight] = mana if fights[fight] is None else min(fights[fight], mana)

    idle = []
    if reach_known:
        for start, end in spans(reach):
            points = [start, *hits[bisect_right(hits, start):bisect_left(hits, end)], end]
            idle.append(max(b - a for a, b in zip(points, points[1:])))
    loose_times = [end - start for start, end in spans(loose)]
    return {
        "reach": max(idle, default=None), "deaths": deaths,
        "loose": max(loose_times, default=0) if engaged else None,
        "count": sum(t > 6000 for t in loose_times),
        "door": (longest(doorway) or 0) if positions_seen else None,
        "cloud": longest(cloud), "mana": fights, "attackers": peak_attackers,
    }


def maximum(rows, key):
    return max((row[key] for row in rows if row[key] is not None), default=None)


def seconds(value):
    return "-" if value is None else f"{value / 1000:.1f}s"


def box(name, failed, seen, value, limit):
    status = "FAIL" if failed else "PASS" if seen else "NOT SEEN"
    print(f"BOX {name} {status} {value} {limit}")
    return {"FAIL": 1, "PASS": 0, "NOT SEEN": 3}[status]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for group in GROUPS:
        parser.add_argument("--" + group, nargs="*", default=(), metavar="FILE")
    args = parser.parse_args(argv)
    groups = {group: getattr(args, group.replace("-", "_")) for group in GROUPS}
    try:
        check_files(groups)
        run_ids = set()
        loaded = {}
        for group, paths in groups.items():
            try:
                loaded[group] = read_group(group, paths, run_ids)
            except ValueError as error:
                raise ValueError(f"{group}: {error}") from error
            except (KeyError, TypeError, AttributeError) as error:
                raise ValueError(f"{group}: malformed trace") from error
        bundles = {
            group: [(measure(trace), events) for trace, events in tries]
            for group, tries in loaded.items()
        }
    except OSError as error:
        reason = f"cannot read input ({error.strerror})"
    except ValueError as error:
        reason = str(error)
    except (KeyError, TypeError, AttributeError):
        reason = "malformed trace sample"
    else:
        return score(bundles)
    for name in BOXES:
        box(name, False, False, "input", f"({reason})")
    return 3


def score(bundles):
    off, on, door, cloud = ([row for row, _ in bundles[group]] for group in GROUPS)
    all_rows = off + on + door + cloud
    off_time, on_time = maximum(off, "reach"), maximum(on, "reach")
    off_deaths = sum(row["deaths"] for row in off)
    on_deaths = sum(row["deaths"] for row in on)
    off_seen, on_seen = (sum(row["reach"] is not None for row in arm) for arm in (off, on))
    reach_seen = off_seen == on_seen == TRIES
    reach_note = "" if reach_seen else " (needs both settings and melee-range and damage evidence)"
    results = [box("reach-enemy", (on_time or 0) > 5000 or on_deaths > off_deaths, reach_seen,
                   f"on={seconds(on_time)} off={seconds(off_time)} deaths={on_deaths}/{off_deaths} "
                   f"tries-on={on_seen}/{TRIES} tries-off={off_seen}/{TRIES}",
                   "limit=5s and no more deaths" + reach_note)]

    count = sum(row["count"] for row in all_rows)
    loose_time = maximum(all_rows, "loose")
    loose_seen = sum(row["loose"] is not None for row in off + on)
    results.append(box("loose-adds", count > 0, loose_seen == 2 * TRIES,
                       f"count={count} longest={seconds(loose_time)} reach-tries={loose_seen}/{2 * TRIES}", "limit=6s"))
    door_time = maximum(door, "door")
    door_seen = sum(row["door"] is not None and any(gate_opened(event) for event in events)
                    for row, events in bundles["door"])
    results.append(box("doorway", (door_time or 0) > 20000, door_seen == TRIES,
                       f"longest={seconds(door_time)} tries={door_seen}/{TRIES}", "limit=20s beyond 25yd"))

    cloud_time = maximum(cloud, "cloud")
    notes = sum(event.kind.startswith("hazard-") and bool(re.search(r"\beffect 17742\b", event.why))
                for _, events in bundles["cloud"] for event in events)
    cloud_seen = sum(row["cloud"] is not None for row in cloud)
    results.append(box("cloud", (cloud_time or 0) > 3000, cloud_seen == TRIES,
                       f"longest={seconds(cloud_time)} hazard-notes={notes} tries={cloud_seen}/{TRIES}", "limit=3s"))
    minima = [mana for row in cloud for mana in row["mana"]]
    peak = max(row["attackers"] for row in cloud)
    mana_seen = sum(row["attackers"] >= 4 and bool(row["mana"]) and None not in row["mana"] for row in cloud)
    values = ",".join("-" if mana is None else f"{mana:.1f}%" for mana in minima) or "-"
    results.append(box("healer-mana", any(mana is not None and mana < 10 for mana in minima), mana_seen == TRIES,
                       f"fights={values} peak-attackers={peak} tries={mana_seen}/{TRIES}", "limit=10%"))
    return 1 if 1 in results else max(results)


def gate_opened(event):
    return (event.kind == "step" and event.step == 64 and event.why.startswith("open 175614")
            and any(text in event.why for text in ("reads open", "is up", " done")))


if __name__ == "__main__":
    sys.exit(main())
