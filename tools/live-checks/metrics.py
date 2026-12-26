#!/usr/bin/env python3
"""Judge the evening checks from SERVER_LOG EVENTS SUMMARY_JSON.

Use one isolated capture and --prefix if the roster prefix replaced PREFIX.
The events must be the full Dire Maul East reply for the named leader and
route, including its run-end trailer. Summary is from both night.json cases.
For traps, also supply --trap-combat JSONL and --trap-target GUID of the single
designated enemy. Use the player-led combat recording format with spell_id,
spell_go or spell_cast_success for placement, and damage or aura application
for the effect. Retain original times, sequence, source and target GUIDs.
Without this capture a trap cast alone is NOT SEEN.

Log and reply sources:
- Spell results: forever/src/host/cmd/TbSpellCheckPure.h:501,508,539.
  Per-bot totals: forever/src/host/cmd/TbSpellCheck.cpp:736.
  Class assignment and all totals: forever/src/host/cmd/TbArena.cpp:1341
  and forever/src/host/cmd/TbSpellCheckPure.h:427,439.
- Trap console cast reply: forever/src/TbScripts.cpp:2736. It records
  the cast request's result, without the triggered hit or aura on the enemy.
  Combat capture fields: tools/playerled_verdict.py:344,503,506.
- Interrupt windows and individual hazard stays:
  ai/playerbot/ReactionMetricsPolicy.h:1235,236. Run report:
  forever/src/host/run/TbRun.cpp:2428 and ai/playerbot/ReactionMetricsPolicy.h:306.
  Run identity and event replies: forever/src/host/run/TbRun.cpp:1620,725
  and forever/src/host/run/TbRunCommands.cpp:927.
- Scenario statuses and summary: tools/server_scenarios.py:416,465.

Exit 0 for all PASS, 1 for any FAIL, or 3 for missing evidence without a FAIL.
"""

import argparse
from collections import Counter, defaultdict
import gzip
from hashlib import sha256
import json
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from playerled_verdict import timed_combat
from run_verdict import fields, number, read_events, sequence_gaps

PLAN = "dire_maul_east"
START, STOP = 201, 237
CLASSES = "warrior paladin hunter rogue priest shaman mage warlock druid".split()
TRAPS = {
    "explosive": (13813, 13812, {"spell_damage", "spell_periodic_damage"}),
    "immolation": (13795, 13797, {"spell_periodic_damage", "spell_aura_applied"}),
    "frost": (13809, 13810, {"spell_aura_applied"}),
    "freezing": (1499, 3355, {"spell_aura_applied"}),
}
ROLES = {"tank", "healer", "dps"}
STATES = ("PASS", "FAIL", "SKIP")
SCENARIOS = ("dummy bench", "dungeon leg")
LIMIT = "limit=0..10s"
BOX_LIMITS = {
    "spellcheck": "limit=9-classes,0-fail",
    **dict.fromkeys(TRAPS, "limit=laid,triggered,right-effect,right-enemy"),
    "interrupt": LIMIT,
    "hazard": LIMIT,
    "scenarios": "limit=2-scenarios,0-invalid",
}
DECIMAL = r"[0-9]+(?:\.[0-9]+)?"
SUMMARY_COUNTS = ("pass", "fail", "skip", "no_reference")
SPELL_RESULT = re.compile(r"(PASS|FAIL|SKIP) (?:data: (?P<diff>.+) )?bot=(\S+) spell=([0-9]+) name=\S+")


class Unseen(ValueError):
    pass


def counts(record):
    return tuple(int(record[key]) if re.fullmatch(r"[0-9]+", record.get(key, "")) else -1
                 for key in SUMMARY_COUNTS)


def spellcheck(log, prefix):
    bots, totals, skipped = {}, {}, set()
    detail, results = [], defaultdict(dict)
    all_done = []
    for line in log:
        if marker := re.search(r"\bspellcheck all bot=(\S+) class=(\w+) slot=[0-9]+$", line):
            bot, cls = marker.groups()
            if bot in bots or cls not in CLASSES or cls in bots.values():
                raise Unseen("more than one spellcheck or unknown class")
            if bot.casefold() != prefix + str(CLASSES.index(cls) + 1):
                raise Unseen("wrong spellcheck roster")
            bots[bot] = cls
        if "[SPELLCHECK] " not in line:
            continue
        body = line.split("[SPELLCHECK] ", 1)[1]
        row = fields(body.replace(" no-reference=", " no_reference="))
        if body.startswith("all done "):
            all_done.append(row)
        elif body.startswith("done bot="):
            if row["bot"] in totals:
                raise Unseen("duplicate spellcheck total")
            totals[row["bot"]] = row
        elif body.startswith("SKIP class="):
            skipped.add(row["class"])
        elif body.startswith("SKIP ") and body.endswith(": taken by a player"):
            skipped.add(body.split()[1].rstrip(":"))
        elif body.startswith("FAIL no reference data:"):
            detail.append("SPELL no reference data")
        elif match := SPELL_RESULT.match(body):
            state, diff, bot, spell = match.groups()
            if spell in results[bot] or bot in totals:
                raise Unseen("duplicate or out-of-order spell result")
            tail = body[match.end():]
            if state == "SKIP" and not row.get("reason"):
                raise Unseen("cut spell skip")
            if state in {"PASS", "FAIL"} and not diff:
                if not re.search(r" power=-?[0-9]+(?: off=\S+)?$", tail) or (state == "FAIL" and not row.get("off")):
                    raise Unseen("cut measured spell result")
            results[bot][spell] = (state, row.get("reason"))
            if state == "FAIL":
                if diff:
                    values = diff.split(" (reference core ", 1)[0]
                    if not re.fullmatch(rf"[a-z-]+ -?{DECIMAL} -> -?{DECIMAL}", values):
                        raise Unseen("cut spell reference difference")
                else:
                    values = " ".join(f"{key}={row[key]}" for key in
                                      ("avg", "expect", "floor", "dotavg", "dotexpect", "off") if key in row)
                detail.append(f"SPELL {bots.get(bot, 'unknown-class')} id={spell} FAIL {values}")
    if len(all_done) != 1 or all_done[0].get("ended") != "finished":
        raise Unseen("missing, cut or repeated spellcheck end")
    if (set(totals) | set(results)) - set(bots) or set(bots) - set(totals):
        raise Unseen("missing class assignment or cut spellcheck totals")

    totals_by_class = {}
    summed = [0, 0, 0, 0]
    for bot, cls in bots.items():
        seen = Counter(state for state, _ in results[bot].values())
        observed = tuple(seen[state] for state in STATES) + (
            sum(reason == "no-reference" for _, reason in results[bot].values()),)
        if counts(totals[bot]) != observed or not re.fullmatch(r"[0-9]+", totals[bot].get("untested", "")):
            raise Unseen("cut or inconsistent spellcheck counts")
        summed = [a + b for a, b in zip(summed, observed)]
        totals_by_class[cls] = (seen, totals[bot].get("ended") == "finished" and totals[bot]["untested"] == "0")
    if any(summed) and tuple(summed) != counts(all_done[0]):
        raise Unseen("cut or inconsistent spellcheck grand total")
    missing = []
    for cls in CLASSES:
        seen, finished = totals_by_class.get(cls, (Counter(), False))
        if cls in skipped or not finished or not (seen["PASS"] or seen["FAIL"]):
            missing.append(cls)
        detail.append(f"CLASS {cls} PASS={seen['PASS']} FAIL={seen['FAIL']} SKIP={seen['SKIP']}")
    failed = summed[1] or (summed[0] == 0 and summed[3] > 0)
    state = "FAIL" if failed else "NOT SEEN" if missing else "PASS"
    value = f"classes={len(CLASSES) - len(missing)} fail={summed[1]}"
    if missing:
        value += " missing=" + ",".join(missing)
    return state, value, detail


def run_events(lines, leader):
    events, last, problems = read_events(lines)
    ends = [fields(line) for line in lines if re.search(r"\brun-end\b", line) and "verb=events" in line]
    if (sum(bool(re.search(r"\brun-begin\b", line)) for line in lines) != 1 or len(ends) != 1
            or not last or problems or list(sequence_gaps(events, last))):
        raise Unseen("cut or conflicting events reply")
    if len(events) != last or number(ends[0], "oldest") != 1:
        raise Unseen("cut events range")
    if ends[0].get("lead", "").casefold() != leader:
        raise Unseen("wrong run group")
    starts = [event for event in events if event.kind == "start"]
    finishes = [event for event in events if event.kind in {"done", "stop"}]
    if len(starts) != 1 or starts[0].why != PLAN or starts[0].step != START:
        raise Unseen("wrong plan or start row")
    if len(finishes) != 1 or finishes[0].kind != "done" or finishes[0].step != STOP:
        raise Unseen("wrong stop row or unfinished run")
    start, end = starts[0], finishes[0]
    if start.seq >= end.seq or any(a.t > b.t for a, b in zip(events, events[1:])):
        raise Unseen("out-of-order run events")
    return events[start.seq - 1:end.seq]


def run_log(lines, events, leader):
    began, end = events[0], events[-1]
    pattern = re.compile(
        rf"TortoiseBots run: {re.escape(leader)} #([0-9]+) (start|done|stop) step=(-?[0-9]+) "
        r"leg=-?[0-9]+ unit=-?[0-9]+(?: (.*))?$", re.IGNORECASE)
    marks = [(i, match.groups()) for i, line in enumerate(lines) if (match := pattern.search(line))]
    if len(marks) != 2:
        raise Unseen("missing or repeated run boundaries in server log")
    (start, first), (stop, last) = marks
    if first != (str(began.seq), "start", str(START), PLAN) or last != (str(end.seq), "done", str(STOP), end.why):
        raise Unseen("server log and events name different runs")
    window = lines[start + 1:stop]
    if any(re.search(r"TortoiseBots run: \S+ #[0-9]+ start ", line) for line in window):
        raise Unseen("another run overlaps the reaction window")
    return window


def interrupt(window):
    samples = []
    for line in window:
        if "[REACTION] interrupt " not in line:
            continue
        row = fields(line.split("[REACTION] interrupt ", 1)[1])
        n, maximum = number(row, "n"), number(row, "max")
        buckets = [number(row, key, -1) for key in ("b50", "b100", "b150", "b250", "b500", "gt500")]
        if (n is None or maximum is None or row.get("role") not in ROLES or number(row, "missed") is None or
                not re.fullmatch(DECIMAL, row.get("mean", "")) or not re.fullmatch(DECIMAL, row.get("seen", ""))):
            raise Unseen("cut interrupt line")
        if min(buckets) < 0 or sum(buckets) != n:
            raise Unseen("cut or inconsistent interrupt counts")
        if n:
            mean = float(row["mean"])
            if mean > maximum:
                raise Unseen("inconsistent interrupt window")
            # The writer gives separate pick and landing aggregates; it has no per-cast total.
            samples.append((maximum, float(row["seen"]) + mean))
    if not samples:
        raise Unseen("no landed interrupt")
    worst = max(pick for pick, _ in samples)
    estimate = max(total for _, total in samples)
    state = "PASS" if max(worst, estimate) <= 10000 else "FAIL"
    return state, f"lines={len(samples)} pick-to-land-max={worst / 1000:.3f}s cast-start-estimate={estimate / 1000:.3f}s", []


def hazard(window, events, group):
    reports = [event.why for event in events if event.kind == "report"]
    if len(reports) != 1:
        raise Unseen("missing or repeated hazard report")
    report = re.fullmatch(rf"longest in a harmful effect: (\w+) ({DECIMAL})", reports[0])
    if not report or report[1] not in ROLES:
        raise Unseen("no measured hazard in run report")
    samples = []
    for line in window:
        if "[REACTION] hazard stay " not in line:
            continue
        row = fields(line.split("[REACTION] hazard stay ", 1)[1])
        if row.get("bot", "").casefold() not in group:
            continue
        inside = number(row, "inside")
        if (inside is None or not number(row, "spell") or row.get("role") not in ROLES or
                row.get("end") not in {"out", "dead", "run-over", "effect-ended"} or
                number(row, "still") is None or number(row, "damage") is None or row.get("ordered") not in {"0", "1"}):
            raise Unseen("cut hazard stay")
        if row["end"] == "out" and row.get("tank_stayed") != "1":
            if inside > round(float(report[2]) * 1000) + 50:
                raise Unseen("hazard stay exceeds the run report")
            samples.append(inside)
    return timing(samples, "no observed exit")


def timing(samples, missing):
    if not samples:
        raise Unseen(missing)
    worst = max(samples)
    return ("PASS" if worst <= 10000 else "FAIL", f"lines={len(samples)} max={worst / 1000:.3f}s", [])


def traps(path, hunter, target):
    try:
        events = [(at, row, gap) for at, row, gap, _ in timed_combat(path)]
    except (OSError, ValueError, KeyError, TypeError, OverflowError) as error:
        raise Unseen("invalid trap combat capture") from error
    if not events or any(gap or type(row.get("seq")) is not int for _, row, gap in events):
        raise Unseen("empty or cut trap combat capture")
    if any(not isinstance(row.get("source_guid", ""), str) for _, row, _ in events):
        raise Unseen("invalid trap source GUID")
    source_guids = {row.get("source_guid") for _, row, _ in events if str(row.get("source", "")).casefold() == hunter}
    if len(source_guids) != 1 or not next(iter(source_guids)):
        raise Unseen("wrong or missing trap hunter")
    hunter_guid = next(iter(source_guids))
    own = [(at, row) for at, row, _ in events if row.get("source_guid") == hunter_guid]
    result = {}
    for trap, (cast, effect, kinds) in TRAPS.items():
        placed = [at for at, row in own if row.get("spell_id") == cast
                  and row.get("kind") in {"spell_go", "spell_cast_success"}]
        if len(placed) != 1:
            result[trap] = "NOT SEEN", "missing or repeated placement", []
            continue
        hits = [row for at, row in own if 0 <= at - placed[0] <= 15000 and row.get("spell_id") == effect
                and row.get("kind") in kinds and (not row["kind"].endswith("_damage")
                                                 or isinstance(row.get("amount"), (int, float)) and row["amount"] > 0)]
        victims = {str(row.get("target_guid", "")).casefold() for row in hits}
        if not victims or "" in victims:
            result[trap] = "NOT SEEN", f"no proven effect={effect}", []
        elif victims != {target}:
            result[trap] = "FAIL", f"effect={effect} reached wrong enemy", []
        else:
            result[trap] = "PASS", f"cast={cast} effect={effect} reached expected enemy", []
    return result


def scenarios(data, prefix):
    summary = json.loads(data)
    rows = summary.get("scenarios") if isinstance(summary, dict) else None
    if (not isinstance(rows, list) or not all(isinstance(row, dict) for row in rows)
            or [row.get("name") for row in rows] != list(SCENARIOS)):
        raise Unseen("wrong group or incomplete scenario list")
    invalid = failed = 0
    bench = {"bench completed", "time limit", "deaths"}
    bench.update(f"{prefix}{i} {check}" for i in range(1, 10) for check in ("result", "damage"))
    run = {"state", "wipes", "pauses", "deaths", "why"}
    for row, required in zip(rows, (bench, run)):
        checks = row.get("checks")
        if (not isinstance(checks, list) or not checks or not all(isinstance(item, dict) for item in checks)
                or any(item.get("status") not in {"INVALID", "FAIL", "PASS"} for item in checks)):
            raise Unseen("cut or unknown scenario checks")
        states = {item["status"] for item in checks}
        expected = "INVALID" if "INVALID" in states else "FAIL" if "FAIL" in states else "PASS"
        names = {str(item.get("name", "")).casefold() for item in checks}
        if row.get("status") != expected:
            raise Unseen("cut or inconsistent scenario status")
        if expected != "INVALID" and not required <= names:
            raise Unseen("wrong scenario group or missing scenario checks")
        invalid += expected == "INVALID"
        failed += expected == "FAIL"
    return ("FAIL" if invalid else "PASS", f"scenarios=2 invalid={invalid} failed={failed} (this box asks for valid scenarios only)", [])


def load_inputs(paths):
    data, digests, problems = {}, {}, {}
    for name, path in paths.items():
        if path is None:
            problems[name] = f"missing {name}"
            continue
        try:
            raw = path.read_bytes()
            if not raw.strip():
                raise Unseen(f"empty {name}")
            if name == "trap combat" and path.suffix == ".gz":
                raw = gzip.decompress(raw)
            if not raw.strip():
                raise Unseen(f"empty {name}")
            digest = sha256(raw).digest()
            if digest in digests:
                return {}, dict.fromkeys(paths, f"duplicate inputs ({digests[digest]} and {name})")
            digests[digest] = name
            if not raw.endswith(b"\n"):
                raise Unseen(f"cut {name}: no final newline")
            data[name] = raw.decode("utf-8")
        except Unseen as error:
            problems[name] = str(error)
        except FileNotFoundError:
            problems[name] = f"missing {name}"
        except (OSError, EOFError):
            problems[name] = f"missing or unreadable {name}"
        except UnicodeError:
            problems[name] = f"invalid UTF-8 in {name}"
    return data, problems


def judge(args):
    paths = {"server log": args.log, "events": args.events, "summary": args.summary, "trap combat": args.trap_combat}
    data, problems = load_inputs(paths)
    prefix = args.prefix.casefold()
    group = {prefix + str(i) for i in range(args.run_first, args.run_first + 5)}
    log = data.get("server log", "").splitlines()

    def require(*names):
        for name in names:
            if name in problems:
                raise Unseen(problems[name])

    def score(action, *names):
        try:
            require(*names)
            return action()
        except Unseen as error:
            return "NOT SEEN", str(error), []
        except json.JSONDecodeError:
            return "NOT SEEN", "cut or invalid summary JSON", []

    results = {"spellcheck": score(lambda: spellcheck(log, prefix), "server log")}
    try:
        require("server log", "events")
        leader = prefix + str(args.run_first)
        events = run_events(data["events"].splitlines(), leader)
        window = run_log(log, events, leader)
    except Unseen as error:
        results.update(dict.fromkeys(("interrupt", "hazard"), ("NOT SEEN", str(error), [])))
    else:
        if any(event.kind == "interrupt" for event in events):
            results["interrupt"] = score(lambda: interrupt(window))
        else:
            results["interrupt"] = "NOT SEEN", "no interrupt by the run party", []
        results["hazard"] = score(lambda: hazard(window, events, group))
    try:
        require("trap combat")
        if not args.trap_target:
            raise Unseen("missing expected enemy GUID")
        results.update(traps(args.trap_combat, prefix + "3", args.trap_target.casefold()))
    except Unseen as error:
        results.update(dict.fromkeys(TRAPS, ("NOT SEEN", str(error), [])))
    results["scenarios"] = score(lambda: scenarios(data["summary"], prefix), "summary")
    return results


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("events", type=Path)
    parser.add_argument("summary", type=Path)
    parser.add_argument("--prefix", default="PREFIX")
    parser.add_argument("--run-first", type=int, default=10, choices=(1, 10),
                        help="first of five consecutive dungeon bots (1 for the short-try driver)")
    parser.add_argument("--trap-combat", type=Path)
    parser.add_argument("--trap-target")
    results = judge(parser.parse_args(argv))
    for name, limit in BOX_LIMITS.items():
        state, value, detail = results[name]
        for line in detail:
            print(line)
        print(f"BOX {name} {state} {value} {limit}")
    states = {state for state, _, _ in results.values()}
    return 1 if "FAIL" in states else 3 if "NOT SEEN" in states else 0


if __name__ == "__main__":
    sys.exit(main())
