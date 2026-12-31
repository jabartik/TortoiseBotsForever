#!/usr/bin/env python3
"""Wiring checks for TortoiseBots.Run.HoldClearOfIdle: the released stand fight stays clear of idle packs.

Pure rules: tools/test_idle_clear_policy.cpp. This file pins the two places that act on them (the start of a reach, the
tank's enemy in reach), the way out, the key and the raid exclusion.

    python3 -m unittest tools/test_idle_clear_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.HoldClearOfIdle"
RUNNING_KEY = "TortoiseBots.Run.HoldClearRunningChase"
REACH = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
ORDERS = "forever/src/host/TbOrders.cpp"


def text(rel):
    return (ROOT / rel).read_text()


def body(rel, head):
    src = text(rel)
    start = src.index(head)
    i = src.index("{", start + len(head) - 1)
    depth = 0
    for j in range(i, len(src)):
        depth += (src[j] == "{") - (src[j] == "}")
        if depth == 0:
            return src[i:j + 1]
    raise AssertionError("unbalanced braces after " + head)


class IdleClearWiring(unittest.TestCase):
    def test_the_key_ships_on_and_is_documented(self):
        self.assertRegex(text("forever/conf/tortoisebots.conf.dist"), rf"(?m)^{re.escape(KEY)} = 1$")
        self.assertIn(f"| `{KEY}` | `1` |", text("docs/server/configuration.md"))
        self.assertIn(f'holdClearOfIdle = sConfigMgr->GetBoolDefault("{KEY}", true, true);', text("forever/src/host/run/TbRunTuning.cpp"))
        self.assertIn("bool holdClearOfIdle = true;", text("runtime/DungeonRunTuning.h"))

    def test_the_key_off_returns_before_any_run_is_read(self):
        read = body("forever/src/host/run/TbRun.cpp", "bool IdleClearOfMember(Player* member,")
        self.assertLess(read.index("!tuning::HoldClearOfIdleOn()"), read.index("RunOfBot(member)"))
        rule = body(REACH, "bool ai::IdleClearReachHeld(")
        self.assertLess(rule.index("TortoiseBots::run::IdleClearOfMember("), rule.index("GetAiObjectContext()"))
        due = body(REACH, "bool ai::IdleClearEngageDue(")
        self.assertLess(due.index("TortoiseBots::run::IdleClearOfMember("), due.index("GetVictim()"))

    def test_the_rule_is_the_runs_after_the_release_and_off_in_raids(self):
        tick = body("runtime/DungeonRunPolicy.h", "inline void StandTankHoldTick(")
        self.assertIn("r.standIdleClear = Tuning().holdClearOfIdle && !f.raid.on;", tick)
        now = body("runtime/DungeonRunPolicy.h", "TB_RUN_FN bool StandIdleClearNow(const Run& r)")
        self.assertIn("r.standIdleClear && r.standHoldReleased && r.standHoldStep == r.step", now)

    def test_the_start_check_does_not_stop_motion(self):
        actions = text("ai/playerbot/strategy/actions/ReachTargetActions.h")
        self.assertIn("if (!isFriend && IdleClearReachHeld(ai, bot, target,", actions)
        self.assertIn("IdleClearReachStopYd(range, inLos, sPlayerbotAIConfig.contactDistance), false, true)", actions)
        self.assertLess(actions.index("IdleClearReachHeld(ai, bot, target,"),
                        actions.index("MoveIntoRange(target, chaseDist)"))
        # A cast already in range and sight returns before the rule: no walk, no hold.
        self.assertLess(actions.index("ownSideStep == OwnSideReachStep::Stop : inLos && inRange"),
                        actions.index("IdleClearReachHeld(ai, bot, target,"))
        rule = body(REACH, "bool ai::IdleClearReachHeld(")
        for needle in ("IdleClearRoleHeld(", "ai::IdleClearWalkEnd(", "ai::IdleClearEndHeld(end, packs",
                       "IdleClearHurtsHealer(bot, target)", "StandPullPlayerOrdered(ai, target)",
                       "ai::FormationPackSeen(bot, end.x, end.y, end.z, pack)"):
            self.assertIn(needle, rule)
        # A running walk is left alone: the rule ends no motion.
        for banned in ("StopMoving", "MoveIdle", "Clear()"):
            self.assertNotIn(banned, rule)
        for untouched in ("bool ai::LedgeHoldReachHeld(", "void ai::LedgeHoldNet(PlayerbotAI* ai, Player* bot)",
                          "void ai::LedgeHoldSupervise("):
            self.assertNotIn("IdleClear", body(REACH, untouched))

    def test_running_chase_off_has_no_movement_order_event_or_log(self):
        self.assertRegex(text("forever/conf/tortoisebots.conf.dist"), rf"(?m)^{re.escape(RUNNING_KEY)} = 0$")
        self.assertIn(f"| `{RUNNING_KEY}` | `0` |", text("docs/server/configuration.md"))
        supervise = body(ORDERS, "void SuperviseIdleClearRunningChase(")
        self.assertRegex(supervise, r"^\{\s+if \(!.*HoldClearRunningChaseOn\(\).*\n\s+return;")
        self.assertLess(supervise.index("IdleClearOfMember("), supervise.index("GetAiObjectContext()"))
        self.assertLess(supervise.index("GetAiObjectContext()"), supervise.index("GetChaseTarget(bot)"))
        for banned in ("MovePoint", "MoveTo", "Engage", "SetTarget", "GetVictim()", "Log", "Event"):
            self.assertNotIn(banned, supervise)
        start = body(REACH, "bool ai::IdleClearReachHeld(")
        self.assertLess(start.index("HoldClearRunningChaseOn()"), start.index("IdleClearChaseRetryPending("))

    def test_running_chase_checks_the_chased_unit_and_visible_end(self):
        tick = body(ORDERS, "void BeforeEngineTick(")
        self.assertEqual(tick.count("SuperviseIdleClearRunningChase(bot, ai);"), 1)
        supervise = body(ORDERS, "void SuperviseIdleClearRunningChase(")
        order = [supervise.index(n) for n in ("HoldClearRunningChaseOn()", "IdleClearOfMember(", "IdleClearChaseLookDue(",
                 "CHASE_MOTION_TYPE", "GetChaseTarget(bot)", "IsWithinMeleeRange(chased)",
                 "StandPullPlayerOrdered(ai, chased)", "IdleClearEndHeld(end, packs", "IdleClearChaseStopped(",
                 "bot->StopMoving()")]
        self.assertEqual(order, sorted(order))
        self.assertIn("ai::FormationPackSeen(bot, end.x, end.y, end.z, pack)", supervise)
        self.assertIn("FinalDestination()", supervise)
        self.assertIn("run::IdleClearChaseVictimOf(bot, chased)", supervise)
        victim = body("forever/src/host/run/TbRun.cpp", "ai::IdleClearChaseVictim IdleClearChaseVictimOf(")
        self.assertIn("target->GetVictim()", victim)
        self.assertIn("victim == bot", victim)
        self.assertIn("victim->GetCharmerOrOwnerPlayerOrPlayerItself()", victim)
        self.assertIn("bot->IsInSameRaidWith(owner)", victim)
        self.assertNotIn("IsHeal", victim)
        self.assertIn("run.fight == fight && run.stall.off", supervise)
        start = body(REACH, "bool ai::IdleClearReachHeld(")
        self.assertIn("IdleClearChaseRetryFor(TortoiseBots::run::IdleClearChaseVictimOf(bot, target)", start)
        self.assertLess(start.index("IdleClearChaseRetry::Allow"), start.index("IdleClearEndHeld(end, packs"))
        self.assertIn("checkChaseRetry && retry == IdleClearChaseRetry::Hold", start)
        self.assertIn("sPlayerbotAIConfig.contactDistance), false, true)", text(REACH.replace(".cpp", ".h")))
        due = body(REACH, "bool ai::IdleClearEngageDue(")
        self.assertLess(due.index("HoldClearRunningChaseOn()"), due.index("IdleClearChaseRetryPending("))
        self.assertLess(due.index("IdleClearChaseRetryPending("), due.index("return true;"))

    def test_the_way_out_is_kept_once_a_fight_on_the_lead(self):
        rule = body(REACH, "bool ai::IdleClearReachHeld(")
        self.assertIn("GetAI(lead)", rule)
        order = [rule.index(n) for n in ("run.fight != fight", "run.stall.off", "IdleClearPartyInReach(ai, bot, restRule, health)",
                                         "ai::IdleClearStallTick(run.stall, inReach, health,")]
        self.assertEqual(order, sorted(order))

    def test_the_tank_takes_an_enemy_in_reach(self):
        supervise = body(ORDERS, "void SuperviseIdleClear(Player* bot, PlayerbotAI* ai)")
        order = [supervise.index(n) for n in ("ai::IdleClearEngageDue(", "PickPartyAttackersForLead(",
                                              "bot->IsWithinMeleeRange(pick.unit)", "EngagePartyAttackerForLead(")]
        self.assertEqual(order, sorted(order))
        self.assertIn("SuperviseIdleClear(bot, ai);", body(ORDERS, "void BeforeEngineTick("))

    def test_the_climb_rule_is_next_to_the_reach_and_all_its_callers_get_it(self):
        rule = body(REACH, "bool ai::IdleClearReachHeld(")
        # Asked before the idle-pack rule and before the rest-only gate: reach melee, reach spell, Charge, Intercept,
        # Feral Charge and the pet's attack all come through here.
        self.assertLess(rule.index("IdleClearClimbReachHeld(ai, bot, target)"),
                        rule.index("IdleClearOfMember("))
        self.assertLess(rule.index("IdleClearClimbReachHeld(ai, bot, target)"),
                        rule.index("restOnly && !restRule"))
        climb = body(REACH, "bool ai::IdleClearClimbReachHeld(")
        self.assertLess(climb.index("ClearOfIdleStepsOn(bot)"), climb.index("GetAiObjectContext()"))
        for needle in ("IdleClearTargetFightsParty(bot, target)", "IdleClearClimbElapsedMs(run.climb",
                       "BotLedRunLead(bot)", "GetAI(lead)", "automated attack target",
                       "ai::StandPullPlayerOrdered(ai, target)", "IdleClearHurtsHealer(bot, target)",
                       "IdleClearRouteYd(bot, target)", "IdleClearClimbHeld(true, ordered, hurtsHealer, fightsParty,",
                       'IdleStepRefusedLog(bot, "reach climb")'):
            self.assertIn(needle, climb)
        self.assertLess(climb.index("IdleClearClimbHeld(true, ordered, hurtsHealer, fightsParty,"),
                        climb.index('IdleStepRefusedLog(bot, "reach climb")'))
        route = body(REACH, "float IdleClearRouteYd(")
        self.assertIn("GetPathTo(to, bot)", route)
        # The time clock lives on the lead bot's memory, keyed by target and party.
        clock = body(REACH, "bool ai::IdleClearClimbReachHeld(")
        self.assertGreater(clock.index("GetAI(lead)"), clock.index("BotLedRunLead(bot)"))
        self.assertIn("run.climb", clock)
        self.assertIn("TortoiseBots::guid::Key(group->GetGUID())", clock)
        self.assertIn("TortoiseBots::guid::Key(target->GetGUID())", clock)

    def test_a_formation_place_walk_in_a_fight_asks_walk_wakes_idle_pack(self):
        guard = body(REACH, "bool ai::FormationWalkGuardOn(")
        self.assertIn("ClearOfIdleStepsOn(bot)", guard)
        self.assertIn("bot->IsInCombat()", guard)
        # The party's fight counts, not only his own: a caster without a target yet walks while the tank fights.
        self.assertIn("for (Player* member : LiveGroupMembers(group))", guard)
        self.assertIn("member->IsInCombat())", guard)
        refused = body(REACH, "bool ai::FormationWalkRefused(")
        self.assertLess(refused.index("FormationWalkGuardOn(ai, bot)"), refused.index("CollisionIdlePacksRead("))
        for needle in ("CollisionIdlePacksRead(ai, bot, packs)", "WalkWakesIdlePack(bot, WorldPosition(bot),",
                       "MoveOutCollisionSearchDue(memory.wakeRetrySet, memory.wakeRetryMs, nowMs)",
                       "memory.wakeRetrySet = true;", "memory.wakeRetryMs = nowMs;",
                       'IdleStepRefusedLog(bot, "formation station")'):
            self.assertIn(needle, refused)
        # The station's own walk, the follow's formation walk, the follow rescues and a player's follow shortcut.
        station = body("ai/playerbot/strategy/actions/FollowActions.cpp", "bool FormationStationAction::Execute(")
        self.assertLess(station.index("FormationWalkRefused(ai, bot, memory.slotX"),
                        station.index("MoveTo(memory.slotMap"))
        follow = body("ai/playerbot/strategy/actions/MovementActions.cpp", "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        self.assertIn("StandLeashFollowDestination(target, bot, distance, angle, slotX, slotY, slotZ)", follow)
        self.assertLess(follow.index("FormationWalkRefused(ai, bot, slotX, slotY, slotZ)"),
                        follow.index("GuardedFollow(target, distance, angle)"))
        rescues = body("ai/playerbot/strategy/actions/FollowActions.cpp", "bool FollowAction::RescueStalledDungeonFollow(")
        self.assertRegex(rescues, r"auto const refused = \[&\]\(WorldPosition const& point\)\s*\{\s*"
                                  r"if \(!ai::FormationWalkRefused\(ai, bot, point\.x, point\.y, point\.z\)\)\s*return false;")
        # Both walks of the rescue ask before they start: the swim leg and the walk to the follow place.
        self.assertRegex(rescues, r"if \(refused\(end\)\)\s*return true;\s*"
                                  r"if \(auto const swim = TrySwimLeg\(end, \"move_follow\", false, playerFollow\)\)")
        self.assertLess(rescues.index("if (doorHeld || refused(destination))"), rescues.index("moved = MoveTo2(destination,"))
        self.assertEqual(rescues.count("TrySwimLeg("), 1)
        self.assertEqual(rescues.count("MoveTo2("), 1)
        holds = body("ai/playerbot/strategy/actions/FollowActions.cpp", "bool FollowAction::FollowHoldingBeforePacks(")
        # This walk stops before packs by itself; a refusal here would park a healer far behind.
        self.assertNotIn("FormationWalkRefused(", holds)
        shortcut = body("ai/playerbot/strategy/actions/ChatShortcutActions.cpp", "bool FollowChatShortcutAction::Execute(")
        self.assertLess(shortcut.index("FormationWalkRefused(ai, bot, loc.x"),
                        shortcut.index("MoveTo(loc.mapId"))
        # A player's follow order refused for a sleeping pack is answered, not dropped in silence.
        refusedOrder = shortcut[shortcut.index("FormationWalkRefused(ai, bot, loc.x"):shortcut.index("MoveTo(loc.mapId")]
        # Only to a player who typed the word: a run's or the host's follow was no order of his.
        self.assertIn('if (announce && event.GetOwner() && source != "tb order" && source != "host summon")', refusedOrder)
        self.assertIn("I cannot come yet, the way would wake enemies.", refusedOrder)
        # `.bot follow` gets the same reason: the refusal is noted for the order queue.
        self.assertIn("ai->NoteFollowWalkRefused();", refusedOrder)
        follow = body(ORDERS, 'if (o.verb == "follow")')
        self.assertIn('ai->TakeFollowWalkRefused() ? "fail:follow-wakes" : "fail:follow"', follow)
        # In a fight the station reads no replacement place: a waking place or way leaves the bot where it stands.
        trigger = text("ai/playerbot/strategy/triggers/RangeTriggers.h")
        self.assertRegex(trigger, r"if \(allowed && ai::FormationWalkGuardOn\(ai, bot\)\)\s*"
                                  r"return FormationSlotRead::Clear;")


if __name__ == "__main__":
    unittest.main()
