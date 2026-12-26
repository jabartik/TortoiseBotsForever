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


def nonzero_number(value):
    try:
        number = Decimal(value)
    except InvalidOperation:
        return False
    return number.is_finite() and number != 0


def check(root):
    players = read_player_switches(root)
    reasons = read_reasons(root)
    values = read_values(root)
    baseline = {}
    for line in (root / BASELINE).read_text(encoding="utf-8").splitlines():
        key, _, value = line.partition("\t")
        baseline[key] = value
    run_only = set((root / RUN_ONLY).read_text(encoding="utf-8").split())
    numeric_settings = set((root / NUMERIC_SETTINGS).read_text(encoding="utf-8").split())
    enabled = {key for key, value in values.items() if nonzero_number(value)}
    new = values.keys() - baseline.keys()
    newly_on = {key for key in enabled & baseline.keys() if baseline[key] and Decimal(baseline[key]) == 0}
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
        if key in changed and is_enabled(key, value) and not why.startswith("approved:"):
            change = "new player switch" if key in new else "was off in 0.4.1 and"
            errors.append(f"{key}: {change} ships on without an approved reason")

    for key, (group, _, why) in reasons.items():
        if key in newly_on and key not in run_only and group != "dungeon" and not why.startswith("approved:"):
            errors.append(f"{key}: was off in 0.4.1 and ships on without an approved reason")
    for key, row in (reasons | players).items():
        if row[-1].lower().startswith("approved: open question"):
            errors.append(f"{key}: replace the placeholder approval")

    for key in sorted(changed - classified):
        if key in newly_on or (key not in numeric_settings and (key in enabled or values[key] == "0")):
            errors.append(f"{key}: say who notices this switch")
    notices = [f"{key}: new switch ships on in switch-reasons.tsv" for key in sorted(new & enabled & reasons.keys())]
    return errors, notices


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT, help="repository root")
    args = parser.parse_args()
    try:
        errors, notices = check(args.root)
    except (OSError, ValueError) as error:
        errors, notices = [str(error)], []
    for notice in notices:
        print(notice)
    for error in errors:
        print(error, file=sys.stderr)
    return int(bool(errors))


if __name__ == "__main__":
    sys.exit(main())
