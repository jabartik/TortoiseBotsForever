"""Compare ranged combat in two arms of a short try.

Run: python3 tools/live-checks/ranged.py --off off-1.jsonl off-2.jsonl off-3.jsonl
         --on on-1.jsonl on-2.jsonl on-3.jsonl
Use the JSONL party traces. The driver's table gives the separate run safety verdict.
Each trace must be from Blackrock Depths (header map 230). In a copy of each
trace, add the integer header field ranged_chase_own_side from the tester's
recorded AiPlayerbot.RangedChaseOwnSide config line (0 for off, 1 for on).
Use at least three distinct traces per arm, each with a run ID and its matching
end record. A gap over 1.5 sample intervals between frames or at either end of
the recording makes the comparison incomplete. The judge prints the try count and switch per arm.

The movement checks use consecutive frames. Fight time is living bot time in
combat, excluding stun and fear. Circling counts walking with the same target
in range and in sight at both ends of the sample. Own-side uses the horizontal
direction from the enemy to the tank at first hit, then measures the bot against
that direction from its current target. Target-turns checks the interval in
which a turn exceeds 90 degrees and the following sample interval. Hazard exits
are excluded from circling and target-turns.

Stock traces show movement and sampled spells but lack some of the evidence.
When independently measured, include these fields in a copy of the JSONL:
* Bot samples: cc (stunned or feared), in_range and los (for the sampled target).
* Enemy samples: angle (absolute facing in degrees).
* first_hit event: b is the enemy, aligned to the frame with the first hit.
* channel_start and channel_end events: a is the caster and n is the spell ID.
  End events use s = complete, self, or enemy. Include all starts and ends.
  Set s to enemy only if the interrupt source is known to be hostile.

Area counts use living engaged enemies at start and end. Enemy interruptions
are shown separately and excluded from the 80% rate. Sampled stock starts and
ends are reported for context when both sides of the change were recorded. Missing evidence gives NOT SEEN. Exits are 0 for
all PASS, 1 for any FAIL, or 3 for incomplete evidence.
"""

import argparse
from collections import Counter, defaultdict
from hashlib import sha256
from math import dist
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from trace_score import load_trace


RANGED = ("mage", "hunter", "warlock")
ROLES = (*RANGED, "healer")
HAZARD_STEPS = {"avoid aoe", "move away from hazard", "raid bomb runout", "dragon flank"}
SPELLS = {
    "blizzard": {10, 6141, 8427, 10185, 10186, 10187},
    "volley": {1510, 14294, 14295},
    "rain-of-fire": {5740, 6219, 11677, 11678},
}


def role_of(member):
    if member.get("role") == "heal":
        return "healer"
    if member.get("role") == "dps" and member.get("class") in RANGED:
        return member["class"]
    return None


def point(sample):
    if sample is not None and all(axis in sample for axis in "xyz"):
        return tuple(sample[axis] for axis in "xyz")
    return None


def frame_samples(frame):
    return {b["g"]: b for b in frame["bots"]}, {m["g"]: m for m in frame["mobs"]}


def in_fight(bot):
    return bot and bot.get("al") and bot.get("cb") and not bot.get("cc")


def can_reach(bot):
    return bot.get("in_range") is True and bot.get("los") is True


def heading_change(before, after):
    return abs((after["angle"] - before["angle"] + 180) % 360 - 180)


def project(bot, enemy, direction):
    return sum((b - e) * d for b, e, d in zip(bot[:2], enemy[:2], direction))


def movement(trace, totals):
    roles = {g: role_of(member) for g, member in trace.party.items()}
    tanks = [g for g, member in trace.party.items() if member.get("role") == "tank"]
    hits = defaultdict(list)
    hazards = defaultdict(list)
    for event in trace.events:
        if event.get("ev") == "first_hit":
            hits[event["t"]].append(event.get("b"))
        if (event.get("ev") == "reaction_step" and event.get("s") in HAZARD_STEPS
                and event.get("s2", "").startswith("to ")):
            hazards[event.get("a")].append(event["t"])

    first_side = {}
    escaping = set()
    recent_turns = set()
    for left, right in zip(trace.frames, trace.frames[1:]):
        t, end = left["t"], right["t"]
        bots, mobs = frame_samples(left)
        next_bots, next_mobs = frame_samples(right)
        seconds = (end - t) / 1000
        if not 0 < end - t <= trace.interval_ms * 1.5:
            first_side.clear()
            recent_turns.clear()
            escaping.clear()
            continue
        if not any(bot.get("cb") for bot in bots.values()):
            first_side.clear()
        tank = point(bots.get(tanks[0])) if len(tanks) == 1 else None
        first_side = {g: axis for g, axis in first_side.items() if g in mobs and mobs[g].get("cb")}
        for guid in hits[t]:
            enemy = point(mobs.get(guid))
            if tank is not None and enemy is not None and tank[:2] != enemy[:2]:
                first_side.setdefault(guid, (tank[0] - enemy[0], tank[1] - enemy[1]))

        turns = set()
        for guid, before in bots.items():
            role = roles.get(guid)
            after = next_bots.get(guid)
            if not role or not (in_fight(before) and after and after.get("al") and not after.get("cc")):
                continue
            row = totals[role]
            start, finish = point(before), point(after)
            if start is None or finish is None:
                continue
            walking = (before.get("mv") or after.get("mv")) and start != finish
            if before.get("fr") or after.get("fr") or any(t <= h < end for h in hazards[guid]):
                escaping.add(guid)
            hazard = guid in escaping
            if not after.get("mv"):
                escaping.discard(guid)

            if before.get("cc") is not False or after.get("cc") is not False:
                row["cc_unknown"] += seconds
                continue
            row["fight"] += seconds
            target = before.get("tg")
            stable = target is not None and target == after.get("tg")
            reachable = stable and can_reach(before) and can_reach(after)
            if reachable:
                row["reach"] += seconds
                if walking and not hazard:
                    row["walk"] += dist(start, finish)
            elif walking and not hazard and stable and any(
                key not in bot for bot in (before, after) for key in ("in_range", "los")
            ):
                row["range_unknown"] += seconds
            if reachable and not hazard:
                prior_enemy, next_enemy = mobs.get(target), next_mobs.get(target)
                if prior_enemy is not None and next_enemy is not None:
                    if "angle" not in prior_enemy or "angle" not in next_enemy:
                        row["turn_unknown"] += 1
                    elif heading_change(prior_enemy, next_enemy) > 90:
                        turns.add((guid, target))
                # The sample after a turn can contain the first step of the response.
                if (guid, target) in turns or (guid, target) in recent_turns:
                    row["turn_samples"] += 1
                    row["turn_walks"] += bool(walking)

            enemy = point(mobs.get(target))
            if role in RANGED and enemy is not None and target in first_side:
                row["side"] += seconds
                if project(start, enemy, first_side[target]) < 0:
                    row["far"] += seconds
        recent_turns = turns


def channel_counts(trace, counts):
    pending = {}
    frames = iter(trace.frames)
    frame = next(frames, None)
    following = next(frames, None)
    records = sorted(trace.events, key=lambda e: e.get("t", 0))
    for event in records:
        kind = event.get("ev")
        if kind not in ("channel_start", "channel_end"):
            continue
        spell = next((name for name, ids in SPELLS.items() if event.get("n") in ids), None)
        if spell is None:
            continue
        guid, t = event.get("a"), event["t"]
        while following is not None and following["t"] <= t:
            frame, following = following, next(frames, None)
        row = counts[spell]
        if kind == "channel_start" and guid in pending:
            counts[pending.pop(guid)[0]]["unknown"] += 1
        enough_frames = frame is not None and 0 <= t - frame["t"] <= trace.interval_ms
        enemies = None
        if enough_frames:
            enemies = sum(bool(m.get("cb")) and m.get("hp", 0) > 0 for m in frame["mobs"])
        if kind == "channel_start":
            if enemies is None:
                row["unknown"] += 1
            elif enemies >= 3:
                row["started"] += 1
                pending[guid] = (spell, event["n"], t)
            continue
        if guid not in pending or pending[guid][1] != event["n"]:
            continue
        _, _, start = pending.pop(guid)
        cause = event.get("s")
        row["ended"] += 1
        row["finished"] += cause == "complete"
        if cause == "enemy":
            row["enemy"] += 1
        elif frame is None or cause not in ("complete", "self"):
            row["unknown"] += 1
        elif t - start >= 5000 or (enemies is not None and enemies < 2):
            row["good"] += 1
        elif enemies is None:
            row["unknown"] += 1
        else:
            row["short"] += 1
    for spell, _, _ in pending.values():
        counts[spell]["unknown"] += 1

    previous = {}
    previous_time = None
    for frame in trace.frames:
        t = frame["t"]
        if previous_time is None or not 0 < t - previous_time <= trace.interval_ms * 1.5:
            previous = {}
        current = {bot["g"]: bot.get("cs") for bot in frame["bots"] if bot.get("al") and not bot.get("cc")}
        for guid in previous.keys() & current.keys():
            before, after = previous[guid], current[guid]
            if before != after:
                for spell, ids in SPELLS.items():
                    counts[spell]["sample-start"] += after in ids
                    counts[spell]["sample-end"] += before in ids
        previous, previous_time = current, t


def verdict(fails, missing):
    return "FAIL" if fails else "NOT SEEN" if missing else "PASS"


def walk_rate(row):
    if row["fight"] and row["reach"] and not (row["cc_unknown"] or row["range_unknown"]):
        return 60 * row["walk"] / row["fight"]
    return None


def circling(arms):
    fails = False
    missing = False
    values = []
    for role in ROLES:
        off, on = (walk_rate(arm[role]) for arm in arms)
        values.append(f"{role} off={display(off)} on={display(on)}")
        missing |= off is None or on is None
        if on is not None:
            fails |= on > 20 or (off is not None and on > off)
    return verdict(fails, missing), " ".join(values), "yd/min on <=20 and <=off"


def display(value):
    return "-" if value is None else f"{value:.2f}"


def own_side(arms):
    missing = fails = False
    values = []
    for role in RANGED:
        for label, arm in zip(("off", "on"), arms):
            row = arm[role]
            far, fight = row["far"], row["fight"] + row["cc_unknown"]
            percent = 100 * far / fight if row["side"] and fight else None
            unplaced = fight - row["side"]
            values.append(f"{role} {label}={far:.2f}s/{fight:.2f}s unknown={unplaced:.2f}s")
            if label == "on":
                fails |= percent is not None and percent >= 5
                missing |= percent is None or (100 * (far + unplaced) >= 5 * fight and unplaced > 0)
    return verdict(fails, missing), " ".join(values), "on <5% of fight time"


def target_turns(arms):
    values = [sum((arm[role] for role in ROLES), Counter()) for arm in arms]
    walks = [row["turn_walks"] for row in values]
    samples = [row["turn_samples"] for row in values]
    detail = f"off={walks[0]}/{samples[0]} on={walks[1]}/{samples[1]} walks/turn samples"
    missing = not all(samples) or any(row["turn_unknown"] for row in values)
    return verdict(any(walks), missing), detail, "0 walks"


def area_spells(arms):
    values = []
    fails = missing = False
    for label, arm in zip(("off", "on"), arms):
        for spell in SPELLS:
            row = arm[spell]
            values.append(f"{label}/{spell} start={row['started']} end={row['ended']} "
                          f"good={row['good']} short={row['short']} enemy={row['enemy']} "
                          f"finished={row['finished']} unknown={row['unknown']} "
                          f"sample-start={row['sample-start']} sample-end={row['sample-end']}")
        total = sum(arm.values(), Counter())
        judged = total["good"] + total["short"]
        possible = judged + total["unknown"]
        fails |= bool(possible and (total["good"] + total["unknown"]) * 5 < possible * 4)
        missing |= not judged or total["good"] * 5 < possible * 4
    return verdict(fails, missing), " ".join(values), ">=80% lasting >=5s or ending with <2 enemies"


def checked_trace(path, switch, seen_paths, seen_hashes, seen_runs):
    resolved = path.resolve()
    if resolved in seen_paths:
        raise ValueError("duplicate trace path")
    digest = sha256(path.read_bytes()).digest()
    if digest in seen_hashes:
        raise ValueError("duplicate trace content")
    trace = load_trace(path)
    if not trace.header or not trace.complete or trace.bad_lines or not trace.frames:
        raise ValueError("incomplete trace")
    if not trace.run.strip():
        raise ValueError("missing run ID")
    if trace.end.get("run") != trace.run:
        raise ValueError("missing end record for run")
    if trace.run in seen_runs:
        raise ValueError("duplicate trace run")
    if trace.header.get("map") != 230:
        raise ValueError("wrong map or missing map (expected 230)")
    recorded = trace.header.get("ranged_chase_own_side")
    if type(recorded) is not int or recorded != switch:
        raise ValueError(f"missing or wrong RangedChaseOwnSide switch (expected {switch})")
    counters = trace.end.get("counters", {})
    if counters.get("dropped") or counters.get("truncated"):
        raise ValueError("trace dropped records or was truncated")
    samples = [trace.header, *trace.frames, trace.end]
    max_gap = trace.interval_ms * 1.5
    for left, right in zip(samples, samples[1:]):
        start, stop = left.get("t"), right.get("t")
        if type(start) is not int or type(stop) is not int:
            raise ValueError("missing or invalid sample time")
        if not 0 <= stop - start <= max_gap:
            raise ValueError(f"frame gap from {start} to {stop} ms")
    seen_paths.add(resolved)
    seen_hashes.add(digest)
    seen_runs.add(trace.run)
    return trace


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--off", nargs="+", required=True, type=Path)
    parser.add_argument("--on", nargs="+", required=True, type=Path)
    args = parser.parse_args(argv)
    arms = (defaultdict(Counter), defaultdict(Counter))
    casts = (defaultdict(Counter), defaultdict(Counter))
    checks = (
        ("circling", circling, arms), ("own-side", own_side, arms),
        ("target-turns", target_turns, arms), ("area-spell", area_spells, casts),
    )
    seen_paths, seen_hashes, seen_runs = set(), set(), set()
    for switch, (label, paths, moves, channels) in enumerate(zip(("off", "on"), (args.off, args.on), arms, casts)):
        for index, path in enumerate(paths, 1):
            try:
                trace = checked_trace(path, switch, seen_paths, seen_hashes, seen_runs)
            except (OSError, ValueError) as error:
                reason = "input unavailable" if isinstance(error, OSError) else str(error)
                for name, _, _ in checks:
                    print(f"BOX {name} NOT SEEN {label} trace {index}: {reason}")
                return 3
            movement(trace, moves)
            channel_counts(trace, channels)
    print(f"Tries used: off={len(args.off)} (switch=0) on={len(args.on)} (switch=1)")
    if min(len(args.off), len(args.on)) < 3:
        for name, _, _ in checks:
            print(f"BOX {name} NOT SEEN need at least three tries per arm")
        return 3
    statuses = []
    for name, check, data in checks:
        status, value, limit = check(data)
        print(f"BOX {name} {status} {value} | {limit}")
        statuses.append(status)
    return 1 if "FAIL" in statuses else 3 if "NOT SEEN" in statuses else 0


if __name__ == "__main__":
    sys.exit(main())
