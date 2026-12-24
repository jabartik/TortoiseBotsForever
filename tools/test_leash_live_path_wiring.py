#!/usr/bin/env python3
"""Wiring checks for the leash live point path read (TortoiseBots.Run.LeashLivePath, off by default).

The pure decision is tested in tools/test_dungeon_run_policy.cpp. This file pins the pieces that connect it: the key read on
use with default false, the no-record branch reading the live point spline before it walks on and recording it only after
the destination and route checks pass, stopping one that fails, the hazard/player-order exemption, the shipped conf default
and the docs rows.

No compiler is needed: `python3 -m unittest tools/test_leash_live_path_wiring.py`
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.LeashLivePath"


def text(rel):
    return (ROOT / rel).read_text()


def function_body(source, signature):
    start_sig = source.index(signature)
    start = source.index("{", start_sig)
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class KeyIsReadAndDefaultsOff(unittest.TestCase):
    def setUp(self):
        self.glue = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        self.sup = function_body(self.glue, "void ai::StandLeashRouteSupervise(PlayerbotAI* ai, Player* bot)")

    def test_key_read_on_use_with_default_false_and_quiet_after_the_first_read(self):
        self.assertIn("static std::atomic<bool> livePathQuiet{false};", self.sup)
        self.assertIn("bool const quiet = livePathQuiet.exchange(true, std::memory_order_relaxed);", self.sup)
        self.assertIn(f'bool const livePath = sConfigMgr->GetBoolDefault("{KEY}", false, quiet);', self.sup)

    def test_key_is_read_before_the_run_read_in_the_no_record_branch(self):
        branch = self.sup[self.sup.index("if (it == routes.end())"):]
        key = branch.index(f'GetBoolDefault("{KEY}", false, quiet)')
        self.assertIn("if (!livePath)\n            return;", branch)
        self.assertLess(key, branch.index("StandLeashRead(ai, bot, leash, tankFighting, isLead)"))

    def test_shipped_conf_default_is_zero_and_reloadable(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        m = re.search(rf"(?m)^{re.escape(KEY)} = 0$", conf)
        self.assertIsNotNone(m)
        block = conf[:m.start()]
        block = block[block.rindex(f"#    {KEY}"):]
        self.assertIn("Default:     0", block)
        self.assertIn(".reload config", block)

    def test_config_docs_row_present(self):
        docs = text("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `0` |", docs)
        self.assertIn(".reload config", docs)


class NoRecordBranchReadsLiveSpline(unittest.TestCase):
    def setUp(self):
        self.glue = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        self.sup = function_body(self.glue, "void ai::StandLeashRouteSupervise(PlayerbotAI* ai, Player* bot)")
        self.no_record = self.sup[self.sup.index("if (it == routes.end())"):self.sup.index("    StandPullLeash leash;")]

    def test_uses_the_policy_live_path_predicate(self):
        self.assertIn(
            "StandLeashLivePointPathRead(livePhase, livePath, moveAlive, bot->movespline->Finalized(), charging)",
            self.no_record)
        policy = text("ai/playerbot/policy/combat/StandPullLeashPolicy.h")
        self.assertRegex(policy, r"inline bool StandLeashLivePointPathRead\(")
        tests = text("tools/test_dungeon_run_policy.cpp")
        self.assertIn("TestStandLeashLivePointPathRead", tests)
        self.assertIn("StandLeashLivePointPathRead(", tests)

    def test_excludes_spell_charges_from_live_point_path_supervision(self):
        self.assertIn("bool const charging = bot->HasUnitState(UNIT_STATE_CHARGING);", self.sup)
        self.assertLess(self.sup.index("UNIT_STATE_CHARGING"), self.sup.index("if (it == routes.end())"))
        self.assertIn(
            "StandLeashLivePointPathRead(livePhase, livePath, moveAlive, bot->movespline->Finalized(), charging)",
            self.no_record)
        policy = text("ai/playerbot/policy/combat/StandPullLeashPolicy.h")
        self.assertRegex(policy, r"StandLeashLivePointPathRead\([^)]*bool spellCharge = false\)")
        tests = text("tools/test_dungeon_run_policy.cpp")
        self.assertIn("StandLeashLivePointPathRead(phase, true, true, false, true)", tests)

    def test_reads_the_remaining_live_spline_and_destination(self):
        self.assertIn("liveRoute.emplace_back(bot);", self.no_record)
        self.assertIn("_currentSplineIdx()", self.no_record)
        self.assertIn("StandLeashSplineEnd(bot, endX, endY, endZ)", self.no_record)
        self.assertIn("StandLeashJudgeDestination(ai, bot, StandLeashSource::PointMove, endX, endY, endZ)",
                      self.no_record)
        self.assertIn("StandLeashRouteVetoed(ai, bot, StandLeashSource::PointMove, liveRoute)", self.no_record)

    def test_records_only_after_the_checks_pass_and_stops_a_failing_spline(self):
        dest = self.no_record.index("StandLeashJudgeDestination(ai, bot, StandLeashSource::PointMove")
        route = self.no_record.index("StandLeashRouteVetoed(ai, bot, StandLeashSource::PointMove, liveRoute)")
        record = self.no_record.index("record.splineId = current;")
        self.assertLess(dest, record)
        self.assertLess(route, record)
        self.assertIn("record.source = StandLeashSource::PointMove;", self.no_record)
        self.assertIn("record.checkedMs = WorldTimer::getMSTime();", self.no_record)
        self.assertIn("routes[botKey] = record;", self.no_record)
        stop = self.no_record[record:]
        for call in ("mm.Clear();", "mm.Clear(MOTION_SLOT_DEFAULT);", "mm.MoveIdle();", "bot->StopMoving();"):
            self.assertIn(call, stop)


class ExemptSplinesAreNeverJudged(unittest.TestCase):
    def setUp(self):
        self.glue = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        self.move = text("ai/playerbot/strategy/actions/MovementActions.cpp")
        self.header = text("ai/playerbot/strategy/actions/MovementActions.h")

    def test_unrecorded_read_skips_an_exempt_spline(self):
        sup = function_body(self.glue, "void ai::StandLeashRouteSupervise(PlayerbotAI* ai, Player* bot)")
        branch = sup[sup.index("if (it == routes.end())"):sup.index("    StandPullLeash leash;")]
        skip = branch.index("StandLeashExemptMoveStillOwns(")
        read = branch.index("StandLeashLivePointPathRead(")
        self.assertLess(skip, read)
        self.assertIn("exempt.erase(ignored);", branch)

    def test_exemption_tracks_the_point_generator_through_initialization_and_repaths(self):
        exempt = function_body(self.glue, "void ai::StandLeashRouteExempt(Player* bot)")
        self.assertIn("GetCurrentMovementGenerator()", exempt)
        self.assertIn("move.generator = generator;", exempt)
        sup = function_body(self.glue, "void ai::StandLeashRouteSupervise(PlayerbotAI* ai, Player* bot)")
        branch = sup[sup.index("if (it == routes.end())"):sup.index("    StandPullLeash leash;")]
        self.assertIn("MovementGenerator* const currentGenerator =", sup)
        self.assertIn("ignored->second.generator", branch)
        self.assertIn("ignored->second.splineId == current", branch)
        self.assertIn("StandLeashExemptMoveStillOwns(", branch)
        self.assertIn("ignored->second.splineId = current;", branch)
        policy = text("ai/playerbot/policy/combat/StandPullLeashPolicy.h")
        self.assertRegex(policy, r"inline bool StandLeashExemptMoveStillOwns\(")
        tests = text("tools/test_dungeon_run_policy.cpp")
        self.assertIn("TestStandLeashExemptMoveStillOwns", tests)

    def test_exempting_a_move_supersedes_its_prior_guarded_record(self):
        exempt = function_body(self.glue, "void ai::StandLeashRouteExempt(Player* bot)")
        self.assertIn("StandLeashRoutes().erase(", exempt)

    def test_forget_and_hazard_record_leave_the_spline_exempt(self):
        forget = function_body(self.glue, "void ai::StandLeashRouteForget(Player* bot)")
        self.assertIn("StandLeashRouteExempt(bot);", forget)
        self.assertGreater(forget.index("StandLeashRouteExempt(bot);"), forget.index("StandLeashRoutes().erase("))
        sup = function_body(self.glue, "void ai::StandLeashRouteSupervise(PlayerbotAI* ai, Player* bot)")
        case = sup[sup.index("case StandLeashRouteCheck::Forget:"):]
        end = case.index("routes.erase(it);")
        self.assertIn("it->second.source == StandLeashSource::Hazard", case[:end])
        self.assertLess(end, case.index("StandLeashRouteExempt(bot);"))
        self.assertIn("void StandLeashRouteExempt(Player* bot);", self.header)

    def test_hazard_launches_mark_the_spline_exempt_even_with_no_leash(self):
        self.assertGreaterEqual(self.move.count("ai::StandLeashRouteExempt(bot);"), 4)
        dispatch = function_body(self.move, "bool MovementAction::DispatchMovement(")
        self.assertGreaterEqual(dispatch.count("ai::StandLeashRouteExempt(bot);"), 3)
        ledge = function_body(self.move, "bool MovementAction::StepDownOffLedge(Unit* target, bool clearOfSleepers)")
        self.assertIn("ai::StandLeashRouteExempt(bot);", ledge)


if __name__ == "__main__":
    unittest.main()
