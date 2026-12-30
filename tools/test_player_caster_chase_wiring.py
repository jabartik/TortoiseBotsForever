#!/usr/bin/env python3
"""Wiring for the player-led dungeon chase guard."""

import math
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REACH = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
REACH_H = REACH.replace(".cpp", ".h")
GLUE = "ai/playerbot/LedgeHoldGlue.h"
VALUES = "ai/playerbot/strategy/values/"
FEED = "forever/src/host/TbHostBehaviourFeed.cpp"
AI = "ai/playerbot/PlayerbotAI.cpp"
POLICY = "runtime/IdleClearPolicy.h"
PLAYER = (3678.0, -3215.0)
TANK = (3688.1, -3212.7)
CASTER_STOP = (3663.8, -3194.0)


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


class PlayerChase(unittest.TestCase):
    def replay_hold(self, end, *, player=PLAYER, member_yd=25.0, wakes=False, boss=False, marked=False,
                    ordered=False, bot_led=False):
        # Feed the pack check's verdict to the chase decision without a dungeon instance.
        held = body(REACH, "bool ai::PlayerChaseHeld(")
        scope = body(REACH, "Player* ai::PlayerChaseLeader(")
        if ((boss and "IsBossUnit(target)" in held) or (marked and "PlayerChaseMarked(bot, target)" in held) or
                (ordered and "StandPullPlayerOrdered(ai, target)" in held) or
                (bot_led and "BotLedRunLeadOfParty(bot).IsEmpty()" in scope)):
            return False

        reach = float(re.search(r"kPlayerChaseHelpYd = ([\d.]+)f", read(REACH))[1])
        limit = float(re.search(r"kPlayerChaseLimitYd = ([\d.]+)f", read(POLICY))[1])
        if "if (PlayerChasePartyHit(ai, leader, target, fleeing))" in held or member_yd <= reach:
            return False
        end_yd = math.dist(player, end)
        if "if (rangedHit && endYd > kPlayerChaseLimitYd)" in held and end_yd > limit:
            return True
        return wakes and ("rangedHit || PlayerChaseChecksPacks(" in held or
                          end_yd > max(limit, math.dist(player, TANK)))

    def test_stratholme_wipe_holds_the_caster_and_picks_the_nearest_allowed_attacker(self):
        caster = CASTER_STOP, {"wakes": True}
        other = (3680.0, -3213.0), {"member_yd": 3.0}
        farther = (3686.0, -3210.0), {"member_yd": 5.0}
        self.assertTrue(self.replay_hold(caster[0], **caster[1]))
        allowed = [end for end, facts in (farther, caster, other) if not self.replay_hold(end, **facts)]
        self.assertEqual(min(allowed, key=lambda end: math.dist(PLAYER, end)), other[0])
        stand_in = body(REACH, "Unit* ai::PlayerChaseStandIn(")
        self.assertIn("leader->GetExactDist(other)", stand_in)
        self.assertIn("distance < nearest", stand_in)

    def test_a_sole_held_attacker_stays_selected_and_the_tank_can_shoot(self):
        self.assertTrue(self.replay_hold(CASTER_STOP, wakes=True))
        pick = body(VALUES + "TankTargetValue.cpp", "TankTargetValue::Calculate()")
        self.assertRegex(pick, r"if \(standIn\)\s*\{\s*unit = standIn;[^}]+\}[^}]+return unit;")
        wait = body(REACH, "bool ai::ReachTargetAction::WaitNearPlayer(")
        self.assertIn("canShoot = (lastEnemy || fleeing)", wait)
        self.assertNotIn("AttackStop()", wait)

    def test_range_and_sleeping_groups_each_hold_a_caster_walk(self):
        close_stop = (3678.0, -3197.0)
        self.assertFalse(self.replay_hold(close_stop))
        self.assertTrue(self.replay_hold(close_stop, wakes=True))
        self.assertTrue(self.replay_hold(CASTER_STOP))

    def test_melee_rescue_and_chase_exceptions_still_allow_the_walk(self):
        for facts in ({"member_yd": 8.0}, {"boss": True}, {"marked": True}, {"ordered": True}, {"bot_led": True}):
            with self.subTest(**facts):
                self.assertFalse(self.replay_hold(CASTER_STOP, wakes=True, **facts))

    def test_player_steps_forward_and_a_launched_walk_can_be_stopped(self):
        forward = (3674.0, -3207.0)
        self.assertTrue(self.replay_hold(CASTER_STOP))
        self.assertFalse(self.replay_hold(CASTER_STOP, player=forward))
        self.assertTrue(self.replay_hold(CASTER_STOP, player=forward, wakes=True))
        self.assertTrue(self.replay_hold((3662.8, -3175.1), player=forward))

    def test_recent_contact_uses_hit_outcomes_and_last_five_seconds(self):
        recent = body(AI, "Player* PlayerbotAI::RecentPlayerChaseVictim(")
        self.assertRegex(recent, r"WorldTimer::getMSTime\(\) - hit->second.second > 5000\b")
        outcome = body("forever/src/TbScripts.cpp", "void OnHitOutcome(")
        self.assertIn("tbhost::botai::NotePlayerChaseContact(attacker, victim,", outcome)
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

    def test_marks_and_attacks_within_eight_yards_override_a_chase_hold(self):
        held = body(REACH, "bool ai::PlayerChaseHeld(")
        self.assertIn("PlayerChaseMarked(bot, target)", held)
        self.assertIn("PlayerChasePartyHit(", held)
        self.assertIn("if (partyHit == PlayerChaseContact::InReach && !standingRanged)", held)
        self.assertIn("kPlayerChaseHelpYd = 8.0f", read(REACH))
        self.assertNotIn("PlayerCasterChaseCandidate", body(FEED, "void NotePlayerChaseContact("))

    def test_scope_and_exceptions_precede_the_idle_pack_read(self):
        scope = body(REACH, "Player* ai::PlayerChaseLeader(")
        self.assertIn("playerKeepClearOfIdle", scope)
        self.assertIn("IsNonRaidDungeon()", scope)
        self.assertIn("BotLedRunLeadOfParty(bot).IsEmpty()", scope)
        self.assertIn("PlayerDungeonRealPlayer(ai, bot, leaderOnly)", scope)
        self.assertIn("bool leaderOnly = true", read(GLUE).split("Player* PlayerChaseLeader(", 1)[1].split(";", 1)[0])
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
        for needle in ("IdlePackLegWakes(", "FormationPackSeen(", "end.x, end.y, end.z"):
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
        self.assertIn("NotePlayerChaseContact(attacker, victim, true)", body(FEED, "void NoteDamager("))
        party_hit = body(REACH, "PlayerChaseContact PlayerChasePartyHit(")
        self.assertIn("RecentPlayerChaseVictim(target)", party_hit)
        self.assertIn("target->GetExactDist(member) <= kPlayerChaseHelpYd", party_hit)


if __name__ == "__main__":
    unittest.main()
