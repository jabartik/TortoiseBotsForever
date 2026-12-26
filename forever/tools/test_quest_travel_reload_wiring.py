#!/usr/bin/env python3
"""Wiring pin for the quest travel reload refresh (#1250, folded #1240).

A quest reload rebuilds quest eligibility, the travel quest relation map (with its objective spawn gate) and the
quest destinations, retiring an in-flight travel target before its destination is deleted.

Run: python3 -m unittest forever/tools/test_quest_travel_reload_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text(encoding="utf-8")
CORE = (ROOT / "forever/src/host/travel/TbTravelCore.cpp").read_text(encoding="utf-8")
CORE_H = (ROOT / "forever/src/host/travel/TbTravelCore.h").read_text(encoding="utf-8")
HOST_H = (ROOT / "forever/src/host/TbHostTravelPurposes.h").read_text(encoding="utf-8")
POLICY = (ROOT / "ai/playerbot/policy/quest/QuestTravelReloadPolicy.h").read_text(encoding="utf-8")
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
        # A reload advances the destination generation, resets every bot's pending/ready future result and
        # clears the saved sliced-pick resumes before the old destinations are freed.
        self.assertIn("AdvanceTravelDestinationGeneration();", body)
        self.assertIn('GetValue<FutureDestinations*>("future travel destinations")', body)
        self.assertIn("future->InvalidateForReload();", body)
        self.assertNotIn("*future = FutureDestinations();", body)
        self.assertIn("InvalidateTravelPickResumes();", body)
        self.assertLess(body.index("AdvanceTravelDestinationGeneration();"), body.index("delete dest;"))
        self.assertLess(body.index("future->InvalidateForReload();"), body.index("delete dest;"))
        self.assertLess(body.index("InvalidateTravelPickResumes();"), body.index("delete dest;"))
        # The map rebuild takes the exclusive destination lock; async readers take it shared.
        self.assertIn("std::unique_lock<std::shared_mutex> writeLock(destinationReloadMutex);", body)
        self.assertLess(body.index("writeLock(destinationReloadMutex)"), body.index("delete dest;"))
        self.assertIn("std::shared_lock<std::shared_mutex> readLock(destinationReloadMutex);", MGR)
        self.assertIn("DestinationList TravelMgr::GetDestinationsLocked(", MGR)
        self.assertIn("scan.SetDestinations(SnapshotDestinationsLocked(purposeFlag, entries));", MGR)
        self.assertIn("std::shared_mutex destinationReloadMutex;", MGR_H)
        clear = function(MGR, "void TravelMgr::Clear()")
        self.assertLess(clear.index("ClearData();"), len(clear))
        clear_data = function(MGR, "void TravelMgr::ClearData()")
        self.assertIn("delete dest;", clear_data)

    def test_chooser_rejects_scans_and_futures_from_a_previous_generation(self):
        chooser = (ROOT / "ai/playerbot/strategy/actions/ChooseTravelTargetAction.cpp").read_text(encoding="utf-8")
        values = (ROOT / "ai/playerbot/strategy/values/TravelValues.h").read_text(encoding="utf-8")
        execute = function(chooser, "bool ChooseTravelTargetAction::Execute(Event& event)")
        check = execute.index("TravelPickGenerationCurrent(resume.destinationGeneration, generation)")
        self.assertLess(execute.index("generation = TravelDestinationGeneration();"), check)
        self.assertLess(check, execute.index("resume.destinationGeneration = generation;"))
        self.assertIn("void InvalidateTravelPickResumes();", (ROOT / "ai/playerbot/strategy/actions/ChooseTravelTargetAction.h").read_text(encoding="utf-8"))
        self.assertIn("sTravelPickScans.clear();", chooser)
        self.assertIn("generation_ = TravelDestinationGeneration();", values)
        self.assertIn("generation_ == TravelDestinationGeneration()", values)
        self.assertIn("futureDestinations->reloaded()", chooser)
        self.assertIn("TravelInvalidFutureReason(", chooser)
        self.assertIn("reloaded_ = true;", values)
        self.assertIn("reloaded_ = false;", values)


class NoStoredQuestPointer(unittest.TestCase):
    """With the module switched off, a quest reload refreshes no travel destination (ReloadQuestEligibilityAndTravel,
    live = false) and LoadQuestTravelTable keeps a filled map, so after a re-enable the old destinations are still in use.
    They must hold the quest id only and cope with a quest that is gone."""

    def test_no_destination_keeps_a_quest_pointer(self):
        members = re.findall(r"^\s*(?:const\s+)?Quest(?:\s+const)?\s*\*\s*(?:const\s+)?(\w+)\s*(?:=[^;(]*)?;",
                             MGR_H, re.M)
        self.assertEqual([], members, "a travel destination stores a Quest pointer that a reload frees")
        self.assertIn("Quest const* GetQuestTemplate() const { return sObjectMgr->GetQuestTemplate(questId); }",
                      MGR_H)

    def test_a_removed_quest_is_checked_before_use(self):
        for signature, name in (("bool QuestRelationTravelDestination::IsPossible(", "quest"),
                                ("bool QuestObjectiveTravelDestination::IsPossible(", "objectiveQuest"),
                                ("std::string QuestTravelDestination::GetTitle() const", "quest")):
            body = function(MGR, signature)
            lookup = body.index(name + " = GetQuestTemplate();")
            guard = re.search(r"if \(!%s\)|return %s \?" % (name, name), body[lookup:])
            self.assertIsNotNone(guard, signature + " uses a removed quest unchecked")
            self.assertNotIn(name + "->", body[:lookup + guard.start()], signature)
            self.assertEqual(1, body.count("GetQuestTemplate()"), signature)
        for signature in ("bool QuestObjectiveTravelDestination::IsActive(", "bool QuestRelationTravelDestination::IsActive("):
            self.assertNotIn("GetQuestTemplate()->", function(MGR, signature), signature)


def lambda_at(text, launch):
    """The lambda of the std::async call that starts at `launch`: from there to the brace that closes its body."""
    start = text.index("{", text.index("]", text.index("[", launch)))
    depth = 0
    for k in range(start, len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[launch:k + 1]
    raise AssertionError(launch)


class QuestSearchesStayOffWorkers(unittest.TestCase):
    """The core frees the quest templates (ObjectMgr::LoadQuests) before OnAfterReload runs, so no wait in the module's
    reload hook can protect a search on a worker thread: a search that reads quests runs on the thread that asks."""

    CHOOSER = (ROOT / "ai/playerbot/strategy/actions/ChooseTravelTargetAction.cpp").read_text(encoding="utf-8")

    def test_performance_docs_distinguish_candidate_collection_from_the_sliced_pick(self):
        docs = (ROOT / "docs/server/settings/performance.md").read_text(encoding="utf-8")
        setting = docs.split("### `AiPlayerbot.AsyncTravelPartitions`", 1)[1].split("\n### ", 1)[0]
        self.assertIn("eligible searches can collect candidates on a worker thread", setting)
        self.assertIn("Searches for quest givers, objectives and takers", setting)
        self.assertIn("stay on the world thread", setting)
        self.assertIn("`TravelPickBudgetUs` limits the split searches on the world thread", setting)

    def test_the_quest_request_is_never_launched_on_a_worker(self):
        start = self.CHOOSER.index("bool RequestQuestTravelTargetAction::Execute(")
        quest = self.CHOOSER[start:self.CHOOSER.index("bool RequestQuestTravelTargetAction::isAllowed()", start)]
        self.assertNotIn("std::async(", quest, "the quest search reads Quest data on a worker thread")
        self.assertNotIn("std::launch::async", quest)
        self.assertIn("SetResumable(", quest)
        self.assertIn("TravelPartitionTask", quest)

    def test_a_named_request_stays_home_for_a_quest_purpose(self):
        start = self.CHOOSER.index("bool RequestTravelTargetAction::Execute(")
        named = self.CHOOSER[start:self.CHOOSER.index("RequestTravelTargetAction::isAllowed()", start)]
        self.assertIn("ai::TravelSearchMayUseWorker(sPlayerbotAIConfig.asyncTravelPartitions, (uint32)actionPurpose)",
                      named)
        self.assertIn("if (onWorker)", named)
        self.assertIn("std::async(std::launch::async,", named)
        self.assertIn("SetResumable(", named)
        self.assertNotIn("std::launch::deferred", named)

    def test_no_deferred_named_search_remains(self):
        self.assertNotIn("std::launch::deferred", self.CHOOSER)
        marker = "std::async("
        launch = self.CHOOSER.find(marker)
        seen = 0
        while launch >= 0:
            body = lambda_at(self.CHOOSER, launch)
            self.assertNotIn("TravelDestinationPurpose::Quest", body)
            self.assertNotIn("TravelDestinationPurpose::None", body)
            seen += 1
            launch = self.CHOOSER.find(marker, launch + 1)
        self.assertEqual(seen, 1)


if __name__ == "__main__":
    unittest.main()
