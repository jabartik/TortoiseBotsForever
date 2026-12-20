#!/usr/bin/env python3
"""Wiring checks for the ledge hold v2 (TortoiseBots.Run.LedgeHold, off by default; #1265).

Pure rules: tools/test_dungeon_run_policy.cpp; reload equality: tools/test_dungeon_plan_reload_policy.cpp. This file
pins the key read, the plan column, the chase-only call sites and the absence of the v1 movement/target hooks.

    python3 -m unittest tools/test_ledge_hold_wiring.py
"""
import re
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.LedgeHold"


def text(rel):
    return (ROOT / rel).read_text()


def body(src, pat):
    m = re.search(pat, src, re.S)
    assert m, f"not found: {pat}"
    i = m.end() - 1 if src[m.end() - 1] == "{" else src.index("{", m.end())
    depth = 0
    for j in range(i, len(src)):
        depth += (src[j] == "{") - (src[j] == "}")
        if depth == 0:
            return src[i:j + 1]
    raise AssertionError(f"unbalanced braces: {pat}")


class KeyAndConf(unittest.TestCase):
    def test_key_read_only_at_load_default_false(self):
        tuning = text("forever/src/host/run/TbRunTuning.cpp")
        self.assertIn(f'ledgeHold = sConfigMgr->GetBoolDefault("{KEY}", false);', tuning)
        self.assertIn("bool LedgeHoldOn()", tuning)
        self.assertIn("bool LedgeHoldOn();", text("forever/src/host/run/TbRunTuning.h"))
        for base in ("ai", "forever/src", "runtime"):
            for path in (ROOT / base).rglob("*"):
                if path.suffix in (".h", ".cpp") and path.relative_to(ROOT).as_posix() != "forever/src/host/run/TbRunTuning.cpp":
                    self.assertNotIn(f'GetBoolDefault("{KEY}"', path.read_text(errors="replace"), str(path))
        glue = body(text("forever/src/host/run/TbRun.cpp"), r"bool LedgeHoldOfMember\(Player\* member, ai::LedgeHold& out\)")
        self.assertLess(glue.index("!tuning::LedgeHoldOn()"), glue.index("Table()"))
        self.assertNotIn("sConfigMgr", glue)
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 0$")
        self.assertIn(f"#    {KEY}", conf)
        docs = text("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `0` |", docs)
        play = text("docs/play/dungeon-run-leader.md")
        for needle in ("### Ledge hold", "`ledge`", "out of scope"):
            self.assertIn(needle, play.lower() if needle == "out of scope" else play)


class PlanColumn(unittest.TestCase):
    def test_migration_loader_policy_and_reload_equality(self):
        sql = text("forever/sql/world/2026_12_18_00_tortoisebots_step_ledge.sql")
        for needle in ("ADD COLUMN `ledge` varchar(64) DEFAULT NULL", "information_schema.COLUMNS"):
            self.assertIn(needle, sql)
        mgr = text("ai/playerbot/DungeonPlanMgr.cpp")
        for needle in ('WorldSchemaHasCompat("ai_dungeon_step", {"ledge"})', 'stepQuery += ", `ledge`";',
                       'if (haveLedge)\n                step.ledge = fields[20].GetString();',
                       'stepColumns += ", `ledge`";', '{"ai_dungeon_step", stepColumns}'):
            self.assertIn(needle, mgr)
        policy = text("ai/playerbot/DungeonPlanPolicy.h")
        for needle in ("ParsePlanLedgeText", "if (!step.ledge.empty())", "kPlanLedgeMinLengthYd"):
            self.assertIn(needle, policy)
        reload = body(text("ai/playerbot/DungeonPlanReloadPolicy.h"),
                      r"inline bool SamePlanStep\(const PlanStep& a, const PlanStep& b\)")
        self.assertIn("a.ledge == b.ledge", reload)


class ChaseOnlyWiring(unittest.TestCase):
    def test_policy_glue_and_host_read(self):
        policy = text("ai/playerbot/policy/combat/LedgeHoldPolicy.h")
        for symbol in ("kLedgeHoldTargetMarginYd", "struct LedgeHold", "LedgeHoldFromText",
                       "LedgeHoldSignedYd", "LedgeHoldBeyond", "LedgeHoldArmed", "LedgeHoldChaseBlocked"):
            self.assertIn(symbol, policy)
        for removed in ("keyOn", "LedgeHoldPointAllowed", "LedgeHoldRouteAllowed", "LedgeHoldDestinationHeld",
                        "LedgeHoldTargetHeld", "LedgeHoldRunLive"):
            self.assertNotIn(removed, policy)
        glue = body(text("forever/src/host/run/TbRun.cpp"),
                    r"bool LedgeHoldOfMember\(Player\* member, ai::LedgeHold& out\)")
        for needle in ("DungeonRun::Current(rec->run)", "rec->run.standLeashOn", "rec->run.standLeashStep",
                       "step->ledge.empty()", "IsPlayerLed(*rec)", "BotMgr::Instance().IsBot", "lead->IsInCombat()",
                       "member->IsInCombat()", "ai::LedgeHoldArmed(", "ai::LedgeHoldFromText(step->ledge",
                       "ai::InRunInstance(member->GetMapId(), member->GetInstanceId(), rec->run.plan->map, rec->instanceId)"):
            self.assertIn(needle, glue)
        for removed in ("LedgeHoldRunLive", "InCombatWithPet"):
            self.assertNotIn(removed, glue)

    def test_reach_use_useful_gap_and_tick_sites(self):
        header = text("ai/playerbot/strategy/actions/ReachTargetActions.h")
        impl = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        self.assertIn('#include "playerbot/LedgeHoldGlue.h"', header)
        move = body(header, r"virtual bool MoveIntoRange\(Unit\* target, float distance\)")
        self.assertLess(move.index("LedgeHoldReachHeld(ai, bot, target)"),
                        move.index("FightTetherReachHeld(ai, bot, target, range)"))
        execute = body(header, r"class ReachTargetAction : public MovementAction[\s\S]*?virtual bool Execute\(Event& event\) override")
        self.assertIn("!isFriend && LedgeHoldReachHeld(ai, bot, target)", execute)
        self.assertLess(execute.index("LedgeHoldReachHeld(ai, bot, target)"), execute.index("StepDownOffLedge(target)"))
        self.assertLess(execute.index("LedgeHoldReachHeld(ai, bot, target)"), execute.index("MoveNear(target, chaseDist)"))
        self.assertLess(execute.index("LedgeHoldReachHeld(ai, bot, target)"), execute.index("MoveIntoRange(target, chaseDist)"))
        for cls in ("ReachMeleeAction", "ReachSpellAction"):
            exe = body(header, rf"class {cls} : public ReachTargetAction[\s\S]*?bool Execute\(Event& event\) override")
            self.assertLess(exe.index("LedgeHoldReachHeld(ai, bot, GetTarget())"),
                            exe.index("FightTetherReachHeld(ai, bot, GetTarget()"))
            self.assertLess(exe.index("LedgeHoldReachHeld(ai, bot, GetTarget())"),
                            exe.index("StandPullLeashVerdict(ai, bot, GetTarget()"))
        melee = body(header, r"class ReachMeleeAction : public ReachTargetAction[\s\S]*?bool isUseful\(\) override")
        self.assertIn("LedgeHoldReachBlocked(ai, bot, target)", melee)
        spell = body(header, r"class ReachSpellAction : public ReachTargetAction[\s\S]*?bool isUseful\(\) override")
        self.assertIn("LedgeHoldReachBlocked(ai, bot, GetTarget())", spell)
        cast = body(header, r"class CastReachTargetSpellAction[\s\S]*?virtual bool isUseful\(\) override")
        self.assertLess(cast.index("LedgeHoldBeyondFor(ai, bot, GetTarget())"), cast.index('HasStrategy("stay"'))
        for sig in ("bool ai::LedgeHoldBeyondFor(", "bool ai::LedgeHoldReachBlocked(", "bool ai::LedgeHoldReachHeld(",
                    "void ai::LedgeHoldSupervise("):
            self.assertIn(sig, impl)
        blocked = body(impl, r"bool ai::LedgeHoldReachBlocked\(")
        self.assertIn("LedgeHoldBeyondFor(ai, bot, target)", blocked)
        self.assertIn("LedgeHoldChaseBlocked(true, RunnerLiquidWalkOutDue(bot, target))", blocked)
        emergency = body(impl, r"bool RunnerLiquidWalkOutDue\(")
        self.assertIn("AttackersValue::IsRunningMob(target)", emergency)
        self.assertIn("RunnerChaseNow(bot, target) == ai::RunnerChase::WalkOut", emergency)
        reach = body(impl, r"bool ai::LedgeHoldReachHeld\(")
        self.assertIn("if (!LedgeHoldReachBlocked(ai, bot, target))", reach)
        for needle in ("CHASE_MOTION_TYPE", "mm.Clear();", "mm.Clear(MOTION_SLOT_DEFAULT);", "mm.MoveIdle();", "return true;"):
            self.assertIn(needle, reach)
        self.assertIn("bot->StopMoving();", reach)
        self.assertLess(reach.index("mm.MoveIdle();"), reach.index("bot->StopMoving();"))
        beyond = body(impl, r"bool ai::LedgeHoldBeyondFor\(")
        self.assertIn("StandPullPlayerOrdered(ai, target)", beyond)
        supervise = body(impl, r"void ai::LedgeHoldSupervise\(")
        for needle in ("IsAlive()", "IsInWorld()", "CHASE_MOTION_TYPE", "sServerFacade.GetChaseTarget(bot)",
                       "LedgeHoldReachHeld(ai, bot, chaseTarget)"):
            self.assertIn(needle, supervise)
        warrior = text("ai/playerbot/strategy/warrior/WarriorGapCloser.cpp")
        self.assertIn('#include "playerbot/LedgeHoldGlue.h"', warrior)
        gap = body(warrior, r"WarriorGapCloser ai::DecideWarriorGapCloser\(")
        self.assertLess(gap.index('SeekMeetPrePlaceHoldsChase(ai, bot, unit, "gapclose")'),
                        gap.index("LedgeHoldBeyondFor(ai, bot, unit)"))
        self.assertNotIn("GetFirstCollisionPosition", gap)
        actions = text("ai/playerbot/strategy/warrior/WarriorActions.h")
        healer = body(actions, r"class CastInterceptOnEnemyHealerAction : public CastSpellOnEnemyHealerAction[\s\S]*?bool isUseful\(\) override")
        self.assertIn("LedgeHoldBeyondFor(ai, bot, GetTarget())", healer)
        snare = body(actions, r"class CastInterceptOnSnareTargetAction : public CastSnareSpellAction[\s\S]*?bool isUseful\(\) override")
        self.assertIn("LedgeHoldBeyondFor(ai, bot, GetTarget())", snare)
        orders = text("forever/src/host/TbOrders.cpp")
        self.assertIn('#include "playerbot/LedgeHoldGlue.h"', orders)
        tick = body(orders, r"void BeforeEngineTick\(")
        self.assertLess(tick.index("SuperviseFightTether(bot, ai, leashWalked)"),
                        tick.index("ai::LedgeHoldSupervise(ai, bot)"))
        through = body(orders, r"bool AttackThroughMark\(")
        self.assertIn('runIssued ? "tb run order" : "tb order"', through)
        run_attack = body(orders, r"bool RunAttackTarget\(")
        self.assertIn('AttackThroughMark(bot, ai, owner ? owner : bot, unit, "attack rti target", fromRun)', run_attack)
        self.assertIn('Event(o.fromRun ? "tb run focus" : "focus skull"', orders)
        attempt = body(orders, r"bool EngagePartyAttackerForLead\(")
        self.assertIn("MarkRunAttackTarget(ai, true, pick.unit->GetGUID());", attempt)

    def test_manual_pull_provenance_exempts_the_hold(self):
        pulls = text("ai/playerbot/strategy/actions/PullActions.cpp")
        request = body(pulls, r"bool PullRequestAction::Execute\(Event& event\)")
        for source in ('"tb order"', '"pull"', '"pullback"', '"pull rti"', '"pull back"'):
            self.assertIn(source, request)
        self.assertNotIn("tb run order", request)
        self.assertIn("strategy->NotePullPlayerOrdered(playerOrdered);", request)
        self.assertLess(request.index("NotePullPlayerOrdered"), request.index("strategy->RequestPull(target)"))
        strategy_h = text("ai/playerbot/strategy/generic/PullStrategy.h")
        self.assertIn("bool IsPullPlayerOrdered() const", strategy_h)
        self.assertIn("void NotePullPlayerOrdered(bool ordered)", strategy_h)
        strategy = text("ai/playerbot/strategy/generic/PullStrategy.cpp")
        ended = body(strategy, r"void PullStrategy::OnPullEnded\(\)")
        self.assertIn("pullPlayerOrdered = false;", ended)
        orders = text("forever/src/host/TbOrders.cpp")
        for verb in ("pull", "pullback"):
            branch = body(orders, rf'if \(o\.verb == "{verb}"\)')
            self.assertIn('Event(o.fromRun ? "tb run order" : "tb order"', branch)
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        order = body(reach, r"bool ai::StandPullPlayerOrdered\(PlayerbotAI\* ai, ObjectGuid const& target\)")
        self.assertIn("pull->IsPullPlayerOrdered()", order)
        self.assertIn("ai::StandPullPlayerPullOrder(", order)

    def test_initial_reach_keeps_the_order_distinction(self):
        attack = text("ai/playerbot/strategy/actions/AttackAction.cpp")
        fn = body(attack, r"bool AttackAction::Attack\(Player\* requester, Unit\* target, float maxDistance, bool acceptCurrentVictim, bool runIssued\)")
        dispatch = fn[fn.index("if (result && maxDistance > 0.0f)"):]
        self.assertIn('context->GetValue<ObjectGuid>("automated attack target")->Set(runIssued ? target->GetGUID() : ObjectGuid());', dispatch)
        self.assertIn('context->GetValue<ObjectGuid>("explicit attack target")->Set(target->GetGUID());', dispatch)
        self.assertLess(dispatch.index('"automated attack target"'), dispatch.index('"attack my target"'))
        self.assertLess(dispatch.index('"explicit attack target"'), dispatch.index('"attack my target"'))
        self.assertIn('context->GetValue<ObjectGuid>("automated attack target")->Set(previousAutomated);', dispatch)
        self.assertIn('context->GetValue<ObjectGuid>("explicit attack target")->Set(previousExplicit);', dispatch)
        rti = body(attack, r"bool AttackRTITargetAction::Execute\(")
        self.assertIn('event.getSource() == "tb run order"', rti)
        self.assertIn('event.getSource() == "tb run focus"', rti)
        self.assertIn("Attack(requester, unit, sPlayerbotAIConfig.reactDistance, true, runIssued)", rti)
        self.assertIn("Attack(requester, rtiTarget, sPlayerbotAIConfig.reactDistance, true, runIssued)", rti)

    def test_v1_movement_hooks_are_not_back(self):
        for rel in ("ai/playerbot/strategy/actions/MovementActions.cpp",
                    "ai/playerbot/strategy/values/DpsTargetValue.cpp",
                    "ai/playerbot/strategy/values/LastMovementValue.h"):
            body_text = text(rel)
            for symbol in ("LedgeHold", "ledgeExempt", "ledge-hold", "MOVE_FAIL_LEDGE_HOLD"):
                self.assertNotIn(symbol, body_text, f"{rel}: {symbol}")

    def test_cpp_tests_and_generated_headers(self):
        tests = text("tools/test_dungeon_run_policy.cpp")
        for name in ("TestLedgeHoldBeyondFarSide", "TestLedgeHoldOffWithoutLine", "TestLedgeHoldArmedRules",
                     "TestParsePlanLedgeCommaAndSpace", "TestLedgeHoldChaseBlockedByLiquidEscape"):
            self.assertIn(f"static void {name}()", tests)
            self.assertIn(f"{name}();", tests)
        reload_tests = text("tools/test_dungeon_plan_reload_policy.cpp")
        self.assertIn("static void TestReloadSeesLedge()", reload_tests)
        self.assertIn("TestReloadSeesLedge();", reload_tests)
        for tool in ("tools/gen_decision_capture.py", "tools/gen_run_policy_api.py"):
            r = subprocess.run([sys.executable, "-I", tool, "--check"], cwd=ROOT, capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)


if __name__ == "__main__":
    unittest.main()
