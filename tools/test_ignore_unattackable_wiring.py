#!/usr/bin/env python3
"""Wiring checks for TortoiseBots.Run.IgnoreUnattackable (off by default).

The behaviour is tested in C++ (tools/test_dungeon_run_policy.cpp TestWalkDropsCombatWithUnattackableOnly,
tools/test_survive_policy.cpp). This file pins the key and the glue around it: the reloadable tuning field and
loader read, the shipped default and docs, the walk's policy drop and recheck, the AI self-defence filter, and the
generated headers.

No compiler is needed: `python3 -m unittest tools/test_ignore_unattackable_wiring.py`
"""
import re
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.IgnoreUnattackable"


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
    raise AssertionError("unbalanced braces: " + signature)


class KeyIsReloadableAndDefaultsOff(unittest.TestCase):
    def test_tuning_field_defaults_off(self):
        tuning = text("runtime/DungeonRunTuning.h")
        self.assertIn("bool ignoreUnattackable = false;", tuning)
        self.assertIn("a.ignoreUnattackable == b.ignoreUnattackable", tuning)

    def test_loader_reads_the_key_with_the_default_off(self):
        loader = text("forever/src/host/run/TbRunTuning.cpp")
        self.assertIn(
            f'tuning.ignoreUnattackable = sConfigMgr->GetBoolDefault("{KEY}", defaults.ignoreUnattackable, true);',
            loader)

    def test_shipped_conf_default_is_zero(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 0$")
        block = conf[conf.rindex("#    TortoiseBots.Run.IgnoreUnattackable"):]
        self.assertIn(".reload config", block)
        self.assertIn("next tick", block)

    def test_docs_rows_present(self):
        docs = text("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `0` |", docs)
        self.assertIn("`IgnoreUnattackable`", text("docs/play/dungeon-run-leader.md"))


class PolicyWalkDrop(unittest.TestCase):
    def setUp(self):
        self.policy = text("runtime/DungeonRunPolicy.h")

    def test_walk_drop_is_keyed_and_never_drops_an_attackable_target(self):
        drop = function_body(self.policy, "inline void WalkUnattackableDropTick(")
        self.assertIn("if (!Tuning().ignoreUnattackable)", drop)
        self.assertIn("if (r.playerLed)", drop)
        self.assertNotIn("!Tuning().ignoreUnattackable || r.playerLed", drop)
        self.assertIn("ClearWalkCover(r);", drop)
        self.assertIn("UpdateWalkCover(r, order);", drop)
        self.assertIn("if (!waitForReturning)\n        QueueWalkUnattackableDrops(r, f);", drop)
        queue = function_body(self.policy, "inline void QueueWalkUnattackableDrops(")
        self.assertIn("!Tuning().ignoreUnattackable || r.state != State::Running || r.walkCover == Run::WalkCover::None", queue)
        self.assertIn("WalkUnattackableAllowed(r, f, m)", queue)
        self.assertIn("r.combatDroppedAt", queue)
        allowed = function_body(self.policy, "inline bool WalkUnattackableAllowed(")
        self.assertIn("r.walkCover == Run::WalkCover::Member && r.walkMembers.count(m.name) == 0", allowed)
        self.assertIn("UnattackableLetGoStep(r)", allowed)
        self.assertIn("EngagedPlanBossOrHold(r, f)", allowed)
        self.assertIn("PlanBossOrHoldEntry(r, u.entry)", allowed)
        self.assertIn("WalkUnattackableCombat(f, m)", allowed)
        combat = function_body(self.policy, "inline bool WalkUnattackableCombat(const Facts& f, const MemberFact& m)\n{")
        self.assertIn("m.attackablePartner", combat)
        self.assertIn("for (const UnitFact& u : m.engaged)", combat)
        self.assertIn("if (u.attackable)", combat)
        self.assertIn("for (const UnitFact& u : f.engagedUnits)", combat)
        self.assertIn("for (const UnitFact& u : f.partyAttackers)", combat)
        cover = function_body(self.policy, "inline void UpdateWalkCover(")
        self.assertIn("r.walkCover = Run::WalkCover::Party", cover)
        self.assertIn("r.walkBot.empty()", cover)
        self.assertIn("if (r.gatherMoveSent)", cover)
        self.assertNotIn("r.phase == Phase::Gather", cover)
        self.assertIn("for (auto const& entry : r.summonWalks)", cover)
        self.assertIn("HasActiveSummonWalk(r, entry.first)", cover)
        self.assertIn("if (!r.liquidExitOrder.empty() && r.liquidExitMs < kLiquidExitResendMs)", cover)
        self.assertIn('r.liquidExitOrder.compare(0, 5, "move ")', cover)
        self.assertIn("addNamed(WalkOrderBot(r.liquidExitOrder))", cover)
        self.assertIn("for (auto const& entry : r.routeReturn)", cover)
        self.assertIn("if (entry.second.sentMs)", cover)
        self.assertIn("r.walkMembers.insert(name)", cover)

    def test_tick_names_members_and_recheck_carries_them(self):
        tick = function_body(self.policy, "TB_RUN_FN std::string Tick(Run& r, const Facts& raw,")
        self.assertIn("WalkUnattackableDropTick(r, raw, order, waitForReturning);", tick)
        names = function_body(self.policy, "TB_RUN_FN std::vector<std::string> DropCombatNames(")
        self.assertIn("HeldByUnattackable(*member, &f, &r) || WalkUnattackableAllowed(r, f, *member);", names)

    def test_summon_walks_stay_active_through_unattackable_combat_with_key_on(self):
        update = function_body(self.policy, "inline void UpdateSummonWalks(")
        self.assertIn("Tuning().ignoreUnattackable && UnattackableLetGoStep(r)", update)
        self.assertIn("WalkUnattackableCombat(f, *m)", update)
        self.assertIn("if (f.anyInCombat && !heldByUnattackable)", update)
        self.assertIn("it->second.ms += dt;", update)
        self.assertIn("it = r.summonWalks.erase(it);", update)

    def test_player_led_finalizes_coverage_after_order_filtering(self):
        led = text("runtime/PlayerLedPolicy.h")
        outer = function_body(led, "inline std::string Tick(DungeonRun::Run& r, State& pl,")
        self.assertIn("if (a.read)", outer)
        self.assertIn("f.maxMemberYd = a.botsMaxYd;", outer)
        self.assertIn("std::string const order = TickOn(r, pl, f, a, dt, lines);", outer)
        self.assertIn("DungeonRun::FinalizePlayerLedWalkCover(r, f, order);", outer)
        final = function_body(self.policy, "TB_RUN_FN void FinalizePlayerLedWalkCover(")
        self.assertIn("UpdatePlayerLedWalkCover(r, f, order);", final)
        self.assertIn("QueueWalkUnattackableDrops(r, f);", final)
        api = text("runtime/DungeonRunApi.gen.h")
        self.assertIn("void FinalizePlayerLedWalkCover(Run& r, const Facts& f, const std::string& order);", api)
        update = function_body(self.policy, "inline void UpdatePlayerLedWalkCover(")
        self.assertIn("if (!Tuning().ignoreUnattackable || r.state != State::Running)", update)
        self.assertIn("order.compare(0, 5, \"move \")", update)
        self.assertIn("r.playerLedWalk = true", update)
        self.assertIn("if (!order.empty())", update)
        self.assertIn("if (any && f.maxMemberYd <= kGatherYd)", update)

    def test_policy_test_covers_the_rule(self):
        tests = text("tools/test_dungeon_run_policy.cpp")
        self.assertIn("TestWalkDropsCombatWithUnattackableOnly", tests)
        self.assertIn("TestWalkCoverRequiresSentMovementAndKeepsLiquidExit", tests)
        self.assertIn("WalkOrderMovesMember(\"walk Tanky 10.0 0.0 0.0\", \"Other\")", tests)
        led_tests = text("tools/test_player_led_policy.cpp")
        self.assertIn("TestPlayerLedWalkCoverNestedPlayerOrderAndRefusal", led_tests)

    def test_gather_move_marks_only_with_the_key_on(self):
        gather = function_body(self.policy, "inline void SendGather(")
        self.assertIn("r.gatherMoveSent = Tuning().ignoreUnattackable;", gather)
        big = function_body(self.policy, "inline bool BigPackWalkGate(")
        self.assertIn("r.gatherMoveSent = Tuning().ignoreUnattackable;", big)

    def test_player_orders_and_refusals_revoke_coverage(self):
        led = text("runtime/PlayerLedPolicy.h")
        note = function_body(led, "inline bool NotePlayerOrder(")
        self.assertIn("DungeonRun::ClearPlayerLedWalkCover(r);", note)
        refused = function_body(self.policy, "TB_RUN_FN void OrderRefused(")
        self.assertIn("RevokePlayerLedWalkRefused(r, order);", refused)
        revoke = function_body(self.policy, "inline void RevokePlayerLedWalkRefused(")
        self.assertIn('order.compare(0, 5, "move ") == 0 || order == "follow"', revoke)
        self.assertIn("ClearPlayerLedWalkCover(r);", revoke)
        self.assertIn("r.walkMembers.erase(bot);", revoke)


class SelfDefenceFilterWired(unittest.TestCase):
    def test_recent_damage_does_not_engage_an_idle_run_boss(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        recent = function_body(ai, "Unit* PlayerbotAI::RecentHostileDamager()")
        self.assertIn("IdleRunBoss(bot, unit)", recent)
        self.assertLess(recent.index("IdleRunBoss(bot, unit)"), recent.index("return unit;"))
        direct = function_body(ai, "bool PlayerbotAI::WasRecentlyDamagedBy(Unit* unit)")
        self.assertIn("return !IdleRunBoss(bot, unit);", direct)
        idle = function_body(ai, "bool IdleRunBoss(Player* bot, Unit* unit)")
        self.assertIn("unit->GetVictim()", idle)
        self.assertIn("unit->IsInCombat()", idle)
        self.assertIn("IsInRunningDungeonRun(bot)", idle)
        self.assertIn("PlanStepKind::Boss", idle)

    def test_pure_helper_and_its_test(self):
        survive = text("ai/playerbot/SurvivePolicy.h")
        self.assertIn("inline bool SelfDefenceTargetAllowed(", survive)
        self.assertIn("SelfDefenceTargetAllowed", text("tools/test_survive_policy.cpp"))

    def test_ai_uses_the_key_and_active_walk_query(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        self.assertIn('#include "../../runtime/DungeonRunTuning.h"', ai)
        helper = function_body(ai, "bool PlayerbotAI::WalkIgnoresUnattackable(Unit* target)")
        self.assertIn("if (!TortoiseBots::DungeonRun::Tuning().ignoreUnattackable)", helper)
        self.assertIn("if (!TortoiseBots::BotCommands::IsInRunWalk(bot))", helper)
        self.assertIn("return !ai::SelfDefenceTargetAllowed(true, true, bot->IsValidAttackTarget(target));", helper)
        self.assertLess(helper.index("Tuning().ignoreUnattackable"),
                        helper.index("IsInRunWalk(bot)"))
        self.assertLess(helper.index("IsInRunWalk(bot)"), helper.index("IsValidAttackTarget(target)"))
        target = function_body(ai, "Unit* PlayerbotAI::SelfDefenceTarget()")
        self.assertGreaterEqual(target.count("WalkIgnoresUnattackable("), 2)
        recent = function_body(ai, "Unit* PlayerbotAI::RecentHostileDamager()")
        self.assertIn("WalkIgnoresUnattackable(unit)", recent)

    def test_combat_start_and_attacker_list_use_the_same_filter(self):
        trigger = text("ai/playerbot/strategy/triggers/BotStateTriggers.cpp")
        start = function_body(trigger, "bool CombatStartTrigger::IsActive()")
        self.assertIn("!ai->WalkIgnoresUnattackable(attacker)", start)
        attackers = text("ai/playerbot/strategy/values/AttackersValue.cpp")
        valid = function_body(attackers, "bool AttackersValue::IsValid(")
        self.assertIn("viewerAi && viewerAi->WalkIgnoresUnattackable(target)", valid)
        self.assertLess(valid.index("WalkIgnoresUnattackable(target)"), valid.index("bool const selfDefence"))

    def test_active_walk_query_is_wired(self):
        query = text("runtime/CommandedGroupQuery.h")
        self.assertIn("bool IsInRunWalk(Player* bot);", query)
        shim = text("forever/src/host/TbHostOwnership.cpp")
        self.assertIn("return run::BotInRunWalk(bot);", shim)
        hooks = text("forever/src/host/run/TbRunHooks.h")
        self.assertIn("bool BotInRunWalk(Player* bot);", hooks)
        run = text("forever/src/host/run/TbRun.cpp")
        body = function_body(run, "bool BotInRunWalk(Player* bot)")
        self.assertIn("!bot->IsInWorld()", body)
        self.assertIn("ai::InRunInstance(bot->GetMapId(), bot->GetInstanceId(), rec->run.plan->map, rec->instanceId)", body)
        self.assertIn("WalkCover::Party", body)
        self.assertIn("WalkCover::Member", body)
        self.assertIn("walkMembers.count(bot->GetName())", body)
        drop = function_body(run, "void ApplyCombatDrops(")
        self.assertIn('GetValue<std::list<ObjectGuid>>("attackers", 1)->Reset();', drop)
        self.assertIn('GetValue<bool>("has attackers")->Reset();', drop)
        self.assertIn("playerled::RosterOwnsBot(playerLed", drop)
        self.assertIn("rec.bound.count(bot->GetGUID())", drop)
        pure = text("forever/src/host/run/TbRunPlayerLedPure.h")
        self.assertIn("inline bool RosterOwnsBot(bool playerLed, bool isLeader, bool bound)", pure)
        self.assertIn("RosterOwnsBot", text("forever/tools/test_run_playerled.cpp"))

    def test_tuning_flag_is_captured_and_replayed(self):
        codec = text("runtime/DecisionCaptureCodec.h")
        self.assertIn('ignoreUnattackable', codec)
        replay = text("tools/DecisionReplay.h")
        self.assertIn('TuneBool(tune, "ignoreUnattackable"', replay)
        self.assertIn("upgrade-pre-walk", text("tools/test_decision_replay.cpp"))

    def test_host_veto_scans_all_controlled_units(self):
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn('#include "host/TbGridHelpers.h"', facts)
        veto = function_body(facts, "bool ControlledUnitsHaveAttackablePartner(")
        self.assertIn("TortoiseBots::units::ForEachControlledUnit(bot", veto)
        self.assertIn("controlled == pet", veto)
        self.assertIn("controlled->getAttackers()", veto)
        self.assertIn("controlled->GetVictim()", veto)
        self.assertIn("controlled->GetCombatManager().GetPvECombatRefs()", veto)
        self.assertIn("budget.Take()", veto)
        self.assertIn("bot->IsValidAttackTarget(unit)", veto)
        engaged = function_body(facts, "void ReadEngaged(Ctx& c, Facts& f)")
        self.assertIn("ControlledUnitsHaveAttackablePartner(*c.rec, bot, pet, budget, attackablePartner)", engaged)
        self.assertIn("DungeonRun::Tuning().ignoreUnattackable", engaged)


class GeneratedHeadersAreCurrent(unittest.TestCase):
    def test_decision_capture_header_is_current(self):
        r = subprocess.run([sys.executable, "tools/gen_decision_capture.py", "--check"], cwd=ROOT,
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)

    def test_run_policy_api_header_is_current(self):
        r = subprocess.run([sys.executable, "tools/gen_run_policy_api.py", "--check"], cwd=ROOT,
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)


if __name__ == "__main__":
    unittest.main()
