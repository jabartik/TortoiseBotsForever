#!/usr/bin/env python3
"""Report boss attempts from a party run trace."""

import argparse
from bisect import bisect_left
from collections import Counter, defaultdict
from dataclasses import dataclass, field
import json
import math
from pathlib import Path
import re
import sys

if __name__ == "__main__":
    sys.dont_write_bytecode = True

from run_verdict import trace_records
from trace_events_fit import load_events


MISSING = "not recorded"
ROLES = {"tank": "tank", "heal": "healer", "dps": "dps"}
DEATH_PLACE = r" at (-?\d+(?:\.\d+)?) (-?\d+(?:\.\d+)?) (-?\d+(?:\.\d+)?)$"


def samples(rows):
    if not isinstance(rows, list):
        raise ValueError("invalid frame samples")
    result = {row["g"]: row for row in rows}
    if len(result) != len(rows):
        raise ValueError("doubled unit sample")
    return result


def load_trace(path):
    header, end = None, None
    party, bosses, hostiles, frames = {}, {}, {}, {}
    events = defaultdict(list)
    run_id = None
    last_frame = -1
    for preceding_records, record in enumerate(trace_records(path)):
        kind = record.get("k")
        if header is None:
            if kind != "header":
                raise ValueError("missing trace header")
            header = record
            run_id = record.get("run")
            if record.get("schema", "bt-trace") != "bt-trace" or record.get("v", 1) != 1:
                raise ValueError("unsupported trace format")
            if record.get("scope") == "bot":
                raise ValueError("trace covers only one bot")
            continue
        if end is not None or kind == "header" or record.get("run") != run_id:
            raise ValueError("doubled or mixed trace")
        if kind in {"party", "mobs", "frame", "event", "end"}:
            t = record["t"]
            if type(t) is not int or t < 0:
                raise ValueError("invalid trace time")
        if kind == "party":
            party[record["g"]] = record
        elif kind == "mobs":
            guid = record["g"]
            hostiles[guid] = record
            if record.get("boss") is True:
                bosses[guid] = record
        elif kind == "frame":
            if t in frames:
                raise ValueError("doubled trace frame")
            if t < last_frame:
                raise ValueError("trace frames out of order")
            frames[t] = samples(record["bots"]), samples(record.get("mobs", []))
            last_frame = t
        elif kind == "event" and record.get("ev") in {"death", "boss_kill"}:
            events[t].append(record)
        elif kind == "end":
            end = record
    if header is None:
        raise ValueError("empty trace")
    if end is None:
        raise ValueError("cut trace: missing end record")
    if end["t"] < max(last_frame, max(events, default=0)):
        raise ValueError("cut trace: end precedes recorded samples")
    counters = end.get("counters", {})
    capped = end.get("reason") == "size_cap" or counters.get("truncated")
    if (counters.get("records", preceding_records) != preceding_records
            or not capped and (counters.get("dropped") or counters.get("frames", len(frames)) != len(frames))):
        raise ValueError("cut trace: missing records")
    if not frames and not capped:
        raise ValueError("empty trace: no frames")
    return header, end["t"] / 1000 if capped else None, party, bosses, hostiles, frames, events


def run_deaths(events):
    deaths = defaultdict(dict)
    for event in events:
        name, separator, detail = event.why.partition(" killed by ")
        if event.kind != "death" or not separator:
            continue
        point = re.search(DEATH_PLACE, detail)
        place = list(map(float, point.groups())) if point else MISSING
        entry = re.search(r"\(entry (\d+), guid [^)]+\)", detail)
        cause = MISSING
        if entry:
            cause = f"entry {entry[1]}"
        elif detail.startswith("the environment at "):
            cause = "environment"
        elif re.search(r"\(player, guid [^)]+\)", detail):
            cause = "player"
        deaths[name][event.t] = (place, cause)
    return deaths


def position(bot):
    point = [bot.get(axis) for axis in ("x", "y", "z")]
    return point if all(isinstance(value, (int, float)) and math.isfinite(value) for value in point) else MISSING


def roles_and_labels(party):
    roles, labels, counts = {}, {}, Counter()
    for guid, row in party.items():
        role = ROLES.get(row.get("role"), MISSING)
        roles[guid] = role
        counts[role] += 1
        labels[guid] = f"{role} {counts[role]}" if role != MISSING else MISSING
    return roles, labels


def members(bots, labels):
    return {
        "total": len(bots),
        "alive": sum(bot["al"] is True for bot in bots.values()) if all("al" in bot for bot in bots.values()) else MISSING,
        "roles": [labels.get(guid, MISSING) for guid in bots],
    }


def mana(bots, roles):
    groups = {"healers": [], "other": []}
    for guid, bot in bots.items():
        role = roles.get(guid, MISSING)
        if bot.get("pt") == 0 and role != MISSING and bot.get("mpw") and bot.get("pw") is not None:
            groups["healers" if role == "healer" else "other"].append(100 * bot["pw"] / bot["mpw"])
    return {key: round(sum(values) / len(values), 1) if values else MISSING for key, values in groups.items()}


def target(mob, labels):
    if mob is None:
        return MISSING
    return labels.get(mob["tg"], MISSING) if mob.get("tg") else "none"


def death_detail(t, guid, bot, before, tanks, mob_samples, boss_ids, labels, roles, fire, recorded, attacker):
    recorded_place, cause = recorded
    point = recorded_place if recorded_place != MISSING else position(bot)
    distance = min((math.dist(point, tank) for tank in tanks), default=MISSING) if point != MISSING else MISSING
    fr = bot.get("fr") or before.get("fr")
    if cause == MISSING and attacker.get("entry") is not None:
        cause = f"last attacker entry {attacker['entry']}"
    if cause == MISSING and fr:
        cause = f"ground effect {fr} present"
    return {
        "second": t / 1000, "member": labels.get(guid, MISSING), "role": roles.get(guid, MISSING),
        "place": point,
        "fr": fr or ("none" if fire and bot else MISSING),
        "tank_distance_yd": round(distance, 1) if distance != MISSING else MISSING,
        "boss_targets": [target(mob_samples.get(g), labels) for g in boss_ids],
        "cause": cause,
    }


@dataclass
class Attempt:
    start: int
    observations: list = field(default_factory=list)
    health: dict = field(default_factory=dict)
    killed: set = field(default_factory=set)
    deaths: list = field(default_factory=list)
    ground: dict = field(default_factory=dict)
    off_tank: dict = field(default_factory=dict)
    quiet_since: int | None = None

    def time_in_states(self, ms, bots, mobs, roles, fire):
        if fire:
            for guid, bot in bots.items():
                role = roles.get(guid, MISSING)
                if role != MISSING and "al" in bot:
                    self.ground[role] = self.ground.get(role, 0) + ms * bool(bot["al"] and bot.get("fr"))
        for guid in self.health.keys() - self.killed:
            mob = mobs.get(guid)
            if mob is None or "cb" not in mob:
                continue
            role = roles.get(mob.get("tg"))
            if mob["cb"] and mob.get("tg") and role in (None, MISSING):
                self.off_tank[guid] = None
            elif self.off_tank.get(guid, 0) is not None:
                self.off_tank[guid] = self.off_tank.get(guid, 0) + ms * bool(mob["cb"] and role not in (None, "tank"))

    def report(self, t, result, registry, roles, labels):
        times = [time for time, _ in self.observations]
        half = (self.start + t) / 2
        index = bisect_left(times, half)
        if index and (index == len(times) or half - times[index - 1] <= times[index] - half):
            index -= 1
        snapshots = [self.observations[i][1] for i in (0, index, -1)]
        mana_samples = [mana(bots, roles) for bots in snapshots]
        bosses = [
            {"entry": registry[g].get("entry", MISSING), "name": registry[g].get("name", MISSING),
             "lowest_health_pct": hp if hp is not None else MISSING,
             "non_tank_target_s": self.off_tank[g] / 1000 if self.off_tank.get(g) is not None else MISSING}
            for g, hp in self.health.items()
        ]
        # Deaths early in a linked encounter can predate a second boss joining.
        for death in self.deaths:
            death["boss_targets"] += [MISSING] * (len(bosses) - len(death["boss_targets"]))
        return {
            "start_s": self.start / 1000, "length_s": (t - self.start) / 1000, "result": result, "bosses": bosses,
            "start_members": members(snapshots[0], labels), "end_members": members(snapshots[-1], labels),
            "mana": {key: [sample[key] for sample in mana_samples] for key in mana_samples[0]},
            "deaths": self.deaths,
            "ground_s": {role: self.ground[role] / 1000 if role in self.ground else MISSING for role in ROLES.values()},
        }


def record_deaths(attempt, t, bots, mobs, before, events, party, hostiles, roles, labels, fire, recorded):
    attackers = {event.get("a"): event.get("b") for event in events if event["ev"] == "death" and event.get("a")}
    fallen = dict.fromkeys(attackers)
    fallen.update(dict.fromkeys(g for g, bot in bots.items() if bot.get("al") is False and before.get(g, {}).get("al")))
    tanks = [position(bot) for g, bot in bots.items() if roles.get(g) == "tank" and bot.get("al") is True]
    tanks = [point for point in tanks if point != MISSING]
    for guid in list(fallen)[:5 - len(attempt.deaths)]:
        notes = recorded.get(party.get(guid, {}).get("name"), {})
        sec = t // 1000
        match = min((s for s in (sec - 1, sec, sec + 1) if s in notes and abs(s * 1000 - t) <= 1000),
                    key=lambda s: abs(s * 1000 - t), default=None)
        attempt.deaths.append(death_detail(
            t, guid, bots.get(guid, {}), before.get(guid, {}), tanks, mobs, attempt.health, labels, roles, fire,
            notes.pop(match, (MISSING, MISSING)), hostiles.get(attackers.get(guid), {}),
        ))


def collect_attempts(frames, events, party, registry, hostiles, fire, recorded):
    roles, labels = roles_and_labels(party)
    attempts, attempt, blocked = [], None, set()
    previous_bots, previous_mobs, preceding = {}, {}, 0
    for t in sorted(frames.keys() | events.keys()):
        if attempt is not None:
            attempt.time_in_states(t - preceding, previous_bots, previous_mobs, roles, fire)
        bots, mobs = frames.get(t, (previous_bots, previous_mobs))
        at_time = events.get(t, ())
        fresh_frame = t in frames
        engaged = set()
        if fresh_frame:
            engaged = {g for g, mob in mobs.items() if g in registry and mob.get("cb") is True}
            blocked.intersection_update(engaged)
            engaged -= blocked
            if attempt is None and engaged:
                attempt = Attempt(t)
        if attempt is not None:
            killed_now = {event.get("a") for event in at_time if event["ev"] == "boss_kill"}
            if fresh_frame:
                killed_now.update(g for g, mob in mobs.items()
                                  if g in registry and mob.get("hp") == 0 and mob.get("cb") is False and not mob.get("ev"))
                attempt.observations.append((t, bots))
            # A kill and a new pull can share a timestamp without the bosses sharing combat.
            separate_pull = (bool(attempt.health) and attempt.health.keys() <= attempt.killed | killed_now
                             and not engaged.intersection(attempt.health))
            if not separate_pull:
                for guid in mobs:
                    if guid in engaged:
                        attempt.health.setdefault(guid, None)
            for guid in attempt.health.keys() - attempt.killed:
                mob = mobs.get(guid, {})
                hp = mob.get("hp")
                if guid in killed_now:
                    attempt.killed.add(guid)
                    hp = 0
                if hp is not None:
                    lowest = attempt.health[guid]
                    attempt.health[guid] = hp if lowest is None else min(hp, lowest)
            if len(attempt.deaths) < 5:
                current_bots, current_mobs = frames.get(t, ({}, {}))
                record_deaths(attempt, t, current_bots, current_mobs, previous_bots, at_time,
                              party, hostiles, roles, labels, fire, recorded)
            living = [bot for bot in bots.values() if bot.get("al") is not False]
            if fresh_frame:
                if living and all(bot.get("al") is True and bot.get("cb") is False for bot in living):
                    if attempt.quiet_since is None:
                        attempt.quiet_since = t
                else:
                    attempt.quiet_since = None
            result = None
            if attempt.killed == attempt.health.keys():
                result = "KILL"
            elif fresh_frame and bots and not living:
                result = "WIPE"
            elif fresh_frame and attempt.quiet_since is not None and t - attempt.quiet_since >= 10000:
                result = "RESET"
            if result:
                attempts.append(attempt.report(t, result, registry, roles, labels))
                blocked.update(g for g in attempt.health if mobs.get(g, {}).get("cb"))
                attempt = None
                if separate_pull and engaged:
                    health = {g: mob.get("hp") for g, mob in mobs.items() if g in engaged}
                    attempt = Attempt(t, observations=[(t, bots)], health=health)
        previous_bots, previous_mobs, preceding = bots, mobs, t
    if attempt is not None:
        attempts.append(attempt.report(preceding, MISSING, registry, roles, labels))
    return attempts


def compare_attempts(attempts):
    by_entry = defaultdict(dict)
    for number, attempt in enumerate(attempts, 1):
        for boss in attempt["bosses"]:
            if boss["entry"] != MISSING:
                by_entry[boss["entry"]].setdefault(number, boss)
    comparisons = []
    for entry, group in by_entry.items():
        if len(group) < 2:
            continue
        ranked = sorted(group, key=lambda i: math.inf if group[i]["lowest_health_pct"] == MISSING
                        else group[i]["lowest_health_pct"])
        first = Counter()
        for i in group:
            deaths = attempts[i - 1]["deaths"]
            if deaths:
                first[deaths[0]["role"], deaths[0]["cause"]] += 1
        common = MISSING
        if first:
            (role, cause), count = first.most_common(1)[0]
            common = {"role": role, "cause": cause, "count": count}
        comparisons.append({"entry": entry, "name": group[ranked[0]]["name"],
                            "attempts": ranked, "first_death": common})
    return comparisons


def show(value, unit=""):
    return f"{value:g}{unit}" if isinstance(value, (int, float)) else value


def one_line(value):
    return " ".join(value.split()) if isinstance(value, str) else MISSING


def print_report(attempts, comparisons, cap):
    if cap is not None:
        print(f"Recording reached its size cap at {cap:g} s.")
    if not attempts:
        print("No boss attempts recorded.")
    for number, attempt in enumerate(attempts, 1):
        print(f"Attempt {number} at {attempt['start_s']:g} s, {attempt['length_s']:g} s, {attempt['result']}")
        bosses = (f"{one_line(b['name'])} ({b['entry']}) {show(b['lowest_health_pct'], '%')} low, "
                  f"{show(b['non_tank_target_s'], ' s')} on non-tanks" for b in attempt["bosses"])
        print("Bosses | " + " | ".join(bosses))
        for when in ("start", "end"):
            roster = attempt[f"{when}_members"]
            print(f"Members at {when} | {roster['alive']} alive of {roster['total']} | " + ", ".join(roster["roles"]))
        for role, values in attempt["mana"].items():
            print(f"Mana, {role} (start, half, end) | " + ", ".join(show(v, "%") for v in values))
        print("Ground effects | " + ", ".join(f"{role} {show(s, ' bot-s')}" for role, s in attempt["ground_s"].items()))
        for death in attempt["deaths"]:
            point = death["place"]
            spot = ", ".join(show(v) for v in point) if isinstance(point, list) else point
            print(f"Death at {death['second']:g} s | {death['member']} | place {spot} | fr {death['fr']} | "
                  f"tank distance {show(death['tank_distance_yd'], ' yd')} | "
                  f"boss targets {', '.join(death['boss_targets'])} | {death['cause']}")
    for comparison in comparisons:
        entry = comparison["entry"]
        ranked = []
        for i in comparison["attempts"]:
            boss = next(b for b in attempts[i - 1]["bosses"] if b["entry"] == entry)
            ranked.append(f"{i} ({show(boss['lowest_health_pct'], '%')})")
        first = comparison["first_death"]
        common = f"{first['role']}, {first['cause']} ({first['count']})" if isinstance(first, dict) else first
        print(f"Compare {one_line(comparison['name'])} ({entry}) | attempts {', '.join(ranked)} | first death {common}")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    parser.add_argument("--events", type=Path)
    parser.add_argument("--events-offset", type=int, default=0, metavar="N", help="add N seconds to all event times")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args(argv)
    note = None
    try:
        header, cap, party, registry, hostiles, frames, events = load_trace(args.trace)
        run_events = []
        if args.events is not None:
            saved = load_events(args.events, args.events_offset)
            note = saved.check(header.get("map"), ((t, mobs.values()) for t, (_, mobs) in frames.items()), hostiles)
            run_events = saved.events
        recorded = run_deaths(run_events)
        caps = header.get("caps")
        fire = "in_fire" in caps if isinstance(caps, list) else any(
            "fr" in bot for bots, _ in frames.values() for bot in bots.values())
        attempts = collect_attempts(frames, events, party, registry, hostiles, fire, recorded)
    except ValueError as error:
        print(f"raid attempts: {error}", file=sys.stderr)
        return 2
    except EOFError:
        print("raid attempts: cut recording", file=sys.stderr)
        return 2
    except (OSError, KeyError, TypeError, AttributeError, OverflowError):
        print("raid attempts: missing or unreadable recording", file=sys.stderr)
        return 2
    comparisons = compare_attempts(attempts)
    if args.json:
        report = {"attempts": attempts, "comparisons": comparisons, "size_cap_s": cap}
        if note:
            report["notes"] = [note]
        print(json.dumps(report))
    else:
        if note:
            print(note)
        print_report(attempts, comparisons, cap)
    return 0


if __name__ == "__main__":
    sys.exit(main())
