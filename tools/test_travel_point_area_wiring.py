"""A travel search asks a destination point's area without reading the destination map.

Every destination point is read once when the server starts, with the two continents' terrain held, and keeps its area
(AsyncGuidPosition). The mailbox, bank, auction and fishing searches filter those points on the world thread. A point
that lost its kept area would read the terrain again, and for a map with no live instance the core builds it from disk
for that one read: the whole server stands still.

Run:
  python3 tools/test_travel_point_area_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
GUID_POSITION = (ROOT / "ai/playerbot/GuidPosition.h").read_text()
TRAVEL_MGR_H = (ROOT / "ai/playerbot/TravelMgr.h").read_text()
TRAVEL_MGR = (ROOT / "ai/playerbot/TravelMgr.cpp").read_text()
TRAVEL_CORE = (ROOT / "forever/src/host/travel/TbTravelCore.cpp").read_text()
ACTION = (ROOT / "ai/playerbot/strategy/actions/ChooseTravelTargetAction.cpp").read_text()


def block(text, name):
    """The body of the first definition of `name`, matched by braces."""
    start = text.index(name)
    open_at = text.index("{", start)
    depth = 0
    for i in range(open_at, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[open_at:i + 1]
    raise AssertionError("unbalanced body of " + name)


class TravelPointAreaWiringTest(unittest.TestCase):
    def test_the_destination_points_keep_their_area(self):
        self.assertRegex(TRAVEL_MGR_H, r"std::unordered_map<TravelPointKey, AsyncGuidPosition, \w+> pointsMap;")
        self.assertIn("getAreaFlag() const override { return areaFlag.has_value() ? areaFlag.value()", GUID_POSITION)

    def test_every_way_into_the_points_reads_the_area_first(self):
        # Creature and game-object spawns at boot, the same two on a quest reload, and the stored fishing places.
        self.assertEqual(len(re.findall(r"point\.FetchArea\(\);",
                                        block(TRAVEL_CORE, "EntryGuidps TravelBuildEntryGuidps()"))), 2)
        self.assertEqual(len(re.findall(r"point\.FetchArea\(\);",
                                        block(TRAVEL_MGR, "void TravelMgr::RefreshQuestDestinations()"))), 2)
        self.assertIn("point->setAreaFlag(areaFlag);", block(TRAVEL_MGR, "void TravelMgr::LoadFishLocations()"))

    def test_the_mailbox_filter_asks_the_point_itself(self):
        # A copy into a plain WorldPosition would drop the kept area.
        mail = block(ACTION, "static void PreferCapitalMailboxes(")
        self.assertIn("WorldPosition* position = std::get<WorldPosition*>(point);", mail)
        self.assertIn("position->HasAreaFlag(", mail)
        self.assertNotIn("*position", mail.replace("WorldPosition* position", ""))


if __name__ == "__main__":
    unittest.main()
