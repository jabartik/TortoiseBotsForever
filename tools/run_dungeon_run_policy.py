#!/usr/bin/env python3
"""Run four shards of an already built dungeon policy test from the repository root."""

import argparse
import json
import subprocess
from concurrent.futures import ThreadPoolExecutor
from itertools import zip_longest
from pathlib import Path


def run_shards(binary, expected_names=None):
    binary = str(binary.resolve())

    def list_cases(*args):
        return subprocess.run([binary, "--list", *args], check=True, stdout=subprocess.PIPE, text=True).stdout.splitlines()

    names = list_cases()
    if not names or "" in names or len(names) != len(set(names)):
        raise RuntimeError("Expected a non-empty list of unique case names")
    if expected_names is not None and names != expected_names:
        for index, (expected, actual) in enumerate(zip_longest(expected_names, names), 1):
            if expected != actual:
                raise RuntimeError(
                    f"Built case list differs from kCases at case {index}: expected {expected!r}, got {actual!r}"
                )

    parts = [f"{i}/4" for i in range(1, 5)]
    expected = [names[i::4] for i in range(4)]
    for part, cases in zip(parts, expected):
        if list_cases("--shard", part) != cases:
            raise RuntimeError(f"Shard {part} case list does not match its positions in --list")

    def run_part(part):
        return subprocess.run([binary, "--shard", part], capture_output=True, text=True)

    errors = []
    with ThreadPoolExecutor(max_workers=4) as executor:
        for part, cases, result in zip(parts, expected, executor.map(run_part, parts)):
            summary = f"test_dungeon_run_policy: ok ({len(cases)} cases)"
            if result.returncode:
                errors.append(f"Shard {part} exited with {result.returncode}\n{result.stderr}{result.stdout}")
            elif result.stdout.splitlines()[-1:] != [summary]:
                errors.append(f"Shard {part} expected {len(cases)} cases\n{result.stderr}{result.stdout}")
    if errors:
        raise RuntimeError("\n".join(errors).rstrip())
    return len(names)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--expected-cases", type=Path, help="case list from the split build")
    args = parser.parse_args()
    try:
        expected_names = json.loads(args.expected_cases.read_text()) if args.expected_cases else None
        count = run_shards(args.binary, expected_names)
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        raise SystemExit(str(error)) from None
    print(f"test_dungeon_run_policy: ok ({count} cases across 4 shards)")
