#!/usr/bin/env python3
"""Wiring pin for the quest travel reload refresh (#1250, folded #1240).

A quest reload rebuilds quest eligibility, the travel quest relation map (with its objective spawn gate) and the
quest destinations, retiring an in-flight travel target before its destination is deleted.

Run: python3 -m unittest forever/tools/test_quest_travel_reload_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text(encoding="utf-8")
CORE = (ROOT / "forever/src/host/travel/TbTravelCore.cpp").read_text(encoding="utf-8")
CORE_H = (ROOT / "forever/src/host/travel/TbTravelCore.h").read_text(encoding="utf-8")
HOST_H = (ROOT / "forever/src/host/TbHostTravelPurposes.h").read_text(encoding="utf-8")
MGR = (ROOT / "ai/playerbot/TravelMgr.cpp").read_text(encoding="utf-8")
MGR_H = (ROOT / "ai/playerbot/TravelMgr.h").read_text(encoding="utf-8")


def function(text, signature):
    start = text.index(signature)
    body = text[start:]
    return body[:body.index("\n}\n") + 3]


class QuestTravelReload(unittest.TestCase):
    def test_relation_map_is_rebuildable(self):
        self.assertIn("std::shared_ptr<EntryQuestRelationMap const>& QuestRelationCache()", CORE)
        self.assertIn("BuildQuestRelationMap()", CORE)
        self.assertIn("void RebuildQuestRelations()", CORE)
        self.assertIn("void RebuildQuestRelations();", CORE_H)
        rebuild = function(CORE, "void RebuildQuestRelations()")
        self.assertIn("QuestRelationCache() = BuildQuestRelationMap();", rebuild)

    def test_refresh_rebuilds_relation_map_then_destinations(self):
        self.assertIn("void RefreshQuestTravel();", HOST_H)
        refresh = function(CORE, "void RefreshQuestTravel()")
        self.assertLess(refresh.index("RebuildQuestRelations();"), refresh.index("sTravelMgr.RefreshQuestDestinations();"))

    def test_reload_hook_refreshes_travel_after_eligibility(self):
        start = SCRIPTS.index("void OnAfterReload(std::string_view command) override")
        body = SCRIPTS[start:SCRIPTS.index("void OnWorldInitialized() override", start)]
        quest = body[body.index('command.find("quest")'):body.index('if (command != "reload all"')]
        self.assertLess(quest.index("RebuildQuestEligibility();"), quest.index("tbhost::travel::RefreshQuestTravel();"))
        self.assertIn("else\n                TortoiseBots::h3::ClearQuestEligibility();", quest)

    def test_refresh_retires_in_flight_targets_before_delete(self):
        self.assertIn("void RefreshQuestDestinations();", MGR_H)
        body = function(MGR, "void TravelMgr::RefreshQuestDestinations()")
        self.assertIn("ObjectAccessor::GetPlayers()", body)
        self.assertIn("retired.count(target->GetDestination())", body)
        self.assertIn("SetNullTravelTarget(target);", body)
        self.assertLess(body.index("SetNullTravelTarget(target);"), body.index("delete dest;"))
        # It rebuilds only the six quest purpose groups and leaves the rest of destinationMap (and pointsMap) intact.
        self.assertIn("destinationMap.erase(it);", body)
        self.assertIn("tbhost::travel::QuestRelations()", body)
        self.assertIn("AddDestination<QuestRelationTravelDestination>", body)
        self.assertIn("AddDestination<QuestObjectiveTravelDestination>", body)


if __name__ == "__main__":
    unittest.main()
