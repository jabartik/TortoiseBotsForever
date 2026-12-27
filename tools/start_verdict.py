#!/usr/bin/env python3
"""Judge a world startup from saved logs and world database travel data."""

import argparse
from pathlib import Path
import re


RULES = ("World", "Stability", "SQL", "Travel map", "Ship links", "Skipped points")
GRAPH_RULES = ("Outdoor groups", "Start areas")
SHIP_TYPES = {3, 7}
SHIP_LINK_HEADER = "type\tnode_id\tto_node_id\tobject"
STARTS_BY_SIDE = (("Human", "Dwarf and Gnome", "Night Elf"), ("Orc and Troll", "Undead", "Tauren"))
CAPITALS_BY_SIDE = (((0, "Stormwind"), (0, "Ironforge"), (1, "Darnassus")),
                    ((1, "Orgrimmar"), (0, "Undercity"), (1, "Thunder Bluff")))
START_TEXT = "Updating World database..."
START = re.compile(re.escape(START_TEXT) + r"\s*$")
READY = re.compile(r"\(worldserver-daemon\) ready\.\.\.\s*$")
BUILD = re.compile(r"TortoiseBots: building the bot travel map; it can take several minutes\.")
SAVE = re.compile(r"TortoiseBots: travel map saved \(([0-9]+) nodes\)\. Later starts reuse the saved map\.")
SAVED_CHANGES = re.compile(r">> Saved changes to ([0-9]+) travel nodes, [0-9]+ links and [0-9]+ points\.")
LOAD = re.compile(r">> Loaded ([0-9]+) travelNodes\.")
SHIP_UPGRADE = re.compile(
    r"TortoiseBots: stored ship routes: ([0-9]+) new links, ([0-9]+) old links kept\."
    r"(?: ([0-9]+) full rides replaced\.)?( Nothing to change\.)?")
SKIP = re.compile(r"TortoiseBots: skipped ([0-9]+) travel points\. Maps missing from loaded client data: "
                  r"([0-9]+ \([0-9]+\)(?:, [0-9]+ \([0-9]+\))*)\.")
STABILITY_ERRORS = re.compile(
    r"ASSERTION FAILED|Assertion [^\n]* failed\.|Segmentation fault|received signal SIG(?:SEGV|ABRT)|"
    r"\b(?:ABORTED|terminate called|Restarting worldserver)\b|(?:Stack trace|Call stack):|#0\s+0x[0-9a-f]+",
    re.IGNORECASE,
)
SQL_ERRORS = re.compile(
    r"Applying of file '[^']+' to database '[^']+' failed|Could not update the \w+ database|Could not prepare"
)
BUILD_ERRORS = re.compile(
    r"TortoiseBots: travel map build produced 0 nodes|"
    r"TortoiseBots: the travel-node tables are missing or incomplete; nothing saved|"
    r"TortoiseBots: travel-node dataset is empty and AiPlayerbot\.GenerateTravelNodes=0|"
    r"TortoiseBots: .*; the travel graph stays empty and travel does nothing|"
    r"TortoiseBots: travel-node IDs are exhausted; nothing saved|"
    r"TortoiseBots: travel graph has unlinked nodes; generation is disabled|"
    r"TortoiseBots: could not upgrade the stored ship routes"
)


class MissingEvidence(ValueError):
    pass


def read_lines(path, label):
    try:
        content = path.read_text(encoding="utf-8-sig")
    except (OSError, UnicodeError):
        raise MissingEvidence(f"{label} could not be read as UTF-8 text") from None
    if not content.strip():
        raise MissingEvidence(f"{label} is empty")
    if not content.endswith("\n"):
        raise MissingEvidence(f"{label} has a cut line at the end")
    return list(enumerate(content.splitlines(), 1))


def matches(pattern, lines):
    return [(location, match) for location, line in lines if (match := pattern.search(line))]


def select_start(paths, start):
    lines = [(f"log {index}:{number}", line)
             for index, path in enumerate(paths, 1)
             for number, line in read_lines(path, f"log {index}")]
    starts = [index for index, (_, line) in enumerate(lines) if START.search(line)]
    if len(starts) > 1 and start is None:
        locations = ", ".join(lines[index][0] for index in starts)
        raise MissingEvidence(f"{len(starts)} starts found at {locations}. Use --start N to choose one.")
    if not starts:
        if start is not None:
            raise MissingEvidence(f"start {start} is outside the 0 recorded starts")
        if any(READY.search(line) for _, line in lines):
            raise MissingEvidence(f"no start marker ({START_TEXT}) before the ready line")
        return lines, None
    selected = 1 if start is None else start
    if not 1 <= selected <= len(starts):
        raise MissingEvidence(f"start {selected} is outside the {len(starts)} recorded starts")
    begin = starts[selected - 1]
    end = starts[selected] if selected < len(starts) else len(lines)
    return lines[0 if selected == 1 else begin:end], lines[begin][0]


def ship_count(path, label):
    rows = read_lines(path, label)
    if rows[0][1] == SHIP_LINK_HEADER:
        return count_ship_links(rows[1:], label)
    if rows[0][1] == "type\tcount":
        rows = rows[1:]
    if not rows:
        raise MissingEvidence(f"{label} has no count rows")
    counts = {}
    for number, line in rows:
        if not re.fullmatch(r"[0-9]{1,3}\t[0-9]{1,20}", line):
            raise MissingEvidence(f"{label}:{number} expected a numeric link type and count separated by a tab")
        link_type, count = map(int, line.split("\t"))
        if link_type > 255:
            raise MissingEvidence(f"{label}:{number} link type is out of range")
        if link_type in counts:
            raise MissingEvidence(f"{label}:{number} repeated link type {link_type}")
        counts[link_type] = (number, count)
    ship_rows = [row for link_type, row in counts.items() if link_type in SHIP_TYPES]
    if not ship_rows:
        first, last = rows[0][0], rows[-1][0]
        return 0, f"{label}:{first}-{last} has no type 3 or 7 rows", 0, None
    total = sum(count for _, count in ship_rows)
    locations = ", ".join(f"{label}:{number}" for number, _ in ship_rows)
    return total, locations, counts.get(7, (0, 0))[1], None


def count_ship_links(rows, label):
    seen = set()
    rides = {}
    old = 0
    for number, line in rows:
        if not re.fullmatch(r"(?:3|7)\t[0-9]{1,8}\t[0-9]{1,8}\t[0-9]{1,20}", line):
            raise MissingEvidence(f"{label}:{number} expected a ship link type, source node, target node and object")
        link_type, source, target, obj = map(int, line.split("\t"))
        pair = (source, target)
        if pair in seen:
            raise MissingEvidence(f"{label}:{number} repeated node pair {source} to {target}")
        seen.add(pair)
        if link_type == 7:
            rides[pair] = obj
        elif obj:
            old += 1
    location = f"{label}:2-{rows[-1][0]}" if len(rows) > 1 else f"{label}:{2 if rows else 1}"
    return old + len(rides), location, len(rides), rides


def check_ships(args, upgrades):
    try:
        count, locations, dock_rides, ride_pairs = ship_count(args.links, "links")
        evidence = f"{count} ship links at {locations}"
        if not count:
            return "FAIL", evidence
        if args.mode == "update":
            if args.before is None:
                raise MissingEvidence(f"{evidence}. Update mode needs --before for comparison")
            before, location, before_rides, before_pairs = ship_count(args.before, "before")
            if (ride_pairs is None) != (before_pairs is None):
                raise MissingEvidence("Use the same ship link columns in --links and --before")
            evidence += f", {before} before at {location}"
            new, kept, replaced, unchanged = 0, 0, 0, False
            if upgrades:
                upgrade = upgrades[-1][1]
                new, kept, replaced = int(upgrade[1]), int(upgrade[2]), int(upgrade[3] or 0)
                unchanged = upgrade[4] is not None
            # Each part on its own: the old links the server kept stay, and no full ride is lost. A replaced ride is
            # one of the new links, so only the others come on top of the saved ones.
            old = count - dock_rides
            old_kept = old >= kept
            rides_kept = dock_rides >= before_rides + new - replaced
            if ride_pairs is not None:
                usable = {pair for pair, obj in ride_pairs.items() if obj}
                saved = {pair for pair, obj in before_pairs.items() if obj}
                # A row with no ship cannot take a rider. Filling that dock pair is already in the new-link count.
                rides_kept = saved <= usable and len(usable) >= len(saved) + new - replaced
            parts = f"{old} rows of type 3, {kept} kept by the server; {dock_rides} rows of type 7, {before_rides} before"
            if count < before:
                # The ship upgrade replaces old rows, so a complete one can end with fewer.
                if not upgrades:
                    return "FAIL", evidence
                line_location, upgrade = upgrades[-1]
                if not unchanged and old_kept and rides_kept and dock_rides > 0:
                    if new:
                        return "PASS", f"{evidence}, the ship upgrade replaced old links ({new} new, {kept} kept)"
                    return "PASS", f"{evidence}, the ship upgrade removed old links ({new} new, {kept} kept)"
                return "FAIL", (f"{evidence}, the ship upgrade does not explain the drop at {line_location} {upgrade[0]} "
                                f"({parts})")
            if not old_kept:
                return "FAIL", f"{evidence}, old links the server kept are missing ({parts})"
            if not rides_kept:
                return "FAIL", f"{evidence}, saved full rides are missing ({parts})"
    except MissingEvidence as error:
        return "NOT SEEN", str(error)
    return "PASS", evidence


def travel_rows(path, label, header):
    rows = read_lines(path, label)
    if rows[0][1] == header:
        rows = rows[1:]
    return rows


def reachable(seeds, adjacent):
    visited = set(seeds)
    pending = list(seeds)
    while pending:
        for node in adjacent[pending.pop()] - visited:
            visited.add(node)
            pending.append(node)
    return visited


def is_capital(node, capitals):
    map_id, name = node
    return any(map_id == city_map and (name == city or name.startswith(city + " ") or name == "Teleport: " + city)
               for city_map, city in capitals)


def check_outdoor_graph(args):
    try:
        if args.nodes is None or args.edges is None:
            raise MissingEvidence("the outdoor check needs --nodes and --edges from the selected start")
        nodes = {}
        for line, row in travel_rows(args.nodes, "nodes", "id\tmap_id\tname"):
            match = re.fullmatch(r"([0-9]{1,8})\t([0-9]{1,8})\t([^\t]*)", row)
            if not match:
                raise MissingEvidence(f"nodes:{line} expected id, map id and name separated by tabs")
            node, map_id = map(int, match.groups()[:2])
            if node in nodes:
                raise MissingEvidence(f"nodes:{line} repeated node id {node}")
            nodes[node] = (map_id, match[3])
        outdoor = {node for node, (map_id, _) in nodes.items() if map_id in (0, 1)}
        if not outdoor:
            raise MissingEvidence("no outdoor travel nodes in the export")

        incoming = {node: set() for node in outdoor}
        neighbours = {node: set() for node in outdoor}
        for line, row in travel_rows(args.edges, "edges", "node_id\tto_node_id\ttype"):
            if not re.fullmatch(r"[0-9]{1,8}\t[0-9]{1,8}\t[0-9]{1,3}", row):
                raise MissingEvidence(f"edges:{line} expected two node ids and a link type separated by tabs")
            source, target, link_type = map(int, row.split("\t"))
            if source not in nodes or target not in nodes:
                raise MissingEvidence(f"edges:{line} unknown travel node")
            if link_type == 1 and source in outdoor and target in outdoor and nodes[source][0] == nodes[target][0]:
                incoming[target].add(source)
                neighbours[source].add(target)
                neighbours[target].add(source)
    except MissingEvidence as error:
        return {rule: ("NOT SEEN", str(error)) for rule in GRAPH_RULES}

    isolated = []
    for map_id in (0, 1):
        remaining = {node for node in outdoor if nodes[node][0] == map_id}
        groups = []
        while remaining:
            group = reachable([min(remaining)], neighbours)
            remaining -= group
            groups.append(group)
        groups.sort(key=lambda group: (-len(group), min(group)))
        for group in groups[1:]:
            names = ", ".join(nodes[node][1] or f"node {node}" for node in sorted(group))
            isolated.append(f"map {map_id} ({len(group)} nodes) {names}")

    failed = []
    for starts, capitals in zip(STARTS_BY_SIDE, CAPITALS_BY_SIDE):
        capital_nodes = [node for node in outdoor if is_capital(nodes[node], capitals)]
        can_walk_to_capital = reachable(capital_nodes, incoming)
        for race in starts:
            name = f"{race} start"
            spawn = {node for node in outdoor if nodes[node][1] == name}
            if not spawn:
                failed.append(f"{name} missing")
            elif not spawn <= can_walk_to_capital:
                failed.append(f"{name} has no walk to a friendly capital")

    return {"Outdoor groups": ("INFO", " | ".join(isolated) if isolated else "no separate outdoor walk groups"),
            "Start areas": ("FAIL", " | ".join(failed)) if failed else ("PASS", "6 of 6 can walk to a friendly capital")}


def safe_errors(pattern, lines, message):
    return [f"{location} {message(match)}" for location, match in matches(pattern, lines)]


def sql_message(match):
    text = match[0]
    if text.startswith("Applying of file"):
        return "Applying of file … failed"
    if text.startswith("Could not update"):
        return "Could not update the database"
    return "Could not prepare"


def check_start(args):
    result = {}
    graph_requested = args.nodes is not None or args.edges is not None
    try:
        lines, start_location = select_start(args.log, args.start)
        positions = {location: index for index, (location, _) in enumerate(lines)}
        ready = matches(READY, lines)
        if len(ready) > 1:
            locations = ", ".join(location for location, _ in ready)
            raise MissingEvidence(f"{len(ready)} ready lines found at {locations}")
        ready_index = positions[ready[0][0]] if ready else len(lines)
        if start_location and ready_index < positions[start_location]:
            raise MissingEvidence("ready line appears before the start marker")
        builds = matches(BUILD, lines)
        saves = matches(SAVE, lines)
        changes = matches(SAVED_CHANGES, lines)
        loads = matches(LOAD, lines)
        if any(len(found) > 1 for found in (builds, saves, changes, loads)):
            raise MissingEvidence("travel-map startup lines repeat")
        if args.mode == "first" and loads and int(loads[0][1][1]) > 0:
            raise MissingEvidence(f"wrong mode at {loads[0][0]}. First mode needs an empty travel map")
        if args.mode == "again" and (builds or saves):
            raise MissingEvidence(f"wrong mode at {(builds or saves)[0][0]}. Again mode needs a saved travel map")
    except MissingEvidence as error:
        return {rule: ("NOT SEEN", str(error)) for rule in RULES + (GRAPH_RULES if graph_requested else ())}

    complete = bool(start_location and ready)
    if complete:
        window = f"{start_location} {START_TEXT} to {ready[0][0]} {ready[0][1][0].strip()}"
        result["World"] = ("PASS", window)
        clean = f"no matching lines in the selected log ({window})"
    else:
        reason = "no ready line after the start marker" if start_location else "no start marker or ready line"
        result["World"] = ("NOT SEEN", reason)
        clean = reason

    for rule, pattern, message in (("Stability", STABILITY_ERRORS, stability_message), ("SQL", SQL_ERRORS, sql_message)):
        errors = safe_errors(pattern, lines, message)
        result[rule] = ("FAIL", ", ".join(errors)) if errors else ("PASS" if complete else "NOT SEEN", clean)

    travel_errors = safe_errors(BUILD_ERRORS, lines, lambda match: match[0])
    build_saves = saves or changes
    if travel_errors:
        result["Travel map"] = ("FAIL", ", ".join(travel_errors))
    elif not complete:
        result["Travel map"] = ("NOT SEEN", clean)
    elif builds and build_saves and int(build_saves[0][1][1]) > 0 and positions[builds[0][0]] < positions[build_saves[0][0]]:
        save_location, save = build_saves[0]
        result["Travel map"] = ("PASS", f"{builds[0][0]} {builds[0][1][0]} {save_location} {save[0]}")
    elif args.mode != "first" and not builds and not saves and loads and int(loads[0][1][1]) > 0:
        result["Travel map"] = ("PASS", f"{loads[0][0]} {loads[0][1][0]}")
    else:
        result["Travel map"] = ("NOT SEEN", "no mode-matching travel map with a positive node count")

    result["Ship links"] = check_ships(args, matches(SHIP_UPGRADE, lines)) if complete else ("NOT SEEN", clean)
    skipped = safe_errors(SKIP, lines, lambda match: match[0])
    result["Skipped points"] = (("PASS" if complete else "NOT SEEN", ", ".join(skipped)) if skipped
                                else ("NOT SEEN", "no skipped travel points reported"))
    if graph_requested:
        result.update(check_outdoor_graph(args) if complete else {rule: ("NOT SEEN", clean) for rule in GRAPH_RULES})
    return result


def stability_message(match):
    text = match[0]
    if text.lower().startswith("assertion"):
        return "ASSERTION FAILED"
    if text.startswith("#0"):
        return "crash stack frame #0"
    return text


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--log", type=Path, action="append", required=True, help="log file, repeat in capture order")
    parser.add_argument("--links", type=Path, required=True, help="TSV of ship links or link counts after startup")
    parser.add_argument("--mode", choices=("first", "update", "again"), required=True)
    parser.add_argument("--before", type=Path, help="TSV of ship links or link counts before an update")
    parser.add_argument("--start", type=int, help="one-based start number in a log with several starts")
    parser.add_argument("--nodes", type=Path, help="TSV of node id, map id and name after startup")
    parser.add_argument("--edges", type=Path, help="TSV of source id, target id and link type after startup")
    result = check_start(parser.parse_args(argv))
    for rule, (status, evidence) in result.items():
        print(f"{status} {rule} - {evidence}")
    required = {result[rule][0] for rule in RULES[:-1]}
    if "Start areas" in result:
        required.add(result["Start areas"][0])
    overall = "FAIL" if "FAIL" in required else "NOT SEEN" if "NOT SEEN" in required else "PASS"
    print(f"START-VERDICT {overall}")
    return {"PASS": 0, "FAIL": 1, "NOT SEEN": 2}[overall]


if __name__ == "__main__":
    raise SystemExit(main())
