#!/usr/bin/env python3
"""Wiring for the player-led dungeon chase guard."""

import math
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REACH = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
REACH_H = REACH.replace(".cpp", ".h")
VALUES = "ai/playerbot/strategy/values/"
FEED = "forever/src/host/TbHostBehaviourFeed.cpp"
AI = "ai/playerbot/PlayerbotAI.cpp"
POLICY = "runtime/IdleClearPolicy.h"
MOVEMENT = "ai/playerbot/strategy/actions/MovementActions.cpp"
MELEE_STRATEGY = "ai/playerbot/strategy/generic/MeleeCombatStrategy.cpp"
STRATEGY = "ai/playerbot/strategy/"


def read(file):
    return (ROOT / file).read_text()


def body(file, signature):
    source = read(file)
    start = source.index("{", source.index(signature))
    depth = 0
    for index in range(start, len(source)):
        depth += (source[index] == "{") - (source[index] == "}")
        if not depth:
            return source[start:index + 1]
    raise AssertionError(f"Unclosed body for {signature}")


class PlayerMeleeIdle(unittest.TestCase):
    def test_scholomance_melee_reach_and_flank(self):
        self.assertTrue("bool ai::PlayerMeleeReachHeld(" in read(REACH), "missing the melee reach guard")
        reach = body(REACH, "bool ai::PlayerMeleeReachHeld(")
        tank_yards = float(re.search(r"member->GetExactDist\(target\) <= ([\d.]+)f", reach)[1])
        rogue = (263.5, 104.0, 110.0)
        tank = (260.4, 104.0, 110.0)
        target = (249.6, 103.3, 110.0)
        idle = (249.3, 118.0, 110.0)
        flank_from = (259.0, 106.1, 110.0)
        flank_end = (256.5, 106.1, 110.0)
        # Use a visible 15-yard waking range for the test. The trace records positions, not the computed range.
        wake_yards = 15.0
        self.assertGreater(math.dist(rogue, idle), wake_yards)
        self.assertLess(math.dist(target, idle), wake_yards)
        self.assertGreater(math.dist(target, tank), tank_yards)
        self.assertEqual(tank_yards, 8.0)
        self.assertLessEqual(math.dist((252.4, 104.0, 110.0), tank), tank_yards)
        self.assertGreater(math.dist(flank_from, idle), wake_yards)
        self.assertLess(math.dist(flank_end, idle), wake_yards)

    def test_rear_flank_opens_the_existing_check_only_for_grounded_player_melee(self):
        flank = body(MOVEMENT, "bool RearFlankAction::Execute(")
        self.assertIn("idleSteps = runIdleSteps || ai::PlayerMeleeIdleGuardOn(ai, bot, target)", flank)
        self.assertLess(flank.index("PlayerMeleeIdleGuardOn("), flank.index("CollisionIdlePacksRead("))
        self.assertEqual(flank.count("WalkWakesIdlePack("), 2)
        scope = body(REACH, "bool ai::PlayerMeleeIdleGuardOn(")
        # The rogue was in the combat engine while its combat flag was clear.
        self.assertIn("bot->IsInCombat() || ai->IsStateActive(BotState::BOT_STATE_COMBAT)", scope)
        for condition in ("playerKeepClearOfIdle", "IsNonRaidDungeon()", "!group->isRaidGroup()",
                          "group->GetMembersCount() <= 5", "!PlayerbotAI::IsTank(bot)", "!ai->IsRanged(bot)",
                          "!PlayerbotAI::IsHeal(bot)", "!InWaterForApproach(bot)", "!InWaterForApproach(target)",
                          "GroundDropLeader(ai, bot)", "BotLedRunLeadOfParty(bot).IsEmpty()"):
            self.assertIn(condition, scope)
        leader = body(MOVEMENT, "static Player* GroundWalkLeader(")
        self.assertIn("group->GetLeaderGUID()", leader)
        self.assertIn("ai->IsRealPlayer(player)", leader)
        self.assertIn("RunRoleOf(bot) != ai::OwnerRunRole::BotLed", leader)

    def test_melee_reach_holds_without_entering_movement_or_recording_a_failure(self):
        source = read(REACH_H).split("class ReachMeleeAction", 1)[1].split("class ReachSpellAction", 1)[0]
        self.assertIn("return ReachTargetAction::isUseful() && !PlayerMeleeReachHeld(ai, bot, target);", source)
        reach = body(REACH, "bool ai::PlayerMeleeReachHeld(")
        walk = "return PlayerChaseWalkWakes("
        for condition in ("PlayerMeleeIdleGuardOn(ai, bot, target, tank)", "target->GetVictim() == bot",
                          "RecentPlayerChaseVictim(target) == bot", "PlayerbotAI::IsTank(member)",
                          "member->GetExactDist(target)"):
            self.assertLess(reach.index(condition), reach.index(walk))
        for move in ("WaitNearPlayer(", "MoveTo(", "StopMoving(", "NoteGroundReachRefused("):
            self.assertNotIn(move, reach)
        self.assertIn("PlayerChaseLegWakes(bot, start, end, pack)", body(REACH, "bool PlayerChaseWalkWakes("))

    def test_running_melee_reach_stops_its_own_unsafe_route_inside_twenty_yards(self):
        leader, tank, bot = (0, 0), (2, 0), (3, 0)
        first_target, moved_target = (8, 0), (18, 0)
        stop, idle, wake = (13, 0), (19, 0), 7
        self.assertLessEqual(math.dist(first_target, tank), 8)
        self.assertGreater(math.dist(moved_target, tank), 8)
        self.assertLess(math.dist(stop, leader), 20)
        self.assertGreater(math.dist(bot, idle), wake)
        self.assertLess(math.dist(stop, idle), wake)

        supervise = body(REACH, "void ai::PlayerChaseSupervise(")
        self.assertRegex(supervise, r"PlayerMeleeReachHeld\(ai, bot, target, route\)\)\s+"
                                    r"return ai->StopMoving\(false, target->GetGUID\(\)\);")
        self.assertIn("meleeChase == bot->GetMotionMaster()->GetCurrentMovementGenerator()", supervise)
        self.assertIn("meleeReachSplineId == bot->movespline->GetId()", supervise)
        self.assertIn("FightTetherRemainingRoute(bot)", supervise)
        self.assertIn("playerChaseWait.meleeChase =", body(MOVEMENT, "bool MovementAction::GuardedChase("))
        self.assertIn('wait.meleeReachSplineId = moved && !water && getName() == "reach melee"',
                      body(REACH_H, "bool Execute(Event& event) final"))

    def test_rear_flank_and_both_set_behind_destinations_check_idle_packs(self):
        bot, idle, wake = (4, 0), (-7, 0), 9
        self.assertGreater(math.dist(bot, idle), wake)
        for end in ((-1.25, 2.17), (-1.25, -2.17), (-4, 0), (0, 1)):
            self.assertLess(math.dist(end, idle), wake)

        strategy = body(MELEE_STRATEGY, "void SetBehindCombatStrategy::InitCombatTriggers(")
        self.assertIn('new NextAction("rear flank", ACTION_HIGH + 1)', strategy)
        self.assertIn('new NextAction("set behind", ACTION_HIGH)', strategy)
        flank = body(MOVEMENT, "bool RearFlankAction::Execute(")
        self.assertIn("if (leftBad && rightBad)", flank)
        behind = body(MOVEMENT, "bool SetBehindTargetAction::Execute(")
        self.assertRegex(behind, r"idleSteps = .* \|\| ai::PlayerMeleeIdleGuardOn\(ai, bot, target\)")
        first, fallback = behind.split("if (!moved && !isLos)")
        for step in (first, fallback):
            self.assertLess(step.index("idleSteps && ai::WalkWakesIdlePack("), step.index("moved = MoveTo("))
            self.assertIn("return refuseWake();", step)

    def test_melee_approach_checks_the_near_side_of_a_stationary_caster(self):
        bot, tank, caster, pack = (0, 0), (2, 0), (12, 0), (18, 0)
        wake, melee = 8, 5
        stop = (caster[0] - melee, 0)
        self.assertGreater(math.dist(tank, caster), 8)
        self.assertLess(math.dist(caster, pack), wake)
        self.assertGreater(math.dist(stop, pack), wake)
        self.assertLess(math.dist(bot, stop), math.dist(bot, caster))

        reach = body(REACH, "bool ai::PlayerMeleeReachHeld(")
        self.assertIn("IdleClearWalkEnd(start, ChasePoint(target),", reach)
        self.assertIn("bot->GetMeleeRange(target) : 0.0f", reach)
        self.assertIn("bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS)", reach)
        self.assertIn("GetPathStepFrom(WorldPosition(bot), bot)", reach)
        self.assertIn("PlayerChaseWalkWakes(ai, bot, target, start, end,", reach)

    def test_stationary_caster_dispatches_near_side_through_repeated_supervision(self):
        caster, pack, wake = 12.0, 18.0, 8.0
        rear, near = caster + 4.0, caster - 5.0
        chase = body(MOVEMENT, "bool MovementAction::ChaseNearTarget(")
        before_dispatch = chase.split("if (!GuardedChase(", 1)[0]
        checks_route = "launchGuard(botPosition.toPointsArray(path))" in before_dispatch
        position = 0.0
        destination = None
        dispatched = []
        for _ in range(5):
            if destination is None:
                destination = near if checks_route and pack - rear <= wake else rear
                dispatched.append(destination)
            if pack - destination <= wake:
                destination = None
            else:
                position = min(destination, position + 2.0)
        self.assertEqual(dispatched, [near])
        self.assertEqual(position, near)
        entry = body(MOVEMENT, "bool MovementAction::ChaseTo(")
        self.assertRegex(entry, r"sServerFacade.GetChaseTarget\(bot\) != chased\) &&\s+"
                                r"ChaseNearTarget\(chased, kBehindMeleeChaseDistance")
        self.assertRegex(entry, r"stopRearChase\(\);\s+distance = 0\.0f;\s+angle = 0\.0f;\s+behind = false;")
        self.assertIn("FightTetherRemainingRoute(bot)", body(REACH, "void ai::PlayerChaseSupervise("))
        self.assertIn("mm.MoveChase(target);", body("forever/src/host/TbActionHelpers.h", "inline void MoveChaseCompat("))


class PlayerTankOpeningIdle(unittest.TestCase):
    def test_opening_tank_checks_taunt_walks_and_charge_at_fifteen_yards(self):
        tank, target, sleeper = 0, 15, 16
        self.assertLess(target - tank, 20)
        self.assertLess(sleeper - (target - 5), 7)
        cast = body(STRATEGY + "actions/GenericSpellActions.cpp", "NextAction** CastSpellAction::getPrerequisites(")
        self.assertIn("reachAction + \"::\" + qualifiersStr", cast)
        self.assertIn('class CastGrowlAction : public CastSpellAction', read(STRATEGY + "druid/DruidActions.h"))
        self.assertIn('class CastTauntOnAttackerAction : public CastSnareSpellAction',
                      read(STRATEGY + "warrior/WarriorActions.h"))
        reach = body(REACH_H, "bool Execute(Event& event) final")
        self.assertIn("PlayerMeleeIdleGuardOn(ai, bot, target, true)", reach)
        self.assertLess(reach.index("launchGuard ="), reach.index("ExecuteReach(event)"))
        self.assertIn("PlayerMeleeReachHeld(ai, bot, target, WorldPosition(bot).fromPointsArray(path))", reach)
        self.assertIn("ai->PlayerChaseIdlePacks().empty()", reach)
        self.assertNotIn("PlayerMeleeReachHeld", cast)
        held = body(REACH, "bool ai::PlayerChaseHeld(")
        gap_hold = "PlayerMeleeReachHeld(ai, bot, target, {}, true)"
        self.assertIn(gap_hold, held)
        self.assertLess(held.index(gap_hold), held.index("PlayerChasePartyHit("))
        self.assertIn("target->GetNearPoint(bot, end.x, end.y, end.z, CONTACT_DISTANCE",
                      body(REACH, "bool ai::PlayerMeleeReachHeld("))
        for file, name in ((REACH_H, "class CastReachTargetSpellAction"),
                           (STRATEGY + "warrior/WarriorActions.h", "class CastWarriorGapCloserAction")):
            self.assertRegex(body(file, name), r"PlayerChaseHeld\(ai, bot, (?:target|GetTarget\(\)), 0\.0f\)")

    def test_interrupted_reach_releases_only_its_own_clock_at_opening_cutoff(self):
        stopped_at, cutoff, travel_remaining = 5900, 6000, 2100
        self.assertGreater(stopped_at + travel_remaining, cutoff)
        supervise = body(REACH, "void ai::PlayerChaseSupervise(")
        self.assertIn("StopMoving(false, target->GetGUID())", supervise)
        clock = body(AI, "void PlayerbotAI::StopMoving(")
        self.assertIn("arrivalTarget_ == reachTarget && arrivalSleepSerial_ == sleepSerial && !isWaiting", clock)
        self.assertIn("ClearActionClock()", clock)

    def test_partial_balcony_path_checks_landing_and_leaves_airborne_drop_running(self):
        balcony, edge, landing, sleeper = (228, 11, 89), (228, 8, 89), (228, 3, 85), (228, 0, 85)
        self.assertGreater(math.dist(balcony, sleeper), 7)
        self.assertGreater(math.dist(edge, sleeper), 7)
        self.assertLess(math.dist(landing, sleeper), 7)
        drop = body(MOVEMENT, "bool MovementAction::StepDownOffLedge(")
        self.assertIn("!launchGuard(legs)", drop)
        self.assertLess(drop.index("!launchGuard(legs)"), drop.index("init.MovebyPath(legs)"))
        supervise = body(REACH, "void ai::PlayerChaseSupervise(")
        self.assertLess(supervise.index("gapDropSpline == bot->movespline->GetId()"), supervise.index("StopMoving(false,"))

    def test_scholomance_balcony_pull_holds_the_tank_on_an_unsafe_walk(self):
        # Use the balcony height and the reported point below it. The other positions are a test layout.
        leader, tank, target = (228, 12, 89), (228, 11, 89), (228, -4, 85)
        landing, idle, wake = (228, 3, 85), (228, 0, 85), 7
        self.assertGreater(math.dist(tank, idle), wake)
        self.assertLess(math.dist(landing, idle), wake)
        self.assertGreater(math.dist(tank, target), 8)
        self.assertGreater(math.dist(leader, target), 8)

        reach = body(REACH, "bool ai::PlayerMeleeReachHeld(")
        self.assertIn("bool const tank = PlayerbotAI::IsTank(bot)", reach)
        self.assertIn("PlayerMeleeIdleGuardOn(ai, bot, target, tank)", reach)
        self.assertIn("member == bot || bot->GetGroup()->IsLeader(member->GetGUID())", reach)
        self.assertRegex(reach, r"IsTank\(member\)\) &&\s+member->GetExactDist\(target\) <= 8\.0f")
        self.assertIn("return PlayerChaseWalkWakes(", reach)
        self.assertIn("PlayerMeleeReachHeld(ai, bot, target, route)", body(REACH, "void ai::PlayerChaseSupervise("))
        self.assertIn("bool includeTank = false", read(MOVEMENT.replace(".cpp", ".h")))

    def test_a_melee_attack_on_any_party_member_releases_the_tank(self):
        reach = body(REACH, "bool ai::PlayerMeleeReachHeld(")
        member_loop = reach.split("for (Player* member : LiveGroupMembers(bot->GetGroup()))", 1)[-1]
        self.assertRegex(member_loop, r"if \(tank\)\s+for \(Unit\* attacker : member->getAttackers\(\)\)")
        self.assertRegex(member_loop, r"attacker->HasUnitState\(UNIT_STATE_MELEE_ATTACKING\) && "
                                      r"attacker->IsWithinMeleeRange\(member\)\)\s+return false;")

    def test_standing_caster_releases_the_tank_six_seconds_after_the_opening_hit(self):
        scope = body(REACH, "bool ai::PlayerMeleeIdleGuardOn(")
        self.assertIn("ai->PlayerPullTarget() == target", scope)
        cutoff = int(re.search(r"ai->PlayerPullAgeMs\(\) < (\d+)", scope)[1])
        self.assertEqual(cutoff, 6000)
        self.assertIn("WorldTimer::getMSTime() - playerPullStartedMs_", body(AI.replace(".cpp", ".h"),
                                                                              "uint32 PlayerPullAgeMs() const"))
        opening = body(AI, "void PlayerbotAI::NotePlayerPull(")
        self.assertLess(opening.index("playerPullTarget_ == target->GetGUID()"), opening.index("playerPullStartedMs_ ="))

    def test_clear_walk_keeps_the_existing_tank_arrival_and_swing(self):
        reach = body(REACH, "bool ai::PlayerMeleeReachHeld(")
        self.assertIn("PlayerMeleeIdleGuardOn(ai, bot, target, tank)", reach)
        self.assertNotIn("return true;", reach)
        self.assertRegex(reach, r"return PlayerChaseWalkWakes\([^;]+;\s*\}$")
        walk = body(REACH, "bool PlayerChaseWalkWakes(")
        self.assertRegex(walk, r"return false;\s*\}$")
        swing = body(AI, "void PlayerbotAI::StartPlayerPullSwing()")
        self.assertIn("attack.AttackAction::Execute(event)", swing)
        self.assertNotIn("PlayerMeleeReachHeld(", swing)


class PlayerChase(unittest.TestCase):
    def test_recent_contact_uses_hit_outcomes_and_last_five_seconds(self):
        recent = body(AI, "Player* PlayerbotAI::RecentPlayerChaseVictim(")
        self.assertRegex(recent, r"WorldTimer::getMSTime\(\) - hit->second.second > 5000\b")
        outcome = body("forever/src/TbScripts.cpp", "void OnHitOutcome(")
        self.assertIn("tbhost::botai::NotePlayerChaseContact(attacker, victim)", outcome)
        self.assertNotRegex(outcome, r"if \([^\n]*\bdamage\b")
        self.assertIn("playerKeepClearOfIdle", body(FEED, "void NotePlayerChaseContact("))

    def test_idle_pack_snapshot_is_shared_for_each_bots_update(self):
        self.assertTrue("PlayerbotAI::PlayerChaseIdlePacks()" in read(REACH), "missing per-bot pack cache")
        cache = body(REACH, "PlayerbotAI::PlayerChaseIdlePacks()")
        self.assertLess(cache.index("playerChasePackTick == UpdateTick()"), cache.index("NearbyTargets("))
        self.assertIn("playerChasePackTick = UpdateTick()", cache)
        self.assertIn("++aiUpdateTick", body(AI, "void PlayerbotAI::UpdateAI("))
        self.assertIn("ai->PlayerChaseIdlePacks()", body(REACH, "bool PlayerChaseWalkWakes("))
        wait = body(REACH, "bool ai::ReachTargetAction::WaitNearPlayer(")
        self.assertIn("auto const& packs = ai->PlayerChaseIdlePacks()", wait)

    def test_scholomance_runner_and_melee_use_the_same_twenty_yard_boundary(self):
        policy = read(POLICY)
        limit = float(re.search(r"kPlayerChaseLimitYd = ([\d.]+)f", policy)[1])
        return_limit = float(re.search(r"kPlayerRunnerReturnYd = ([\d.]+)f", policy)[1])
        # The trace records the healer near the player, but has no frame for the player.
        nearby = (230.6, 47.0, 115.7)
        departure = (231.6, 39.7, 115.7)
        chased = (229.6, 17.8, 115.8)
        far_tank = (229.5, 14.3, 115.7)
        self.assertLess(math.dist(nearby, departure), return_limit)
        self.assertGreater(math.dist(nearby, chased) - 5.0, limit)
        self.assertGreater(math.dist(nearby, far_tank), math.dist(nearby, chased))
        held = body(REACH, "bool ai::PlayerChaseHeld(")
        self.assertNotIn("PlayerCasterChaseCandidate", held)
        self.assertIn("UnitIsFleeing(target)", held)
        self.assertIn("HoldPlayerRunner(", held)
        self.assertIn("PlayerChaseChecksPacks(", held)
        self.assertIn("endYd > kPlayerChaseLimitYd && endYd > botYd", policy)
        self.assertIn("targetYd > kPlayerRunnerReturnYd && (held || (fleeing && endYd > kPlayerChaseLimitYd))", policy)

    def test_running_chase_reads_the_launched_route_and_never_paths_twice(self):
        supervise = body(REACH, "void ai::PlayerChaseSupervise(")
        self.assertIn("FightTetherRemainingRoute(bot)", supervise)
        self.assertIn("PlayerChaseHeld(", supervise)
        self.assertIn("StopMoving()", supervise)
        self.assertNotIn("GetPathTo", supervise)

    def test_marks_and_current_party_damage_override_a_chase_hold(self):
        held = body(REACH, "bool ai::PlayerChaseHeld(")
        self.assertIn("PlayerChaseMarked(bot, target)", held)
        self.assertIn("PlayerChasePartyHit(", held)
        self.assertIn("kPlayerChaseHelpYd = 30.0f", read(REACH))
        self.assertNotIn("PlayerCasterChaseCandidate", body(FEED, "void NotePlayerChaseContact("))

    def test_scope_and_exceptions_precede_the_idle_pack_read(self):
        scope = body(REACH, "Player* ai::PlayerChaseLeader(")
        self.assertIn("playerKeepClearOfIdle", scope)
        self.assertIn("IsNonRaidDungeon()", scope)
        self.assertIn("BotLedRunLeadOfParty(bot).IsEmpty()", scope)
        self.assertIn("PlayerDungeonRealPlayer(ai, bot)", scope)
        held = body(REACH, "bool ai::PlayerChaseHeld(")
        pack_read = held.index("PlayerChaseWalkWakes(")
        for exemption in ("IsBossUnit(target)", "PlayerChasePartyHit(", "StandPullPlayerOrdered(ai, target)",
                          "PlayerChaseMarked(bot, target)", "PlayerChaseChecksPacks("):
            self.assertLess(held.index(exemption), pack_read)
        key = "TortoiseBots.Player.KeepClearOfIdle"
        self.assertIn(f"\n{key} = 1\n", read("forever/conf/tortoisebots.conf.dist"))
        self.assertIn(f'flag("{key}", true)', read("forever/src/host/TbLiveKeys.cpp"))
        self.assertIn("bool playerKeepClearOfIdle = true;", read("forever/src/host/TbLiveKeys.h"))

    def test_pack_check_reuses_the_cached_list_and_checks_the_way_and_destination(self):
        check = body(REACH, "bool PlayerChaseWalkWakes(")
        for needle in ("PlayerChaseIdlePacks(", "PlayerChaseLegWakes(", "WorldPosition const& step"):
            self.assertIn(needle, check)
        leg = body(REACH, "bool PlayerChaseLegWakes(")
        for needle in ("PackSafeSegmentClosest(", "FormationPackSeen(", "end.x, end.y, end.z"):
            self.assertIn(needle, leg)
        self.assertNotIn("GetPathTo", check)
        self.assertNotIn("PathGenerator", check)
        self.assertIn("NearbyTargets(this, true)", body(REACH, "PlayerbotAI::PlayerChaseIdlePacks()"))
        attackers = VALUES + "AttackersValue.cpp"
        self.assertIn("NearbyTargets(playerBot)", body(attackers, "void AttackersValue::AddTargetsOf(Player*"))
        self.assertIn("HasCachedValue() ? nearby->LazyGet()", body(attackers, "AttackersValue::NearbyTargets("))

    def test_tank_and_melee_retarget_and_ranged_can_keep_shooting(self):
        for value in ("TankTargetValue", "DpsTargetValue"):
            calculate = body(VALUES + value + ".cpp", value + "::Calculate()")
            self.assertIn("PlayerChaseStandIn(ai, bot, unit)", calculate)
            self.assertIn("PlayerChaseReturnedRunner(ai, bot)", calculate)
        stand_in = body(REACH, "Unit* ai::PlayerChaseStandIn(")
        self.assertIn('"attackers"', stand_in)
        self.assertIn("PlayerChaseHeld(ai, bot, other)", stand_in)
        self.assertIn("PlayerChaseHeld(ai, bot, currentTarget)",
                      body("ai/playerbot/strategy/triggers/GenericTriggers.cpp", "bool TankAssistTrigger::IsActive()"))
        ranged = body(VALUES + "DpsTargetValue.cpp", "Unit* PlayerChaseRangedTarget(")
        for needle in ("IsRanged(bot)", "PlayerChaseHeld(", "IsWithinLOSInMap(", "IsRunningMob(target)"):
            self.assertIn(needle, ranged)

    def test_reach_and_gap_closers_share_the_guard(self):
        reach = body(REACH_H, "virtual bool ExecuteReach(Event& event)")
        self.assertLess(reach.index("PlayerChaseHeld("), reach.index("MoveIntoRange("))
        self.assertIn("WaitNearPlayer(", reach)
        gap = body(REACH_H, "class CastReachTargetSpellAction")
        self.assertIn("PlayerChaseHeld(ai, bot, GetTarget(), 0.0f)", gap)
        wait = body(REACH, "bool ai::ReachTargetAction::WaitNearPlayer(")
        for needle in ('"attackers"', "GetSpellName()", "PickRunnerSlow(", "StandPullPointSees(", "launchGuard"):
            self.assertIn(needle, wait)

    def test_damage_feed_records_the_party_member_hit_by_each_enemy(self):
        feed = body(FEED, "void NotePlayerChaseContact(")
        for needle in ("victim->ToPlayer()", "LiveGroupMembers(group)", "PlayerChaseCandidate(attacker)",
                       "NotePlayerChaseHit(attacker->GetGUID(), member->GetGUID())"):
            self.assertIn(needle, feed)
        self.assertIn("NotePlayerChaseContact(attacker, victim)", body(FEED, "void NoteDamager("))
        party_hit = body(REACH, "bool PlayerChasePartyHit(")
        self.assertIn("RecentPlayerChaseVictim(target)", party_hit)
        self.assertIn("leader->GetExactDist(member) <= kPlayerChaseHelpYd", party_hit)


if __name__ == "__main__":
    unittest.main()
