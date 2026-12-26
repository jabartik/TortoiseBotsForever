#!/usr/bin/env python3
"""Wiring pins for the door watch (door-seen-1225): a bot-led run reports every shut door a member walked through.

The rules (moved enough, stop-and-go, steady shut, each door's own model at both heights, once per member and door,
the watch's own set, the event text) are pure in runtime/RunDoorWatchPolicy.h and proven by
tools/test_run_door_watch_policy.cpp. These pins prove the host file is wired to the run tick, tests each shut
DOOR's own collision model (never the whole dynamic tree), keeps each near door's state per sample, and
reports the run event once per member and door with the shared door counter.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SRC = ROOT / "forever" / "src"
RUNTIME = ROOT / "runtime"


def read(path):
    return Path(path).read_text(encoding="utf-8")


def function_body(source, signature_regex):
    m = re.search(signature_regex, source)
    assert m, "function not found: %s" % signature_regex
    start = source.index("{", m.end() - 1 if source[m.end() - 1] == "{" else m.end())
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class ThePureRulesAreTableTested(unittest.TestCase):
    def test_pure_header_and_table(self):
        header = read(RUNTIME / "RunDoorWatchPolicy.h")
        for needle in ("kMinMoveYd = 0.3f", "kMaxMoveYd = 12.0f", "kLowHeightYd = 0.5f",
                       "kHighHeightYd = 1.5f", "kNearYd = 60.0f",
                       "kForgetMs = 60000", "kStaleMs = 3000", "kSampleMs = 250",
                       "DoorTypeCounts", "SpotTakenSinceShut",
                       "ClassifyMove", "Crossed", "DoorCrossed", "SteadyShut", "SampleStep",
                       "WatchNoteDoor", "LetGoNoteDoor", "PointSegmentDistance", "EventText",
                       "ReportDue", "ClearDoor"):
            self.assertIn(needle, header)
        test = read(ROOT / "tools" / "test_run_door_watch_policy.cpp")
        self.assertIn('#include "../runtime/RunDoorWatchPolicy.h"', test)
        self.assertIn("TestMoveTable", test)
        self.assertIn("TestBothHeightsTable", test)
        self.assertIn("TestDoorModelTable", test)
        self.assertIn("TestSteadyShutTable", test)
        self.assertIn("TestSpotTakenSinceShutTable", test)
        self.assertIn("TestStopAndGoTrackTable", test)
        self.assertIn("TestWatchSetAndReopenTable", test)
        self.assertIn("TestOncePerMemberAndDoor", test)
        self.assertIn("RESULT: PASS", test)


class TheHostWatchIsSmallAndWired(unittest.TestCase):
    def test_header_declares_one_tick(self):
        header = read(SRC / "host" / "run" / "TbRunDoorWatch.h")
        self.assertIn("void DoorWatchTick(RunRec& rec, uint32 nowMs);", header)

    def test_state_lives_on_the_run_record(self):
        run_h = read(SRC / "host" / "run" / "TbRun.h")
        self.assertIn('#include "runtime/RunDoorWatchPolicy.h"', run_h)
        self.assertIn("DoorWatch::State doorWatch;", run_h)

    def test_called_from_the_run_update_at_most_every_250_ms(self):
        run = read(SRC / "host" / "run" / "TbRun.cpp")
        self.assertIn('#include "host/run/TbRunDoorWatch.h"', run)
        body = function_body(run, r"void Update\(uint32 diffMs\)\s*\{")
        self.assertIn("TortoiseBots::DoorWatch::kSampleMs", body)
        self.assertIn("doorWatchTick", body)
        self.assertIn("DoorWatchTick(rec, doorNowMs)", body)
        self.assertIn("if (Ended(rec))", body)
        self.assertLess(body.index("DoorWatchTick(rec, doorNowMs)"), body.index("if (!tick)"))

    def test_each_doors_own_model_at_both_heights(self):
        cpp = read(SRC / "host" / "run" / "TbRunDoorWatch.cpp")
        self.assertIn('#include "host/run/TbRun.h"', cpp)
        self.assertIn('#include "runtime/RunDoorWatchPolicy.h"', cpp)
        self.assertIn('#include "GameObjectModel.h"', cpp)
        self.assertNotIn("LINEOFSIGHT_CHECK_VMAP", cpp)
        self.assertNotIn("LINEOFSIGHT_ALL_CHECKS", cpp)
        self.assertNotIn("LINEOFSIGHT_CHECK_GOBJECT", cpp)
        self.assertNotIn("isInLineOfSight", cpp)
        self.assertNotIn("IsInLineOfSightCompat", cpp)
        block = function_body(cpp, r"bool DoorHitAt\(GameObject\* door, PhaseShift const& phaseShift, DoorWatch::Spot const& from, DoorWatch::Spot const& to,\s*float heightYd\)\s*\{")
        self.assertIn("door->m_model->IntersectRay(ray, dist, true, phaseShift, VMAP::ModelIgnoreFlags::Nothing)", block)
        crossed = function_body(cpp, r"bool DoorCrossedBySegment\(GameObject\* door, PhaseShift const& phaseShift, DoorWatch::Spot const& from,\s*DoorWatch::Spot const& to\)\s*\{")
        self.assertIn("DoorWatch::DoorCrossed(", crossed)
        self.assertIn("DoorHitAt(door, phaseShift, from, to, DoorWatch::kLowHeightYd)", crossed)
        self.assertIn("DoorHitAt(door, phaseShift, from, to, DoorWatch::kHighHeightYd)", crossed)
        tick = function_body(cpp, r"void DoorWatchTick\(RunRec& rec, uint32 nowMs\)\s*\{")
        self.assertIn("return DoorCrossedBySegment(candidate.go, phase, a, b);", tick)
        self.assertIn("bot->GetPhaseShift()", tick)
        self.assertRegex(tick, r"DoorWatch::CrossedShutDoor\(spot\.box, candidate\.shutNow, candidate\.shutPrev,\s*"
                         r"candidate\.shutSinceMs,\s*steps, rays, from, touchSide\)")
        header = read(RUNTIME / "RunDoorWatchPolicy.h")
        rule = function_body(header, r"inline bool CrossedShutDoor\([^)]*\)\s*\{")
        for needle in ("SteadyShut(shutNow, shutPrevious)", "PlaneUsable(box)",
                       "PlaneCrossed(box, steps.previous, steps.now, touchSide)",
                       "SpotTakenSinceShut(steps.keptTakenMs, shutSinceMs)", "rays(steps.kept, steps.now)"):
            self.assertIn(needle, rule)
        self.assertIn("IsPlayerLed(rec)", tick)
        self.assertIn("DungeonRun::State::Running", tick)

    def test_each_near_door_carries_the_box_of_its_own_model(self):
        cpp = read(SRC / "host" / "run" / "TbRunDoorWatch.cpp")
        box = function_body(cpp, r"DoorWatch::DoorBox ReadDoorBox\(GameObjectModel const& model\)\s*\{")
        for needle in ("model.GetWorldModel()", "getGroupModels()", "GetMeshTreeBound()", "model.GetInvRot()",
                       "model.GetPosition()", "model.GetScale()", "box.known = true;"):
            self.assertIn(needle, box)
        read_door = function_body(cpp, r"DoorWatch::NearDoor ReadNearDoor\([^)]*\)\s*\{")
        self.assertIn("door.box = ReadDoorBox(*go->m_model);", read_door)

    def test_door_types_and_steady_state_sample_to_sample(self):
        cpp = read(SRC / "host" / "run" / "TbRunDoorWatch.cpp")
        types = function_body(cpp, r"bool WatchDoorType\(GameObject const\* go\)\s*\{")
        self.assertIn("DoorWatch::DoorTypeCounts", types)
        self.assertNotIn("GAMEOBJECT_TYPE_BUTTON", cpp)
        self.assertNotIn("GAMEOBJECT_TYPE_GOOBER", types)
        shut = function_body(cpp, r"bool ShutWithModel\(GameObject const\* go\)\s*\{")
        for needle in ("go->isSpawned()", "go->GetGoState() == GO_STATE_READY", "go->m_model",
                       "go->m_model->IsCollisionEnabled()"):
            self.assertIn(needle, shut)
        near = function_body(cpp, r"void CollectNearDoors\(Player\* bot, std::vector<DoorWatch::NearDoor>& out\)\s*\{")
        self.assertIn("GetGameObjectListWithOptionsInGrid", near)
        self.assertIn("options.GameObjectType = GAMEOBJECT_TYPE_DOOR", near)
        self.assertIn("kNearYd", near)
        refresh = function_body(cpp, r"void RefreshNearDoors\(RunRec& rec, std::uint32_t nowMs\)\s*\{")
        self.assertIn("1000u", refresh)
        self.assertIn("state.shutSince", refresh)
        self.assertIn("ObjectAccessor::FindPlayer(rec.leader)", refresh)
        self.assertIn("rec.bound", refresh)
        tick = function_body(cpp, r"void DoorWatchTick\(RunRec& rec, uint32 nowMs\)\s*\{")
        self.assertIn("RefreshNearDoors(rec, nowMs)", tick)
        self.assertIn("DoorWatch::Track& track = state.last[id];\n"
                      "        DoorWatch::Steps const steps = DoorWatch::TakeSample(track, now, nowMs);", tick)
        self.assertIn("state.shutSince", tick)
        self.assertNotIn("state.last[id] = now", tick)

    def test_every_living_bot_reports_once_and_keeps_its_own_set(self):
        cpp = read(SRC / "host" / "run" / "TbRunDoorWatch.cpp")
        tick = function_body(cpp, r"void DoorWatchTick\(RunRec& rec, uint32 nowMs\)\s*\{")
        self.assertIn("members.push_back(rec.leader)", tick)
        self.assertIn("rec.bound", tick)
        self.assertIn("bot->IsAlive()", tick)
        self.assertIn("bot->IsBeingTeleported()", tick)
        self.assertIn("bot->GetMap()", tick)
        self.assertIn("DoorWatch::ReportDue(state, spot.entry", tick)
        self.assertIn("EventText(spot.entry, bot->GetName(), rec.run.step + 1, doorYd)", tick)
        self.assertIn('NoteTaskEvent(rec, nowMs, "door-walked-through", -1, text)', tick)
        self.assertIn("DoorWatch::WatchNoteDoor(rec.run.doorsSeenShut, rec.run.doorsWalkedThrough, spot.entry)", tick)
        self.assertIn("++rec.run.doorWalkedThrough", tick)
        self.assertNotIn("rec.run.doorsWalkedThrough.insert", cpp)
        clear = function_body(cpp, r"void ClearOpenDoors\(DoorWatch::State& state\)\s*\{")
        self.assertIn("ShutWithModel(go)", clear)
        self.assertIn("state.doors.erase(it)", clear)
        run_policy = read(RUNTIME / "DungeonRunPolicy.h")
        self.assertIn("std::set<std::uint32_t> doorsSeenShut;", run_policy)
        self.assertIn("DoorWatch::LetGoNoteDoor(r.doorsWalkedThrough, r.doorsSeenShut, go.object)", run_policy)


class TheDocsNameTheEvent(unittest.TestCase):
    def test_manual_and_changelog(self):
        docs = read(ROOT / "docs" / "play" / "dungeon-run-leader.md")
        self.assertIn("door-walked-through", docs)
        self.assertIn("seen (shut,", docs)
        changelog = read(ROOT / "CHANGELOG.md")
        section = changelog.split("\n### Dungeons\n", 1)[1].split("\n### ", 1)[0]
        line = next((l for l in section.splitlines() if "door-walked-through" in l), None)
        self.assertIsNotNone(line)
        self.assertLessEqual(len(line), 250)


if __name__ == "__main__":
    unittest.main()
