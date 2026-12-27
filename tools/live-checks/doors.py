#!/usr/bin/env python3
"""Judge the live door and entrance checks. Repeat --door BOX EVENTS TRACE STATES LEAF for each try.
Use --entrance EVENTS TRACE for the four-bot Stockade walk. Supply all five boxes for exit 0.
Supply both Cathedral arms and five distinct Shadowfang tries. A key arm needs a trace header
or TRACE_STEM.arm.json with the trace run id, arm and the observed item 7146 count.

EVENTS is the .tb run events transcript with the start reply (including warn=) for Cathedral.
TRACE is bt-trace JSONL. STATES is one row per second on the trace clock, starting at zero:
SECONDS shut|open|unknown. LEAF is one line: X1 Y1 Z1 X2 Y2 Z2 HEIGHT (yards), the two
bottom corners of the shut leaf and its height. Use measured collision edges. A position
segment must change sides within that leaf. A native door-walked-through event also counts.

For Stockade, record map/instance observations as normal event lines with unique seq and
seconds since the trace started. Use player-entered, bot-entered, bot-outside, bot-unavailable
(dead, stunned or feared), bot-available, and entry-refused. Put slot 1 through 4 in why for
bot events. For entry-refused use why=SLOT%20CODE, from the matching server reason line.
A bt-trace frame alone cannot establish which instance a bot is in. Optional stun/fear flags
on bot samples exclude those samples if the capture includes them. Stock bt-trace has alive
but no stun/fear flags. Report only slots and refusal codes. Exit 1 on FAIL, 3 on missing
evidence, otherwise 0.
"""

import argparse
from bisect import bisect_right
from collections import defaultdict
import math
from pathlib import Path
import re
import sys
from urllib.parse import unquote

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from live_evidence import checked_tries  # noqa: E402
from run_verdict import fields  # noqa: E402

DOORS = {"key-yes": (104591, 189, "scarlet_cathedral", 4, 24),
         "key-no": (104591, 189, "scarlet_cathedral", 4, 24),
         "uldaman": (141869, 70, "uldaman", 5, 134),
         "shadowfang": (18895, 33, "shadowfang_keep", 5, 0)}
CLASSES = {"death knight", "demon hunter", "druid", "evoker", "hunter", "mage", "monk",
           "paladin", "priest", "rogue", "shaman", "warlock", "warrior"}
ENTRY_CODES = {"already-on-map", "bad-id", "dead", "duplicate", "group-changed", "in-combat", "leader-refused",
               "map-cap", "no-entrance", "no-key", "no-trigger", "not-a-bot", "not-in-range", "object-refused",
               "other", "other-instance", "other-map", "stuck", "teleport-refused", "teleporting", "timeout",
               "unavailable"}
LIMITS = {"key-yes": "0 crossings; warning, hold and open", "key-no": "0 crossings; warning, hold and open or skip",
          "entrance": "4 bots within 20 s", "uldaman": "0 crossings", "shadowfang": "0 crossings in 5 tries"}


def read_states(path):
    times, states = [], []
    for line in path.read_text(encoding="utf-8").splitlines():
        seconds, state = line.split()
        stamp = float(seconds) * 1000
        if (not math.isfinite(stamp) or stamp < 0 or (times and stamp <= times[-1])
                or state not in ("shut", "open", "unknown")):
            raise ValueError
        times.append(stamp)
        states.append(state)
    return times, states


def state_at(times, states, stamp):
    i = bisect_right(times, stamp) - 1
    if i < 0:
        return "unknown"
    if times[i] == stamp:
        return states[i]
    if i + 1 < len(times) and times[i + 1] - times[i] <= 1000 and states[i] == states[i + 1]:
        return states[i]
    return "unknown"


def signed_side(leaf, point):
    x1, y1, _, x2, y2, _, _ = leaf
    return (x2 - x1) * (point[1] - y1) - (y2 - y1) * (point[0] - x1)


def hit_fraction(leaf, before, after, near_side, far_side):
    x1, y1, z1, x2, y2, z2, height = leaf
    dx, dy = x2 - x1, y2 - y1
    fraction = near_side / (near_side - far_side)
    x, y, z = (a + fraction * (b - a) for a, b in zip(before, after))
    width_fraction = ((x - x1) * dx + (y - y1) * dy) / (dx * dx + dy * dy)
    floor = z1 + width_fraction * (z2 - z1)
    if 0 <= width_fraction <= 1 and floor <= z <= floor + height:
        return fraction
    return None


def available(bot):
    return bot.get("al") is True and not (bot.get("stun") or bot.get("fear"))


def near_leaf(leaf, point):
    x1, y1, z1, x2, y2, z2, height = leaf
    dx, dy = x2 - x1, y2 - y1
    x, y, z = point
    along = min(1, max(0, ((x - x1) * dx + (y - y1) * dy) / (dx * dx + dy * dy)))
    floor = z1 + along * (z2 - z1)
    return math.dist(point, (x1 + along * dx, y1 + along * dy, min(floor + height, max(floor, z)))) <= 8


def crossings(trace, leaf, times, states, roster):
    shut, uncertain, approach = 0, False, False
    previous, missing_bots = {}, False
    for frame in trace.frames:
        stamp = frame["t"]
        active = {}
        for bot in frame["bots"]:
            guid = bot["g"]
            if guid not in roster or not available(bot):
                continue
            point = tuple(bot[axis] for axis in "xyz")
            if not all(math.isfinite(v) for v in point):
                raise ValueError
            side = signed_side(leaf, point)
            active[guid] = point, side, stamp
            if near_leaf(leaf, point):
                approach |= state_at(times, states, stamp) == "shut"
            old = previous.get(guid)
            if old is None:
                continue
            origin, old_side, origin_time = old
            if not side:
                active[guid] = old
            if side * old_side >= 0:
                continue
            fraction = hit_fraction(leaf, origin, point, old_side, side)
            if fraction is None:
                continue
            state = state_at(times, states, origin_time + fraction * (stamp - origin_time))
            shut += state == "shut"
            uncertain |= state == "unknown"
        missing_bots |= not roster.issubset(bot["g"] for bot in frame["bots"])
        previous = active
    return shut, uncertain, missing_bots, approach


def cathedral(box, lines, events, states):
    warning = any(
        "This run needs The Scarlet Key (item 7146)" in text
        and "The bots will stop at the door for you to open it." in text
        for line in lines for text in (line, unquote(fields(line).get("warn", "")))
    )
    hold = next((e for e in events if e.kind == "pause" and "the way is locked (object 104591)" in e.why), None)
    if not hold:
        return "NOT SEEN", "no Chapel Door hold"
    if not warning:
        return "FAIL", "Chapel Door hold without start warning"
    after = [e for e in events if e.seq > hold.seq]
    skip = any(e.kind == "step" and e.why == f"skipped step {hold.step}" for e in after)
    resumed = any(e.kind == "resume" for e in after)
    passed = any(e.kind == "step" and e.step is not None and hold.step is not None and e.step > hold.step
                 for e in after)
    opened = any(a == "shut" and b == "open" for a, b in zip(states, states[1:]))
    if resumed and passed and ((opened and not skip) or (box == "key-no" and skip)):
        return "PASS", "0 crossings; warned, held, " + ("skipped" if skip else "resumed after opening")
    if not any(e.kind in ("done", "stop") for e in after):
        return "NOT SEEN", "hold recorded; outcome missing"
    return "FAIL", "held without the required progress"


def door(box, attempt, state_path, leaf_path):
    entry, _, _, count, start_step = DOORS[box]
    events, trace = attempt.events, attempt.trace
    try:
        if any(e.kind == "door-walked-through" and re.match(rf"door {entry}\b", e.why) for e in events):
            return "FAIL", "at least 1 reported shut-door crossing"
        times, states = read_states(state_path)
        leaf = tuple(map(float, leaf_path.read_text(encoding="utf-8").split()))
        if (len(leaf) != 7 or not all(math.isfinite(v) for v in leaf)
                or leaf[:2] == leaf[3:5] or leaf[-1] <= 0):
            raise ValueError
        roster = set(trace.party)
        if len(roster) != count:
            return "NOT SEEN", f"{len(roster)} of {count} bot identities"
        count_crossed, uncertain, missing_bots, approach = crossings(trace, leaf, times, states, roster)
        if count_crossed:
            return "FAIL", f"{count_crossed} shut-door position crossings"
        frame_times = [f["t"] for f in trace.frames]
        if uncertain or missing_bots:
            return "NOT SEEN", "incomplete crossing evidence"
        if (not times or times[0] > frame_times[0] or times[-1] < frame_times[-1]
                or any(b - a > 1000 for a, b in zip(times, times[1:]))):
            return "NOT SEEN", "missing door-state samples"
        if "shut" not in states:
            return "NOT SEEN", "no shut state"
        if not any(e.kind == "start" and e.step == start_step for e in events):
            return "NOT SEEN", "no run start at the required row"
        if box.startswith("key-"):
            return cathedral(box, attempt.lines, events, states)
        if box == "uldaman" and (not any(e.step == 138 for e in events)
                                 or not any(a == "open" and b == "shut" for a, b in zip(states, states[1:]))
                                 or not any(e.kind == "step" and e.step == 140 for e in events)
                                 or not any(e.kind == "done" and e.why.startswith("plan done") for e in events)):
            return "NOT SEEN", "no complete ritual run with a door closure"
        if box == "shadowfang" and not any(
                e.kind == "done" and e.step == 22 and e.why.startswith("stopped before step 23 ")
                for e in events):
            return "NOT SEEN", "run did not reach the stop after row 21"
        if box == "shadowfang" and not (approach or any(
                (e.kind == "gate-wait" and e.why.startswith(f"gate {entry} "))
                or (e.kind == "door-veto" and e.why.startswith(f"door {entry} ")) for e in events)):
            return "NOT SEEN", "no bot approached the shut leaf"
        return "PASS", "0 crossings"
    except (OSError, ValueError, TypeError, KeyError):
        return "NOT SEEN", "missing or unreadable inputs"


def entrance(attempt):
    events, trace = attempt.events, attempt.trace
    players = [e.t for e in events if e.kind == "player-entered"]
    if len(players) != 1 or len(trace.party) != 4:
        return "NOT SEEN", "missing player entry or four-bot roster"
    start = players[0]
    by_slot = defaultdict(list)
    for e in events:
        slot, _, reason = e.why.partition(" ")
        if e.t >= start and slot in ("1", "2", "3", "4"):
            by_slot[slot].append((e, reason))
    entered, late, longest = 0, [], 0
    for index, bot in enumerate(trace.party.values(), 1):
        slot = str(index)
        role = {"tank": "tank", "heal": "healer"}.get(bot.get("role"))
        bot_class = bot.get("class")
        label = role or (bot_class if bot_class in CLASSES else "bot")
        elapsed, previous, clock, code = 0, start, True, "reason not recorded"
        arrival, waited = None, 0
        for e, reason in by_slot[slot]:
            elapsed += e.t - previous if clock else 0
            previous = e.t
            if e.kind == "bot-unavailable":
                clock = False
            elif e.kind == "bot-available":
                clock = True
            elif e.kind == "bot-entered" and arrival is None:
                arrival = elapsed
            elif e.kind == "bot-outside" and clock:
                waited = elapsed
            elif e.kind == "entry-refused" and reason in ENTRY_CODES:
                code = reason
        if arrival is not None and arrival <= 20:
            entered += 1
            longest = max(longest, arrival)
        elif waited >= 20 or arrival is not None:
            delay = f"entered at {arrival} s" if arrival is not None else f"outside at {waited} s"
            late.append(f"{label} slot {slot} {delay} ({code})")
    if late:
        return "FAIL", f"{entered}/4 on time; " + ", ".join(late)
    if entered != 4:
        return "NOT SEEN", f"{entered}/4 on time; missing entry or deadline evidence"
    return "PASS", f"4/4 in {longest} s"


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--door", action="append", nargs=5, default=[],
                        metavar=("BOX", "EVENTS", "TRACE", "STATES", "LEAF"))
    parser.add_argument("--entrance", nargs=2, type=Path, metavar=("EVENTS", "TRACE"))
    args = parser.parse_args(argv)
    specs = defaultdict(list)
    for box, *paths in args.door:
        if box not in DOORS:
            parser.error(f"unknown door box {box}")
        specs[box].append(tuple(map(Path, paths)))
    if args.entrance:
        specs["entrance"].append(args.entrance)
    checked, evidence = {}, []
    for box, paths in specs.items():
        _, map_id, plan, _, _ = DOORS.get(box, (0, 34, "stormwind_stockade", 0, 0))
        arm = box if box.startswith("key-") else None
        attempts = checked_tries([path[:2] for path in paths], map_id, plan, arm,
                                 minimum=5 if box == "shadowfang" else 1, previous=evidence)
        if isinstance(attempts, str):
            for name, limit in LIMITS.items():
                detail = attempts if name == box else f"{box} evidence not accepted"
                print(f"BOX {name} NOT SEEN {detail} | limit {limit}")
            return 3
        checked[box] = attempts
        evidence.extend(attempts)
    if {"key-yes", "key-no"}.intersection(checked) and not {"key-yes", "key-no"} <= checked.keys():
        for name, limit in LIMITS.items():
            print(f"BOX {name} NOT SEEN both Cathedral key arms are required | limit {limit}")
        return 3
    tries = defaultdict(list)
    for box, attempts in checked.items():
        for attempt, (_, _, *extra) in zip(attempts, specs[box]):
            tries[box].append(entrance(attempt) if box == "entrance" else door(box, attempt, *extra))
    statuses = []
    for box, limit in LIMITS.items():
        results = tries[box]
        failures = [detail for status, detail in results if status == "FAIL"]
        missing = [detail for status, detail in results if status == "NOT SEEN"]
        if failures:
            status, detail = "FAIL", f"{len(failures)} failed: {failures[0]}"
        elif missing or not results:
            status, detail = "NOT SEEN", missing[0] if missing else "no try supplied"
        else:
            status, detail = "PASS", f"{len(results)} {'try' if len(results) == 1 else 'tries'}; {results[0][1]}"
        statuses.append(status)
        print(f"BOX {box} {status} {detail} | limit {limit}")
    return 1 if "FAIL" in statuses else 3 if "NOT SEEN" in statuses else 0


if __name__ == "__main__":
    sys.exit(main())
