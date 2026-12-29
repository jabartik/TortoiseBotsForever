#!/usr/bin/env python3
"""Check the encounter and door names in the early player-led dungeon guides."""

import re
import sys
import unittest
from pathlib import Path

from gen_docs_lists import load_names

REPO = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO / "forever/tools"))
import plan_rows_forever  # noqa: E402
from plan_doors import load_leg_needs  # noqa: E402
from test_plan_rows_forever import final_plan  # noqa: E402

PAGES = """
ragefire-chasm the-deadmines wailing-caverns the-stockade shadowfang-keep gnomeregan razorfen-kraul
scarlet-graveyard scarlet-library scarlet-armory scarlet-cathedral the-drowned-city hall-of-thanes
ruins-of-lordaeron city-of-dalaran-sewers uldaman blackmaw-hold
""".split()

DOORS = {
    "Factory Door": (13965,),
    "Heavy Door in the factory": (17153,),
    "Mast Room Door": (16400,),
    "Heavy Door beyond the mast room": (17154,),
    "Foundry Door": (16399,),
    "Iron Clad Door": (16397,),
    "Cell Door": (18935,),
    "Courtyard Door": (18895,),
    "Sorcerer's Gate": (18972,),
    "Arugal's Lair": (18971,),
    "Final Chamber door": (142207,),
    "Herod's Door": (101854,),
    "Chapel Door": (104591,),
    "Portcullises": (642024, 642025),
    "Iron Door": (645389,),
    "Vault Door": (645393,),
    "city gate": (665036,),
    "Prismatic Doors": (555247,),
    "door to the inner hall": (124371, 124372),
    "door to the Keepers' altar": (124368,),
    "door to the descent": (124367,),
    "door to Archaedas's altar": (141869,),
    "door beyond Archaedas": (124369,),
}

ENCOUNTER_NAMES = {
    6907: "Eric",
    3976: "Scarlet Commander Mograine",
    3977: "High Priestess Whitemane",
    250631: "The Abandoned",
    2748: "Archaedas",
}
EXTRA_ENCOUNTERS = {
    "wailing_caverns": ("pull", (3671,)),
    "scarlet_cathedral": ("hold", (3976, 3977)),
    "ruins_of_lordaeron": ("hold", (250631,)),
    "uldaman": ("hold", (2748,)),
}


class EarlyPlayerLedGuidesTest(unittest.TestCase):
    def test_sections_match_shipped_plans(self):
        names = load_names(REPO, plan_rows_forever)
        names.update(ENCOUNTER_NAMES)
        for page in PAGES:
            with self.subTest(page=page):
                path = REPO / "docs/play/dungeons" / f"{page}.md"
                text = path.read_text(encoding="utf-8")
                heading = "## If you lead yourself\n"
                self.assertEqual(text.count(heading), 1)
                before, section = text.split(heading)
                self.assertNotIn("\n## ", before)
                section, _, next_section = section.partition("\n## ")
                self.assertTrue(next_section.startswith("Before you start\n"))
                self.assertIn(len(re.findall(r"^- ", section, re.MULTILINE)), range(5, 10))
                self.assertIn("../dungeons-and-raids.md#dead-bots", section)

                plan = re.search(r"^plan: (\w+)$", text, re.MULTILINE)[1]
                rows, _ = final_plan(plan)
                encounter_entries = []
                door_entries = {need["object"] for need in load_leg_needs(REPO, plan) if need["mode"] == 2}
                extra_kind, extras = EXTRA_ENCOUNTERS.get(plan, ("", ()))
                for _, row in sorted(rows.items()):
                    if row["kind"] == "boss":
                        encounter_entries.append(int(row["entry"]))
                    if row["kind"] == extra_kind:
                        entries = str(row["entries"] or "").split(",")
                        encounter_entries.extend(entry for entry in extras
                                                 if str(entry) in entries and entry not in encounter_entries)
                    if row["kind"] in ("open", "wait_object"):
                        door_entries.add(int(row["entry"]))
                    door_entries.add(int(row["door"] or 0))

                # Bold labels identify the route's encounters and named doors in the player text.
                labels = re.findall(r"\*\*([^*\n]+)\*\*", section)
                self.assertEqual([label for label in labels if label not in DOORS],
                                 [names[entry] for entry in encounter_entries])
                self.assertEqual({label for label in labels if label in DOORS},
                                 {label for label, entries in DOORS.items() if door_entries.issuperset(entries)})


if __name__ == "__main__":
    unittest.main()
