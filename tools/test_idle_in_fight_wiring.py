#!/usr/bin/env python3
"""Idle-pack rule, filtered tank fallback and clocks in the host glue (#1265, review fix round).

Reads the real call sites in the host glue (ReachTargetActions.cpp, DpsTargetValue.cpp, TbRun.cpp/TbRunPlan.h) and the
pure policy headers; the pure rules are exercised by tools/test_stand_pull_idle_pack_policy.cpp,
tools/test_melee_tank_fallback_policy.cpp, tools/test_run_recall_policy.cpp and tools/test_dungeon_run_policy.cpp.

Run: python3 -m unittest tools.test_idle_in_fight_wiring
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def body(text, start, end="\n}\n"):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class IdleInFightWiring(unittest.TestCase):
    def test_the_own_walk_rule_is_the_one_glue_call(self):
        reach = read("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        policy = read("ai/playerbot/policy/combat/StandPullLeashPolicy.h")
        helper = body(reach, "bool StandPullWalkEntersIdlePackRead(")
        # The bot's own hitting spot and the whole route it really walks (navmesh path, hit spot the last point, straight
        # segment only with no path); every idle unit of the possible-targets-no-los read but the target itself; the 1.5 yd margin.
        self.assertIn("ai::StandPullMeleeHitSpot(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),", helper)
        self.assertIn("from.GetPathTo(to, bot)", helper)
        self.assertIn("points.push_back(hit);", helper)
        self.assertIn('GetValue<std::list<ObjectGuid>>("possible targets no los")', helper)
        self.assertIn("if (guid == target->GetGUID())", helper)
        self.assertIn("ai::StandPullSupportWalkPassesIdlePack(points.data(), points.size(), packs[p],", helper)
        self.assertIn("*packGuid = guids[p];", helper)
        self.assertIn("ai::kStandPullIdlePackRouteMarginYd", helper)
        self.assertIn("kStandPullIdlePackRouteMarginYd = 1.5f", policy)
        self.assertIn("float const radius = pack.radius + extraYd;",
                      body(policy, "inline bool StandPullSupportWalkPassesIdlePack("))
        # The real calls: tank reach, melee reach, the ranking read and the release-chase supervision.
        tank = body(reach, "ai::StandPullReach StandPullTankHeld(", "\n}\n")
        self.assertLess(tank.index("facts.idlePackWalkEnters = StandPullWalkEntersIdlePackRead(ai, bot, target, sPlayerbotAIConfig.meleeDistance, nullptr,"),
                        tank.index("ai::StandPullTankReach(leash, facts, wx, wy, wz)"))
        self.assertIn("facts.idlePackWalkEnters = StandPullWalkEntersIdlePackRead(ai, bot, target, sPlayerbotAIConfig.meleeDistance, nullptr,", tank)
        self.assertIn("&routeBlocker);", tank)
        self.assertIn("if (facts.idlePackWalkEnters || !facts.targetNearIdlePack)", tank)
        self.assertIn("facts.reachYd = sPlayerbotAIConfig.meleeDistance;", tank)
        member = body(reach, "int ai::StandPullLeashVerdict(", "\n}\n")
        self.assertLess(member.index("facts.idlePackWalkEnters = StandPullWalkEntersIdlePackRead(ai, bot, target, reachYd, &facts.targetNearIdlePack, &packGuid)"),
                        member.index("StandPullReachOnFloor(bot, leash, facts, wx, wy, wz)"))
        self.assertIn("ai::StandPullReach const tankVerdict = StandPullTankHeld(ai, bot, target, leash, facts, wx, wy, wz, &tankPack);", member)
        self.assertIn("if (tankVerdict == ai::StandPullReach::Hold)", member)
        holds = body(reach, "bool ai::StandPullLeashHoldsTarget(", "\n}\n")
        self.assertIn("facts.idlePackWalkEnters = StandPullWalkEntersIdlePackRead(ai, bot, target, sPlayerbotAIConfig.meleeDistance,", holds)
        self.assertIn("ai::StandPullReach const tankVerdict = StandPullTankReach(leash, facts);", holds)
        self.assertIn("if (tankVerdict == StandPullReach::EdgeMove)", holds)
        self.assertIn("facts.idlePackWalkEnters = StandPullWalkEntersIdlePackRead(ai, bot, target, reachYd, &facts.targetNearIdlePack);", holds)
        sup = body(reach, "bool ai::StandPullLeashSupervise(")
        self.assertIn("StandPullWalkEntersIdlePackRead(ai, bot, chased, sPlayerbotAIConfig.meleeDistance)", sup)
        # The policy holds only on that fact, without a time limit or the old at-tank blanket release.
        self.assertNotIn("kStandPullIdlePackHoldMs", policy)
        self.assertNotIn("targetNearIdlePackMs", policy)
        self.assertNotIn("targetAtTank", policy)
        self.assertNotIn("StandPullIdlePackHoldElapsedMs", reach)
        self.assertNotIn("StandPullTargetAtTank", reach)
        melee_hold = body(policy, "inline bool StandPullMeleeIdlePackHold(")
        self.assertIn("return r.melee && r.idlePackWalkEnters;", melee_hold)
        tank_hold = body(policy, "inline bool StandPullTankIdlePackHold(")
        self.assertIn("return r.idlePackWalkEnters;", tank_hold)
        suspend = body(policy, "inline StandPullReach StandPullLeashReach(", "\n    }\n")
        self.assertIn("l.suspendedByRelease && r.melee && r.idlePackWalkEnters", suspend)
        # The stall report keeps the target-spot read (it names the idle unit for the run's tick) separate from the own-walk hold.
        self.assertIn("facts.targetNearIdlePack = StandPullTargetNearIdlePackRead(ai, bot, target, meleeRange, &blocker);", tank)
        self.assertIn("if (!l.on || (!r.targetNearIdlePack && !r.idlePackWalkEnters))",
                      body(policy, "inline bool StandPullHoldStallsPull("))
        route = body(read("forever/src/host/run/TbRun.cpp"), "bool StandPullBlockerRouteEnters(")
        self.assertIn("from.GetPathTo(to, tank)", route)
        self.assertIn("ai::StandPullHoldPackStill(qualifies, fromBlocker, wake, tank->GetMeleeRange(target))",
                      body(read("forever/src/host/run/TbRun.cpp"), "bool StandPullBlockerStill("))
        self.assertIn("return qualifies && StandPullBlockerRouteEnters(tank, target, creature, wake);",
                      body(read("forever/src/host/run/TbRun.cpp"), "bool StandPullBlockerStill("))

    def test_both_measured_cases_are_in_the_policy_test(self):
        test = read("tools/test_stand_pull_idle_pack_policy.cpp")
        # Scholomance x1: fight point 250,132, Adept 257.1,134.8, rogue 250,143.1, sleeper 240,148 -> released.
        for part in ("250.0f", "132.0f", "257.1f", "134.8f", "143.1f", "240.0f", "148.0f",
                     "CHECK(ai::StandPullLeashReach(l, rogue, wx, wy, wz) == ai::StandPullReach::Free);",
                     "CHECK(ai::StandPullTankReach(l, tank) == ai::StandPullReach::Free);"):
            self.assertIn(part, test)
        # Sunken Temple st-r11b: stand -486,-62, High Priest -459.898,-77.784, group 7's 19 yd ranges -> held at 5 s and 60 s.
        for part in ("-486.0f", "-459.898f", "-77.784f", "-457.172f", "5000u, 60000u",
                     "CHECK(ai::StandPullTankReach(l, tank) == ai::StandPullReach::Hold);",
                     "CHECK(ai::StandPullLeashReach(l, rogue, wx, wy, wz) == ai::StandPullReach::Hold);"):
            self.assertIn(part, test)
        # The old line-62 hiding assertion (melee reach != Hold at the bounded time) is now an exact EdgeMove expectation.
        self.assertNotIn("!= ai::StandPullReach::Hold", test)
        self.assertIn("CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::EdgeMove);", test)
        # The file's own example (idle unit 18 yd off the stand, 16.5 yd range, target 9 yd out on the line) stays held.
        self.assertIn("CHECK(ai::StandPullLeashReach(l, rogue, wx, wy, wz) == ai::StandPullReach::Hold);", test)
        # And the tank/rogue ST case at 30.5 yd with flee / on a member at 60 s is held with no time limit.
        self.assertIn("target.fleeing = true;", test)

    def test_the_tank_enemy_fallback_runs_through_every_filter(self):
        dps = read("ai/playerbot/strategy/values/DpsTargetValue.cpp")
        policy = read("ai/playerbot/policy/combat/MeleeTankFallbackPolicy.h")
        fallback = body(dps, "// A melee damage dealer whose own target cannot be reached or seen for more than about 5 s takes the enemy the tank")
        # Own target stuck includes the idle-pack hold (the stand leash heading) and the clock is per bot + target + run key.
        self.assertIn("ai::StandPullLeashHoldsTarget(ai, bot, own, sPlayerbotAIConfig.meleeDistance, true, leash,", fallback)
        self.assertLess(fallback.index("StandPullLeashHoldsTarget("), fallback.index("ai::MeleeTakesTankTarget(fallback)"))
        # Every filter is asked on the tank enemy; no return precedes the allowed check.
        allowed = fallback[fallback.index("fallback.tankTargetAllowed ="):fallback.index("fallback.tankTargetIsOwn")]
        for flt in ("ccProbe.IsCcTarget(tankEnemy)", "SkipsCrowdControlledTarget(ai, tankEnemy)",
                    "IsWastedDpsTarget(ai, tankEnemy)", "HeldDpsTarget(ai, bot, tankEnemy)",
                    "RunnerNotPicked(ai, bot, tankEnemy)", "KillWakesPack(ai, bot, tankEnemy)",
                    "LinkedDeathHoldsMember(linkedScan.param, linkedScan.members"):
            self.assertIn(flt, allowed)
        self.assertNotIn("return tankEnemy;", fallback[:fallback.index("fallback.tankTargetAllowed =")])
        self.assertIn("if (ai::MeleeTakesTankTarget(fallback))\n            return pick(tankEnemy, targetchange::TargetPick::Tank);", fallback)
        self.assertIn("f.tankTargetAllowed &&", policy)
        # Player control first: the boss plan, explicit order and raid icon return before the fallback, so a player's mark
        # or kill order is never overridden by the tank's enemy; and the normal filtered tank pick is kept right below.
        self.assertLess(dps.index("if (Unit* planned = TortoiseBots::bossplan::PickKill(ai, bot).unit)"),
                        dps.index("ai::MeleeTakesTankTarget(fallback)"))
        self.assertLess(dps.index("if (Unit* explicitTarget = GetExplicitAttackTarget())"),
                        dps.index("ai::MeleeTakesTankTarget(fallback)"))
        self.assertLess(dps.index("if (rti && !(rtiIsSkull && skullDefers)"), dps.index("ai::MeleeTakesTankTarget(fallback)"))
        self.assertLess(dps.index("ai::MeleeTakesTankTarget(fallback)"), dps.index("if (!tankTargetRead)\n        tankTarget = GetGroupTankTarget(ai);"))
        # The clock is keyed by target and the run/step/pass key; reset on fight end, target change, step and wipe.
        self.assertIn("!own || !stuck || !bot->IsInCombat()", fallback)
        self.assertIn("stuckTarget != own->GetGUID() || stuckFightKey != fightKey", fallback)
        self.assertIn("TortoiseBots::run::RunClockOfMember(bot, fightKey);", fallback)
        self.assertIn("stuckFightKey = 0;", fallback)
        self.assertIn("stuckSinceMs = nowMs;", fallback)
        # The host key changes with the step, the step pass (a wipe return) and the run.
        run = read("forever/src/host/run/TbRun.cpp")
        clock = body(run, "bool RunClockOfMember(Player* member, std::uint64_t& key)", "\n}\n")
        self.assertIn("rec->run.step", clock)
        self.assertIn("rec->run.stepPass", clock)
        self.assertIn("rec->runId", clock)
        self.assertIn("bool RunClockOfMember(Player* member, std::uint64_t& key);", read("forever/src/host/run/TbRunPlan.h"))

    def test_the_recall_cast_is_remembered_by_cast_id_and_the_healer_chain_stays(self):
        run = body(read("ai/playerbot/strategy/triggers/GenericTriggers.cpp"), "bool RunRecallTrigger::IsActive()")
        policy = read("ai/playerbot/policy/combat/RunRecallPolicy.h")
        # Damage dealers wait at most the running cast: the cast's own id, not a time (a pushback keeps it, a chained cast does not).
        self.assertIn("cast->m_castId", run)
        self.assertNotIn("recallCastUntilMs", run)
        self.assertNotIn("GetTimer()", run)
        self.assertIn("if (recallCastId.IsEmpty())", run)
        self.assertIn("else if (castId != recallCastId)", run)
        self.assertIn("recallCastId = ObjectGuid();", run)
        self.assertIn("recallCastSpent = false;", run)
        # A healer's heal/resurrect chain is never cut while somebody is under 60 % (dead counts as 0 %).
        self.assertIn("f.healer = PlayerbotAI::IsHeal(bot);", run)
        self.assertIn("f.healNeeded = f.healer && RecallPartyMemberUnderPct(bot, 60.0f);", run)
        helper = body(read("ai/playerbot/strategy/triggers/GenericTriggers.cpp"), "static bool RecallPartyMemberUnderPct(")
        self.assertIn("member->GetInstanceId() != bot->GetInstanceId()", helper)
        self.assertIn("!sServerFacade.IsAlive(member) || member->GetHealthPct() < pct", helper)
        self.assertIn("if (f.healer && f.healNeeded)\n        return false;", policy)
        self.assertIn("return !f.casting || f.castElapsed;", policy)


if __name__ == "__main__":
    unittest.main()
