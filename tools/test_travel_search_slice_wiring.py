#!/usr/bin/env python3
"""Wiring pins for the bounded travel pick.

The pick's destination walk runs in slices across visits instead of whole
inside choose_travel_target (TravelMgr::GetPartitions / TravelPartitionTask),
and the chooser resumes it under TravelPickBudgetUs.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
MGR = (ROOT / "ai/playerbot/TravelMgr.cpp").read_text(encoding="utf-8")
MGR_H = (ROOT / "ai/playerbot/TravelMgr.h").read_text(encoding="utf-8")
CHOOSER = (ROOT / "ai/playerbot/strategy/actions/ChooseTravelTargetAction.cpp").read_text(encoding="utf-8")
VALUES = (ROOT / "ai/playerbot/strategy/values/TravelValues.h").read_text(encoding="utf-8")


def function(text, signature):
    start = text.index(signature)
    body = text[start:]
    return body[:body.index("\n}\n") + 3]


class PickSearchSlice(unittest.TestCase):
    def test_get_partitions_runs_the_shared_scan(self):
        body = function(MGR, "PartitionedTravelList TravelMgr::GetPartitions(")
        self.assertIn("TravelPartitionScan<PartitionScanHooks>", body)
        self.assertIn("SnapshotDestinationsLocked(", MGR)
        self.assertIn("TravelPartitionScanPolicy.h", MGR)
        policy = (ROOT / "ai/playerbot/policy/travel/TravelPartitionScanPolicy.h").read_text(encoding="utf-8")
        scan = policy.split("class TravelOrderZoneScan", 1)[0]
        self.assertLess(scan.index("if (!point)"), scan.index("hooks_.PointDistance(point)"))

    def test_resumable_task_checks_generation_and_resumes(self):
        self.assertIn("class TravelPartitionTask", MGR_H)
        self.assertIn("std::uint64_t generation() const", MGR_H)
        body = function(MGR, "TravelPartitionTask::Status TravelPartitionTask::Step(")
        lock = body.index("destinationReloadMutex")
        self.assertLess(lock, body.rindex("TravelDestinationGeneration()"))
        self.assertLess(body.rindex("TravelDestinationGeneration()"), body.index("impl_->Step("))
        self.assertIn("Status::Stale", body)
        take = function(MGR, "PartitionedTravelList TravelPartitionTask::TakeResult()")
        self.assertLess(take.index("TravelDestinationGeneration()"), take.index("impl_->TakeResult()"))

    def test_resumed_pick_checks_generation_and_skips_missing_points(self):
        chooser = function(CHOOSER, "bool ChooseTravelTargetAction::Execute(Event& event)")
        self.assertLess(chooser.index("TravelPickGenerationCurrent(resume.destinationGeneration, generation)"),
                        chooser.index("scanList = resumeIt->second.list;"))
        self.assertIn("resume.deathSerial != ai->DeathSerial()", chooser)
        self.assertIn("resume.destinationGeneration = generation;", chooser)
        pick = function(CHOOSER, "ai::TravelPickOutcome ChooseTravelTargetAction::SetBestTargetSliced(")
        self.assertLess(pick.index("!destination || !position || !position->GetMapEntry()"),
                        pick.index("position->distance(center)"))

    def test_future_destinations_holds_the_task_and_clears_on_reload(self):
        self.assertIn("SetResumable(", VALUES)
        self.assertIn("hasResumable()", VALUES)
        self.assertIn("std::shared_ptr<TravelPartitionTask> task_", VALUES)
        self.assertEqual(VALUES.count("std::shared_ptr<TravelPartitionTask> task_"), 1)
        invalidate = VALUES[VALUES.index("void InvalidateForReload()"):]
        invalidate = invalidate[:invalidate.index("}", invalidate.index("reloaded_ = true;"))]
        self.assertIn("task_.reset();", invalidate)

    def test_chooser_steps_the_task_under_the_pick_budget(self):
        body = CHOOSER[CHOOSER.index("bool ChooseTravelTargetAction::Execute(Event& event)"):]
        body = body[:body.index("bool ChooseTravelTargetAction::isUseful()")]
        self.assertIn("resumableFresh", body)
        self.assertIn("task->Step(searchStart, sPlayerbotAIConfig.travelPickBudgetUs)", body)
        self.assertIn("TravelPartitionTask::Status::Pending", body)
        self.assertIn("TravelPartitionTask::Status::Stale", body)
        self.assertIn("travelPickBudgetUs", body)
        # The pick's own deadline and resume cursor are still in front of every candidate.
        self.assertIn("SetBestTargetSliced(", body)
        self.assertIn("TravelPickOverBudget", (ROOT / "ai/playerbot/strategy/actions/ChooseTravelTargetAction.cpp").read_text(encoding="utf-8"))

    def test_resumable_search_is_dropped_on_death_map_change_or_full_reset(self):
        body = CHOOSER[CHOOSER.index("bool ChooseTravelTargetAction::Execute(Event& event)"):]
        body = body[:body.index("bool ChooseTravelTargetAction::isUseful()")]
        self.assertIn("bot->IsAlive()", body)
        self.assertIn("resumable()->RequestMapId() == bot->GetMapId()", body)
        self.assertIn("std::uint32_t RequestMapId() const;", MGR_H)
        # The map of the bot's own snapshot, never the search centre's: that is the master's place, which can be another map.
        self.assertIn("RequestMapId() const { return info_.getPosition().GetMapId(); }", MGR)
        self.assertNotIn("CenterMapId", MGR + MGR_H + CHOOSER)
        ai = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text(encoding="utf-8")
        self.assertIn("void ClearResumableTravelSearch(AiObjectContext* context)", ai)
        self.assertIn("destinations->ClearResumable();", ai)
        self.assertIn("ClearResumableTravelSearch(aiObjectContext);", ai)
        # A full reset drops it with the other travel state (the assignment resets the task); OnDeath drops it too.
        reset = function(ai, "void PlayerbotAI::Reset(bool full)")
        self.assertIn('*AI_VALUE(FutureDestinations*, "future travel destinations") = FutureDestinations();',
                      reset[reset.index("if (full)"):])
        death = ai[ai.index("void PlayerbotAI::OnDeath()"):]
        self.assertIn("ClearResumableTravelSearch(aiObjectContext);", death)

    def test_a_spread_search_is_not_counted_as_failed_between_two_slices(self):
        chooser = function(CHOOSER, "bool ChooseTravelTargetAction::Execute(Event& event)")
        # Between two slices there is no finished search: that alone must not park the purpose.
        self.assertIn("if (!resuming && !futureDestinations->valid() && !resumableFresh)", chooser)
        self.assertLess(chooser.index("Status::Pending"), chooser.index("scanList = task->TakeResult();"))
        # A partial reset (teleport ack, chat order) keeps the target in PREPARE, so it keeps the search too.
        ai = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text(encoding="utf-8")
        reset = function(ai, "void PlayerbotAI::Reset(bool full)")
        self.assertNotIn("ClearResumable", reset[:reset.index("if (full)")])
        # The remembered failed walk (TravelRefusedGoalPolicy.h) is no part of it: a bot whose target is still
        # prepared walks nowhere, so it neither asks nor remembers a path between two slices.
        move = (ROOT / "ai/playerbot/strategy/actions/MoveToTravelTargetAction.cpp").read_text(encoding="utf-8")
        walk = function(move, "bool MoveToTravelTargetAction::Execute(Event& event)")
        gate = walk.index("if (target->GetStatus() != TravelStatus::TRAVEL_STATUS_TRAVEL)")
        self.assertLess(gate, walk.index("refusedGoals.Remember("))
        self.assertLess(gate, walk.index('MoveTo(mapId, x, y, z, false, false, false, false, "move_travel")'))
        self.assertNotIn("refusedGoals", MGR + CHOOSER)

    def test_a_search_that_ended_moved_is_asked_again_soon(self):
        chooser = function(CHOOSER, "bool ChooseTravelTargetAction::Execute(Event& event)")
        self.assertIn('ai::TravelEmptyPickParkSeconds(questErrand && !beginnerRepark, lastRejectReasons == "moved")',
                      chooser)
        self.assertIn('lastRejectReasons = "moved";', CHOOSER)

    def test_spread_search_runs_on_the_world_thread_not_a_worker(self):
        task = MGR[MGR.index("class TravelPartitionTask::Impl"):MGR.index("PartitionedTravelList TravelMgr::GetOrderZonePartitions")]
        self.assertNotIn("std::async", task)
        self.assertNotIn("std::thread", task)
        step = function(MGR, "TravelPartitionTask::Status TravelPartitionTask::Step(")
        self.assertIn("destinationReloadMutex", step)
        self.assertIn("TravelDestinationGeneration()", step)

    def test_requests_use_the_resumable_task_instead_of_a_deferred_search(self):
        main = CHOOSER[CHOOSER.index("bool RequestTravelTargetAction::Execute(Event& event)"):]
        main = main[:main.index("bool RequestTravelTargetAction::isAllowed()")]
        self.assertIn("SetResumable(", main)
        self.assertIn("if (onWorker)", main)
        quest = CHOOSER[CHOOSER.index("bool RequestQuestTravelTargetAction::Execute(Event& event)"):]
        quest = quest[:quest.index("bool RequestQuestTravelTargetAction::isAllowed()")]
        self.assertIn("SetResumable(", quest)
        self.assertNotIn("std::async(", quest)

    def test_named_requests_use_the_resumable_task_and_no_deferred_async_remains(self):
        named = CHOOSER[CHOOSER.index("bool RequestNamedTravelTargetAction::Execute(Event& event)"):]
        named = named[:named.index("bool RequestNamedTravelTargetAction::isAllowed()")]
        self.assertIn("SetResumable(", named)
        self.assertNotIn("std::async", named)
        self.assertNotIn("std::launch::deferred", CHOOSER)
        self.assertNotIn("std::launch::deferred", MGR)


if __name__ == "__main__":
    unittest.main()
