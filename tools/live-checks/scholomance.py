#!/usr/bin/env python3
"""Judge a Scholomance short-try session on map 289.

Give each option its driver's .ev file followed by that group's .jsonl traces:
    --reach-off EVENTS TRACE ...   rows 86–89, TankTakesReachEnemy=0
    --reach-on  EVENTS TRACE ...   rows 86–89, TankTakesReachEnemy=1
    --door      EVENTS TRACE ...   rows 60–67
    --cloud     EVENTS TRACE ...   rows 248–261
Include every try, in order. All times are measured between samples in one try.
An enemy that switches from one non-tank to another remains a loose add.
Doorway needs a gate-open note and uses actual displacement (1 yd), so a
blocked movement generator does not count as moving. Cloud uses combat frames
with the 17742 hazard aura. Run hazard notes can corroborate the spell, but
cannot establish time inside. Mana lists one minimum per fight in trace order
and requires a fight with at least four simultaneous attackers in the group.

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
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from run_verdict import parse_event
from trace_score import dist3, load_trace


CLOUD = 17742
GROUPS = ("reach-off", "reach-on", "door", "cloud")


def read_group(paths):
    events = []
    traces = []
    try:
        with open(paths[0], encoding="utf-8", errors="replace") as handle:
            events = [event for line in handle if (event := parse_event(line))]
    except OSError:
        pass
    for path in paths[1:]:
        try:
            trace = load_trace(path)
        except OSError:
            continue
        if trace.header.get("map") == 289:
            traces.append(trace)
    return traces, events, bool(events) and len(traces) == len(paths) - 1 and all(map(complete, traces))


def complete(trace):
    counters = (trace.end or {}).get("counters", {})
    return (trace.complete and not trace.bad_lines and bool(trace.frames)
            and not counters.get("dropped") and not counters.get("truncated")
            and all(0 < b["t"] - a["t"] <= 2 * trace.interval_ms
                    for a, b in zip(trace.frames, trace.frames[1:])))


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
        "reach": max(idle, default=None), "reach_known": reach_known, "deaths": deaths,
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
        parser.add_argument("--" + group, nargs="+", required=True, metavar="FILE")
    args = parser.parse_args(argv)
    bundles = []
    for group in GROUPS:
        paths = getattr(args, group.replace("-", "_"))
        if len(paths) < 2:
            parser.error(f"--{group} needs an event file and at least one trace")
        traces, events, ready = read_group(paths)
        bundles.append(([measure(trace) for trace in traces], events, ready))
    (off, _, off_ready), (on, _, on_ready), (door, door_events, door_ready), (cloud, cloud_events, cloud_ready) = bundles
    all_rows = off + on + door + cloud

    off_time, on_time = maximum(off, "reach"), maximum(on, "reach")
    off_deaths = sum(row["deaths"] for row in off)
    on_deaths = sum(row["deaths"] for row in on)
    comparison_ready = off_ready and on_ready and len(off) == len(on)
    death_regression = comparison_ready and on_deaths > off_deaths
    reach_seen = (comparison_ready and on_time is not None and off_time is not None
                  and all(row["reach_known"] for row in off + on))
    reach_note = "" if reach_seen else " (needs both settings and melee-range and damage evidence)"
    results = [box("reach-enemy", (on_time or 0) > 5000 or death_regression, reach_seen,
                   f"on={seconds(on_time)} off={seconds(off_time)} deaths={on_deaths}/{off_deaths}",
                   "limit=5s and no more deaths" + reach_note)]

    count = sum(row["count"] for row in all_rows)
    loose_time = maximum(all_rows, "loose")
    results.append(box("loose-adds", count > 0, all(bundle[2] for bundle in bundles) and loose_time is not None,
                       f"count={count} longest={seconds(loose_time)}", "limit=6s"))
    door_time = maximum(door, "door")
    gate_seen = any(event.kind == "step" and event.step == 64 and event.why.startswith("open 175614")
                    and ("reads open" in event.why or "is up" in event.why or " done" in event.why)
                    for event in door_events)
    results.append(box("doorway", (door_time or 0) > 20000, door_ready and gate_seen and door_time is not None,
                       f"longest={seconds(door_time)}", "limit=20s beyond 25yd"))

    cloud_time = maximum(cloud, "cloud")
    notes = sum(event.kind.startswith("hazard-") and bool(re.search(r"\beffect 17742\b", event.why))
                for event in cloud_events)
    results.append(box("cloud", (cloud_time or 0) > 3000, cloud_ready and cloud_time is not None,
                       f"longest={seconds(cloud_time)} hazard-notes={notes}", "limit=3s"))
    minima = [mana for row in cloud for mana in row["mana"]]
    seen = [mana for mana in minima if mana is not None]
    peak = max((row["attackers"] for row in cloud), default=0)
    values = ",".join("-" if mana is None else f"{mana:.1f}%" for mana in minima) or "-"
    results.append(box("healer-mana", any(mana < 10 for mana in seen),
                       cloud_ready and bool(seen) and len(seen) == len(minima) and peak >= 4,
                       f"fights={values} peak-attackers={peak}", "limit=10%"))
    return 1 if 1 in results else max(results)


if __name__ == "__main__":
    sys.exit(main())
