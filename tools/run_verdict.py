#!/usr/bin/env python3
"""Check the saved evidence for one full dungeon run."""

import argparse
from bisect import bisect_right
from collections import Counter, defaultdict, deque
from dataclasses import dataclass
import gzip
import json
import math
from pathlib import Path
import re
import sys
from urllib.parse import unquote

if __name__ == "__main__":
    sys.dont_write_bytecode = True

sys.path.append(str(Path(__file__).resolve().parents[1] / "forever" / "tools"))
from plan_scout import load_plan_migrations


EVENT = re.compile(r"\bevent\s+(?=seq=)")
OLD_EVENT = re.compile(r"(?:^|\s)#(\d+)\s+t=(\d+)\s+([\w-]+)\b")
OLD_PREFIX = re.compile(r"(?:^|\s)#(\d+)\s+t=")
STATUS = re.compile(r"\brun\s+(?=lead=)")
END = re.compile(r"\brun-end\s+")
HELP = {
    "bring", "catch-up", "door-walked-through", "far-combat-dropped", "help", "member-floor-rescue", "move-skip",
    "place-unstick", "rescue-teleport", "ride-place", "self-recover", "wipe-return",
}
REVIVE_HELP = ("teleported dead", "raised by the teleport", "ghost teleported")
HELD_UNIT = r"(?:entry \d+|\d+|possessed by \d+: [^,()]+) \((?:cannot be attacked|held at low health)\)"
HELD_UNITS = re.compile(rf"{HELD_UNIT}(?:, {HELD_UNIT})*")
COMBAT_DROP = re.compile(r"the party's combat with (.+) is dropped \(the run goes on\)\.?$")
END_KINDS = {"stop", "until", "done"}
NO_HELP = END_KINDS | {
    "bag-clear", "body-lap-arm", "body-lap-cache", "body-lap-handoff", "body-lap-retire", "body-pull-aggro",
    "body-pull-join", "body-pull-outsider", "body-pull-recall", "body-pull-refused", "body-pull-walk", "boss-rose",
    "buy", "cc", "cc-clear", "chase-floor", "clawbert-eat", "clear", "cloud-step", "death",
    "deferred-open-done", "deferred-open-given-up", "deferred-open-return", "direct-across-refused",
    "door-open-given-up", "door-veto",
    "event-hp", "event-partner-wait", "event-probe", "fight-end", "gate-wait",
    "gather-stop", "gather-wait", "gossip", "guard-chase-skipped", "guide-act", "hazard-rest",
    "hazard-rest-end", "hazard-stuck", "hazard-wait", "hold", "hook", "interrupt", "item", "kill-order",
    "late-answer-dropped", "lead-corpse", "lead-dead", "lead-revive", "leave-later", "ledge-hold", "left",
    "loot", "loot-ahead", "los-pull-end", "move-retry", "object", "off-map", "open", "order",
    "patrol-gate-counted", "patrol-gate-narrow", "patrol-gate-second-over", "pause", "post-clear-tether",
    "post-clear-tether-end", "pull", "pull-cancelled", "pull-no-answer", "pull-skipped", "pull-step-cap",
    "pull-start-refused",
    "quest", "raise-walk", "release", "report", "repull", "respawned-pack-cleared", "rest", "rest-walk-skipped",
    "rest-walk-stop-refused", "resume", "return-gate", "ritual", "roster", "runner", "self-recover-stop",
    "side-room", "skip-refused",
    "stand-pull-adopt", "stand-pull-ahead-blocked", "stand-pull-away-regroup", "stand-pull-fight-back",
    "stand-pull-hold-released", "stand-pull-intercept", "stand-pull-member-recall", "stand-pull-no-los",
    "stand-pull-open", "stand-pull-order", "stand-pull-shot-abort", "stand-pull-shot-los-failed",
    "stand-pull-shot-recall", "stand-pull-tank-hold", "stand-pull-tank-hold-lifted", "stand-pull-tank-wait",
    "stand-pull-tank-wait-end", "start", "step", "target-change", "too-far-leg", "use", "wipe",
    "wipe-return-refused", "zero-match",
}
CROSSING_KINDS = {"ride", "lift", "move_hop_exact", "portal"}
OPTIONAL_BOSS = 4096  # kPlanFlagSkipUnreachable
OPTIONAL_SUMMON = re.compile(r"\bcannot be summoned here\b.*\bthe run\b.*\bgoes on\.?$")
WAIVED_BOSS = re.compile(r"\bboss (\d+) \(step (\d+), waived(?:: ([^)]*))?\)")
SKIPPED_PACK = re.compile(
    r"\b(?:pack(?: at [^;]+?)? skipped, not cleared: [^;]+"
    r"|shared pack not cleared: [^;]+(?:; [^;]+?, \d+(?:\.\d+)? yd from the lead)?"
    r"|the end of leg [^;]+?: the deferred pack of step [^;]+? was never within reach: skipped, not cleared"
    r"|\d+ packs? left alive \(deferred, not reachable from this floor\): [^;)]+)"
)
FIGHT_RECORD_UNIT = r"\d+ 0x\S+ (?:last )?\d+% \((?:[^()]|\([^()]*\))*\)"
PACK_LOOK = re.compile(
    r"\b(?:\d+ left within \d+(?:\.\d+)? yd out of the party's reach \([^;)]+\)"
    r"|not-cleared: no member of the step matched a spawn of this map"
    r"|pack not cleared: left patroller [^;]+"
    r"|[^;]+?: skipped, not cleared \(the plan marks him out of reach\)"
    rf"|its fight record left alive: {FIGHT_RECORD_UNIT}(?:, {FIGHT_RECORD_UNIT})*)"
)
STEP_REASON_KEYWORDS = re.compile(r"not cleared|left alive|skipped")
ONE_UNREACHABLE = "pack skipped, not cleared: 1 units out of reach after 3 pulls that killed nothing"
WALKED_AWAY_BOSS = "10435"
BOSS_WALKED_AWAY = re.compile(
    rf"\bboss {WALKED_AWAY_BOSS} is alive\b[^;]*?: skipped, not cleared \(he stays alive elsewhere after his wait\)"
)
NEAREST_LEFT = re.compile(r"\bnearest of its units left: (\d+) 0x\S+ (\d+(?:\.\d+)?) yd from the centre"
                          r"[^;()]*\(([^()]+)\)")
WINDOW_MS = 1500
MAX_WALK_RISE_RATIO = 1.2
LIMIT = 3
EVIDENCE = {
    1: "complete events",
    2: "complete events",
    3: "complete events and final --status",
    4: "shipped --plan and final --status",
    5: "party --trace with AiPlayerbot.RunTrace.Enabled and matching events and --plan",
    6: "complete events",
}


@dataclass(frozen=True)
class Event:
    seq: int
    t: int
    kind: str
    step: int | None
    why: str

    def place(self, reason=None):
        return place(self.t, self.step, reason or (f"{self.kind}: {self.why}" if self.why else self.kind))


@dataclass
class Trace:
    frames: dict
    tanks: set
    problems: list


@dataclass(frozen=True)
class Sample:
    position: tuple
    run_speed: float
    ghost_speed: float | None
    moving: bool


def fields(line):
    return dict(re.findall(r"(?:^|\s)(\w+)=([^\s]*)", line))


def number(record, key, default=None):
    value = record.get(key, "")
    return int(value) if re.fullmatch(r"[0-9]+", value) else default


def parse_event(line):
    match = EVENT.search(line)
    if match:
        row = fields(line[match.end():])
        seq, t, kind = number(row, "seq"), number(row, "t"), row.get("kind")
        why = row.get("why", "")
    else:
        match = OLD_EVENT.search(line)
        if not match:
            return None
        seq, t, kind = int(match[1]), int(match[2]), match[3]
        tail = line[match.end():]
        head, _, why = tail.partition(" why=")
        row = fields(head)
        why = re.sub(r"\s+#\S+$", "", why.rstrip())
    if seq and t is not None and kind:
        return Event(seq, t, kind, number(row, "step"), unquote(why))
    return None


def read_status(lines):
    status = {}
    for line in lines:
        match = STATUS.search(line)
        if match:
            status = fields(line[match.end():])
    return status


def place(t, step, reason):
    return {"t": t, "step": step, "reason": " ".join(reason.split())}


def read_events(lines):
    by_seq, problems = {}, []
    damaged = {}
    last = 0
    for line in lines:
        event = parse_event(line)
        if event:
            previous = by_seq.setdefault(event.seq, event)
            same_place = (previous.t, previous.kind, previous.step) == (event.t, event.kind, event.step)
            if not same_place or not (previous.why.startswith(event.why) or event.why.startswith(previous.why)):
                problems.append(event.place(f"conflicting readings of seq {event.seq}"))
            elif len(event.why) > len(previous.why):
                by_seq[event.seq] = event
        elif match := EVENT.search(line):
            row = fields(line[match.end():])
            damaged[number(row, "seq")] = number(row, "t")
        elif match := OLD_PREFIX.search(line):
            damaged[int(match[1])] = None
        match = END.search(line)
        if match:
            last = max(last, number(fields(line[match.end():]), "last", 0))
    for seq, t in damaged.items():
        if seq not in by_seq:
            problems.append(place(t, None, f"damaged event at seq {seq}" if seq else "damaged event"))
    return [by_seq[seq] for seq in sorted(by_seq)], last, problems


def sequence_gaps(events, last):
    expected = 1
    for event in events:
        if event.seq > expected:
            yield event.place(f"missing seq {expected} through {event.seq - 1}")
        expected = event.seq + 1
    if expected <= last:
        yield place(None, None, f"missing seq {expected} through {last}")


def rule(number, name, failures=(), missing=(), notes=()):
    verdict = "FAIL" if failures else "NOT SEEN" if missing else "PASS"
    places = sorted(failures or missing, key=lambda entry: entry["t"] if entry["t"] is not None else math.inf)
    return {"number": number, "name": name, "verdict": verdict, "places": (places + list(notes))[:LIMIT]}


def until_stop(why):
    return why.lower().startswith(("stopped before step ", "until "))


def completion(starts, ends, status, gaps):
    start, end = (starts[0] if starts else None), (ends[-1] if ends else None)
    failures = [event.place("multiple start events") for event in starts[1:]]
    failures.extend(event.place("multiple end events") for event in ends[:-1])
    missing = list(gaps)
    if start is None or start.step is None:
        missing.append(place(None, None, "start step missing"))
    elif start.step != 0:
        failures.append(start.place("started after step 0"))
    ended_early = end is not None and (end.kind != "done" or until_stop(end.why))
    if end is None:
        missing.append(place(None, None, "end event missing"))
    elif ended_early:
        failures.append(end.place())
    state, step, steps = status.get("state"), number(status, "step"), number(status, "steps")
    note = unquote(status.get("note", ""))
    short = state == "done" and step is not None and steps is not None and step < steps
    if not ended_early and (state == "stopped" or short or until_stop(note)):
        failures.append(place(number(status, "elapsed"), step, note if until_stop(note) else "ended before plan end"))
    return rule(1, "start and finish", failures, missing)


def step_kind(rows, step):
    return rows[step]["kind"] if rows is not None and step is not None and step < len(rows) else ""


def tank_death_evidence(events, lead, tanks):
    by_member = defaultdict(list)
    notices = []
    for event in events:
        if event.kind == "lead-dead":
            notices.append(event)
        elif event.kind == "death":
            member, separator, _ = event.why.partition(" killed by ")
            if separator:
                by_member[member].append(event)
    if not lead and notices:
        match = re.match(r"the lead bot (.+?) has been dead for ", notices[0].why)
        lead = match[1] if match else ""
    deaths = [event for tank in tanks | {lead} for event in by_member[tank]]
    # A delayed lead-dead notice can name a later step than the recorded death.
    if not by_member[lead]:
        deaths.extend(notices)
    by_step, repeated = Counter(), []
    for event in sorted(deaths, key=lambda item: item.seq):
        by_step[event.step] += 1
        if event.step is not None and by_step[event.step] == 2:
            repeated.append(event.place("tank died twice at this step"))
    return repeated, len(deaths), len(notices)


def incidents(events, rows, status, gaps, final_status, tanks):
    wipes_pauses = [event.place() for event in events if event.kind in {"wipe", "pause"}]
    repeated, deaths, notices = tank_death_evidence(events, unquote(status.get("lead", "")), tanks)
    helps, missing_help, help_notes = [], list(gaps), []
    for event in events:
        kind = event.kind
        if kind in HELP:
            helps.append(event.place())
        elif kind == "combat-drop":
            match = COMBAT_DROP.fullmatch(event.why)
            units = match[1] if match else event.why
            (help_notes if HELD_UNITS.fullmatch(units) else helps).append(event.place())
        elif kind == "portal-bring":
            if step_kind(rows, event.step) != "portal":
                helps.append(event.place())
        elif kind == "revive-teleport":
            if re.search(r"\bput beside the lead\.?$", event.why) and not re.search(
                    r"\bteleport (?:refused|held back)\b", event.why):
                helps.append(event.place())
        elif kind == "revive":
            if any(phrase in event.why for phrase in REVIVE_HELP):
                helps.append(event.place())
        elif kind not in NO_HELP:
            missing_help.append(event.place(f"unknown event kind {kind}"))
    observed = {event.kind for event in events}
    for key, kind, places in (("wipes", "wipe", wipes_pauses), ("pauses", "pause", wipes_pauses),
                              ("skips", "move-skip", helps), ("door_walked_through", "door-walked-through", helps)):
        count = number(status, key, 0)
        if count and kind not in observed:
            places.append(place(number(status, "elapsed"), number(status, "step"), f"{key}={count}"))
    if not final_status or ("skips" in status and number(status, "skips") is None):
        missing_help.append(place(None, None, "final status needed for skips"))
    name = f"wipes, pauses and tank deaths (tank deaths={deaths}, lead-dead notices={notices})"
    return (rule(2, name, wipes_pauses + repeated, gaps), rule(3, "help and skips", helps, missing_help, help_notes))


def bosses(rows, status, end, final_status, events):
    if rows is None:
        return rule(4, "bosses", missing=[place(None, None, "shipped plan unavailable")])
    have_states = final_status and "boss" in status
    states = dict(re.findall(r"(?:^|;)(\d+):(alive|dead|waived)(?=;|$)", status["boss"])) if have_states else {}
    done_note = end.why if end else ""
    note = unquote(status.get("note", "")) if final_status else ""
    waivers = {(entry, int(step) - 1): why for entry, step, why in WAIVED_BOSS.findall(done_note + " " + note)}
    last_walkaway_boss_row = max((i for i, row in enumerate(rows)
                                 if row["kind"] == "boss" and str(row["entry"]) == WALKED_AWAY_BOSS), default=-1)
    # A step event names the row entered after the boss walked away.
    walkaways = {event.step - 1 for event in events if event.kind == "step" and event.step is not None
                 and BOSS_WALKED_AWAY.search(event.why)}
    failures, notes, missing = [], [], []
    if not have_states:
        missing.append(place(None, None, "final boss status missing"))
    t = end.t if end else number(status, "elapsed")
    found = False
    for step, row in enumerate(rows):
        if row["kind"] != "boss" or not row["entry"]:
            continue
        found = True
        entry = str(row["entry"])
        waiver = waivers.get((entry, step))
        if entry == WALKED_AWAY_BOSS and step < last_walkaway_boss_row and step in walkaways and waiver == "still alive":
            continue
        state = "waived" if waiver is not None else states.get(entry, "unread")
        comment = row.get("comment") or ""
        optional = (row.get("flags") or 0) & OPTIONAL_BOSS or OPTIONAL_SUMMON.search(comment)
        optional = optional or ("waived when absent" in comment and waiver == "not found")
        if optional:
            notes.append(place(t, step, f"optional boss {entry} {state}"))
        elif state == "waived" or (have_states and state != "dead"):
            failures.append(place(t, step, f"boss {entry} {state}"))
    if not found:
        missing.append(place(None, None, "shipped plan has no boss rows"))
    return rule(4, "bosses", failures, missing, notes)


def trace_records(path):
    opener = gzip.open if path.suffix == ".gz" else open
    with opener(path, "rt", encoding="utf-8") as handle:
        for line_no, line in enumerate(handle, 1):
            if not line.strip():
                continue
            try:
                record = json.loads(line)
            except ValueError:
                raise ValueError(f"invalid JSON on trace line {line_no}") from None
            if not isinstance(record, dict):
                raise ValueError(f"invalid record on trace line {line_no}")
            yield record


def trace_frames(paths, map_id, secs):
    trace = Trace(defaultdict(dict), set(), [])
    maps, run_ids = set(), set()
    missing_map = False
    duration = 0
    for path in paths:
        try:
            for record in trace_records(path):
                kind = record.get("k")
                if record.get("run"):
                    run_ids.add(record["run"])
                if kind == "party" and record.get("role") == "tank" and record.get("name"):
                    trace.tanks.add(record["name"])
                elif kind == "frame":
                    t = record["t"]
                    if type(t) is not int or t < 0 or not isinstance(record["bots"], list):
                        raise ValueError("bad frame")
                    samples = trace.frames[t]
                    for bot in record["bots"]:
                        position = tuple(float(bot[axis]) for axis in ("x", "y", "z"))
                        if not all(map(math.isfinite, position)):
                            raise ValueError("bad position")
                        alive = bot["al"] not in (False, 0)
                        ghost = not alive and bot.get("ghost") in (True, 1)
                        speed = float(bot["ghost_speed"]) if ghost and "ghost_speed" in bot else None
                        if speed is not None and (not math.isfinite(speed) or speed < 0):
                            raise ValueError("bad ghost speed")
                        run_speed = 7 * (1.6 if bot.get("speed_boost") in (True, 1) else 1) if alive else 0
                        if alive and "run_speed" in bot:
                            raw_speed = bot["run_speed"]
                            try:
                                run_speed = float(raw_speed)
                            except (TypeError, ValueError, OverflowError):
                                run_speed = 0
                            if isinstance(raw_speed, bool) or not math.isfinite(run_speed) or run_speed <= 0:
                                trace.problems.append(place(t / 1000, None, "bad run speed"))
                                continue
                        sample = Sample(position, run_speed, speed, ghost and bot.get("mv") in (True, 1))
                        guid = bot["g"]
                        if samples.setdefault(guid, sample) != sample:
                            trace.problems.append(place(t / 1000, None, "conflicting bot samples"))
                elif kind == "end":
                    duration = max(duration, record["t"])
                    counters = record.get("counters", {})
                    if counters.get("dropped") or counters.get("truncated"):
                        trace.problems.append(place(record["t"] / 1000, None, "trace dropped records or was cut short"))
                elif kind == "header":
                    if type(record.get("map")) is int:
                        maps.add(record["map"])
                    else:
                        missing_map = True
                    if record.get("scope") == "bot":
                        trace.problems.append(place(None, None, "trace covers only one bot"))
        except (OSError, EOFError, ValueError, AttributeError, TypeError, KeyError, OverflowError):
            trace.problems.append(place(None, None, "trace file missing or unreadable"))
    wrong_maps = maps - {map_id} if map_id is not None else set()
    mismatch = []
    if missing_map or (trace.frames and not maps):
        mismatch.append("trace map missing or invalid")
    if wrong_maps:
        mismatch.append(f"trace map {min(wrong_maps)} differs from plan map {map_id}")
    if len(run_ids) > 1:
        mismatch.append("trace files have different run IDs")
    elapsed = max(duration, max(trace.frames, default=0))
    if secs is not None and elapsed > secs * 1000 + max(5000, secs * 100):
        mismatch.append("trace is longer than the run")
    if mismatch:
        return Trace({}, set(), [place(None, None, reason) for reason in mismatch])
    return trace


def movement(events, rows, trace, secs):
    frames, missing = trace.frames, list(trace.problems)
    if not frames:
        return rule(5, "jumps", missing=missing or [place(None, None, "trace frames missing")])
    times = sorted(frames)
    if secs is None or times[0] > WINDOW_MS or times[-1] + WINDOW_MS < secs * 1000:
        missing.append(place(None, None, "trace does not cover the run"))

    transitions = [(event.t * 1000, event.step) for event in events
                   if event.kind in {"start", "step"} and event.step is not None
                   and not event.why.startswith("not-cleared:")]
    transitions.sort(key=lambda transition: transition[0])
    step_times = [t for t, _ in transitions]
    failures, explained, history = [], [], {}
    compared = False
    previous_time = times[0]
    for t in times:
        if secs is not None and t >= (secs + 1) * 1000:
            break
        step_index = bisect_right(step_times, t) - 1
        step = transitions[step_index][1] if step_index >= 0 else None
        if t - previous_time > WINDOW_MS:
            missing.append(place(t / 1000, step, "gap between trace frames exceeds 1.5 s"))
        previous_time = t
        history = {guid: history.get(guid, deque()) for guid in frames[t]}
        for guid, sample in frames[t].items():
            x, y, z = sample.position
            samples = history[guid]
            walked_since = t
            while samples and t - samples[0][0] > WINDOW_MS:
                samples.popleft()
            if samples:
                compared = True
                last_t, previous, previous_walked_since = samples[-1]
                distance = math.dist(previous.position, sample.position)
                dt = (t - last_t) / 1000
                if sample.ghost_speed is not None and previous.ghost_speed is not None:
                    ghost_limit = max(sample.ghost_speed, previous.ghost_speed) * dt + 0.2
                    if (sample.moving or previous.moving) and distance <= ghost_limit:
                        samples.clear()
                if sample.run_speed and previous.run_speed:
                    walk_limit = max(sample.run_speed, previous.run_speed) * dt + 0.2
                    prev_x, prev_y, prev_z = previous.position
                    pair_flat = math.hypot(x - prev_x, y - prev_y)
                    if distance <= walk_limit and z - prev_z <= MAX_WALK_RISE_RATIO * pair_flat:
                        walked_since = previous_walked_since
            for earlier, old_sample, _ in samples:
                old_x, old_y, old_z = old_sample.position
                flat, up = math.hypot(x - old_x, y - old_y), z - old_z
                walked = walked_since <= earlier < samples[-1][0] and up <= MAX_WALK_RISE_RATIO * flat
                if (flat <= 12 and up <= 6) or walked:
                    continue
                reason = f"jump {flat:.1f} yd flat, {up:+.1f} yd up in {(t - earlier) / 1000:g} s"
                jump_step = step
                authored = step_kind(rows, step)
                # A landing can advance the step before the first frame at the new position.
                crossed_step = step_index > 0 and bisect_right(step_times, samples[-1][0]) == step_index
                if rows and step is not None and 0 < step <= len(rows) and crossed_step:
                    previous_step = transitions[step_index - 1][1]
                    if previous_step == step - 1 and rows[previous_step]["kind"] in CROSSING_KINDS:
                        jump_step, authored = previous_step, rows[previous_step]["kind"]
                if authored in CROSSING_KINDS:
                    explained.append(place(t / 1000, jump_step, f"{reason}, explained by {authored}"))
                elif not authored:
                    if rows is None:
                        why = "shipped plan unavailable"
                    elif step is None:
                        why = "no start or step event at or before this jump"
                    else:
                        why = f"step {step} is outside the shipped plan"
                    missing.append(place(t / 1000, step, f"{reason}, {why}"))
                else:
                    failures.append(place(t / 1000, step, reason))
                samples.clear()
                walked_since = t
                break
            samples.append((t, sample, walked_since))
    if not compared:
        missing.append(place(None, None, "no comparable bot samples"))
    return rule(5, "jumps", failures, missing, explained)


def enemies_left(events, gaps):
    skipped, nearby = defaultdict(list), defaultdict(list)
    for event in events:
        look_notes = PACK_LOOK.findall(event.why) + BOSS_WALKED_AWAY.findall(event.why)
        skipped_packs = SKIPPED_PACK.findall(event.why)
        if "the row's own pack is dead" not in event.why:
            for entry, yards, why in NEAREST_LEFT.findall(event.why):
                look_notes.append(f"entry {entry} {yards} yd ({why})")
        if not (skipped_packs or look_notes) and event.kind == "step" and STEP_REASON_KEYWORDS.search(event.why):
            look_notes.append(f"unknown text: {event.why}")
        for note in skipped_packs:
            (nearby if note.startswith(ONE_UNREACHABLE) else skipped)[event.step].append((event.t, note))
        for note in look_notes:
            nearby[event.step].append((event.t, note))

    failures = []
    for step, notes in skipped.items():
        t, reason = notes[0]
        if len(notes) > 1:
            rest = "; ".join(f"t={time}: {note}" for time, note in notes[1:])
            reason = f"{len(notes)} notes: {reason}; {rest}"
        failures.append(place(t, step, reason))
    result = rule(6, "steps with enemies left", failures, gaps)
    extra = len(failures) - LIMIT
    if extra > 0:
        result["places"][-1]["reason"] += f" ({extra} more failing {'step' if extra == 1 else 'steps'})"
    for step, notes in nearby.items():
        count = f"{len(notes)} notes: " if len(notes) > 1 else ""
        reason = "; ".join(note for _, note in notes)
        result["places"].append(place(notes[0][0], step, f"LOOK {count}{reason}"))
    return result


def evaluate(lines, status, paths, requested_plan):
    events, last, gaps = read_events(lines)
    starts = [event for event in events if event.kind == "start"]
    ends = [event for event in events if event.kind in END_KINDS]
    start, end = (starts[0] if starts else None), (ends[-1] if ends else None)
    start_plan = start.why.partition(" (")[0] if start else ""
    plan = requested_plan or status.get("plan") or start_plan
    plan = plan if re.fullmatch(r"[a-zA-Z0-9_-]+", plan) else None
    if plan and status.get("plan", plan) != plan:
        status = {}
    status_seq = number(status, "ev")
    elapsed = number(status, "elapsed")
    final_status = bool(status_seq) and status.get("state") in {"done", "stopped"} and elapsed is not None
    if end and (not final_status or status_seq < end.seq or elapsed != end.t):
        final_status = False
    gaps.extend(sequence_gaps(events, max(last, status_seq or 0)))
    if start is None or end is None:
        gaps.append(place(None, None, "run start or end missing"))
    rows = map_id = None
    if plan:
        try:
            _, map_id, steps, _ = load_plan_migrations(plan)
            rows = [steps[key] for key in sorted(steps)]
        except SystemExit:
            if not requested_plan and not status.get("plan"):
                plan = None
    secs = end.t if end else elapsed
    trace = trace_frames(paths, map_id, secs)
    deaths = sum(event.kind == "death" for event in events)
    deaths = max(deaths, number(status, "member_deaths", number(status, "deaths", 0)))
    rules = [
        completion(starts, ends, status if final_status else {}, gaps),
        *incidents(events, rows, status if final_status else {}, gaps, final_status, trace.tanks),
        bosses(rows, status, end, final_status, events),
        movement(events, rows, trace, secs),
        enemies_left(events, gaps),
    ]
    states = {entry["verdict"] for entry in rules}
    verdict = "FAIL" if "FAIL" in states else "INCOMPLETE" if "NOT SEEN" in states else "PASS"
    return {"verdict": verdict, "plan": plan, "steps": number(status, "steps", len(rows) if rows is not None else None),
            "deaths": deaths, "secs": secs, "rules": rules}


def display(value):
    if value is None:
        return "-"
    return f"{value:.3f}".rstrip("0").rstrip(".") if isinstance(value, float) else str(value)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("events", type=Path)
    parser.add_argument("--status", type=Path)
    parser.add_argument("--trace", type=Path, action="append", default=[])
    parser.add_argument("--plan")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args(argv)
    try:
        lines = args.events.read_text(encoding="utf-8").splitlines()
    except (OSError, UnicodeError):
        lines = []
    if args.status:
        try:
            status = read_status(args.status.read_text(encoding="utf-8").splitlines())
        except (OSError, UnicodeError):
            status = {}
    else:
        status = read_status(lines)
    report = evaluate(lines, status, args.trace, args.plan)
    if args.json:
        print(json.dumps(report))
    else:
        for result in report["rules"]:
            places, looks = [], []
            for p in result["places"]:
                location = f"t={display(p['t'])} step={display(p['step'])}"
                reason = p["reason"]
                if result["number"] == 6 and reason.startswith("LOOK "):
                    looks.append(f"LOOK {location} reason={reason.removeprefix('LOOK ')}")
                else:
                    places.append(f"{location} reason={reason}")
            print(" | ".join([f"{result['number']} {result['verdict']} {result['name']}", *places]))
            for line in looks:
                print(line)
        summary = " ".join(f"{key}={display(report[key])}" for key in ("plan", "steps", "deaths", "secs"))
        unseen = [f"{result['number']}({EVIDENCE[result['number']]})"
                  for result in report["rules"] if result["verdict"] == "NOT SEEN"]
        if unseen:
            summary += " not_seen=" + ", ".join(unseen)
        print(f"RUN-VERDICT {report['verdict']} {summary}")
    return {"PASS": 0, "FAIL": 1, "INCOMPLETE": 3}[report["verdict"]]


if __name__ == "__main__":
    sys.exit(main())
