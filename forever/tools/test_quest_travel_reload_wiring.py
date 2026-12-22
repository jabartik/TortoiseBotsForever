#!/usr/bin/env python3
"""Wiring pin for the quest travel reload refresh (#1250, folded #1240).

A quest reload rebuilds quest eligibility, the travel quest relation map (with its objective spawn gate) and the
quest destinations, retiring an in-flight travel target before its destination is deleted.

Run: python3 -m unittest forever/tools/test_quest_travel_reload_wiring.py
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text(encoding="utf-8")
CORE = (ROOT / "forever/src/host/travel/TbTravelCore.cpp").read_text(encoding="utf-8")
CORE_H = (ROOT / "forever/src/host/travel/TbTravelCore.h").read_text(encoding="utf-8")
HOST_H = (ROOT / "forever/src/host/TbHostTravelPurposes.h").read_text(encoding="utf-8")
POLICY = (ROOT / "ai/playerbot/policy/quest/QuestTravelReloadPolicy.h").read_text(encoding="utf-8")
MGR = (ROOT / "ai/playerbot/TravelMgr.cpp").read_text(encoding="utf-8")
MGR_H = (ROOT / "ai/playerbot/TravelMgr.h").read_text(encoding="utf-8")
FUTURE_TEST = ROOT / "tools/test_travel_future_reload.cpp"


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
        self.assertIn("ai::RefreshQuestTravelStages(", refresh)
        self.assertLess(refresh.index("RebuildQuestRelations();"), refresh.index("sTravelMgr.RefreshQuestDestinations();"))
        stages = function(POLICY, "inline void RefreshQuestTravelStages(")
        self.assertLess(stages.index("rebuildRelations)()"), stages.index("refreshDestinations)()"))

    def test_reload_hook_refreshes_travel_after_eligibility(self):
        start = SCRIPTS.index("void OnAfterReload(std::string_view command) override")
        body = SCRIPTS[start:SCRIPTS.index("void OnWorldInitialized() override", start)]
        quest = body[body.index('command.find("quest")'):body.index('if (command != "reload all"')]
        self.assertIn("ai::ReloadQuestEligibilityAndTravel(", quest)
        self.assertLess(quest.index("RebuildQuestEligibility();"), quest.index("tbhost::travel::RefreshQuestTravel();"))
        self.assertIn("TortoiseBots::h3::ClearQuestEligibility();", quest)
        reload = function(POLICY, "inline void ReloadQuestEligibilityAndTravel(")
        self.assertLess(reload.index("rebuildEligibility)()"), reload.index("refreshTravel)()"))
        self.assertLess(reload.index("refreshTravel)()"), reload.index("else"))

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

    def test_refresh_invalidates_pending_results_and_saved_scans_before_delete(self):
        body = function(MGR, "void TravelMgr::RefreshQuestDestinations()")
        # A reload advances the destination generation, retires every bot's pending future result without
        # waiting for its worker, and clears the saved sliced-pick resumes before the old destinations are freed.
        self.assertIn("AdvanceTravelDestinationGeneration();", body)
        self.assertIn('GetValue<FutureDestinations*>("future travel destinations")', body)
        self.assertIn("ai::RetirePendingFuture(future->TakeFuture(), retiredTravelFutures);", body)
        self.assertIn("future->InvalidateForReload();", body)
        self.assertNotIn("*future = FutureDestinations();", body)
        self.assertIn("InvalidateTravelPickResumes();", body)
        self.assertLess(body.index("AdvanceTravelDestinationGeneration();"), body.index("delete dest;"))
        self.assertLess(body.index("ai::RetirePendingFuture(future->TakeFuture(), retiredTravelFutures);"), body.index("delete dest;"))
        self.assertLess(body.index("future->InvalidateForReload();"), body.index("delete dest;"))
        self.assertLess(body.index("InvalidateTravelPickResumes();"), body.index("delete dest;"))
        # The map rebuild takes the exclusive destination lock; async readers take it shared.
        self.assertIn("std::unique_lock<std::shared_mutex> writeLock(destinationReloadMutex);", body)
        self.assertLess(body.index("writeLock(destinationReloadMutex)"), body.index("delete dest;"))
        self.assertIn("std::shared_lock<std::shared_mutex> readLock(destinationReloadMutex);", MGR)
        self.assertIn("DestinationList TravelMgr::GetDestinationsLocked(", MGR)
        self.assertIn("DestinationList destinations = GetDestinationsLocked(", MGR)
        self.assertIn("std::shared_mutex destinationReloadMutex;", MGR_H)
        # A search queued for a worker permit must not hold the map read lock: a reload's write lock would
        # otherwise wait for every queued search, not just the active ones.
        parts = function(MGR, "PartitionedTravelList TravelMgr::GetPartitions(")
        self.assertIn("sTravelMgr.GetPartitionsLock();", parts)
        self.assertLess(parts.index("sTravelMgr.GetPartitionsLock();"), parts.index("readLock(destinationReloadMutex)"))
        order = function(MGR, "PartitionedTravelList TravelMgr::GetOrderZonePartitions(")
        self.assertLess(order.index("sTravelMgr.GetPartitionsLock();"), order.index("readLock(destinationReloadMutex)"))
        # Retired futures are swept on reload and drained before the map is cleared.
        clear = function(MGR, "void TravelMgr::Clear()")
        self.assertLess(clear.index("DrainRetiredTravelFutures();"), clear.index("ClearData();"))
        clear_data = function(MGR, "void TravelMgr::ClearData()")
        self.assertIn("delete dest;", clear_data)
        self.assertIn("SweepRetiredFutures(retiredTravelFutures)", body)

    def test_chooser_rejects_scans_and_futures_from_a_previous_generation(self):
        chooser = (ROOT / "ai/playerbot/strategy/actions/ChooseTravelTargetAction.cpp").read_text(encoding="utf-8")
        values = (ROOT / "ai/playerbot/strategy/values/TravelValues.h").read_text(encoding="utf-8")
        future = (ROOT / "ai/playerbot/policy/travel/TravelFutureDestinations.h").read_text(encoding="utf-8")
        self.assertIn("TravelPickGenerationCurrent(resume.destinationGeneration, TravelDestinationGeneration())", chooser)
        self.assertIn("resume.destinationGeneration = TravelDestinationGeneration();", chooser)
        self.assertIn("void InvalidateTravelPickResumes();", (ROOT / "ai/playerbot/strategy/actions/ChooseTravelTargetAction.h").read_text(encoding="utf-8"))
        self.assertIn("sTravelPickScans.clear();", chooser)
        self.assertIn('#include "playerbot/policy/travel/TravelFutureDestinations.h"', values)
        self.assertIn("generation_ = TravelDestinationGeneration();", future)
        self.assertIn("generation_ == TravelDestinationGeneration()", future)
        self.assertIn("TravelInvalidFutureReason(futureDestinations->reloaded())", chooser)
        self.assertIn("reloaded_ = true;", future)
        self.assertIn("reloaded_ = false;", future)

    def test_future_destinations_reload_state_drives_the_reason(self):
        # Compiled and run so forcing FutureDestinations::reloaded() false fails this test: the probe drives
        # assign -> invalidate -> reassign and the generation-only reload with the real reason helper.
        gxx = shutil.which("g++")
        if gxx is None:
            self.skipTest("no g++")
        with tempfile.TemporaryDirectory() as tmp:
            exe = pathlib.Path(tmp) / "test_travel_future_reload"
            build = subprocess.run(["g++", "-std=c++17", "-O1", "-Wall", "-Wextra",
                f"-I{ROOT}", str(FUTURE_TEST), "-o", str(exe)], capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stdout + build.stderr)
            ran = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            self.assertIn("PASS test_travel_future_reload", ran.stdout)


if __name__ == "__main__":
    unittest.main()
