#!/usr/bin/env python3
"""Check the late player-led guides against the shipped dungeon routes."""

import math
import re
import unittest
import warnings
from pathlib import Path

from gen_docs_lists import _tool_paths, load_names

ROOT = Path(__file__).resolve().parents[1]
GUIDES = ROOT / "docs/play/dungeons"
PARSER, REPLAY = _tool_paths(ROOT)

# Descriptions are used where the route identifies an object only by entry.
DOORS = {
    "sunken-temple": {"Jammal'an barrier": 149431},
    "blackrock-depths": {
        "Supply Room Door": 170561, "arena gate": 161524, "East Garrison Door": 170570,
        "first Shadowforge Gate": 170560, "second Shadowforge Gate": 170559, "bridge gate": 161516,
        "Seven's exit": 170577, "Lyceum door": 170558, "east and west golem doors": (170573, 170574),
        "throne door": 170575,
    },
    "scholomance": {
        "entrance hall gates": (175611, 175612, 175614), "Iron Gate": 175613,
        "Viewing Room Door": 175167, "gates on the way to Vectus, Ras and Malicia": (175615, 175617, 175618),
    },
    "stratholme-live": {"Bastion Door": 175967, "Hall of the High Command door": 176194, "Hoard Door": 175968},
    "stratholme-undead": {
        "Service Entrance Gate": 175368, "Gauntlet Gate": 175357,
        "ziggurat doors": (175379, 175381, 175380), "inner gate": 175796,
    },
    "dire-maul-east": {"Conservatory Door": 176907},
    "dire-maul-west": {"door on the way to Tendris": 177221, "locked door beyond Immol'thar": 179550,
                       "door that closes by itself": 177211},
    "dire-maul-north": {"Gordok Courtyard Door": 177219, "Gordok Inner Door": 177217},
}
PAGES = (
    "maraudon-orange", "maraudon-purple", "sunken-temple", "blackrock-depths", "lower-blackrock-spire",
    "scholomance", "stratholme-live", "stratholme-undead", "dire-maul-east", "dire-maul-west",
    "dire-maul-north", "kroldok-stronghold", "alcaz-prison", "the-shapers-terrace",
)
BOSS_COMPANIONS = {"stratholme-live": (10812,), "dire-maul-north": (14324,), "the-shapers-terrace": (253218,)}


def nearby_undead_gates(rows):
    # The guide documents these two crossings without an open row. Check against the mapped objects.
    spawns = ROOT / "forever/data/plans/spawns-map329.tsv"
    for line in spawns.read_text(encoding="utf-8").splitlines():
        if line.startswith("#"):
            continue
        _, entry, x, y, z, _, kind, *_ = line.split("\t")
        if kind == "object" and entry in {"175368", "175357"}:
            point = (float(x), float(y), float(z))
            if any(math.dist(point, tuple(float(row[axis]) for axis in "xyz")) < 15 for row in rows):
                yield int(entry)


class LeadYourselfLateTest(unittest.TestCase):
    def test_sections_match_shipped_routes(self):
        from plan_doors import load_leg_needs

        names = load_names(ROOT, PARSER)
        for page in PAGES:
            with self.subTest(page=page):
                guide = (GUIDES / f"{page}.md").read_text(encoding="utf-8")
                sections = re.findall(r"^## If you lead yourself\n(.*?)(?=^## |\Z)", guide, re.M | re.S)
                self.assertEqual(len(sections), 1, "expected one player-led section")
                self.assertIn("../dungeons-and-raids.md#dead-bots", sections[0])
                section = " ".join(sections[0].split())
                plan = page.replace("-", "_")
                steps, _ = REPLAY.final_plan(plan)
                rows = [steps[key] for key in sorted(steps)]
                bosses = [row for row in rows if row["kind"] == "boss"]
                offset = 0
                for row in bosses:
                    name = names[int(row["entry"])]
                    offset = section.find(name, offset)
                    self.assertGreaterEqual(offset, 0, f"missing or out of order: {name}")
                    offset += len(name)
                adds = {int(entry) for row in bosses for entry in row["entries"].split(",") if entry}
                for entry in BOSS_COMPANIONS.get(page, ()):
                    self.assertIn(entry, adds)
                    self.assertIn(names[entry], section)

                doors = DOORS.get(page, {})
                self.assertCountEqual(re.findall(r"\*([^*]+)\*", section), tuple(doors))
                planned = {int(row.get("door") or 0) for row in rows}
                planned.update(int(row["entry"]) for row in rows if row["kind"] in {"open", "wait_object"})
                if doors:
                    with warnings.catch_warnings():
                        # The existing reader leaves its input handles to the garbage collector.
                        warnings.simplefilter("ignore", ResourceWarning)
                        planned.update(need["object"] for need in load_leg_needs(ROOT, plan))
                if page == "stratholme-undead":
                    planned.update(nearby_undead_gates(rows))
                for label, entries in doors.items():
                    for entry in entries if isinstance(entries, tuple) else (entries,):
                        self.assertIn(entry, planned, label)


if __name__ == "__main__":
    unittest.main()
