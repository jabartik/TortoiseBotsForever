#!/usr/bin/env python3
"""Judge one set of Stratholme short tries.

Pass any of --bait, --double-names, --courtyard, --knockback and --riflemen
with a file stem. Read STEM.ev, STEM.jsonl and, for double-names, courtyard
and knockback, STEM.setup.json. Keep each try's files together. Align trace
time zero with run start. Event steps are zero-based and a step event names the
row entered. The undead route comes from 902fb75e0c.

For double-names, setup JSON contains instance and patrol_guids, an object
mapping spawn IDs "20053676" and "20053650" to their live GUIDs as the trace
writes them. Read both before the pull. Other units with the same entry
do not count as work on the revisits.

For courtyard, setup JSON contains the trace's integer instance and
alive_spawns, the list of live abomination spawn IDs checked after prekill and
before combat. A census missing any required ID refuses the try. Fight starts
are first engagement samples per abomination. All 13 must be sampled for a pass.

For knockback, setup JSON contains instance and landings. For each confirmed
tank knockback, record t in trace milliseconds and nearby, the complete list
of living other-row hostiles within 25 yd at landing. Each has g (trace GUID),
row (zero-based), and x, y, z. The judge checks distance against the tank's
landing sample and follows combat until the try ends. The trace omits idle
enemies and has no knockback marker, so confirm landings and nearby units in
game. Do not infer a landing from an abrupt position change.

Optional disabled_ms contains nonoverlapping [start, end] intervals, on the
trace clock, when the entire party was dead, stunned or feared and unable to
act. Supply it from live observation if applicable. It extends the bait and
riflemen limits. Courtyard gaps use the instance's wave clock.

The trace must show the riflemen fighting and continue through the 60-second
deadline after boss death, even when the run ends sooner. An omitted or
unreadable input yields NOT SEEN. Exit 0 for all passes, 1 for any failure,
or 3 for missing evidence without a failure.
"""

import argparse
from bisect import bisect_left
import json
from math import dist, isfinite
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from run_verdict import END_KINDS, read_events, sequence_gaps
from trace_score import load_trace

ABOMINATIONS = frozenset({
    20053969, 20054002, 20054018, 20054019, 20054020, 20054021, 20054022,
    20054026, 20054027, 20054039, 20054040, 20054041, 20054050,
})
BAIT_ROW, KNOCK_ROW = 180, 39
WAVE_ENTRIES = {10416, 10417}
LIMITS = {
    "bait": "limit=120s",
    "double-names": "limit=no repeat fights",
    "courtyard": "limits=no wipe, tank/healer alive, gaps>=20s, elites<=2",
    "knockback": "limit=no other-row join within 25yd of landing",
    "riflemen": "limit=60s after boss death",
}
MISSING = ("NOT SEEN", "incomplete evidence")


def entered(events, step):
    return next((e.t * 1000 for e in events if e.step == step and
                 (e.kind == "start" or e.kind == "step" and not e.why.startswith("not-cleared:"))), None)


def ended(events):
    return next((e.t * 1000 for e in events if e.kind in END_KINDS), None)


def finished_row(events, next_step):
    at = entered(events, next_step)
    if at is not None:
        return at
    return next((e.t * 1000 for e in events if e.step == next_step and e.kind in END_KINDS
                 and (e.kind == "until" or e.why.startswith(f"stopped before step {next_step + 1} ("))), None)


def frames_between(trace, start, end):
    if start is None or end is None or end < start:
        return []
    return [frame for frame in trace.frames if start <= frame["t"] <= end]


def covered(trace, start, end, frames):
    if not frames or end <= start:
        return False
    cadence = trace.interval_ms * 1.5
    times = [start, *(frame["t"] for frame in frames), end]
    return all(0 <= b - a <= cadence for a, b in zip(times, times[1:]))


def role_ids(trace, role):
    return {guid for guid, member in trace.party.items() if member.get("role") == role}


def xyz(unit):
    return tuple(unit[axis] for axis in "xyz")


def engaged(trace, frame, entries=None):
    party = {bot["g"] for bot in frame["bots"]}
    targets = {bot.get("tg") for bot in frame["bots"] if bot["al"] and bot["cb"]}
    for mob in frame["mobs"]:
        guid = mob["g"]
        if not mob["cb"] or mob["hp"] <= 0:
            continue
        if entries is not None and trace.mobs.get(guid, {}).get("entry") not in entries:
            continue
        if guid in targets or mob.get("tg") in party or any(row[0] in party for row in mob.get("thr", [])):
            yield mob


def first_combat(trace, frames, entries, guids=None):
    return next((frame["t"] for frame in frames for mob in engaged(trace, frame, entries)
                 if guids is None or mob["g"] in guids), None)


def disabled(evidence):
    spans = sorted(evidence.get("disabled_ms", []))
    if any(type(a) is not int or type(b) is not int or not 0 <= a < b for a, b in spans):
        raise ValueError
    if any(b > following for (_, b), (following, _) in zip(spans, spans[1:])):
        raise ValueError
    return spans


def deadline(start, allowance, evidence):
    end = start + allowance
    for a, b in disabled(evidence):
        if a >= end:
            break
        end += max(0, b - max(a, start))
    return end


def bait(events, trace, evidence=None):
    start = entered(events, BAIT_ROW)
    if start is None:
        return MISSING
    if first_combat(trace, frames_between(trace, 0, start - 1), {10411}) is not None:
        return "NOT SEEN", "bait target entered combat before its row"
    limit = deadline(start, 120000, evidence or {})
    finish = finished_row(events, BAIT_ROW + 1)
    end = finish if finish is not None else ended(events)
    frames = frames_between(trace, start, end if end is not None else limit)
    first = first_combat(trace, [f for f in frames if finish is None or f["t"] < finish], {10411})
    if first is not None and first <= limit:
        return "PASS", f"first fight at {(first - start) / 1000:.1f}s"
    if (end is None or end >= limit) and covered(trace, start, limit, frames_between(trace, start, limit)):
        return "FAIL", f"first fight at {(first - start) / 1000:.1f}s" if first is not None else "no fight by deadline"
    timeout = any(e.kind == "step" and e.step == BAIT_ROW + 1 and e.why.startswith("stealth bait:")
                  and re.search(r"did not come within \d+ s", e.why) for e in events)
    return ("FAIL", "bait timed out") if timeout else MISSING


def double_names(events, trace, evidence=None):
    evidence = evidence or {}
    if type(evidence.get("instance")) is not int or evidence["instance"] != trace.header.get("instance"):
        return "NOT SEEN", "same-instance patrol mapping missing"
    targets = {row: evidence.get("patrol_guids", {}).get(spawn)
               for row, spawn in ((77, "20053676"), (82, "20053650"))}
    guids = set(targets.values())
    if None in guids or len(guids) != 2:
        return "NOT SEEN", "both patrol GUIDs required"
    first = entered(events, 72)
    if first is None or first_combat(trace, frames_between(trace, 0, first - 1), {10405}, guids) is not None:
        return "NOT SEEN", "first patrol pull not isolated"
    opening = frames_between(trace, first, finished_row(events, 74))
    if first_combat(trace, opening, {10405}, guids) is None:
        return "NOT SEEN", "no patrol fight at the first pull"
    labels = {}
    for row, guid in targets.items():
        start, end = entered(events, row), finished_row(events, row + 2)
        frames = frames_between(trace, start, end)
        if first_combat(trace, [f for f in frames if f["t"] < end], {10405}, {guid}) is not None:
            labels[row] = "fought"
        else:
            # Both transitions can be in the same event-log second when the wait has nothing to hold.
            window = frames_between(trace, start, end + 1000 if end is not None else None)
            observed = end is not None and covered(trace, start, end + 1000, window)
            empty = observed and first_combat(trace, window, {10405}, {guid}) is None
            labels[row] = "empty" if empty else "unknown"
    status = "FAIL" if "fought" in labels.values() else "NOT SEEN" if "unknown" in labels.values() else "PASS"
    return status, " ".join(f"{row}={label}" for row, label in labels.items())


def courtyard(events, trace, evidence):
    if type(evidence.get("instance")) is not int or evidence["instance"] != trace.header.get("instance"):
        return "NOT SEEN", "same-instance prekill census missing"
    if "alive_spawns" not in evidence:
        return "NOT SEEN", "prekill census missing"
    missing = ABOMINATIONS - set(evidence["alive_spawns"])
    if missing:
        return "FAIL", f"setup refused, {len(missing)} of 13 required spawns missing or dead"
    start = next((e.t * 1000 for e in events if e.kind == "start" and e.step is not None and 412 <= e.step <= 419), None)
    if start is None:
        return MISSING
    finish = finished_row(events, 422)
    end = finish if finish is not None else ended(events)
    if end is None and trace.frames:
        end = trace.frames[-1]["t"]
    frames = frames_between(trace, start, end)
    tanks, healers = role_ids(trace, "tank"), role_ids(trace, "heal")
    roles = tanks | healers
    starts = {}
    peak = 0
    mana = []
    dead = set()
    for frame in frames:
        elites = 0
        for mob in engaged(trace, frame):
            info = trace.mobs.get(mob["g"], {})
            wave = info.get("entry") in WAVE_ENTRIES
            if wave:
                starts.setdefault(mob["g"], frame["t"])
            elites += wave or info.get("rank") in (1, 2, 3)
        peak = max(peak, elites)
        for bot in frame["bots"]:
            if bot["g"] in roles and not bot["al"]:
                dead.add(bot["g"])
            if bot["g"] in healers and bot["al"] and bot.get("pt") == 0 and bot.get("mpw", 0) > 0:
                mana.append(100 * bot["pw"] / bot["mpw"])
    dead.update(e["a"] for e in trace.events if e.get("ev") == "death" and e.get("a") in roles
                and end is not None and start <= e["t"] <= end)
    times = sorted(starts.values())
    gaps = [(b - a) / 1000 for a, b in zip(times, times[1:])]
    gap_text = ",".join(f"{gap:.1f}" for gap in gaps) or "-"
    mana_text = f"{min(mana):.1f}%" if mana else "-"
    detail = f"starts={len(times)}/13 gaps_s={gap_text} elites={peak} healer_mana={mana_text}"
    wipe = any(e.kind == "wipe" and e.t * 1000 >= start and (end is None or e.t * 1000 <= end) for e in events)
    if wipe or dead:
        losses = ",".join(role for role, ids in (("tank", tanks), ("healer", healers)) if dead & ids) or "-"
        return "FAIL", f"{detail} wipe={int(wipe)} dead={losses}"
    continuous = covered(trace, start, end, frames)
    if peak > 2 or continuous and any(gap < 20 for gap in gaps):
        return "FAIL", detail
    all_roles_sampled = all(roles <= {bot["g"] for bot in f["bots"]} for f in frames)
    passed = finish is not None and continuous and len(times) == 13 and tanks and mana and all_roles_sampled
    return ("PASS" if passed else "NOT SEEN"), detail


def knockback(events, trace, evidence):
    start, end = entered(events, KNOCK_ROW), entered(events, 41)
    if end is None:
        end = ended(events)
    tanks = role_ids(trace, "tank")
    if (type(evidence.get("instance")) is not int or evidence["instance"] != trace.header.get("instance")
            or len(tanks) != 1 or start is None):
        return MISSING
    frames = frames_between(trace, start, end)
    times = [frame["t"] for frame in frames]
    distances = []
    incomplete = False
    landings = 0
    for landing in evidence.get("landings", []):
        at = landing["t"]
        if at < start or end is None or at >= end:
            continue
        index = bisect_left(times, at)
        if index >= len(times) or times[index] - at > trace.interval_ms or "nearby" not in landing:
            incomplete = True
            continue
        tank = next((b for b in frames[index]["bots"] if b["g"] in tanks and b["al"]), None)
        if tank is None:
            incomplete = True
            continue
        landings += 1
        nearby = {}
        for enemy in landing["nearby"]:
            if enemy["row"] in (KNOCK_ROW, KNOCK_ROW + 1):
                continue
            distance = dist(xyz(tank), xyz(enemy))
            if not isfinite(distance):
                raise ValueError
            distances.append(distance)
            if distance <= 25:
                nearby[enemy["g"]] = distance
        already = {mob["g"] for mob in engaged(trace, frames[index - 1])} if index > 0 else set()
        for frame in frames[index:]:
            for mob in engaged(trace, frame):
                if mob["g"] in nearby and mob["g"] not in already:
                    return "FAIL", f"other-row enemy joined at landing distance {nearby[mob['g']]:.1f}yd"
        if not covered(trace, at, end, frames[index:]):
            incomplete = True
    if not landings or incomplete:
        return MISSING
    nearest = f"{min(distances):.1f}yd" if distances else "none within 25yd"
    return "PASS", f"landings={landings} nearest={nearest}, no other-row join"


def riflemen(events, trace, evidence=None):
    row = entered(events, 258)
    if row is None:
        return MISSING
    kill = next((e["t"] for e in trace.events
                 if e.get("ev") == "boss_kill" and e.get("n") == 10997 and e["t"] >= row), None)
    if kill is None:
        return MISSING
    limit = deadline(kill, 60000, evidence or {})
    if first_combat(trace, frames_between(trace, row, limit), {11054}) is None:
        return "NOT SEEN", "no riflemen fight recorded"
    following = next((frame["t"] for frame in trace.frames if frame["t"] >= limit), None)
    frames = frames_between(trace, kill, following)
    if not covered(trace, kill, following, frames):
        return MISSING
    quiet = None
    last_fighting = None
    for frame in frames:
        living = [b for b in frame["bots"] if b["al"]]
        if not living or not trace.party or not trace.party.keys() <= {b["g"] for b in frame["bots"]}:
            return MISSING
        if any(b["cb"] for b in living):
            quiet = None
            last_fighting = frame["t"]
        elif quiet is None:
            quiet = frame["t"]
    if quiet is not None and quiet <= limit:
        return "PASS", f"party clear after {(quiet - kill) / 1000:.1f}s"
    if last_fighting is not None and last_fighting >= limit:
        return "FAIL", "party still fighting at deadline"
    return MISSING


def judge(stem, check):
    if stem is None:
        return MISSING
    try:
        with open(f"{stem}.ev", encoding="utf-8") as stream:
            events, last, problems = read_events(stream)
        if problems or list(sequence_gaps(events, last)) or sum(e.kind == "start" for e in events) != 1:
            return "NOT SEEN", "run event sequence incomplete"
        trace = load_trace(f"{stem}.jsonl")
        counters = (trace.end or {}).get("counters", {})
        if (trace.header.get("map") != 329 or trace.header.get("scope") == "bot" or trace.bad_lines
                or not trace.complete or counters.get("dropped") or counters.get("truncated")):
            return "NOT SEEN", "party trace missing, incomplete or on another map"
        path = Path(f"{stem}.setup.json")
        evidence = json.loads(path.read_text(encoding="utf-8")) if path.exists() else {}
        if evidence and evidence.get("instance") != trace.header.get("instance"):
            return "NOT SEEN", "setup instance differs from trace"
        return check(events, trace, evidence)
    except (OSError, ValueError, TypeError, KeyError, AttributeError, IndexError):
        return "NOT SEEN", "input missing or unreadable"


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    checks = {"bait": bait, "double-names": double_names, "courtyard": courtyard,
              "knockback": knockback, "riflemen": riflemen}
    for name in checks:
        parser.add_argument(f"--{name}", metavar="STEM")
    args = parser.parse_args(argv)
    statuses = set()
    for name, check in checks.items():
        status, measured = judge(getattr(args, name.replace("-", "_")), check)
        print(f"BOX {name} {status} {measured} {LIMITS[name]}")
        statuses.add(status)
    if "FAIL" in statuses:
        return 1
    return 3 if "NOT SEEN" in statuses else 0


if __name__ == "__main__":
    raise SystemExit(main())
