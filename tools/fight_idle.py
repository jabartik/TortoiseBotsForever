#!/usr/bin/env python3
"""List idle stretches in saved combat traces."""

import argparse
from bisect import bisect_left, bisect_right
from collections import Counter, defaultdict
from dataclasses import dataclass, field
import gzip
from hashlib import sha256
from itertools import pairwise
import json
import math
from pathlib import Path
import sys
from types import SimpleNamespace
import zlib

if __name__ == "__main__":
    sys.dont_write_bytecode = True

from trace_score import acted, dist3, load_trace, ok_intervals, pct, trace_from_records, trace_records


FAILURES = {"IMPOSSIBLE", "USELESS", "PREREQ", "FAILED"}
MOVEMENT_PREFIXES = ("reach ", "move ", "walk ", "follow ", "flee ", "avoid ", "go ", "stay ")
MOVEMENT_ACTIONS = {
    "avoid", "follow", "flee", "go", "move", "walk", "stay", "jump", "formation station", "runaway",
    "rear flank", "set behind", "tank face away", "hunter step out", "hunter kite step out", "freeze trap step",
    "idle wander", "leave magma", "surface for breath", "prowl behind", "dragon flank", "raid spread",
    "boss tactics stand", "boss tactics seek", "boss tactics spread slot", "boss tactics object anchor",
    "boss tactics step behind", "boss tactics tank post healer", "boss tactics flee", "boss tactics avoid cast",
}
CONTROL = ("stunned", "feared", "asleep")
ROLES = {"tank", "heal", "dps"}
CLASSES = {"druid", "hunter", "mage", "paladin", "priest", "rogue", "shaman", "warlock", "warrior"}
STATUSES = ("idle", "nothing to heal", "cannot act")
AXES = ("x", "y", "z")


def read_trace(path, seen):
    digest = sha256()
    with path.open("rb") as stream:
        compressed = stream.read(2) == b"\x1f\x8b"
    opener = gzip.open if compressed or path.suffix == ".gz" else open

    def lines(stream):
        for line in stream:
            digest.update(line.encode("utf-8"))
            yield line

    def checked(records):
        header = end = None
        previous_frame = -1
        for record in records:
            if record is None:
                raise ValueError("cut or malformed trace record" if header else "not a run trace")
            kind = record.get("k")
            if header is None:
                if kind != "header" or record.get("schema") != "bt-trace" or record.get("v") != 1:
                    raise ValueError("not a run trace (expected a bt-trace v1 header)")
                header = record
            elif kind == "header" or (kind == "end" and end is not None):
                raise ValueError("duplicate trace header or end")
            elif end is not None:
                raise ValueError("cut or malformed trace (records after end)")
            if record.get("run") != header.get("run"):
                raise ValueError("trace records belong to different runs")
            if kind == "frame":
                t = record.get("t")
                if type(t) is not int or t < 0 or t < previous_frame:
                    raise ValueError("invalid frame time or order")
                if t == previous_frame:
                    raise ValueError("duplicate frame time")
                previous_frame = t
            elif kind == "end":
                end = record
            yield record
        if header is None:
            raise ValueError("empty trace")
        if end is None:
            raise ValueError("cut trace (missing end record)")

    with opener(path, "rt", encoding="utf-8") as stream:
        records = checked(trace_records(lines(stream)))
        if opener is gzip.open:
            trace = trace_from_records(records)
        else:
            for _ in records:
                pass
            trace = load_trace(path)

    if digest.digest() in seen:
        raise ValueError("duplicate trace content")
    seen.add(digest.digest())
    counters = trace.end.get("counters", {})
    if not isinstance(counters, dict) or type(counters.get("frames")) is not int:
        raise ValueError("cut trace (end record requires integer counters.frames)")
    if (counters.get("truncated") or counters.get("dropped") or trace.end.get("reason") == "size_cap"
            or counters["frames"] != len(trace.frames)
            or trace.end.get("t", -1) < (trace.frames[-1]["t"] if trace.frames else 0)):
        raise ValueError("cut trace (end record or counters show missing data)")
    if not trace.frames:
        raise ValueError("trace has no frames")
    if not any(frame["bots"] for frame in trace.frames):
        raise ValueError("trace has no member samples")
    return trace


def movement_order(name):
    name = name.partition("::")[0]
    return name in MOVEMENT_ACTIONS or name.startswith(MOVEMENT_PREFIXES)


def activity_intervals(trace):
    actions = [a for a in trace.actions if a.get("res") == "OK" and not movement_order(a.get("name", ""))]
    actions.extend({"g": e.get("a"), "t": e["t"], "res": "OK"} for e in trace.events
                   if e.get("ev") in {"cast", "cast_interrupted", "hit", "death", "combat_off"})
    return ok_intervals(SimpleNamespace(actions=actions))


def health_floor(bots, expected):
    health = [pct(b["hp"], b["mhp"]) for b in bots if b.get("mhp") and "hp" in b]
    whole_party = expected and len(health) == len(bots) and expected.issubset({b["g"] for b in bots})
    return min(health, default=None), bool(whole_party)


def nearby_enemy(bot, map_id, mobs, frame_map, caps):
    if isinstance(bot.get("enemy_within_60"), bool):
        return bot["enemy_within_60"]
    if map_id is not None:
        for mob in mobs:
            if mob.get("map", frame_map) == map_id and mob.get("al", True) and dist3(bot, mob) <= 60:
                return True
        if "nearby_enemies" in caps:
            return False
    return None


@dataclass
class Stretch:
    guid: str
    start: int
    end: int
    map_id: int | None
    anchor: dict
    step: int | None
    target_yards: float | None
    target_entry: int | None
    hp: float | None = None
    healthy: bool = True
    blocked: bool = True
    reasons: set = field(default_factory=set)
    missing: set = field(default_factory=set)
    failures: Counter = field(default_factory=Counter)

    def observe(self, t, hp, party_seen, is_healer, controls, enemy, control_seen):
        self.end = t
        if hp is not None:
            self.hp = hp if self.hp is None else min(self.hp, hp)
        self.healthy &= party_seen and hp is not None and hp >= 90
        reasons = list(controls)
        if enemy is False:
            reasons.append("no enemy within 60 yd")
        self.blocked &= bool(reasons)
        self.reasons.update(reasons)
        if not control_seen:
            self.missing.add("bot control")
        if enemy is None:
            self.missing.add("enemy range")
        if is_healer and not party_seen:
            self.missing.add("whole party health")

    def report(self, trace, trace_number, hits_seen):
        member = trace.party.get(self.guid, {})
        role, cls = member.get("role"), member.get("class")
        status, reason = "idle", None
        if self.blocked:
            status, reason = "cannot act", ", ".join(sorted(self.reasons))
        elif role == "heal" and self.healthy:
            status = "nothing to heal"
        missing = self.missing if hits_seen else self.missing | {"landed hits"}
        return {
            "trace": trace_number, "status": status, "reason": reason, "step": self.step,
            "role": role if role in ROLES else "unknown", "class": cls if cls in CLASSES else "unknown",
            "start_s": self.start / 1000, "seconds": (self.end - self.start) / 1000,
            "map": self.map_id, "position": [self.anchor[axis] for axis in AXES],
            "target_yards": self.target_yards, "target_entry": self.target_entry,
            "lowest_health_pct": self.hp, "not_recorded": sorted(missing),
            "failures": [{"action": name, "result": result, "count": n}
                         for (name, result), n in sorted(self.failures.items(), key=lambda item: (-item[1], item[0]))[:3]],
        }


def stretches(trace, minimum_ms):
    active = {}
    previous = None
    activity = activity_intervals(trace)
    caps = trace.header.get("caps", [])
    roster = sorted((m.get("t", 0), g) for g, m in trace.party.items())
    expected = set()
    member_index = 0
    steps = sorted((e["t"], e.get("step", e.get("n"))) for e in trace.events
                   if e.get("ev") == "step" and type(e.get("step", e.get("n"))) is int)
    interval_ms = trace.interval_ms
    has_party_scope = trace.header.get("scope") == "party"
    for frame in trace.frames:
        t = frame["t"]
        continuous = previous is not None and t - previous <= 2 * interval_ms
        if not continuous:
            yield from (s for s in active.values() if s.end - s.start >= minimum_ms)
            active.clear()
        before = previous + 1 if continuous else t
        bots, mobs = frame["bots"], frame["mobs"]
        if len({b["g"] for b in bots}) != len(bots):
            raise ValueError("duplicate member sample")
        frame_map = frame.get("map", trace.header.get("map"))
        targets = {m["g"]: m for m in [*mobs, *bots]}
        while member_index < len(roster) and roster[member_index][0] <= t:
            expected.add(roster[member_index][1])
            member_index += 1
        hp, party_seen = health_floor(bots, expected)
        continued = {}
        for bot in bots:
            guid = bot["g"]
            if not bot["al"] or not bot["cb"] or bot.get("cs") or acted(activity, guid, before, t):
                continue
            map_id = bot.get("map", frame_map)
            stretch = active.get(guid)
            if stretch is not None and map_id == stretch.map_id and dist3(stretch.anchor, bot) <= 3:
                del active[guid]
            else:
                target_guid = bot.get("tg")
                target = targets.get(target_guid)
                distance = (dist3(bot, target)
                            if target is not None and target.get("map", frame_map) == map_id else None)
                entry = trace.mobs.get(target_guid, {}).get("entry")
                i = bisect_right(steps, (t, math.inf)) - 1
                step = frame.get("step", steps[i][1] if i >= 0 else trace.header.get("step"))
                stretch = Stretch(guid, t, t, map_id, bot, step, distance, entry)
            controls = [state for state in CONTROL if bot.get(state) is True]
            enemy = nearby_enemy(bot, map_id, mobs, frame_map, caps)
            is_healer = trace.party.get(guid, {}).get("role") == "heal"
            control_seen = bool(controls) or "crowd_control" in caps or all(state in bot for state in CONTROL)
            stretch.observe(t, hp, party_seen and has_party_scope, is_healer, controls, enemy, control_seen)
            continued[guid] = stretch
        yield from (s for s in active.values() if s.end - s.start >= minimum_ms)
        active, previous = continued, t
    yield from (s for s in active.values() if s.end - s.start >= minimum_ms)


def count_failures(trace, spans):
    by_member = defaultdict(list)
    for span in spans:
        by_member[span.guid].append(span)
    ends = {guid: [s.end for s in member_spans] for guid, member_spans in by_member.items()}
    for rec in trace.actions:
        guid, result = rec.get("g"), rec.get("res")
        if guid not in ends or result not in FAILURES:
            continue
        start, end = rec["t"], rec.get("tl", rec["t"])
        n = rec.get("n", 1)
        name = rec["name"].partition("::")[0]
        member_spans = by_member[guid]
        i = bisect_left(ends[guid], start)
        while i < len(member_spans) and member_spans[i].start <= end:
            span = member_spans[i]
            if end > start and n > 1:
                # Count evenly spaced merged attempts in the closed span without expanding them.
                width = end - start
                first = max(0, ((span.start - start) * (n - 1) + width - 1) // width)
                after = min(n, ((span.end + 1 - start) * (n - 1) + width - 1) // width)
                count = after - first
            else:
                count = n
            if count > 0:
                span.failures[name, result] += count
            i += 1


def count_coverage(trace, totals, roles):
    max_interval = 2 * trace.interval_ms
    for before, after in pairwise(trace.frames):
        fighting = {b["g"] for b in before["bots"] if b["al"] and b["cb"]}
        if not fighting:
            continue
        elapsed = after["t"] - before["t"]
        totals["combat"] += elapsed
        sampled = fighting.intersection(b["g"] for b in after["bots"])
        if elapsed > max_interval or not sampled:
            totals["gaps"] += 1
            totals["gap_ms"] += elapsed
            continue
        totals["judged"] += elapsed
        sampled_roles = {trace.party.get(guid, {}).get("role") for guid in sampled}
        for role in {role if role in ROLES else "unknown" for role in sampled_roles}:
            roles[role] += elapsed


def report_text(rows, roles, coverage, incomplete):
    def value(v, suffix="", precision=None):
        if v is None:
            return "not recorded"
        return (f"{v:.{precision}f}" if precision is not None else str(v)) + suffix

    for status in STATUSES:
        print(status)
        for row in rows:
            if row["status"] != status:
                continue
            point = ", ".join(f"{axis:.1f}" for axis in row["position"])
            failures = ", ".join(f"{f['action']} {f['result']} ×{f['count']}" for f in row["failures"]) or "-"
            reason = f" | {row['reason']}" if row["reason"] else ""
            missing = ", ".join(row["not_recorded"])
            notes = f" | not recorded ({missing})" if missing else ""
            print(f"trace {row['trace']} | step {value(row['step'])} | {row['role']} {row['class']} | "
                  f"start {row['start_s']:.3f}s | length {row['seconds']:.3f}s | map {value(row['map'])} ({point}) | "
                  f"target {value(row['target_entry'])}, {value(row['target_yards'], ' yd', 1)} | "
                  f"lowest health {value(row['lowest_health_pct'], '%', 1)} | {failures}{reason}{notes}")
    print("Role     Status                Count     Seconds")
    for role, categories in roles.items():
        for status, total in categories.items():
            print(f"{role:<8} {status:<21} {total['count']:>5} {total['seconds']:>11.3f}")
    by_role = ", ".join(f"{role} {seconds:.3f} s" for role, seconds in coverage["judged_seconds_by_role"].items())
    percent = coverage["judged_pct"]
    ratio = f"{percent:.1f}%" if percent is not None else "no sampled combat"
    prefix = "NOT JUDGED ENOUGH " if incomplete else ""
    print(f"{prefix}Combat judged {coverage['judged_seconds']:.3f}/{coverage['combat_seconds']:.3f} s ({ratio}) | "
          f"{by_role} | combat gaps {coverage['combat_gap_count']} ({coverage['combat_gap_seconds']:.3f} s)")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("traces", nargs="+", metavar="TRACE", type=Path)
    parser.add_argument("--min-seconds", type=float, default=15, help="minimum stretch length (default 15)")
    parser.add_argument("--top", type=int, default=20, help="maximum stretches to list (default 20)")
    parser.add_argument("--json", action="store_true", help="write a JSON report")
    args = parser.parse_args(argv)
    if not math.isfinite(args.min_seconds) or args.min_seconds <= 0 or args.top < 0:
        parser.error("--min-seconds must be positive and finite, and --top must be nonnegative")

    seen, rows = set(), []
    elapsed, judged_by_role = Counter(), Counter(dict.fromkeys(ROLES, 0))
    for number, path in enumerate(args.traces, 1):
        try:
            trace = read_trace(path, seen)
            count_coverage(trace, elapsed, judged_by_role)
            spans = list(stretches(trace, args.min_seconds * 1000))
            count_failures(trace, spans)
            hits_seen = "hits" in trace.header.get("caps", [])
            rows.extend(span.report(trace, number, hits_seen) for span in spans)
        except (EOFError, zlib.error, gzip.BadGzipFile):
            print(f"trace {number}: cut or invalid gzip file", file=sys.stderr)
            return 2
        except (OSError, UnicodeError, KeyError, TypeError, AttributeError, OverflowError):
            print(f"trace {number}: unreadable file or malformed trace data", file=sys.stderr)
            return 2
        except ValueError as error:
            print(f"trace {number}: {error}", file=sys.stderr)
            return 2

    rows.sort(key=lambda row: (-row["seconds"], row["trace"], row["start_s"]))
    roles = {}
    for role in sorted(ROLES | {row["role"] for row in rows}):
        roles[role] = categories = {status: {"count": 0, "seconds": 0} for status in STATUSES}
        for row in rows:
            if row["role"] == role:
                total = categories[row["status"]]
                total["count"] += 1
                total["seconds"] += round(row["seconds"] * 1000)
        for total in categories.values():
            total["seconds"] /= 1000
    top = rows[:args.top]
    incomplete = 2 * elapsed["judged"] < elapsed["combat"]
    coverage = {
        "combat_seconds": elapsed["combat"] / 1000,
        "judged_seconds": elapsed["judged"] / 1000,
        "judged_pct": 100 * elapsed["judged"] / elapsed["combat"] if elapsed["combat"] else None,
        "judged_seconds_by_role": {role: ms / 1000 for role, ms in sorted(judged_by_role.items())},
        "combat_gap_count": elapsed["gaps"],
        "combat_gap_seconds": elapsed["gap_ms"] / 1000,
    }
    if args.json:
        print(json.dumps({"stretches": top, "roles": roles, "coverage": coverage}))
    else:
        report_text(top, roles, coverage, incomplete)
    return 3 if incomplete else 0


if __name__ == "__main__":
    sys.exit(main())
