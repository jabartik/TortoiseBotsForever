"""Resurrection entrances of the dungeons the core names none for: a wipe revives inside, not at the zone's graveyard."""
import re
from pathlib import Path
import unittest

SRC = Path(__file__).resolve().parents[1] / "src"
LANDINGS = {
    2959: 1104130,  # City of Dalaran
    2970: 1104120,  # The Drowned City
    2974: 1104126,  # Blackmaw Hold
    2994: 1104124,  # Alcaz Prison
    2999: 1104100,  # Ruins of Lordaeron
    3001: 1104128,  # The Shaper's Terrace
    3039: 1104122,  # Krol'dok Stronghold
    3065: 1104102,  # The Hall of Thanes
}


def ensure_entrance():
    return (SRC / "TbBotMgr.cpp").read_text().split("void BotMgr::EnsureEntrance(", 1)[1].split("uint32 BotMgr::InstanceEntrance", 1)[0]


def host_landings():
    """map -> the row the host knows by itself, from the table or a fixed line in EnsureEntrance."""
    rows = re.findall(r"mapId == (\d+)\)\s*safeLocId = (\d+)", ensure_entrance())
    table = SRC / "host" / "TbEntrancePure.h"
    if table.exists():
        rows += re.findall(r"^\s*\{ (\d+), (\d+) \},", table.read_text(), re.M)
    return {int(map_id): int(row) for map_id, row in rows}


class DungeonEntrances(unittest.TestCase):
    def test_every_map_without_a_core_entrance_has_its_landing(self):
        known = host_landings()
        for map_id, row in LANDINGS.items():
            with self.subTest(map=map_id):
                self.assertEqual(known.get(map_id), row, "the host knows no landing for map %d" % map_id)
        self.assertEqual(sorted(known), sorted(LANDINGS))

    def test_the_host_asks_core_data_first_and_still_checks_the_row(self):
        mgr = ensure_entrance()
        # A script that set its own entrance is left alone.
        self.assertLess(mgr.index("if (script->GetEntranceLocation())"), mgr.index("entrance::SafeLocFor"))
        # The core's trigger of this map is what the table is the fallback of; a landing on another map is refused.
        self.assertIn("GetMapEntranceTrigger(mapId)", mgr)
        self.assertLess(mgr.index("entrance::SafeLocFor"), mgr.index("GetWorldSafeLoc(safeLocId)"))
        self.assertLess(mgr.index("loc->Loc.GetMapId() != mapId"), mgr.index("SetEntranceLocation(safeLocId)"))


if __name__ == "__main__":
    unittest.main()
