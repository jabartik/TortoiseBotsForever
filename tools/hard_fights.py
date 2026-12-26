#!/usr/bin/env python3
"""Compare hard fights in saved dungeon run events."""

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass, field
import json
from pathlib import Path
import re
from statistics import mean
import sys
from urllib.parse import unquote

if __name__ == "__main__":
    sys.dont_write_bytecode = True

from run_verdict import (
    END_KINDS, EVENT, OLD_EVENT, fields, number, parse_event, read_events, read_status, sequence_gaps, until_stop,
)
from plan_scout import listed_entries, load_plan_migrations


PULLS = {"pull", "stand-pull-order"}
PLAN_UNIT_EVENTS = PULLS | {"start", "step", "fight-end"}
SKIPPED = re.compile(r"\b(?:pack skipped, not cleared|pack not cleared):")
SHAPE = re.compile(r"engaged ([^;]+); party min (\d{1,3})%; kills (\d+)(?:;|$)")
DEAD_SAMPLE = re.compile(r"(\d+) 0%(?: victim)?")
DEAD_RECORD = re.compile(r"(\d+) (0x[0-9a-fA-F]+) dead(?=$|[, ;])")
TEXT_LIMIT = 40


@dataclass
class Row:
    leg: int
    seq: int
    comment: str
    units: list
    entry: int | None

    @property
    def key(self):
        return self.leg, self.seq


@dataclass
class Fight:
    hp: int
    kills: int
    entries: list
    alternatives: list = field(default_factory=list)


def plan_rows(steps, units):
    by_row = defaultdict(list)
    for unit in units:
        by_row[unit["leg"], unit["seq"]].append(unit["entry"])
    rows = []
    for (leg, seq), row in sorted(steps.items()):
        entry = row.get("entry") or None
        listed = listed_entries(row)
        creatures = row["kind"] in {"pull", "boss"}
        if entry and creatures:
            listed.add(entry)
        pack = by_row[leg, seq]
        if not entry and creatures:
            entry = next((int(value) for value in (row.get("entries") or "").split(",")
                          if value.strip().isdigit() and int(value)), None)
        # Explicit spawn rows preserve repeated entries. Row entries also cover packs without spawn rows.
        entries = sorted(pack + list(listed - set(pack)))
        rows.append(Row(leg, seq, " ".join((row.get("comment") or "").split()), entries, entry if creatures else None))
    return rows


def read_run(lines):
    events, last, problems = read_events(lines)
    if not events:
        raise ValueError("no events")
    raw = {}
    for line in lines:
        event = parse_event(line)
        if event is None:
            continue
        if event.seq in raw:
            raise ValueError(f"repeated seq {event.seq}")
        match = EVENT.search(line) or OLD_EVENT.search(line)
        raw[event.seq] = fields(line[match.end():].partition(" why=")[0])
    status = read_status(lines)
    problems.extend(sequence_gaps(events, max(last, number(status, "ev", 0))))
    if problems:
        raise ValueError(problems[0]["reason"])
    starts = [event for event in events if event.kind == "start"]
    ends = [event for event in events if event.kind in END_KINDS]
    if len(starts) > 1 or len(ends) > 1:
        raise ValueError("multiple run starts or ends")
    if not starts or not ends:
        raise ValueError("start event missing" if not starts else "end event missing")
    if any(event.kind == "fight-end" and not SHAPE.match(event.why) for event in events):
        raise ValueError("incomplete fight-end")
    return events, raw, status, starts[0], ends[0]


def plan_difference(rows, name, events, raw, status, start, end):
    if start.why.partition(" (")[0] != name or unquote(status.get("plan", name)) != name:
        return "different plan name"
    if start.step != 0 or end.kind != "done" or end.step is not None or until_stop(end.why):
        return "run did not cover the full plan"
    if any(event.kind == "replan" for event in events):
        return "plan was reloaded during the run"
    count = number(status, "steps")
    if count is None:
        count = max(event.step for event in events if event.step is not None) + 1
    if count != len(rows):
        return f"run has {count} rows, plan has {len(rows)}"
    for event in events:
        step = event.step
        if step is None:
            continue
        if step >= len(rows):
            return f"step {step} is outside the plan"
        row = rows[step]
        leg, entry = (number(raw[event.seq], key) for key in ("leg", "unit"))
        if leg is not None and leg != row.leg:
            return f"step {step} has leg {leg}, expected {row.leg}"
        if event.kind in PLAN_UNIT_EVENTS and entry is not None and entry != row.entry:
            return f"step {step} has entry {entry}, expected {row.entry if row.entry is not None else 'none'}"
    return None


def fight_shape(why, seen_dead):
    engaged, hp, kills = SHAPE.match(why).groups()
    kills = int(kills)
    samples = Counter(int(match[1]) for unit in engaged.split(", ") if (match := DEAD_SAMPLE.fullmatch(unit)))
    records = Counter()
    for entry, guid in DEAD_RECORD.findall(why.partition("; record ")[2]):
        if guid not in seen_dead:
            records[int(entry)] += 1
            seen_dead.add(guid)
    # The same corpse can be in both lists, and the record can include older deaths.
    named = samples | records
    entries = named if named.total() <= kills else samples
    return Fight(int(hp), kills, sorted(entries.elements()) if entries.total() <= kills else [])


def run_fights(events, row_count):
    fights, skipped = defaultdict(list), set()
    current = previous = None
    pulls = {}
    seen_dead = set()
    for event in events:
        kind, step, why = event.kind, event.step, event.why
        if kind == "start":
            current = step
        elif kind == "step" and step is not None:
            if why.startswith("not-cleared:"):
                skipped.add(step)
                continue
            if SKIPPED.search(why):
                skipped.add(current)
            if step != current:
                previous = (current, event.t)
                current = step
        elif kind in PULLS and step is not None:
            pulls[step] = event.seq
        elif kind in {"pull-cancelled", "pull-no-answer"}:
            pulls.pop(step, None)
        elif kind == "pull-skipped":
            skipped_step = number(fields(why), "step", step)
            if skipped_step is not None and skipped_step < row_count:
                skipped.add(skipped_step)
        elif kind == "hold" and step is not None and why.startswith("end:") and SKIPPED.search(why):
            skipped.add(step)
        elif kind == "done" and SKIPPED.search(why):
            skipped.add(current)
        elif kind == "fight-end":
            fight = fight_shape(why, seen_dead)
            # An order can outlast a row change and the next order can precede the first fight's delayed end.
            candidates = sorted(pulls, key=pulls.get)
            if not candidates:
                if previous and previous[1] == event.t:
                    candidates.append(previous[0])
                candidates.append(current)
            if step is not None and (not pulls or len(candidates) > 1 or step != current):
                candidates.append(step)
            first, *fight.alternatives = dict.fromkeys(candidates)
            fights[first].append(fight)
            for row in candidates:
                pulls.pop(row, None)
            previous = None
    return fights, skipped


def summarize(rows, runs, below):
    later = defaultdict(set)
    for step, row in enumerate(rows):
        for entry in row.units:
            later[entry].add(step)
    report = []
    for step, row in enumerate(rows):
        totals, skipped_runs, skipped_fights, questions = [], [], [], []
        for run, (fights, skipped) in enumerate(runs, 1):
            at_row = fights.get(step, ())
            hp = min((fight.hp for fight in at_row), default=None)
            kills = sum(fight.kills for fight in at_row)
            totals.append(dict(min_hp=hp, fights=len(at_row), kills=kills, extra=max(0, kills - len(row.units))))
            for fight in at_row:
                if fight.alternatives:
                    questions.append(dict(run=run, rows=[row.key, *(rows[i].key for i in fight.alternatives)]))
            if step not in skipped:
                continue
            skipped_runs.append(run)
            for fight in at_row:
                entries = set(fight.entries)
                candidates = set.intersection(*(later[entry] for entry in entries)) if entries else set()
                matches = {i for i in candidates if i > step}
                foreign = sorted(entry for entry in entries.difference(row.units) if any(i > step for i in later[entry]))
                match = rows[matches.pop()].key if foreign and len(matches) == 1 else None
                skipped_fights.append(dict(run=run, entries=fight.entries, later_entries=foreign, later_row=match))
        minima = [total["min_hp"] for total in totals if total["min_hp"] is not None]
        under = sum(hp < below for hp in minima)
        report.append(dict(leg=row.leg, seq=row.seq, comment=row.comment, units=row.units, runs=totals,
                           mean_hp=mean(minima) if minima else None, below=under, again=under >= 2,
                           skipped_runs=skipped_runs, skipped_fights=skipped_fights, row_questions=questions))
    report.sort(key=lambda row: (not row["skipped_runs"], not row["below"],
                                 row["mean_hp"] if row["mean_hp"] is not None else float("inf")))
    return report


def row_label(key):
    return f"{key[0]}/{key[1]}"


def values(items):
    return ",".join(map(str, items)) or "-"


def row_text(row):
    parts = [f'{row["leg"]}/{row["seq"]} {row["comment"]}'.rstrip(), f'units {values(row["units"])}']
    if row["skipped_runs"]:
        parts.append(f'pack skipped, not cleared in {values(row["skipped_runs"])}')
    for fight in row["skipped_fights"]:
        detail = f'run {fight["run"]} killed entries {values(fight["entries"])}'
        if fight["later_entries"]:
            detail += f' (wrong order, later entries {values(fight["later_entries"])}'
            if fight["later_row"]:
                detail += f' fit {row_label(fight["later_row"])}'
            detail += ")"
        parts.append(detail)
    for run, total in enumerate(row["runs"], 1):
        hp = "-" if total["min_hp"] is None else f'{total["min_hp"]}%'
        parts.append(f'run {run} min {hp}, fights {total["fights"]}, kills {total["kills"]}, extra {total["extra"]}')
    if row["mean_hp"] is not None:
        parts.append(f'mean {row["mean_hp"]:.1f}%')
    if row["again"]:
        parts.append("again")
    for question in row["row_questions"]:
        parts.append(f'run {question["run"]} row? ' + " or ".join(map(row_label, question["rows"])))
    return " | ".join(parts)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--plan", required=True, help="shipped plan name")
    parser.add_argument("events", type=Path, nargs="+")
    parser.add_argument("--below", type=int, default=55, metavar="PERCENT")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--all", action="store_true", help="show all text lines")
    args = parser.parse_args(argv)
    try:
        name, _, steps, units = load_plan_migrations(args.plan)
    except SystemExit as error:
        parser.error(str(error))
    rows = plan_rows(steps, units)
    report = dict(plan=name, runs=[], excluded=[], warnings=[], rows=[])
    runs, paths, recordings, bad_file = [], set(), {}, False
    for path in args.events:
        try:
            resolved = path.resolve()
            if resolved in paths:
                raise ValueError("event file was supplied twice")
            paths.add(resolved)
            run = read_run(path.read_text(encoding="utf-8").splitlines())
            reason = plan_difference(rows, name, *run)
            recording = tuple(run[0])
            if not reason and recording in recordings:
                raise ValueError(f"same recording as {recordings[recording]}")
        except (ValueError, OSError) as error:
            bad_file = True
            reason = str(error)
        else:
            if not reason:
                recordings[recording] = path
                fights, skipped = run_fights(run[0], len(rows))
                runs.append((fights, skipped))
                report["runs"].append(str(path))
                if not fights and any(event.kind in PULLS for event in recording):
                    report["warnings"].append(dict(file=str(path), reason="pull events but no fight-end"))
        if reason:
            report["excluded"].append(dict(file=str(path), reason=reason))
    if runs:
        report["rows"] = summarize(rows, runs, args.below)
    if args.json:
        print(json.dumps(report))
    else:
        lines = [f'Excluded {item["file"]} ({item["reason"]})' for item in report["excluded"]]
        lines.extend(f'Warning for {item["file"]} ({item["reason"]})' for item in report["warnings"])
        lines.extend(map(row_text, report["rows"]))
        if not args.all and len(lines) > TEXT_LIMIT:
            lines = lines[:TEXT_LIMIT - 1] + [f"{len(lines) - TEXT_LIMIT + 1} more lines. Use --all to see them."]
        print("\n".join(lines))
    return 2 if bad_file or not runs else 0


if __name__ == "__main__":
    sys.exit(main())
