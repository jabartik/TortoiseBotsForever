"""Select spell cast times from the dashboard export produced at the pinned core commit."""

import argparse
import json
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
PIN_FILE = ROOT / "forever/PINNED_CORE"
OUTPUT = ROOT / "forever/data/boss-cast-facts.json"


def pinned_core(pin):
    override = os.environ.get("FOREVER_CORE")
    candidates = [Path(override)] if override else []
    candidates.extend((Path.home() / "ForeverCore", Path.home() / f"ForeverCore-{pin[:9]}"))
    for core in candidates:
        if not (core / ".git").exists():
            continue
        head = subprocess.run(["git", "-C", str(core), "rev-parse", "HEAD"], capture_output=True, text=True)
        if head.returncode == 0 and head.stdout.strip() == pin:
            return core
    return None


def extract(source, spell_ids, pin):
    casts = {}
    for row in source["spells"]:
        spell = row["id"]
        if spell not in spell_ids or "cast_ms" not in row:
            continue
        cast_ms = row["cast_ms"]
        if type(cast_ms) is not int or cast_ms < 0 or spell in casts:
            raise ValueError(f"invalid cast time or duplicate record for spell {spell}")
        casts[spell] = cast_ms
    missing = spell_ids - casts.keys()
    if missing:
        raise ValueError(f"no loaded spell facts for {sorted(missing)}")
    return {"core": pin, "cast_ms": casts}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dashboard_json", type=Path)
    parser.add_argument("spell_id", type=int, nargs="+")
    args = parser.parse_args()
    pin = PIN_FILE.read_text(encoding="utf-8").strip()
    if pinned_core(pin) is None:
        parser.error(f"set FOREVER_CORE to the checkout at {pin[:9]} that produced the dashboard export")
    try:
        facts = extract(json.loads(args.dashboard_json.read_text(encoding="utf-8")), set(args.spell_id), pin)
    except (OSError, ValueError, KeyError, TypeError) as error:
        parser.error(str(error))
    OUTPUT.write_text(json.dumps(facts, indent=2, sort_keys=True) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
