#!/usr/bin/env python3
"""Wiring pins for the door watch (door-seen-1225): a bot-led run reports every shut door a member walked through.

The rules (moved enough, teleport, both heights, once per member and door, the event text) are pure in
runtime/RunDoorWatchPolicy.h and proven by tools/test_run_door_watch_policy.cpp. These pins prove the host file
is wired to the run tick, reads the map's dynamic game-object tree only, finds the nearest shut DOOR, and reports
the run event once per member and door with the shared door counter.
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
                       "kHighHeightYd = 1.5f", "kDoorReachYd = 12.0f", "kForgetMs = 60000",
                       "kSampleMs = 250", "ClassifyMove", "Crossed", "PointSegmentDistance",
                       "EventText", "ReportDue", "ClearDoor"):
            self.assertIn(needle, header)
        test = read(ROOT / "tools" / "test_run_door_watch_policy.cpp")
        self.assertIn('#include "../runtime/RunDoorWatchPolicy.h"', test)
        self.assertIn("TestMoveTable", test)
        self.assertIn("TestBothHeightsTable", test)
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
        self.assertIn("DoorWatchTick(*rec, doorNowMs)", body)
        self.assertIn("!Ended(*rec)", body)
        self.assertLess(body.index("DoorWatchTick(*rec, doorNowMs)"), body.index("if (!tick)"))

    def test_dynamic_tree_only_at_both_heights(self):
        cpp = read(SRC / "host" / "run" / "TbRunDoorWatch.cpp")
        self.assertIn('#include "host/run/TbRun.h"', cpp)
        self.assertIn('#include "runtime/RunDoorWatchPolicy.h"', cpp)
        self.assertNotIn("LINEOFSIGHT_CHECK_VMAP", cpp)
        self.assertNotIn("LINEOFSIGHT_ALL_CHECKS", cpp)
        self.assertNotIn("IsInLineOfSightCompat", cpp)
        block = function_body(cpp, r"bool BlockedAt\(Map\* map, DoorWatch::Spot const& from, DoorWatch::Spot const& to, float heightYd\)\s*\{")
        self.assertIn("map->isInLineOfSight(PhasingHandler::GetEmptyPhaseShift()", block)
        self.assertIn("LINEOFSIGHT_CHECK_GOBJECT", block)
        self.assertIn("VMAP::ModelIgnoreFlags::Nothing", block)
        tick = function_body(cpp, r"void DoorWatchTick\(RunRec& rec, uint32 nowMs\)\s*\{")
        self.assertIn("kLowHeightYd", tick)
        self.assertIn("kHighHeightYd", tick)
        self.assertIn("DoorWatch::Crossed(lowBlocked, highBlocked)", tick)
        self.assertIn("IsPlayerLed(rec)", tick)
        self.assertIn("DungeonRun::State::Running", tick)

    def test_nearest_shut_door_with_a_model(self):
        cpp = read(SRC / "host" / "run" / "TbRunDoorWatch.cpp")
        near = function_body(cpp, r"GameObject\* NearestShutDoor\(Player\* bot, DoorWatch::Spot const& from, DoorWatch::Spot const& to, float movedYd, float& outYd\)\s*\{")
        self.assertIn("GetGameObjectListWithOptionsInGrid", near)
        self.assertIn("options.GameObjectType = GAMEOBJECT_TYPE_DOOR", near)
        self.assertIn("go->isSpawned()", near)
        self.assertIn("go->GetGoType() != GAMEOBJECT_TYPE_DOOR", near)
        self.assertIn("go->GetGoState() != GO_STATE_READY", near)
        self.assertIn("go->m_model", near)
        self.assertIn("PointSegmentDistance", near)
        self.assertIn("kDoorReachYd", near)

    def test_every_living_bot_reports_once_and_shares_the_counter(self):
        cpp = read(SRC / "host" / "run" / "TbRunDoorWatch.cpp")
        tick = function_body(cpp, r"void DoorWatchTick\(RunRec& rec, uint32 nowMs\)\s*\{")
        self.assertIn("members.push_back(rec.leader)", tick)
        self.assertIn("rec.bound", tick)
        self.assertIn("bot->IsAlive()", tick)
        self.assertIn("bot->IsBeingTeleported()", tick)
        self.assertIn("bot->GetMap()", tick)
        self.assertIn("ClassifyMove(from, now)", tick)
        self.assertIn("ReportDue(state, object", tick)
        self.assertIn("EventText(object, bot->GetName(), rec.run.step + 1, doorYd)", tick)
        self.assertIn('NoteTaskEvent(rec, nowMs, "door-walked-through", -1, text)', tick)
        self.assertIn("rec.run.doorsWalkedThrough.insert(object)", tick)
        self.assertIn("++rec.run.doorWalkedThrough", tick)
        clear = function_body(cpp, r"void ClearOpenDoors\(DoorWatch::State& state\)\s*\{")
        self.assertIn("GetGoState() != GO_STATE_READY", clear)
        self.assertIn("state.doors.erase(it)", clear)


class TheDocsNameTheEvent(unittest.TestCase):
    def test_manual_and_changelog(self):
        docs = read(ROOT / "docs" / "play" / "dungeon-run-leader.md")
        self.assertIn("door-walked-through", docs)
        self.assertIn("seen (shut,", docs)
        changelog = read(ROOT / "CHANGELOG.md")
        section = changelog[changelog.index("### Dungeons"):changelog.index("### Playing with bots")]
        line = next((l for l in section.splitlines() if "door-walked-through" in l), None)
        self.assertIsNotNone(line)
        self.assertLessEqual(len(line), 250)


if __name__ == "__main__":
    unittest.main()
