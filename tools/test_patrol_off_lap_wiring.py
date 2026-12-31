#!/usr/bin/env python3
"""Wiring checks for the stand-pull off-lap locate key (TortoiseBots.Run.StandPullAwayLocate, off by default; #1265).

The behaviour is tested in C++ (tools/test_dungeon_run_policy.cpp TestStandPullAwayLocate); this file pins the key
plumbing, the policy use, the host body/route read and the facts coverage rows.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.StandPullAwayLocate"


def text(rel):
    return (ROOT / rel).read_text()


def function_body(source, name):
    m = re.search(r"^[^\n]*\b" + re.escape(name) + r"\s*\([^)]*\)\s*(?:override\s*)?\{", source, re.M)
    if not m:
        raise AssertionError(f"{name} not found")
    start = source.index("{", m.start())
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[m.start():i + 1]
    raise AssertionError(f"{name} has no closing brace")


class KeyPlumbing(unittest.TestCase):
    def test_tuning_field_defaults_off(self):
        tuning = text("runtime/DungeonRunTuning.h")
        self.assertIn("bool standPullAwayLocate = false;", tuning)
        self.assertIn("a.standPullAwayLocate == b.standPullAwayLocate", tuning)
        self.assertIn('static_assert(RunTuning{}.standPullAwayLocate == false', text("runtime/DungeonRunPolicy.h"))
        self.assertIn('tuning.standPullAwayLocate ? "true" : "false"', text("runtime/DecisionCaptureCodec.h"))
        self.assertIn('tune.Find("standPullAwayLocate")', text("tools/DecisionReplay.h"))

    def test_loader_reads_the_key(self):
        loader = text("forever/src/host/run/TbRunTuning.cpp")
        self.assertIn(
            'tuning.standPullAwayLocate = sConfigMgr->GetBoolDefault("TortoiseBots.Run.StandPullAwayLocate", defaults.standPullAwayLocate, true);',
            loader)

    def test_shipped_conf_and_docs(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 0$")
        self.assertIn("TortoiseBots.Run.StandPullAwayLocate", conf)
        self.assertIn(".reload config", conf[conf.rindex("#    TortoiseBots.Run.StandPullAwayLocate"):])
        self.assertIn(f"| `{KEY}` | `0` |", text("docs/server/configuration.md"))
        self.assertIn("| `StandPullAwayLocate` | `0` |", text("docs/play/dungeon-run-leader.md"))


class PolicyUse(unittest.TestCase):
    def setUp(self):
        self.policy = text("runtime/DungeonRunPolicy.h")

    def test_away_wait_checks_the_key_before_its_pause(self):
        body = function_body(self.policy, "StandPullAwayWait")
        self.assertIn("Tuning().standPullAwayLocate", body)
        self.assertIn("formation ", body)
        self.assertIn('": passed"', body)
        self.assertIn("StandPullAwayDispatch(r, f, *body, dt, *order)", body)
        self.assertIn("kAwayLocateMinYd", body)
        self.assertIn("kAwayLocateMaxYd", body)

    def test_own_pull_is_left_out_of_the_idle_pack_scan(self):
        client = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        scan = function_body(client, "StandLeashScanIdlePacks")
        self.assertIn("bool offLapPull = false", scan)
        self.assertIn("TortoiseBots::run::StandPullAwayOwnUnit(bot, own)", scan)
        for fn in ("StandLeashCoreChaseHeld", "StandLeashRouteUnstated", "StandLeashRouteVetoed"):
            self.assertIn("f.offLapPull", function_body(client, fn))
        host = text("forever/src/host/run/TbRunFacts.cpp")
        own = function_body(host, "StandPullAwayOwnUnit")
        self.assertIn("creature->GetSpawnId()", own)
        self.assertIn("group->GetLeaderSpawnId()", own)
        self.assertIn("DungeonRun::StandPullAwayOwnUnitFor(rec->run, spawnId, formationSpawnId)", own)
        self.assertIn("bool StandPullAwayOwnUnit(Player* member, Unit* unit);", text("forever/src/host/run/TbRunPlan.h"))
        match = function_body(text("runtime/DungeonRunPolicy.h"), "StandPullAwayOwnUnitFor")
        for part in ("StandPullAwayPullActive(r)", "StandChaseVetoOwnUnit(r, spawnId, formationSpawnId, false)"):
            self.assertIn(part, match)

    def test_body_reader_prefers_a_pullable_body(self):
        body = function_body(self.policy, "StandPullAwayOwnBody")
        for part in ("f.standPullOwnBodies", "b.attackable", "b.evading", "b.stealthed"):
            self.assertIn(part, body)

    def test_failed_stand_pull_can_locate_a_still_body_before_the_wait_ends(self):
        wait = function_body(self.policy, "StandPullAwayWait")
        self.assertLess(wait.index("if (locateStill)"), wait.index("if (d.verdict == StandPullVerdict::Wait"))
        self.assertIn("f.standPullAwayLocatePathOk && !f.standPullAwayLocateBlocked", wait)
        fight = function_body(self.policy, "FightStep")
        self.assertIn("StandPullStillBody(r, f, dt)", fight)
        self.assertLess(fight.index("StandPullStillBody(r, f, dt)"), fight.index("AwaitPull(r, f,"))
        still = function_body(self.policy, "StandPullStillBody")
        for part in ("StandPullNoWalk(*s)", "kStandPullStillMs", "kStandPullStillYd", "StandPullAwayBodyEligible"):
            self.assertIn(part, still)
        dispatch = function_body(self.policy, "StandPullAwayDispatch")
        self.assertIn("PullUnit(r, f, u, order, nullptr, false, dt, false, false, still);", dispatch)

    def test_request_cleared_on_step_and_hold_reset(self):
        self.assertGreaterEqual(self.policy.count("r.standPullAwayLocateWanted = 0;"), 4)

    def test_standing_body_does_not_block_its_own_walk(self):
        match = function_body(self.policy, "StandPullAwayOwnUnitFor")
        self.assertIn("StandPullStillPullActive(r)", match)
        self.assertIn("return matchesPulledBody;", match)
        host = text("forever/src/host/run/TbRunFacts.cpp")
        own = function_body(host, "StandPullAwayOwnUnit")
        self.assertIn("StandPullStillPullActive(rec->run)", own)
        self.assertIn("PulledBodyOrSummon(creature, targetGuid)", own)
        self.assertIn("creature->GetFormation() == formation", own)
        body = function_body(host, "PulledBodyOrSummon")
        for link in ("GetGUID()", "GetOwnerGUID()", "GetCreatorGUID()", "GetSummonerGUID()"):
            self.assertIn(link + " == body", body)
        self.assertIn("PulledBodyOrSummon(", function_body(host, "ScanPullRoutes"))

    def test_single_point_body_approach_checks_the_foot_route(self):
        movement = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        dispatch = function_body(movement, "DispatchMovement")
        single = dispatch[dispatch.index("if (singlePointMove)"):dispatch.index("bool const hazardRewrote")]
        for part in ('generatePath && getName() == "reach pull"', "pull->IsCommandBodyOrder()",
                     "pull->GetTarget() == groundFightTarget", "StandPullAwayPullLead(bot)",
                     "!checkBodyRoute", "allowShortDetour, supportWalkRouteGuard, followTarget"):
            self.assertIn(part, single)
        self.assertIn("StandLeashRouteVetoed(ai, bot, leashSource, route)", function_body(movement, "WalkChecked"))

    def test_exhausted_standing_body_pull_pauses_before_patrol_wait(self):
        fight = function_body(self.policy, "FightStep")
        self.assertIn("AwaitPull(r, f, still && standAttempt, still)", fight)
        await_pull = function_body(self.policy, "AwaitPull")
        self.assertIn("the tank does not reach it", await_pull)
        exhausted = function_body(self.policy, "StandPullStandingExhausted")
        for part in ("StandPullStillPullActive(r)", "r.standPullStill.moved", "kPullTriesPerUnit", "!unit->patrols"):
            self.assertIn(part, exhausted)
        still = function_body(self.policy, "StandPullStillBody")
        self.assertIn("still.moved |=", still)

    def test_missing_stand_pull_uses_the_checked_body_pull(self):
        wait = function_body(self.policy, "StandPullAwayWait")
        self.assertIn("StandPullMissingRetryTick(r, f, away, dt, *order)", wait)
        retry = function_body(self.policy, "StandPullMissingRetryTick")
        for part in ("r.playerLed", "f.players.empty()", "f.raid.on", "standPullAwayLocateWanted = away",
                     "StandPullAwayBodyEligible", "standPullAwayLocatePathOk", "standPullAwayLocateBlocked"):
            self.assertIn(part, retry)
        self.assertIn("StandPullAwayDispatch(r, f, *body, dt, order, true)", retry)
        self.assertIn("kAwayPullRecheckMs", function_body(self.policy, "StandPullAwayPullTick"))
        pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("DungeonRun::Tuning().standPullAwayLocate || stillPull", pure)
        self.assertIn("w.AwayRoute(run.standPullAwayLocateWanted, body->guid,", pure)
        host = text("forever/src/host/run/TbRunFacts.cpp")
        route = function_body(host, "AwayRoute")
        strict = route[route.index("StandPullMissingRouteRequested"):route.index("_f.standPullOwnSpawns")]
        for part in ("liquid::PathRefused", "RouteCrossesShutDoor", "target->GetFormation()", "ScanPullRoutes"):
            self.assertIn(part, strict)
        self.assertIn("creature->GetFormation() == formation", function_body(host, "StandPullAwayOwnUnit"))
        self.assertIn("bool StandPullMissingRouteRequested(const Run& r);", text("runtime/DungeonRunApi.gen.h"))

    def test_standing_pack_uses_the_same_combat_rule_for_the_step_and_route(self):
        body = function_body(self.policy, "TickBody")
        self.assertIn("StandPullStillCombatQuiet(r, input)", body)
        quiet = body.index("StandPullStillCombatQuiet(r, input)")
        self.assertLess(quiet, body.index("StandPullAwayPullTick(r, f, dt, order)"))
        self.assertLess(quiet, body.index("FightStep(r, f, *s, {}, dt, order)"))
        pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("stillPull && DungeonRun::StandPullStillCombatQuiet(run, f)", pure)
        self.assertIn("bool StandPullStillCombatQuiet(const Run& r, const Facts& f);",
                      text("runtime/DungeonRunApi.gen.h"))

    def test_water_targets_left_behind_do_not_block_the_standing_pack_route_read(self):
        quiet = function_body(self.policy, "StandPullStillCombatQuiet")
        self.assertIn("WaterTargetsToAvoid(r, f)", quiet)
        self.assertLess(quiet.index("u.hitting || u.seriousWaterHarm"), quiet.index("waterTargets.count(u.guid)"))

    def test_review_fixes_are_wired(self):
        offlap = function_body(self.policy, "StandPullAwayBodyEligible")
        for part in ("r.residueOutOfReach.count(b.guid)", "r.spawnPatrolGaveUp.count(b.guid)",
                     "PullableIgnoringPassed(r, f, u)"):
            self.assertIn(part, offlap)
        wait = function_body(self.policy, "StandPullAwayWait")
        self.assertIn("bool const locateAway = !locateStill && offLap && Tuning().standPullAwayLocate && order;", wait)
        self.assertLess(wait.index("if (locateAway)"), wait.index("if (d.verdict == StandPullVerdict::Pause)"))
        tick = function_body(self.policy, "StandPullAwayPullTick")
        for part in ("kAwayPullRecheckMs", "StandPullAwayBodyEligible", "standPullAwayLocateBlocked", "order = \"stay\"",
                     "r.standPullAwayLocateWanted = r.standPullAwayPullFor;"):
            self.assertIn(part, tick)
        leash = text("ai/playerbot/policy/combat/StandPullLeashPolicy.h")
        self.assertIn("bool awayPull = false;", leash)
        self.assertIn("bool offLapPull = false;", leash)
        self.assertIn("bool const offLap = f.offLapPull", leash)
        client = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        self.assertIn("bool const offLapPull = isLead && leash.awayPull;", client)
        self.assertIn("if (liveIsLead && liveLeash.awayPull)", client)
        self.assertIn("if (isLead && leash.awayPull)", client)
        host = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("bool StandPullAwayPullLead(Player* member)", host)
        self.assertIn("DungeonRun::StandPullAwayPullActive(rec->run)", host)
        self.assertIn("bool StandPullAwayPullLead(Player* member);", text("forever/src/host/run/TbRunPlan.h"))
        self.assertIn("bool const awayLead = TortoiseBots::run::StandPullAwayPullLead(bot);", client)

    def test_body_reader_is_declared_for_the_split_module_build(self):
        self.assertIn("TB_RUN_FN const StandPullOwnBody* StandPullAwayOwnBody(const Facts& f, std::uint64_t formation)",
                      self.policy)
        self.assertIn("const StandPullOwnBody* StandPullAwayOwnBody(const Facts& f, std::uint64_t formation);",
                      text("runtime/DungeonRunApi.gen.h"))
        self.assertIn("DungeonRun::StandPullAwayOwnBody(f, run.standPullAwayLocateWanted)",
                      text("forever/src/host/run/TbRunFactsPure.h"))
        self.assertIn("TB_RUN_FN bool StandPullAwayBodyEligible(const Run& r, const Facts& f, const StandPullOwnBody& b)",
                      self.policy)
        self.assertIn("bool StandPullAwayBodyEligible(const Run& r, const Facts& f, const StandPullOwnBody& b);",
                      text("runtime/DungeonRunApi.gen.h"))
        api = text("runtime/DungeonRunApi.gen.h")
        self.assertIn("bool StandPullAwayBodyInWindow(const Run& r, const Facts& f, const StandPullOwnBody& b, float yd);",
                      api)


class HostGlue(unittest.TestCase):
    def test_stationary_body_read_excludes_walkers_and_uses_the_locate_switch(self):
        glue = text("forever/src/host/run/TbRunFacts.cpp")
        still = function_body(glue, "StandPullBodyStill")
        for part in ("GetDefaultMovementType() != IDLE_MOTION_TYPE",
                     "GetCurrentMovementGeneratorType() != IDLE_MOTION_TYPE", "IsInCombat()", "IsInEvadeMode()",
                     "UNIT_STATE_FLEEING", "GetHomePosition()", "GetLeaderSpawnId()", "GetFormationInfo(",
                     "WalkedPathId(body->", "WalkedPathId(leader->"):
            self.assertIn(part, still)
        self.assertRegex(glue, r"readStill = standPullRow && DungeonRun::Tuning\(\)\.standPullAwayLocate")
        self.assertIn("o.still = readStill && StandPullBodyStill(body);", glue)
        pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("b.still = o.still;", function_body(pure, "StandPullOwnBodyOf"))
        self.assertIn("StandPullOwnBodyOf(*pick)", function_body(pure, "FillStandPullOwn"))

    def test_own_read_keeps_a_living_body(self):
        glue = text("forever/src/host/run/TbRunFacts.cpp")
        pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("std::uint64_t bodyGuid = 0;", pure)
        self.assertIn("o.bodyGuid = _c.H(body->GetGUID());", glue)
        fill = function_body(pure, "FillStandPullOwn")
        self.assertIn("f.standPullOwnBodies.push_back(StandPullOwnBodyOf(*pick));", fill)
        # The formation's living escorts are read when no listed body is eligible; FillStandPullOwn ranks all of them.
        self.assertIn("m.formationStealthed = row.formationStealthed;", glue)
        self.assertIn("DungeonRun::StandPullAwayBodyEligible(run, _f, body)", glue)
        self.assertIn("DungeonRun::StandPullAwayBodyInWindow(run, _f, body, yd)", glue)
        self.assertIn("for (std::uint32_t member : FormationMembers(row.leaderSpawn))", glue)
        self.assertNotIn("fillBody(o, alive);", glue)
        # The body's health is carried to the synthetic pull unit so the runner leash reads it.
        self.assertIn("o.health = body->GetHealth();", glue)
        self.assertIn("o.maxHealth = body->GetMaxHealth();", glue)
        self.assertIn("b.health = o.health;", pure)
        self.assertIn("b.maxHealth = o.maxHealth;", pure)
        dispatch = function_body(text("runtime/DungeonRunPolicy.h"), "StandPullAwayDispatch")
        self.assertIn("u.health = body.health;", dispatch)
        self.assertIn("u.maxHealth = body.maxHealth;", dispatch)

    def test_request_answers_with_route_read(self):
        pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("f.standPullAwayLocateRead = true;", pure)
        self.assertIn("f.standPullAwayLocateFor = run.standPullAwayLocateWanted;", pure)
        self.assertIn("f.standPullAwayLocatePathOk = route.pathOk;", pure)
        self.assertIn("virtual bool AwayRoute(", pure)
        glue = text("forever/src/host/run/TbRunFacts.cpp")
        route = function_body(glue, "AwayRoute")
        self.assertIn("QueryPath(_c, _c.lead, x, y, z)", route)
        self.assertIn("AwayRoutePathOk", route)
        self.assertIn("FormationMembers(", route)
        self.assertIn("_f.standPullOwnFormations", route)
        self.assertIn("ScanPullRoutes(_c.lead, body,", route)
        scan = function_body(glue, "ScanPullRoutes")
        self.assertIn("ReadRunnerPacksImpl(lead, body,", scan)
        self.assertIn("DungeonRun::kLiveHostileMarginYd", scan)
        self.assertIn("ai::StandPullSegmentDistanceYd", scan)
        self.assertIn("RATE_CREATURE_AGGRO", scan)
        self.assertIn("_c.lead->movespline", route)
        self.assertIn("kAwayScanMaxYd", scan)
        helper = function_body(pure, "AwayRoutePathOk")
        self.assertIn("!p.incomplete", helper)
        self.assertIn("DungeonRun::NavPathReaches", helper)
        self.assertIn("p.points.back()", helper)
        self.assertIn("DungeonRun::kArriveYd", helper)
        fill = function_body(text("forever/src/host/run/TbRunFactsPure.h"), "FillStandPullOwn")
        self.assertIn("DungeonRun::StandPullAwayBodyInWindow(run, f, body, yd)", fill)
        self.assertIn("DungeonRun::StandPullAwayBodyEligible(run, f, body)", fill)


    def test_far_body_retry_reads_the_same_pack_scan_and_keeps_the_return(self):
        glue = text("forever/src/host/run/TbRunFacts.cpp")
        check = function_body(glue, "ReadBodyRetryRoute")
        for guard in ("FarBodyRetryDue", "IsWithinLOSInMap", "AwayRoutePathOk", "WadePointOnMap",
                      "RouteCrossesShutDoor", "ScanPullRoutes"):
            self.assertIn(guard, check)
        dispatch = function_body(text("forever/src/host/run/TbRunOrders.cpp"), "DoPull")
        self.assertIn("run.farBodyRetry", dispatch)
        self.assertIn('pullback ? "pullback" : "pull"', dispatch)


class FactsDocs(unittest.TestCase):
    def test_coverage_rows(self):
        self.assertIn('put("standPullOwnBodies", F,', text("forever/tools/facts_f6_table.py"))
        self.assertIn('put("standPullAwayLocateRead', text("forever/tools/facts_f6_table.py"))
        tsv = text("forever/docs/RUN-S6-F-FIELDS.tsv")
        for name in ("standPullOwnBodies", "standPullAwayLocateRead", "standPullAwayLocateFor",
                     "standPullAwayLocatePathOk", "standPullAwayLocateBlocked"):
            self.assertRegex(tsv, rf"(?m)^{name}\t\d+\t\w+\t")


if __name__ == "__main__":
    unittest.main()
