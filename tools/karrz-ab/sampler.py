#!/usr/bin/env python3
"""Neutral dungeon A/B sampler.

Polls a worldserver every --interval seconds over SOAP (or the RA console FIFO)
and writes one CSV row per sample: the time, each party member's position,
alive/dead and in-combat state, and every boss's alive state.

The same script drives both sides:
  side A (TortoiseBots)      positions/combat: `.tb where <bot>`
  side B (PlayerbotV2)       positions/combat: `.playerbot inspect <bot>`
  both sides                 bosses:          `.instance getbossstate <encounter_id> <tank>`
                             (core command, so the boss data is identical)

The SOAP login is read from the box's config at run time and is never printed
or written anywhere. Exit codes: 0 finished, 2 bad arguments/config, 3 poll
failure limit reached.

Usage:
  sampler.py --side a --dungeon rfc --out run-a-rfc-1.csv \
             --members Atank,Ahealer,Amage,Arogue,Ahunter --tank Atank \
             --config /path/to/soap.json
  sampler.py --side b --dungeon wc --out run-b-wc-1.csv \
             --members Dungtank,Dunghealer,Dungmage,Dungrogue,Dunghunter \
             --tank Dungtank --soap-url http://127.0.0.1:7878/ \
             --soap-user-file /path/user --soap-pass-file /path/pass

A credentials file is JSON: {"soap_user": "...", "soap_password": "...",
"soap_url": "http://127.0.0.1:7878/"}; only the keys present are used.
Environment variables SOAP_USER / SOAP_PASSWORD / SOAP_URL are read too, but
never echoed.
"""

from __future__ import annotations

import argparse
import base64
import csv
import datetime as _dt
import http.client
import json
import os
import re
import sys
import time
import urllib.parse
import urllib.request

from dungeon_catalog import DUNGEONS_EXTENDED, dev_baselines

SOAP_ACTION = "urn:TC#executeCommand"
SOAP_ENVELOPE = (
    '<?xml version="1.0" encoding="utf-8"?>'
    '<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/" '
    'xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" '
    'xmlns:xsd="http://www.w3.org/2001/XMLSchema">'
    "<SOAP-ENV:Body>"
    '<ns1:executeCommand xmlns:ns1="urn:TC">'
    "<command>{command}</command>"
    "</ns1:executeCommand>"
    "</SOAP-ENV:Body>"
    "</SOAP-ENV:Envelope>"
)

# The original three tables are in EncounterState index order of the *classic* instance script
# (src/server/scripts/Custom/Classic/instances/*/classic_instance_*.cpp on this
# core; the modern TC scripts are replaced on a level-60 realm). The 3rd field
# is the DungeonEncounter id, kept for matching `.tb instance ... info` logs.
# Extended routes use explicit encounter_ids because plan order differs from index order.
DUNGEONS = {
    "rfc": {
        "name": "Ragefire Chasm",
        "map": 389,
        "bosses": [
            ("Oggleflint", 11517, 2732),
            ("Taragaman", 11520, 2733),
            ("Jergosh", 11518, 2734),
            ("Bazzalan", 11519, 2735),
        ],
    },
    "wc": {
        "name": "Wailing Caverns",
        "map": 43,
        "bosses": [
            ("Anacondra", 3671, 585),
            ("Cobrahn", 3669, 586),
            ("Kresh", 3653, 587),
            ("Pythas", 3670, 588),
            ("Skum", 3674, 589),
            ("Serpentis", 3673, 590),
            ("Verdan", 5775, 591),
            ("Mutanus", 3654, 592),
        ],
    },
    "sfk": {
        "name": "Shadowfang Keep",
        "map": 33,
        "bosses": [
            ("Rethilgore", 3914, 2748),
            ("Razorclaw", 3886, 2749),
            ("Silverlaine", 3887, 2750),
            ("Springvale", 4278, 2751),
            ("Odo", 4279, 2752),
            ("Fenrus", 4274, 2753),
            ("Nandos", 3927, 2754),
            ("Arugal", 4275, 2755),
        ],
    },
}

# Preserve the original creature/DBC tuples while making their polling indices explicit.
for _dungeon in DUNGEONS.values():
    _dungeon["encounter_ids"] = {boss[0]: index for index, boss in enumerate(_dungeon["bosses"])}
    _dungeon["optional"] = []
    _dungeon["final"] = _dungeon["bosses"][-1][0]
for _key, _dungeon in {**DUNGEONS_EXTENDED, **dev_baselines()}.items():
    DUNGEONS[_key] = dict(_dungeon, encounter_ids=dict(_dungeon["bosses"] + _dungeon["optional"]))


def polled_encounters(dungeon: dict) -> list[tuple[str, int]]:
    """Required route order followed by optional observations, with core indices."""
    return [(boss[0], dungeon["encounter_ids"][boss[0]])
            for boss in dungeon["bosses"] + dungeon.get("optional", [])]


SOAP_RESULT_RE = re.compile(r"<result>(.*?)</result>", re.S)
XML_ESCAPES = (("&lt;", "<"), ("&gt;", ">"), ("&quot;", '"'), ("&apos;", "'"), ("&amp;", "&"))

# A: `.tb where <bot>`
A_WHERE_RE = re.compile(
    r"(?:TortoiseBots:\s*)?(?P<name>\S+) level (?P<level>\d+) map (?P<map>\d+) "
    r"at (?P<x>-?\d+(?:\.\d+)?) (?P<y>-?\d+(?:\.\d+)?) (?P<z>-?\d+(?:\.\d+)?), "
    r"health (?P<hp>\d+)/(?P<hpmax>\d+), (?P<combat>in combat|out of combat), victim"
)
# B: `.playerbot inspect <bot>` (fixed-width labels)
B_NAME_RE = re.compile(r"^Name\s*:\s*(?P<name>\S+)", re.M)
B_POS_RE = re.compile(r"^Position\s*:\s*\((?P<x>-?\d+(?:\.\d+)?), (?P<y>-?\d+(?:\.\d+)?), "
                      r"(?P<z>-?\d+(?:\.\d+)?)\) map=(?P<map>\d+)", re.M)
B_HP_RE = re.compile(r"^HP\s*:\s*(?P<hp>\d+)/(?P<hpmax>\d+)", re.M)
B_COMBAT_RE = re.compile(r"^InCombat\s*:\s*(?P<v>True|False)", re.M)

B_BOSS_RE = re.compile(r"\b(?P<state>NOT_STARTED|IN_PROGRESS|DONE|FAIL|SPECIAL)\b")

MEMBER_FIELDS = ("x", "y", "z", "alive", "combat")


def _unescape(text: str) -> str:
    for src, dst in XML_ESCAPES:
        text = text.replace(src, dst)
    return text


def parse_soap_result(xml: str) -> str:
    m = SOAP_RESULT_RE.search(xml)
    return _unescape(m.group(1)) if m else ""


def endpoint_ok(url: str) -> bool:
    """HTTPS to any host; plain HTTP only to loopback, so the login is never sent in clear text."""
    parts = urllib.parse.urlsplit(url)
    if parts.scheme == "https":
        return True
    return parts.scheme == "http" and parts.hostname in ("127.0.0.1", "localhost", "::1")


class _NoRedirect(urllib.request.HTTPRedirectHandler):
    """Never follow a redirect: the Authorization header must not reach another host.

    A 3xx reply then surfaces as an HTTPError, which sample() counts as a failed poll.
    """

    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


class Transport:
    """SOAP or RA console; credentials never leave this object."""

    def __init__(self, url: str, user: str, password: str, timeout: float = 20.0):
        self.url = url
        self._auth = "Basic " + base64.b64encode(f"{user}:{password}".encode()).decode()
        self.timeout = timeout
        # no redirects; an explicit empty ProxyHandler stops environment proxies (they would see the login)
        self._opener = urllib.request.build_opener(urllib.request.ProxyHandler({}), _NoRedirect())

    def command(self, cmd: str) -> str:
        body = SOAP_ENVELOPE.format(command=_xml_escape(cmd)).encode("utf-8")
        req = urllib.request.Request(
            self.url,
            data=body,
            headers={"Content-Type": "text/xml; charset=utf-8", "SOAPAction": f'"{SOAP_ACTION}"',
                     "Authorization": self._auth},
            method="POST",
        )
        with self._opener.open(req, timeout=self.timeout) as resp:
            return parse_soap_result(resp.read().decode("utf-8", "replace"))


def _xml_escape(text: str) -> str:
    return (text.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;"))


def load_credentials(args) -> tuple[str, str, str]:
    """URL, user, password, in that order. Values are never printed."""
    cfg = {}
    paths = []
    if args.config:
        paths.append(args.config)
    env_cfg = os.environ.get("TORTUGE_AB_SOAP_CONFIG")
    if env_cfg:
        paths.append(env_cfg)
    for p in paths:
        try:
            with open(os.path.expanduser(p), encoding="utf-8") as f:
                data = json.load(f)
            if isinstance(data, dict):
                cfg.update({k: v for k, v in data.items() if isinstance(v, (str, int))})
                break
        except (OSError, ValueError):
            continue
    url = args.soap_url or cfg.get("soap_url") or os.environ.get("SOAP_URL") or ""
    user = cfg.get("soap_user") or os.environ.get("SOAP_USER") or ""
    password = cfg.get("soap_password") or os.environ.get("SOAP_PASSWORD") or ""
    if not url:
        url = "http://127.0.0.1:7878/"
    if args.soap_user_file:
        with open(os.path.expanduser(args.soap_user_file), encoding="utf-8") as f:
            user = f.read().strip()
    if args.soap_pass_file:
        with open(os.path.expanduser(args.soap_pass_file), encoding="utf-8") as f:
            password = f.read().strip()
    if not user or not password:
        raise SystemExit("sampler: no SOAP login found (pass --config, --soap-user-file and "
                         "--soap-pass-file, or set SOAP_USER/SOAP_PASSWORD); nothing was printed "
                         "from any file")
    return url, user, password


def parse_a_where(text: str, want: str) -> dict | None:
    m = A_WHERE_RE.search(text)
    if not m or m.group("name") != want:
        return None
    hp = int(m.group("hp"))
    return {
        "map": int(m.group("map")),
        "x": float(m.group("x")), "y": float(m.group("y")), "z": float(m.group("z")),
        "alive": 1 if hp > 0 else 0,
        "combat": 1 if m.group("combat") == "in combat" else 0,
    }


def parse_b_inspect(text: str, want: str) -> dict | None:
    name = B_NAME_RE.search(text)
    pos = B_POS_RE.search(text)
    hp = B_HP_RE.search(text)
    combat = B_COMBAT_RE.search(text)
    if not (name and pos and hp and combat):
        return None
    if name.group("name") != want:
        return None
    return {
        "map": int(pos.group("map")),
        "x": float(pos.group("x")), "y": float(pos.group("y")), "z": float(pos.group("z")),
        "alive": 1 if int(hp.group("hp")) > 0 else 0,
        "combat": 1 if combat.group("v") == "True" else 0,
    }


def parse_boss_state(text: str) -> int:
    """One `.instance getbossstate <encounter_id> <tank>` reply -> -1 unknown, 0 dead(DONE), 1 alive."""
    m = B_BOSS_RE.search(text)
    if not m:
        return -1
    return 0 if m.group("state") == "DONE" else 1


def make_header(members: list[str], bosses: list[str]) -> list[str]:
    head = ["time_utc", "elapsed_s", "map", "tag"]
    for m in members:
        for f in MEMBER_FIELDS:
            head.append(f"{m}_{f}")
    for b in bosses:
        head.append(f"{b}_alive")
    return head


def sample(args, transport: Transport, started_monotonic: float,
           optional_warnings: list[str] | None = None) -> tuple[dict, list[str]]:
    """Return row and required-poll errors; optional failures remain unknown observations."""
    dungeon = DUNGEONS[args.dungeon]
    members = [m.strip() for m in args.members.split(",") if m.strip()]
    row: dict[str, object] = {}
    errors: list[str] = []
    map_seen = -1
    for member in members:
        cmd = f".tb where {member}" if args.side == "a" else f".playerbot inspect {member}"
        try:
            text = transport.command(cmd)
        except (OSError, http.client.HTTPException, TimeoutError) as exc:
            errors.append(f"{member}: {type(exc).__name__}")
            text = ""
        parsed = parse_a_where(text, member) if args.side == "a" else parse_b_inspect(text, member)
        if parsed is None:
            errors.append(f"{member}: no usable reply")
            values = {"map": -1, "x": 0.0, "y": 0.0, "z": 0.0, "alive": -1, "combat": -1}
        else:
            values = parsed
        if member == args.tank and values["map"] > 0:
            map_seen = values["map"]  # the row's map is the tank's, never another member's
        for f in MEMBER_FIELDS:
            row[f"{member}_{f}"] = values[f]
    row["map"] = map_seen if map_seen > 0 else -1

    encounters = polled_encounters(dungeon)
    optional_names = {boss[0] for boss in dungeon.get("optional", [])}
    warnings = optional_warnings if optional_warnings is not None else []
    for name, encounter_id in encounters:
        diagnostics = warnings if name in optional_names else errors
        try:
            text = transport.command(f".instance getbossstate {encounter_id} {args.tank}")
        except (OSError, http.client.HTTPException, TimeoutError) as exc:
            diagnostics.append(f"{name} (encounter {encounter_id}): {type(exc).__name__}")
            text = ""
        state = parse_boss_state(text)
        if state == -1:
            diagnostics.append(f"{name} (encounter {encounter_id}): no usable reply")
        row[f"{name}_alive"] = state

    row["elapsed_s"] = round(time.monotonic() - started_monotonic, 1)
    row["time_utc"] = _dt.datetime.now(_dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    row["tag"] = args.tag
    return row, errors


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Neutral dungeon A/B sampler")
    ap.add_argument("--side", choices=("a", "b"), required=True)
    ap.add_argument("--dungeon", choices=sorted(DUNGEONS), required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--members", required=True, help="comma separated character names, tank first")
    ap.add_argument("--tank", required=True)
    ap.add_argument("--interval", type=float, default=20.0)
    ap.add_argument("--max-minutes", type=float, default=90.0)
    ap.add_argument("--tag", default="")
    ap.add_argument("--config", help="JSON with soap_url/soap_user/soap_password")
    ap.add_argument("--soap-url")
    ap.add_argument("--soap-user-file")
    ap.add_argument("--soap-pass-file")
    ap.add_argument("--max-errors", type=int, default=5, help="consecutive failed samples before exit")
    ap.add_argument("--start-utc", help="override the start timestamp (informational)")
    args = ap.parse_args(argv)

    if os.path.exists(args.out):
        # one run per file: a retry or a second session would mix two timelines
        print(f"sampler: {args.out} already exists; each run needs a new --out name", file=sys.stderr)
        return 2
    url, user, password = load_credentials(args)
    if not endpoint_ok(url):
        print("sampler: the SOAP endpoint must be https, or http on loopback; nothing was sent",
              file=sys.stderr)
        return 2
    transport = Transport(url, user, password)

    members = [m.strip() for m in args.members.split(",") if m.strip()]
    bosses = [name for name, _index in polled_encounters(DUNGEONS[args.dungeon])]
    header = make_header(members, bosses)
    started = time.monotonic()
    t_end = started + args.max_minutes * 60.0
    failed = 0
    try:
        # exclusive create: a concurrent launch on the same name fails here instead of mixing runs
        f = open(args.out, "x", newline="", encoding="utf-8")
    except FileExistsError:
        print(f"sampler: {args.out} already exists; each run needs a new --out name", file=sys.stderr)
        return 2
    with f:
        writer = csv.DictWriter(f, fieldnames=header)
        writer.writeheader()
        try:
            while time.monotonic() < t_end:
                tick = time.monotonic()
                optional_warnings: list[str] = []
                row, errors = sample(args, transport, started, optional_warnings)
                if optional_warnings:
                    print(f"sample {int(row['elapsed_s'])}s: optional observation warning(s): "
                          f"{', '.join(optional_warnings[:3])}", file=sys.stderr)
                if errors:
                    failed += 1
                    print(f"sample {int(row['elapsed_s'])}s: {len(errors)} problem(s): {', '.join(errors[:3])}",
                          file=sys.stderr)
                else:
                    failed = 0
                writer.writerow({k: row.get(k, "") for k in header})
                f.flush()
                if failed >= args.max_errors:
                    print(f"sampler: {failed} consecutive failed samples; stopping", file=sys.stderr)
                    return 3
                wait = args.interval - (time.monotonic() - tick)
                if wait > 0:
                    time.sleep(wait)
        except KeyboardInterrupt:
            print("sampler: stopped; the rows written so far are kept", file=sys.stderr)
            return 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
