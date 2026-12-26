#!/usr/bin/env python3
"""Check that new and newly enabled player switches have approved reasons."""

import argparse
import sys
from decimal import Decimal, InvalidOperation
from pathlib import Path

from gen_switches_page import ROOT, is_enabled, read_player_switches, read_reasons, read_values

BASELINE = "forever/data/switch-keys-0.4.1.txt"
RUN_ONLY = "forever/data/run-only-switches.txt"
NUMERIC_SETTINGS = "forever/data/numeric-settings.txt"


def switch_state(value):
    if value in ("true", "yes", "on"):
        return True
    if value in ("false", "no", "off"):
        return False
    try:
        number = Decimal(value)
    except InvalidOperation:
        return None
    return number != 0 if number.is_finite() else None


def normalized_value(value):
    if len(value) >= 2 and value[0] in "\"'" and value[0] == value[-1]:
        value = value[1:-1].strip()
    return value.lower()


def needs_classification(value):
    value = normalized_value(value)
    return value == "0" or (bool(value) and switch_state(value) is not False)


def decided_or_open(why):
    return why.startswith(("approved:", "open:"))


def check(root):
    players = read_player_switches(root)
    reasons = read_reasons(root)
    values = read_values(root)
    baseline = {}
    for line in (root / BASELINE).read_text(encoding="utf-8").splitlines():
        key, _, value = line.partition("\t")
        baseline[key] = value
    run_only = set((root / RUN_ONLY).read_text(encoding="utf-8").split())
    numeric_settings = {
        line.partition("#")[0].strip()
        for line in (root / NUMERIC_SETTINGS).read_text(encoding="utf-8").splitlines()
    }
    enabled = {key for key, value in values.items() if switch_state(normalized_value(value))}
    new = values.keys() - baseline.keys()
    newly_on = {key for key in enabled & baseline.keys() if switch_state(normalized_value(baseline[key])) is False}
    changed = new | newly_on
    classified = players.keys() | reasons.keys() | run_only
    errors = []
    for key, (_, since, shipped, _, why) in players.items():
        value = values.get(key)
        if value is None:
            errors.append(f"{key}: missing from the shipped configuration")
            continue
        if shipped != value:
            errors.append(f"{key}: shipped value {shipped} differs from the template value {value}")
        expected_since = "0.4.1" if key in baseline else "1.0"
        if since != expected_since:
            errors.append(f"{key}: expected since {expected_since}, found {since}")
        state = switch_state(normalized_value(value))
        if key in changed and (is_enabled(key, value) if state is None else state) and not decided_or_open(why):
            change = "new player switch" if key in new else "was off in 0.4.1 and"
            errors.append(f"{key}: {change} ships on without an approved reason")

    for key, (group, _, why) in reasons.items():
        if key in newly_on and key not in run_only and group != "dungeon" and not decided_or_open(why):
            errors.append(f"{key}: was off in 0.4.1 and ships on without an approved reason")
    undecided = []
    for key, row in sorted((reasons | players).items()):
        why = row[-1].lower()
        if why.startswith("open:") or "still being decided" in why or "open question" in why:
            shipped = players[key][2] if key in players else values.get(key, "missing shipped value")
            undecided.append(f"{key}: {shipped}")

    for key in sorted(changed - classified):
        if key in newly_on or (key not in numeric_settings and needs_classification(values[key])):
            errors.append(f"{key}: say who notices this switch")
    notices = [f"{key}: new switch ships on in switch-reasons.tsv" for key in sorted(new & enabled & reasons.keys())]
    return errors, notices, undecided


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT, help="repository root")
    parser.add_argument("--release", action="store_true", help="fail if any shipped defaults are undecided")
    args = parser.parse_args()
    try:
        errors, notices, undecided = check(args.root)
    except (OSError, ValueError) as error:
        errors, notices, undecided = [str(error)], [], []
    for notice in notices:
        print(notice)
    if undecided:
        output = sys.stderr if args.release else sys.stdout
        print("Undecided:", file=output)
        for row in undecided:
            print(f"  {row}", file=output)
    for error in errors:
        print(error, file=sys.stderr)
    return int(bool(errors or (args.release and undecided)))


if __name__ == "__main__":
    sys.exit(main())
