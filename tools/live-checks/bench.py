#!/usr/bin/env python3
"""Judge three level 60 dummy or arena trials per arm.

Run bench.py CURRENT --scenarios bench.json [--old OLD]. Pass the same filled
scenario file used for both builds. Each directory uses NAME-N.log for the
server log slice of one fight and N = 1, 2, 3. Damage trials also take
damage-N.csv (Cast rows) and damage-N.snapshot (concatenated .tb snapshot
replies for all damage specs). Keep one kit per spec for all trials and arms.
The judge prints the three-fight mean DPS and compares it with the matched
old build. The ticket's old numbers are printed for reference. Include the
.tb version reply in a damage log for each arm, or give its revision with
--current-build and --old-build. The two revisions must differ.

Some observations have no server record. Use NAME-N.ev for transcriptions
from synchronized combat, state, inventory and action captures. Give each
observation a separate line, using the normal event format:
    event seq=1 t=0 kind=dispel why=eligible=2%20walks=0
Prefix each event line with the actual fight start timestamp from the log.
Use distinct positive seq values, milliseconds for t, and %20 between fields
inside why. Use the fields below. Omit an event if the source or the qualifying
condition is missing. Enter zero only when a complete observation found zero.
Use -1 for a timed action that did not happen in a complete opportunity.
Exclude dead, stunned and feared time and opportunities throughout.

Files and kinds:
- rotation-N.ev, retribution: full_ms (all relevant allies at 100% mana),
  command_ms (Seal of Command up in those same intervals), low_ms (time in
  the Wisdom demand window), wisdom_low and wisdom_outside (Wisdom
  Judgements inside and outside that window). The window opens when a
  healer or caster drops below 70% and closes once all are above 85%.
  Damaging Judgements come from rotation-N.log.
- rotation-N.ev, enhancement: active_ms (eligible combat time), idle_ms
  (time without a useful action when one was available, excluding time
  spent casting or on the global cooldown), ready (five-charge opportunities with a
  valid target and time to act), bolts (opportunities spent on Lightning
  Bolt) and min_mana_pct (lowest eligible mana).
- mana-tide-auto-N.ev, mana-tide-auto: eligible_ms (time with the early
  trigger ready and its combat and mana conditions met), tide_ms (delay
  until Mana Tide), average_pct (mean reachable healer mana at cast),
  lowest_pct (lowest mana among the shaman and reachable healers/casters
  at cast) and low_pct (configured ordinary low-mana threshold). If Tide
  never casts, take both mana readings in the eligible window.
- mana-tide-none-N.ev, mana-tide-none: eligible_ms (same test with water
  explicitly set to none), all_water_casts (all water totems in that fight).
- shield-block-hurt-N.ev and shield-block-two-N.ev, same kind as filename:
  hp_pct and attackers (melee attackers on the tank) when both actions
  become available in a non-raid party, then block_ms and sunder_ms from
  that time to the first Shield Block and Sunder Armor.
- hired-shaman-N.ev, hired-shaman: items (number of distinct starter totems
  in the bags before combat), relogs since hire and totems placed in combat.
- utility-N.ev: fortitude with fortitude_ms (single-target Fortitude on an
  ally who needs it with Prayer unavailable) and other_ms (first competing
  buff), both from eligibility; shield-bash with eligible melee interrupt
  attempts, interrupts landed by Shield Bash and rage_spends (Sunder Armor
  or Demoralizing Shout spends that left too little for the ready Bash);
  dispel with eligible (unaffordable cures on a party member out of range)
  and walks (moves toward them specifically to attempt the unaffordable cure);
  first-heal with heal_ms and other_ms (first optional non-heal action)
  from the first reachable wound that calls for a heal. The source commit
  gives no absolute time limits for these four checks.
- mana-potion-N.ev, mana-potion: combat_ms (continuous fight time),
  eligible_ms (time with a carried ready potion, mana below MediumMana,
  no critical health or current heal, and an enemy above critical health)
  and potions actually used. Include the 210-second fightback dummy log.

Keep the timestamped server and CSV rows from fight start to end. The judge
checks logs, event rows and cast rows for copies across both arms. Equal gear
and talent snapshots are expected. Each arm needs three distinct finished
fights of at least 60 seconds. A positive reset discards the whole try.
Missing, short or unqualified tries yield NOT SEEN. Retribution needs 10
seconds each at full mana and in the Wisdom window. Enhancement needs 150
seconds active. Mana Tide with water set to none needs 10 seconds eligible.
Automatic Mana Tide and mana potions each need one second eligible. For the
successful cast, count qualifying time after the cast while all conditions
other than the cooldown or potion just spent still hold.
Exit 0 when all nine boxes pass, 1 for any FAIL, or 3 for NOT SEEN.
"""

import argparse
from collections import Counter, defaultdict
import csv
from dataclasses import dataclass
from hashlib import sha256
import json
import math
from pathlib import Path
import re
from statistics import mean
import sys
from urllib.parse import unquote

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from cast_coverage import COL_EVENT, parse_rows
from run_verdict import fields, parse_event
from server_scenarios import Invalid, frame, load_cases, validate

TRIALS = range(1, 4)
MIN_FIGHT_SECONDS = 60
MANA_WINDOW_MS = 10000
ACTIVE_WINDOW_MS = 150000
ACTION_WINDOW_MS = 1000
ARENA_PREFIXES = ("mana-tide-auto", "mana-tide-none", "shield-block-hurt", "shield-block-two", "utility")
VERSION_LINE = re.compile(r"TortoiseBots: version: \S+ \(commit ([\w.-]+), core [\w.-]+\)")
HISTORICAL_DPS = {"fury": 260, "demonology": 157, "destruction": 184}
ROSTERS = {
    "damage": {*HISTORICAL_DPS, "rogue-subtlety"},
    "rotation": {"retribution", "enhancement", "mana-witness"},
}


@dataclass
class Fight:
    results: dict
    spells: dict


@dataclass
class Check:
    passed: bool | None
    value: str


@dataclass
class Kit:
    spec: str
    items: tuple
    talents: tuple


def lines(path):
    try:
        return path.read_text(encoding="utf-8").splitlines()
    except (OSError, UnicodeError):
        return []


def fight_rows(rows, suffix):
    if suffix == ".log":
        return [line.strip() for line in rows if "[BENCH] " in line or "[ARENA] result " in line
                or "[ARENA] start " in line]
    if suffix == ".ev":
        return [line.strip() for line in rows if parse_event(line)]
    return [row for row in csv.reader(rows) if len(row) > COL_EVENT and row[COL_EVENT] == "Cast"]


class Evidence:
    def __init__(self, current, old):
        self.rows = {}
        self.issues = {}
        fingerprints = defaultdict(list)
        current_prefixes = (*ROSTERS, *ARENA_PREFIXES, "hired-shaman", "mana-potion")
        for folder, prefixes in ((current, current_prefixes), (old, ("damage",))):
            if folder is None:
                continue
            for prefix in prefixes:
                suffixes = (".log", ".csv") if prefix == "damage" else (".log", ".ev")
                for trial in TRIALS:
                    for suffix in suffixes:
                        path = folder / f"{prefix}-{trial}{suffix}"
                        self.rows[path] = lines(path)
                        rows = fight_rows(self.rows[path], suffix)
                        if rows:
                            digest = sha256(json.dumps(sorted(rows)).encode()).digest()
                            fingerprints[suffix, digest].append(path)
        for paths in fingerprints.values():
            if len(paths) > 1:
                self.issues.update((path, "same file twice") for path in paths)

    def fight(self, path, bots=None, seconds=180, arena=False):
        if path in self.issues:
            return None
        rows = self.rows[path]
        fight = arena_fight(rows) if arena else bench_fight(rows, bots, seconds)
        if fight is None:
            self.issues[path] = "no qualifying finished fight" if rows else "missing or empty log"
        return fight

    def notes(self, folder, prefix, *suffixes):
        paths = (folder / f"{prefix}-{trial}{suffix}" for trial in TRIALS for suffix in suffixes)
        return [f"{path.name}: {self.issues[path]}" for path in paths if path in self.issues]

    def build(self, folder, supplied):
        revisions = {match[1] for trial in TRIALS for line in self.rows[folder / f"damage-{trial}.log"]
                     if (match := VERSION_LINE.search(line)) and match[1] != "unknown"}
        if supplied and supplied != "unknown":
            revisions.add(supplied)
        if len(revisions) == 1:
            return revisions.pop()
        return "conflicting" if revisions else "missing"


def completed_result(row, outcomes, seconds=None):
    try:
        elapsed = float(row["secs"])
        return (bool(row["bot"]) and int(row["level"]) == 60 and row["outcome"] in outcomes
                and int(row.get("resets", "0")) == 0
                and math.isfinite(elapsed) and elapsed >= MIN_FIGHT_SECONDS
                and (seconds is None or seconds <= elapsed <= seconds + 1))
    except (ValueError, KeyError):
        return False


def arena_fight(lines):
    results = [fields(result) for line in lines if (result := line.partition("[ARENA] result ")[2])]
    if (len(results) == 1 and completed_result(results[0], ("won", "timeout"))
            and not any("[BENCH] " in line for line in lines)):
        row = results[0]
        return Fight({row["bot"].casefold(): row}, {})
    return None


def bench_fight(lines, bots=None, seconds=180):
    results = {}
    spells = defaultdict(list)
    starts, ends = [], []
    for line in lines:
        if "[ARENA] result " in line:
            return None
        _, marker, record = line.partition("[BENCH] ")
        if not marker:
            continue
        row = fields(record)
        if record.startswith("group start "):
            starts.append(row)
        elif record.startswith("group end "):
            ends.append(row)
        elif record.startswith("group refused "):
            return None
        elif record.startswith("result "):
            bot = row.get("bot", "").casefold()
            if bot in results or "resets" not in row or not completed_result(row, ("done",), seconds):
                return None
            results[bot] = row
        elif record.startswith("spell "):
            spells[row.get("bot", "").casefold()].append(row)
    if bots is None:
        if starts or ends or len(results) != 1 or next(iter(results.values())).get("fightback") != "1":
            return None
    else:
        if len(starts) != 1 or len(ends) != 1 or results.keys() != set(bots):
            return None
        start, end = starts[0], ends[0]
        if start.get("bots") != str(len(bots)) or start.get("secs") != str(seconds) or end.get("reason") != "done":
            return None
        if not start.get("slot") or any(row.get("slot") != start["slot"] for row in [end, *results.values()]):
            return None
    return Fight(results, spells)


def read_kits(path):
    kits = {}
    reply = []
    for line in lines(path):
        if line == "snapshot-begin":
            if reply:
                return {}
            reply = [line]
        elif reply:
            reply.append(line)
            if line.startswith("snapshot-end "):
                try:
                    kit = snapshot_kit(reply)
                except (Invalid, KeyError, ValueError):
                    return {}
                if kit:
                    bot, evidence = kit
                    if bot in kits:
                        return {}
                    kits[bot] = evidence
                reply = []
    return kits if not reply else {}


def snapshot_kit(reply):
    rows, end = frame(reply, "snapshot", {"bot", "item", "talent"})
    if end.get("trunc") != "no" or not rows or rows[0][0] != "bot":
        return None
    bot = rows[0][1]
    equipment = [row for label, row in rows[1:] if label == "item" and row["bot"] == bot["name"]]
    points = [row for label, row in rows[1:] if label == "talent" and row["bot"] == bot["name"]]
    if (bot["level"] != "60" or not equipment or not points or len(equipment) != int(bot["items"])
            or len(points) != int(bot["talents"]) or len(rows) != 1 + len(equipment) + len(points)):
        return None
    gear = tuple(sorted(tuple(item[key] for key in ("slot", "item", "enchant", "temp", "bonus", "stats"))
                        for item in equipment))
    talents = tuple(sorted(tuple(talent[key] for key in ("kind", "id", "spell", "rank", "name")) for talent in points))
    return bot["name"].casefold(), Kit(bot["spec"].casefold(), gear, talents)


def cast_list(path, bot):
    spells = Counter()
    try:
        with path.open(newline="", encoding="utf-8") as handle:
            for who, cls, level, spec, _, spell, name, _, _, combat, count in parse_rows(handle):
                if who.casefold() == bot and cls == 4 and level == 60 and spec.casefold() == "subtlety" and combat:
                    spells[spell, name] += count
    except (OSError, UnicodeError):
        pass
    return spells


def same_kit(kits, spec):
    return all(kit and kit.spec == spec and kit == kits[0] for kit in kits)


def damage_data(folder, roster, evidence):
    fights, kits = [], []
    for trial in TRIALS:
        fights.append(evidence.fight(folder / f"damage-{trial}.log", roster[trial].values()))
        kits.append(read_kits(folder / f"damage-{trial}.snapshot"))
    return fights, kits


def dps_rows(role, roster, fights, kits):
    bots = [roster[trial][role] for trial in TRIALS]
    rows = [fight.results[bot] if fight else {} for bot, fight in zip(bots, fights)]
    return rows, [kit.get(bot) for kit, bot in zip(kits, bots)]


def dps_values(rows):
    try:
        values = [float(row["dps"]) for row in rows if row]
    except (ValueError, KeyError):
        return []
    return values if all(math.isfinite(value) and value >= 0 for value in values) else []


def subtlety(folder, roster, fights, kits, evidence):
    rows, gear = dps_rows("rogue-subtlety", roster, fights, kits)
    if not all(rows):
        return None
    if any(kit and kit.spec != "subtlety" for kit in gear):
        return Check(False, "snapshot shows a different spec")
    if not all(gear):
        return None
    if not same_kit(gear, "subtlety"):
        return Check(False, "gear or talents changed between tries")
    spells = Counter()
    for trial in TRIALS:
        path = folder / f"damage-{trial}.csv"
        if path in evidence.issues:
            return None
        casts = cast_list(path, roster[trial]["rogue-subtlety"])
        if not casts:
            return None
        spells.update(casts)
    for (spell, name), count in sorted(spells.items()):
        print(f"CAST rogue-subtlety {name} [{spell}] x{count}")
    print("GEAR rogue-subtlety " + ", ".join(f"slot {slot}={item}" for slot, item, *_ in gear[0].items))
    print("TALENTS rogue-subtlety " + ", ".join(f"{unquote(name)} rank {rank}" for _, _, _, rank, name in gear[0].talents))
    values = dps_values(rows)
    return Check(True, f"new={mean(values):.1f} old=160 DPS") if values else None


def damage(folder, old, roster, fights, kits, evidence, current_build, old_build):
    old_fights, old_kits = damage_data(old, roster, evidence) if old else ([None] * len(TRIALS), [{}] * len(TRIALS))
    current_label = evidence.build(folder, current_build)
    old_label = evidence.build(old, old_build) if old else "not supplied"
    invalid_labels = {"missing", "conflicting", "not supplied"}
    distinct = current_label != old_label and not invalid_labels.intersection((current_label, old_label))
    comparisons, measurements = [], []
    for role, historic in HISTORICAL_DPS.items():
        rows, gear = dps_rows(role, roster, fights, kits)
        prior, prior_gear = dps_rows(role, roster, old_fights, old_kits)
        current_dps, old_dps = dps_values(rows), dps_values(prior)
        current_text = f"{mean(current_dps):.1f}" if current_dps else "unseen"
        if 0 < len(current_dps) < len(TRIALS):
            current_text += f" ({len(current_dps)}/{len(TRIALS)})"
        measurement = f"{role} new={current_text} old={historic}"
        keys = ("entry", "moblevel", "armor", "fightback")
        targets = [tuple(row.get(key) for key in keys) for row in rows + prior]
        comparable = (distinct and len(current_dps) == len(old_dps) == len(TRIALS)
                      and all(targets[0]) and len(set(targets)) == 1
                      and same_kit(gear + prior_gear, role))
        if comparable:
            better = mean(current_dps) > mean(old_dps)
            comparisons.append(better)
            measurement += f" matched_old={mean(old_dps):.1f} better={'yes' if better else 'no'}"
        else:
            measurement += " better=NOT SEEN"
        measurements.append(measurement)
    status = "FAIL" if False in comparisons else "PASS" if len(comparisons) == len(HISTORICAL_DPS) else "NOT SEEN"
    labels = f"build current={current_label} old={old_label}"
    if current_label == old_label and current_label not in invalid_labels:
        labels += " (same build)"
    notes = evidence.notes(folder, "damage", ".log")
    if old:
        notes.extend(f"old {note}" for note in evidence.notes(old, "damage", ".log"))
    return with_notes((status, " / ".join(measurements) + f" [{labels}]"), notes)


def observation(lines, kind):
    selected = [event for line in lines if (event := parse_event(line)) and event.kind == kind]
    return fields(selected[0].why) if len(selected) == 1 else {}


def integers(row, names, timed):
    values = [int(row[name]) for name in names]
    if any(value < (-1 if name in timed else 0) for name, value in zip(names, values)):
        raise ValueError("invalid observation")
    return values


def retribution(row, fight, bot):
    full, command, low, wisdom, outside = integers(
        row, ("full_ms", "command_ms", "low_ms", "wisdom_low", "wisdom_outside"), ())
    spells = fight.spells[bot]
    result = fight.results[bot]
    window = f"full={full} ms low={low} ms (each >= {MANA_WINDOW_MS} ms)"
    if outside:
        return Check(False, f"Wisdom outside demand={outside} {window}")
    if command > full or len(spells) != int(result["spells"]):
        return None
    if min(full, low) < MANA_WINDOW_MS:
        return Check(None, window)
    dealt = sum(int(spell["dmg"]) for spell in spells
                if spell["name"].lower().replace("judgment", "judgement").startswith("judgement")
                and not any(seal in spell["name"].lower() for seal in ("wisdom", "light", "justice")))
    if dealt == 0:
        return Check(False, f"Judgement damage=0 {window}")
    share = 100 * command / full
    return Check(share > 50 and wisdom > 0,
                 f"Command={share:.1f}% Judgement damage={dealt} Wisdom on demand={wisdom} {window}")


def enhancement(row):
    active, idle, ready, bolts, mana = integers(row, ("active_ms", "idle_ms", "ready", "bolts", "min_mana_pct"), ())
    window = f"active={active} ms (>= {ACTIVE_WINDOW_MS} ms)"
    if active < ACTIVE_WINDOW_MS:
        return Check(None, window)
    if not ready or idle > active or bolts > ready or mana > 100:
        return None
    share = 100 * idle / active
    return Check(share < 15 and bolts == ready,
                 f"idle={share:.1f}% Lightning Bolt={bolts}/{ready} lowest mana={mana}% {window}")


def mana_tide_auto(row):
    eligible, tide, avg, lowest, low = integers(
        row, ("eligible_ms", "tide_ms", "average_pct", "lowest_pct", "low_pct"), ("tide_ms",))
    window = f"eligible={eligible} ms (>= {ACTION_WINDOW_MS} ms)"
    if eligible < ACTION_WINDOW_MS:
        return Check(None, window)
    if avg > 100 or lowest > avg or low > 100:
        return None
    return Check(tide >= 0 and avg < 60 and lowest >= low,
                 f"Mana Tide={delay(tide)} healer mean={avg}% lowest={lowest}% ordinary low={low}% {window}")


def mana_tide_none(row):
    eligible, casts = integers(row, ("eligible_ms", "all_water_casts"), ())
    window = f"eligible={eligible} ms (>= {MANA_WINDOW_MS} ms)"
    if eligible < MANA_WINDOW_MS:
        return Check(None, window)
    return Check(casts == 0, f"water casts={casts} {window}")


def delay(value):
    return f"{value} ms" if value >= 0 else "none"


def before(first, other):
    return first >= 0 and (other < 0 or first < other)


def order(row, first, second, first_label, second_label):
    a, b = integers(row, (first, second), (first, second))
    return Check(before(a, b), f"{first_label}={delay(a)} {second_label}={delay(b)}")


def shield_block(row, hurt):
    hp, attackers = integers(row, ("hp_pct", "attackers"), ())
    if not (attackers == 1 and 0 < hp < 80 if hurt else attackers >= 2 and 80 <= hp <= 100):
        return None
    return order(row, "block_ms", "sunder_ms", "Shield Block", "Sunder Armor")


def hired_shaman(row):
    items, relogs, totems = integers(row, ("items", "relogs", "totems"), ())
    return Check(items == 4 and totems > 0, f"items={items}/4 totems={totems}") if not relogs else None


def shield_bash(row):
    eligible, interrupts, spends = integers(row, ("eligible", "interrupts", "rage_spends"), ())
    if not eligible or interrupts > eligible:
        return None
    return Check(interrupts == eligible and spends == 0, f"Shield Bash={interrupts}/{eligible} rage spends={spends}")


def dispel(row):
    eligible, walks = integers(row, ("eligible", "walks"), ())
    return Check(walks == 0, f"dispel walks={walks}/{eligible}") if eligible else None


def mana_potion(row):
    combat, eligible, potions = integers(row, ("combat_ms", "eligible_ms", "potions"), ())
    window = f"eligible={eligible} ms (>= {ACTION_WINDOW_MS} ms)"
    if eligible < ACTION_WINDOW_MS:
        return Check(None, window)
    if combat <= 180000 or eligible > combat:
        return None
    return Check(potions > 0, f"mana potions={potions} combat={combat / 1000:.1f} s {window}")


def check_trials(folder, prefix, kind, measure, evidence, fights):
    checks = []
    for trial in TRIALS:
        path = folder / f"{prefix}-{trial}.ev"
        fight = fights[prefix][trial]
        if fight is None or path in evidence.issues:
            checks.append(None)
            continue
        try:
            checks.append(measure(observation(evidence.rows[path], kind), fight, trial))
        except (KeyError, ValueError):
            checks.append(None)
    return checks


def event_box(folder, evidence, fights, *checks):
    observations = []
    for prefix, kind, measure in checks:
        trials = check_trials(folder, prefix, kind, measure, evidence, fights)
        observations.extend(trials)
    notes = [note for prefix in dict.fromkeys(prefix for prefix, _, _ in checks)
             for note in evidence.notes(folder, prefix, ".log", ".ev")]
    status, measured = with_notes(verdict(observations), notes)
    return status, measured + " (by hand)"


def with_notes(result, notes):
    status, measured = result
    return ("NOT SEEN", f"{measured} [{' / '.join(notes)}]") if notes else (status, measured)


def verdict(checks):
    seen = [check for check in checks if check is not None and check.passed is not None]
    status = "FAIL" if any(not check.passed for check in seen) else "PASS" if len(seen) == len(checks) else "NOT SEEN"
    measured = " / ".join(check.value for check in checks if check is not None)
    return status, f"{len(seen)}/{len(checks)} seen" + (f" [{measured}]" if measured else "")


def read_roster(path):
    cases = {case["name"]: case for case in load_cases(path, None)}
    roster = {}
    for prefix, roles in ROSTERS.items():
        roster[prefix] = {}
        for trial in TRIALS:
            case = cases[f"{prefix}-{trial}"]
            validate(case)
            mapping = case["checks"]["roles"]
            if (case["kind"] != "dummy" or case["seconds"] != 180 or len(mapping) != len(roles)
                    or set(mapping.values()) != roles):
                raise ValueError("unexpected bench scenario")
            roster[prefix][trial] = {role: bot.casefold() for bot, role in mapping.items()}
    return roster


def judge(folder, roster, old, current_build, old_build):
    evidence = Evidence(folder, old)
    event_fights = {
        "rotation": {trial: evidence.fight(folder / f"rotation-{trial}.log", roster["rotation"][trial].values())
                     for trial in TRIALS},
        "mana-potion": {trial: evidence.fight(folder / f"mana-potion-{trial}.log", seconds=210) for trial in TRIALS},
        "hired-shaman": {trial: evidence.fight(folder / f"hired-shaman-{trial}.log", seconds=None) for trial in TRIALS},
    }
    for prefix in ARENA_PREFIXES:
        event_fights[prefix] = {trial: evidence.fight(folder / f"{prefix}-{trial}.log", arena=True) for trial in TRIALS}

    def ret(row, fight, trial):
        return retribution(row, fight, roster["rotation"][trial]["retribution"])

    def events(*checks):
        return event_box(folder, evidence, event_fights, *checks)

    fights, kits = damage_data(folder, roster["damage"], evidence)
    rogue = subtlety(folder, roster["damage"], fights, kits, evidence)
    yield "retribution", events(("rotation", "retribution", ret)), "Command >50%, damage >0, Wisdom only on demand"
    yield "enhancement", events(("rotation", "enhancement", lambda row, *_: enhancement(row))), (
        "idle <15%, Lightning Bolt at five charges")
    yield "rogue-subtlety", with_notes(verdict([rogue]), evidence.notes(folder, "damage", ".log", ".csv")), (
        "cast list, matching gear and talents")
    yield "damage", damage(folder, old, roster["damage"], fights, kits, evidence, current_build, old_build), (
        "better than the matched old build")
    yield "mana-tide", events(
        ("mana-tide-auto", "mana-tide-auto", lambda row, *_: mana_tide_auto(row)),
        ("mana-tide-none", "mana-tide-none", lambda row, *_: mana_tide_none(row))), "early cast and no water casts on none"
    yield "shield-block", events(
        ("shield-block-hurt", "shield-block-hurt", lambda row, *_: shield_block(row, True)),
        ("shield-block-two", "shield-block-two", lambda row, *_: shield_block(row, False))), (
        "Shield Block before Sunder Armor")
    yield "hired-shaman", events(("hired-shaman", "hired-shaman", lambda row, *_: hired_shaman(row))), (
        "four starter items and a totem before relog")
    yield "utility", events(
        ("utility", "fortitude", lambda row, *_: order(row, "fortitude_ms", "other_ms", "Fortitude", "other buff")),
        ("utility", "shield-bash", lambda row, *_: shield_bash(row)),
        ("utility", "dispel", lambda row, *_: dispel(row)),
        ("utility", "first-heal", lambda row, *_: order(row, "heal_ms", "other_ms", "first heal", "other action"))), (
        "Fortitude and heal first, Shield Bash interrupts, zero unaffordable dispel walks")
    yield "mana-potion", events(("mana-potion", "mana-potion", lambda row, *_: mana_potion(row))), (
        "at least one in combat >180 s")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("current", type=Path)
    parser.add_argument("--scenarios", type=Path, required=True)
    parser.add_argument("--old", type=Path)
    parser.add_argument("--current-build", help="current build revision if absent from the log")
    parser.add_argument("--old-build", help="old build revision if absent from the log")
    args = parser.parse_args(argv)
    if any(label and not re.fullmatch(r"[\w.-]+", label) for label in (args.current_build, args.old_build)):
        parser.error("build revisions use letters, digits, dots, hyphens or underscores")
    try:
        roster = read_roster(args.scenarios)
    except (Invalid, OSError, KeyError, TypeError, ValueError):
        print("Cannot read the six dummy scenarios and their role assignments.")
        return 3
    statuses = []
    for name, (status, measured), limit in judge(args.current, roster, args.old, args.current_build, args.old_build):
        print(f"BOX {name} {status} {measured} | {limit}")
        statuses.append(status)
    return 1 if "FAIL" in statuses else 3 if "NOT SEEN" in statuses else 0


if __name__ == "__main__":
    sys.exit(main())
