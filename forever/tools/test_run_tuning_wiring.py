#!/usr/bin/env python3
"""Wiring pins for the run's live tuning (`.tb run` reloadable `TortoiseBots.Run.*` keys).

The run reads its numbers at the point of use (runtime/DungeonRunTuning.h), the host re-reads the keys on every config
load (forever/src/host/run/TbRunTuning.cpp), and `.tb run status all` says `tuning=default|custom`. These checks pin the
shipped defaults in the template, the loader reads, both config-load call sites and the absence of a cached `Tuning()`.

Run: python3 -m unittest forever/tools/test_run_tuning_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
CONF = ROOT / "forever" / "conf" / "tortoisebots.conf.dist"
LOADER = ROOT / "forever" / "src" / "host" / "run" / "TbRunTuning.cpp"
SCRIPTS = ROOT / "forever" / "src" / "TbScripts.cpp"
POLICY = ROOT / "runtime" / "DungeonRunPolicy.h"
COMMANDS = ROOT / "forever" / "src" / "host" / "run" / "TbRunCommands.cpp"

# Every key of the tuning table and the default the template ships (the run's own constants).
DEFAULTS = {
    "RestLines": "80 50 35 90 80 60",
    "LightRestLines": "60 35 25 75 60 45",
    "WalkFloorHealthPct": "50",
    "WalkFloorCheck": "0",
    "RestCapSec": "120",
    "SelfAdjust": "0",
    "SelfAdjustMaxPerRun": "6",
    "SelfAdjustMaxKills": "3",
    "PatrolWaitSec": "60",
    "PatrolLapSec": "90",
    "PatrolWaitCapSec": "1800",
    "TwoLapRowTimeout": "0",
    "FightBackRangedFollow": "1",
    "PullStallSec": "180",
    "IdleStallSec": "90",
    "WalkMovingCapSec": "120",
    "DeepUnitYd": "5.0",
    "WadeDepthYd": "2.03128",
    "StandHoldRecallSec": "6",
    "StandHoldRangedHitKeep": "0",
    "StandHoldOwnsTank": "1",
    "LedgeLetGo": "0",
    "StandPullAdoptArrival": "1",
    "StandPullAdoptMaxYd": "0",
    "PostClearTetherYd": "12",
    "RefusedTeleportRetry": "0",
    "NoPathStepBack": "0",
    "RetryRefusedMove": "1",
    "ReturnDropsFarCombat": "0",
    "FleeFinishJoinerPct": "0",
    "RescueArrivalCancel": "0",
    "ReplanWalkToStand": "0",
    "RestWalksToPoint": "0",
    "StealthPassedDeadClear": "0",
    "BossDeadNeedsRecord": "0",
    "AmmoForeverCrafted": "0",
    "AmmoFreeSlotReserve": "0",
    "StandPullWanderWaitSec": "20",
    "RestFightIdleMates": "0",
    "ReviveStandRead": "0",
    "HeldLeadJoinsOwnRow": "0",
    "PatrolGateDirection": "1",
    "PatrolGateEndPull": "1",
    "LeaveFarPatroller": "0",
    "RepullSharedSpawns": "1",
    "DeferredOpenAnyStep": "1",
    "TorchBodyMarginYd": "8",
    "RespawnedPackClears": "0",
    "PullStepCapSec": "0",
    "PullShotStop": "0",
    "SneakWalkOn": "0",
    "RestSettleMs": "4000",
    "MoveHealerGather": "0",
    "HoldUnreachableLead": "0",
    "HoldClearRunningChase": "0",
    "HoldLeashTankOnly": "0",
    "RunnerGuard": "0",
    "FightBackPassIdle": "0",
    "PatrollerShotGate": "0",
    "StandPullShotLosAhead": "0",
    "StallShortStepOff": "0",
    "IgnoreUnattackable": "0",
    "StandPullAwayLocate": "0",
    "StepOffOnMesh": "0",
    "StandPullLeaveLaterRow": "1",
    "BodyPullFloorFilter": "1",
    "StandPullBodyAfterLap": "1",
    "TankFetchPath": "0",
    "PackMopUp": "1",
    "HazardRest": "1",
    "RaidCloudWalk": "0",
    "CrewSweepInsideRadius": "0",
    "GossipWaitCountsFight": "0",
    "QuestLootTooFarNext": "0",
    "RangedWalkForSight": "0",
    "TankHoldsKillFirstBoss": "0",
    "TankTakesReachEnemy": "0",
}


def function_body(source, signature_regex):
    m = re.search(signature_regex, source)
    assert m, f"function not found: {signature_regex}"
    start = source.index("{", m.end())
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class RunTuningWiring(unittest.TestCase):
    def setUp(self):
        self.conf = CONF.read_text()
        self.loader = LOADER.read_text()

    def test_template_ships_every_key_with_its_default(self):
        for key, default in DEFAULTS.items():
            m = re.search(rf"^TortoiseBots\.Run\.{key}\s*=\s*(.+?)\s*$", self.conf, re.M)
            self.assertIsNotNone(m, f"TortoiseBots.Run.{key} is not set in tortoisebots.conf.dist")
            value = m.group(1).strip('"')
            self.assertEqual(value, default, f"TortoiseBots.Run.{key} ships {value}, not {default}")

    def test_template_documents_the_reload(self):
        # One commented block per key, each saying a running run uses the new value on its next tick.
        for key in DEFAULTS:
            block = re.search(rf"(?:^#.*\n|\n)+^TortoiseBots\.Run\.{key}\s*=", self.conf, re.M)
            self.assertIsNotNone(block, f"TortoiseBots.Run.{key} has no commented block above its line")
            # The text wraps: join the comment lines before looking for a phrase.
            words = " ".join(" ".join(line.lstrip("#") for line in block.group(0).splitlines()).split())
            self.assertIn(".reload config", words, f"TortoiseBots.Run.{key} does not say it is re-read on .reload config")
            self.assertIn("next tick", words, f"TortoiseBots.Run.{key} does not say a running run uses it on its next tick")

    def test_loader_reads_every_key(self):
        for key in DEFAULTS:
            m = re.search(rf'(?:Get\w+Default|SecondsOf|ReadRestLines|Bounded(?:<[^>]*>)?)\(\s*"TortoiseBots\.Run\.{key}"', self.loader)
            self.assertIsNotNone(m, f"TbRunTuning.cpp does not read TortoiseBots.Run.{key}")

    def test_loader_clamps_and_logs_once(self):
        body = function_body(self.loader, r"void LoadConfig\(\)")
        self.assertIn("TC_LOG_WARN", body)
        self.assertEqual(body.count("TC_LOG_WARN"), 1, "the clamped keys must be named in one log line")
        self.assertIn("SetTuning(tuning)", body)

    def test_raid_trace_is_off_by_default_and_requires_a_raid_group_and_map(self):
        self.assertRegex(self.conf, r"(?m)^TortoiseBots\.Run\.RaidTrace = 0$")
        tuning = (ROOT / "runtime" / "DungeonRunTuning.h").read_text()
        self.assertIn("bool raidTrace = false;", tuning)
        self.assertIn('tuning.raidTrace = sConfigMgr->GetBoolDefault("TortoiseBots.Run.RaidTrace", false, true);',
                      self.loader)
        sample = function_body((ROOT / "runtime" / "RunTrace.cpp").read_text(), r"void RunTraceSession::Sample\(\)")
        self.assertIn("DungeonRun::Tuning().raidTrace && std::any_of", sample)
        self.assertIn("group && group->isRaidGroup() && map && map->IsRaid()", sample)
        self.assertIn("!raidFrame && mobSamples.size() >= RunTrace::kMaxMobsPerFrame", sample)
        self.assertIn("else\n            sampleHostile(bot, guid, unit, raw);", sample)
        self.assertIn("RunTrace::FrameMobOrder(met, isBoss, raidFrame)", sample)

    def test_raid_player_tank_guide_uses_the_live_keys_loader(self):
        self.assertRegex(self.conf, r"(?m)^TortoiseBots\.Run\.PlayerTankGuideRaid = 0$")
        host = ROOT / "forever" / "src" / "host"
        self.assertIn('flag("TortoiseBots.Run.PlayerTankGuideRaid", false)', (host / "TbLiveKeys.cpp").read_text())
        self.assertIn("bool playerTankGuideRaid = false;", (host / "TbLiveKeys.h").read_text())
        run = (host / "run" / "TbRun.cpp").read_text()
        self.assertIn("return tbhost::livekeys::Get().playerTankGuideRaid;", run)

    def test_both_config_load_sites_call_the_loader(self):
        scripts = SCRIPTS.read_text()
        for signature in (r"void OnConfigLoad\(bool reload\)", r"void OnWorldInitialized\(\)"):
            body = function_body(scripts, signature)
            self.assertIn("TortoiseBots::run::tuning::LoadConfig()", body, f"{signature} does not load the run tuning")
            self.assertIn("#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1", body)

    def test_policy_does_not_cache_the_tuning(self):
        policy = POLICY.read_text()
        self.assertIsNone(re.search(r"\bstatic\b[^\n;]*\bTuning\(\)", policy),
                          "DungeonRunPolicy.h caches Tuning() instead of reading it at the point of use")
        self.assertIn("Tuning().restCapMs", policy)
        self.assertIn("Tuning().restFightIdleMates", policy)
        self.assertIn("static_assert(RunTuning{}.restFightIdleMates == false", policy)

    def test_two_lap_row_timeout_is_read_by_the_policy(self):
        policy = POLICY.read_text()
        self.assertIn("Tuning().twoLapRowTimeout", policy)
        tuning = (ROOT / "runtime" / "DungeonRunTuning.h").read_text()
        self.assertIn("bool twoLapRowTimeout = false;", tuning)

    def test_patroller_shot_gate_host_glue(self):
        facts = (ROOT / "forever" / "src" / "host" / "run" / "TbRunFacts.cpp").read_text()
        self.assertIn("ai::PlanStep const* const row = DungeonRun::Current(rec.run);", facts)
        self.assertIn("ai::PlanStep const* const shotStand = row ? DungeonRun::StandPullStand(rec.run, *row) : nullptr;", facts)
        self.assertIn("}, shotStand);", facts)
        pure = (ROOT / "forever" / "src" / "host" / "run" / "TbRunFactsPure.h").read_text()
        read = function_body(pure, r"inline void ReadStepCreatures\(")
        self.assertIn("            if (Tuning().patrollerShotGate)\n                u.patrols = c.ownWaypoint || c.followsWaypointLeader;", read)

    def test_quest_loot_too_far_next_is_read_by_the_policy(self):
        policy = POLICY.read_text()
        self.assertIn("Tuning().questLootTooFarNext", policy)
        tuning = (ROOT / "runtime" / "DungeonRunTuning.h").read_text()
        self.assertIn("bool questLootTooFarNext = false;", tuning)

    def test_far_patroller_uses_the_existing_timeout(self):
        wait = function_body(POLICY.read_text(), r"inline bool WaitForPatroller\(")
        self.assertIn("Tuning().leaveFarPatroller", wait)
        self.assertLess(wait.index("r.patrolWaitMs >= capMs"), wait.index("LeaveFarPatroller(r,"))
        self.assertLess(wait.index("LeaveFarPatroller(r,"), wait.index("MopUpPull(r,"))

    def test_absent_patrol_waits_before_the_pull_step_ends(self):
        policy = POLICY.read_text()
        end = function_body(policy, r"inline FightEnd FightStepEnd\([^;{}]+\)\s*(?=\{)")
        pending = "PatrolPullPending(r, f, s)"
        self.assertIn(pending, end)
        self.assertLess(end.index(pending), end.index("return FightEnd::Friendly;"))
        self.assertLess(end.index(pending), end.index("return FightEnd::Cleared;"))
        fight = function_body(policy, r"inline void FightStep\(")
        self.assertLess(fight.index("WaitForAbsentPatroller(r, f, s, dt, timedOut)"),
                        fight.index("CompletePullRowClear(r, f, s,"))
        wait = function_body(policy, r"inline bool WaitForAbsentPatroller\(")
        self.assertLess(wait.index("r.patrolWaitMs >= capMs"), wait.index("NextStep(r,"))
        self.assertIn("PatrolWaitCapMs(s)", wait)
        self.assertIn("r.notCleared.insert(r.step);", wait)

    def test_absent_patrol_wait_defers_to_visible_or_engaged_patrols(self):
        policy = POLICY.read_text()
        fight = function_body(policy, r"inline void FightStep\(")
        absent = "WaitForAbsentPatroller(r, f, s, dt, timedOut)"
        self.assertLess(fight.index("WaitForPatroller(r, f, s, dt, order, timedOut)"), fight.index(absent))
        wait = function_body(policy, r"inline bool WaitForAbsentPatroller\(")
        self.assertIn("f.stepPackSpawns.empty() && !timedOut.empty()", wait)
        self.assertIn("|| StepFightUnitsHold(r, f))\n        return false;", wait)

    def test_absent_patrol_wait_is_outside_the_own_fight_exit(self):
        policy = POLICY.read_text()
        end = function_body(policy, r"inline FightEnd FightStepEnd\([^;{}]+\)\s*(?=\{)")
        self.assertIn("if (spawnHold && PatrolPullPending(r, f, s))", end)
        wait = function_body(policy, r"inline bool WaitForAbsentPatroller\(")
        self.assertIn("if (f.anyInCombat ||", wait)
        self.assertLess(wait.index("return false;"), wait.index("NextStep(r,"))

    def test_a_read_friendly_patrol_does_not_start_the_absent_wait(self):
        policy = POLICY.read_text()
        pending = function_body(policy, r"inline bool PatrolPullSpawnPending\(")
        self.assertIn("spawn.unread ||", pending)
        self.assertIn("spawn.alive && spawn.hostile && !r.passed.count(spawn.guid)", pending)

    def test_a_listed_follower_does_not_need_a_waypoint_path_to_hold_the_wait(self):
        policy = POLICY.read_text()
        pending = function_body(policy, r"inline bool PatrolPullPending\(")
        self.assertIn("if (!AbsentPatrolWaitEnabled(s))", pending)
        self.assertIn("s.patrolWaitS.value_or(0)", function_body(policy, r"inline bool AbsentPatrolWaitEnabled\("))
        self.assertIn("PatrolPullSpawnPending(r, spawn)", pending)
        self.assertNotIn("walksPath", pending)

    def test_the_absent_patrol_timeout_names_only_spawns_still_pending(self):
        policy = POLICY.read_text()
        wait = function_body(policy, r"inline bool WaitForAbsentPatroller\(")
        self.assertIn("PatrolPullSpawnPending(r, spawn)", wait)
        self.assertIn("std::to_string(spawn.spawnId)", wait)
        self.assertIn('spawn.unread ? " (not read)"', wait)
        self.assertIn("did not come", wait)

    def test_fight_back_ranged_follow_is_read_by_the_policy(self):
        policy = POLICY.read_text()
        self.assertIn("Tuning().fightBackRangedFollow", policy)
        tuning = (ROOT / "runtime" / "DungeonRunTuning.h").read_text()
        self.assertIn("bool fightBackRangedFollow = true; ", tuning)

    def test_leave_later_row_is_read_for_bot_led_runs_outside_raids(self):
        facts = (ROOT / "forever" / "src" / "host" / "run" / "TbRunFacts.cpp").read_text()
        self.assertIn("bool const leaveLater = fx::LeaveLaterRowOn(DungeonRun::Tuning().standPullLeaveLaterRow, run.playerLed,\n"
                      "            _c.map && _c.map->IsRaid());", facts)

    def test_status_all_reports_default_or_custom(self):
        body = function_body(COMMANDS.read_text(), r"if \(verb == \"status\" && Lower\(leaderName\) == \"all\"\)")
        self.assertIn('S("tuning"', body)
        self.assertIn("IsDefault(DungeonRun::Tuning())", body)


if __name__ == "__main__":
    unittest.main()
