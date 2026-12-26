#!/usr/bin/env python3
"""Check that new player switches ship off unless they have an approved reason."""

import argparse
import sys
from pathlib import Path

from gen_switches_page import ROOT, is_enabled, read_player_switches, read_reasons, read_values

BASELINE = "forever/data/switch-keys-0.4.1.txt"
RUN_ONLY = "forever/data/run-only-switches.txt"


def check(root):
    players = read_player_switches(root)
    values = read_values(root)
    baseline = set((root / BASELINE).read_text(encoding="utf-8").split())
    run_only = set((root / RUN_ONLY).read_text(encoding="utf-8").split())
    classified = players.keys() | read_reasons(root).keys() | baseline | run_only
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
        if since == "1.0" and is_enabled(key, value) and not why.startswith("approved:"):
            errors.append(f"{key}: new player switch ships on without an approved reason")

    for key in sorted(values.keys() - classified):
        if values[key] in {"0", "1"}:
            errors.append(f"{key}: say who notices this switch")
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT, help="repository root")
    args = parser.parse_args()
    try:
        errors = check(args.root)
    except (OSError, ValueError) as error:
        errors = [str(error)]
    for error in errors:
        print(error, file=sys.stderr)
    return int(bool(errors))


if __name__ == "__main__":
    sys.exit(main())
