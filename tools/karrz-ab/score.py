#!/usr/bin/env python3
"""Score a sampler CSV for the Karrz-vs-ours dungeon A/B.

Metrics (one run):
  clear time          first sample on the dungeon map to the last boss's death;
                      reported only when every boss in the table died (a
                      partial run is not cleared and has no clear time)
  bosses per minute   per-boss kill time and the cumulative count at each
                      whole minute after the start
  deaths              alive->dead transitions per member
  wipes               3+ deaths inside any 30 s window (clusters merged)
  pauses              tank out of combat and moved < 5 yd over 60 s; the
                      place is reported
  stop flag           first 10 min without progress (no boss death, tank out
                      of combat, < 5 yd net movement)

Usage:
  score.py --csv run-a-rfc-1.csv --dungeon rfc [--json out.json]
"""

from __future__ import annotations

import argparse
import csv
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sampler import DUNGEONS  # noqa: E402

PAUSE_SECONDS = 60.0
PAUSE_YARDS = 5.0
WIPE_WINDOW_SECONDS = 30.0
WIPE_DEATHS = 3
STOP_SECONDS = 600.0


def _rows(path: str) -> list[dict]:
    with open(path, newline="", encoding="utf-8") as f:
        rows = list(csv.DictReader(f))
    for r in rows:
        try:
            r["_t"] = float(r.get("elapsed_s") or 0.0)
        except ValueError:
            r["_t"] = 0.0
    rows.sort(key=lambda r: r["_t"])
    return rows


def _num(row: dict, key: str, default=None):
    try:
        v = row.get(key, "")
        if v in (None, ""):
            return default
        return float(v)
    except (TypeError, ValueError):
        return default


def members_of(rows: list[dict]) -> list[str]:
    if not rows:
        return []
    out = []
    for key in rows[0]:
        if key.endswith("_x"):
            out.append(key[:-2])
    return out


def start_row(rows: list[dict], map_id: int) -> int:
    for i, r in enumerate(rows):
        if _num(r, "map", -1) == map_id:
            return i
    return 0


def boss_kills(rows: list[dict], bosses: list[str]) -> dict[str, float]:
    kills: dict[str, float] = {}
    last = {b: None for b in bosses}
    for r in rows:
        for b in bosses:
            v = _num(r, f"{b}_alive")
            if v is None:
                continue
            if last[b] == 1 and v == 0:
                kills[b] = r["_t"]
            if v in (0, 1):
                last[b] = int(v)
    return kills


def deaths_of(rows: list[dict], members: list[str], t0: float) -> list[dict]:
    prev: dict[str, int | None] = {m: None for m in members}
    out = []
    for r in rows:
        if r["_t"] < t0:
            continue
        for m in members:
            v = _num(r, f"{m}_alive")
            if v not in (0, 1):
                # unknown (-1 from a failed poll) keeps the last known state
                continue
            if prev[m] == 1 and v == 0:
                out.append({"member": m, "t": r["_t"],
                            "x": _num(r, f"{m}_x"), "y": _num(r, f"{m}_y"),
                            "z": _num(r, f"{m}_z")})
            prev[m] = int(v)
    return out


def wipes(deaths: list[dict]) -> list[dict]:
    """Every 30 s window that holds WIPE_DEATHS deaths; windows sharing a death merge.

    The window slides over all deaths, so a later wipe is found even when an
    earlier isolated death starts a window that does not reach it.
    """
    ds = sorted(deaths, key=lambda d: d["t"])
    n = len(ds)
    groups: list[list[int]] = []  # [first, last] death indexes of each merged wipe
    for i in range(n):
        j = i
        while j < n and ds[j]["t"] - ds[i]["t"] <= WIPE_WINDOW_SECONDS:
            j += 1
        if j - i < WIPE_DEATHS:
            continue
        if groups and i <= groups[-1][1]:
            groups[-1][1] = max(groups[-1][1], j - 1)
        else:
            groups.append([i, j - 1])
    return [{"start": ds[a]["t"], "end": ds[b]["t"], "events": ds[a:b + 1]} for a, b in groups]


def pauses(rows: list[dict], tank: str) -> list[dict]:
    """Stretches where the tank stays out of combat and within PAUSE_YARDS of its start.

    A stretch is the longest run of consecutive samples that meets the condition,
    measured by sample timestamps, and it counts when it spans at least
    PAUSE_SECONDS. Polling jitter therefore does not erase a pause.
    """
    out: list[dict] = []
    times = [r["_t"] for r in rows]
    for i, r in enumerate(rows):
        if not r.get("_on", True) or _num(r, f"{tank}_combat", 1) != 0 or _num(r, f"{tank}_alive", 0) != 1:
            continue
        x0, y0, z0 = _num(r, f"{tank}_x"), _num(r, f"{tank}_y"), _num(r, f"{tank}_z")
        if None in (x0, y0, z0):
            continue
        last = i
        for j in range(i + 1, len(rows)):
            if not rows[j].get("_on", True) or _num(rows[j], f"{tank}_combat", 1) != 0:
                break
            x, y = _num(rows[j], f"{tank}_x"), _num(rows[j], f"{tank}_y")
            if None in (x, y) or math.hypot(x - x0, y - y0) >= PAUSE_YARDS:
                break
            last = j
        if times[last] - r["_t"] >= PAUSE_SECONDS - 1e-9:
            entry = {"start": r["_t"], "end": times[last], "x": x0, "y": y0, "z": z0}
            if out and entry["start"] <= out[-1]["end"] + 1e-9:
                out[-1]["end"] = max(out[-1]["end"], entry["end"])
            else:
                out.append(entry)
    return out


def stop_flag(rows: list[dict], tank: str, kills: dict[str, float], t0: float) -> dict | None:
    if not rows:
        return None
    kill_times = sorted(kills.values())
    for i, r in enumerate(rows):
        if r["_t"] - t0 < STOP_SECONDS:
            continue
        window_start = r["_t"] - STOP_SECONDS
        recent = [r2 for r2 in rows if window_start <= r2["_t"] <= r["_t"]]
        if any(window_start <= k <= r["_t"] for k in kill_times):
            continue
        if not recent or any(not x.get("_on", True) for x in recent):
            continue  # a window with off-map or unknown-map samples is not a stop
        if any(_num(x, f"{tank}_combat", 1) != 0 for x in recent):
            continue
        xs = [_num(x, f"{tank}_x") for x in recent]
        ys = [_num(x, f"{tank}_y") for x in recent]
        if any(v is None for v in xs + ys):
            continue
        if max(xs) - min(xs) >= PAUSE_YARDS or max(ys) - min(ys) >= PAUSE_YARDS:
            continue
        return {"t": r["_t"], "since": window_start, "x": xs[-1], "y": ys[-1], "z": _num(recent[-1], f"{tank}_z")}
    return None


def per_minute(kills: dict[str, float], t0: float, end: float) -> list[dict]:
    out = []
    minute = 1
    while t0 + minute * 60.0 <= max(end, t0):
        count = sum(1 for t in kills.values() if t <= t0 + minute * 60.0)
        out.append({"minute": minute, "killed": count})
        minute += 1
    return out


def score(path: str, dungeon: str) -> dict:
    spec = DUNGEONS[dungeon]
    bosses = [b[0] for b in spec["bosses"]]
    rows = _rows(path)
    if not rows:
        return {"error": "empty CSV"}
    if not any(_num(r, "map", -1) == spec["map"] for r in rows):
        return {"error": "the dungeon map never appears in this capture; nothing was scored"}
    for r in rows:
        r["_on"] = _num(r, "map", -1) == spec["map"]
    members = members_of(rows)
    first = start_row(rows, spec["map"])
    t0 = rows[first]["_t"]
    end = rows[-1]["_t"]
    inside = rows[first:]  # pauses and the stop flag never count time before the dungeon
    tank = members[0] if members else ""
    kills = boss_kills(rows, bosses)
    deaths = deaths_of(rows, members, t0)
    wp = wipes(deaths)
    ps = pauses(inside, tank)
    stop = stop_flag(inside, tank, kills, t0)
    # cleared only when every boss in the table died; the clear is the last death, not the last table entry
    cleared = bool(bosses) and all(b in kills for b in bosses)
    clear_time = (max(kills.values()) - t0) if cleared else None
    return {
        "csv": path,
        "dungeon": dungeon,
        "start_s": t0,
        "end_s": end,
        "duration_s": end - t0,
        "members": members,
        "bosses": {b: {"kill_s": kills.get(b), "kill_minute": (kills[b] - t0) / 60.0 if b in kills else None}
                   for b in bosses},
        "bosses_killed": len(kills),
        "bosses_total": len(bosses),
        "cleared": cleared,
        "clear_time_s": clear_time,
        "clear_time_min": clear_time / 60.0 if clear_time is not None else None,
        "deaths": len(deaths),
        "death_events": deaths,
        "wipes": [{"start": w["start"], "end": w["end"], "deaths": len(w["events"])} for w in wp],
        "pauses": ps,
        "per_minute": per_minute(kills, t0, end),
        "stop_flag": stop,
    }


def render(res: dict) -> str:
    if "error" in res:
        return f"error: {res['error']}"
    lines = [
        f"{res['dungeon']}  {res['csv']}",
        f"  start {res['start_s']:.0f}s  end {res['end_s']:.0f}s  duration {res['duration_s'] / 60:.1f} min",
        f"  bosses {res['bosses_killed']}/{res['bosses_total']}"
        + (f"  clear {res['clear_time_min']:.1f} min" if res["clear_time_min"] is not None else "  not cleared"),
        f"  deaths {res['deaths']}  wipes {len(res['wipes'])}  pauses {len(res['pauses'])}"
        + (f"  STOP at {res['stop_flag']['t']:.0f}s (10 min no progress)" if res["stop_flag"] else ""),
    ]
    for name, b in res["bosses"].items():
        if b["kill_s"] is not None:
            lines.append(f"    {name:12s} {b['kill_s']:.0f}s ({b['kill_minute']:.1f} min)")
    for p in res["pauses"]:
        lines.append(f"    pause {p['start']:.0f}-{p['end']:.0f}s at ({p['x']:.0f},{p['y']:.0f},{p['z']:.0f})")
    if res["per_minute"]:
        lines.append("  per minute: " + " ".join(f"{m['minute']}:{m['killed']}" for m in res["per_minute"]))
    return "\n".join(lines)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Score a Karrz-vs-ours dungeon sampler CSV")
    ap.add_argument("--csv", required=True, action="append", help="one run; repeat for several")
    ap.add_argument("--dungeon", choices=sorted(DUNGEONS), required=True)
    ap.add_argument("--json", help="write the list of results as JSON here")
    args = ap.parse_args(argv)
    results = [score(p, args.dungeon) for p in args.csv]
    for res in results:
        print(render(res))
        print()
    if args.json:
        with open(args.json, "w", encoding="utf-8") as f:
            json.dump(results, f, indent=2)
    return 0


if __name__ == "__main__":
    sys.exit(main())
