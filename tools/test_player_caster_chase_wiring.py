#!/usr/bin/env python3
"""Wiring for the player-led dungeon caster chase guard."""

import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REACH = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
REACH_H = REACH.replace(".cpp", ".h")
VALUES = "ai/playerbot/strategy/values/"
FEED = "forever/src/host/TbHostBehaviourFeed.cpp"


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


class PlayerCasterChase(unittest.TestCase):
    def test_scope_and_exceptions_precede_the_idle_pack_read(self):
        scope = body(REACH, "Player* ai::PlayerCasterChaseLeader(")
        self.assertIn("playerKeepClearOfIdle", scope)
        self.assertIn("IsNonRaidDungeon()", scope)
        self.assertIn("BotLedRunLeadOfParty(bot).IsEmpty()", scope)
        self.assertIn("PlayerDungeonRealPlayer(ai, bot)", scope)
        held = body(REACH, "bool ai::PlayerCasterChaseHeld(")
        pack_read = held.index("PlayerCasterWalkWakes(")
        for exemption in ("IsBossUnit(target)", "PlayerCasterContact(target)", "StandPullPlayerOrdered(ai, target)",
                          "leader->GetVictim() == target", "kPlayerCasterChaseYd"):
            self.assertLess(held.index(exemption), pack_read)
        self.assertIn("kPlayerCasterChaseYd = 15.0f", read(REACH))
        self.assertIn("\nTortoiseBots.Player.KeepClearOfIdle = 0\n", read("forever/conf/tortoisebots.conf.dist"))

    def test_pack_check_reuses_the_cached_list_and_checks_the_way_and_destination(self):
        check = body(REACH, "bool PlayerCasterWalkWakes(")
        for needle in ("PlayerCasterIdlePacks(", "PackSafeSegmentClosest(", "FormationPackSeen(", "end.x, end.y, end.z"):
            self.assertIn(needle, check)
        self.assertNotIn("GetPathTo", check)
        self.assertNotIn("PathGenerator", check)
        self.assertIn("NearbyTargets(ai, true)", body(REACH, "PlayerCasterIdlePacks("))
        attackers = VALUES + "AttackersValue.cpp"
        self.assertIn("NearbyTargets(playerBot)", body(attackers, "void AttackersValue::AddTargetsOf(Player*"))
        self.assertIn("HasCachedValue() ? nearby->LazyGet()", body(attackers, "AttackersValue::NearbyTargets("))

    def test_tank_and_melee_retarget_and_ranged_can_keep_shooting(self):
        for value in ("TankTargetValue", "DpsTargetValue"):
            self.assertIn("PlayerCasterChaseStandIn(ai, bot, unit)", body(VALUES + value + ".cpp", value + "::Calculate()"))
        stand_in = body(REACH, "Unit* ai::PlayerCasterChaseStandIn(")
        self.assertIn('"possible attack targets"', stand_in)
        self.assertIn("PlayerCasterChaseHeld(ai, bot, other)", stand_in)
        self.assertIn("PlayerCasterChaseHeld(ai, bot, currentTarget)",
                      body("ai/playerbot/strategy/triggers/GenericTriggers.cpp", "bool TankAssistTrigger::IsActive()"))
        ranged = body(VALUES + "DpsTargetValue.cpp", "Unit* PlayerCasterRangedTarget(")
        for needle in ("IsRanged(bot)", "PlayerCasterChaseHeld(", "IsWithinLOSInMap("):
            self.assertIn(needle, ranged)

    def test_reach_and_gap_closers_share_the_guard(self):
        reach = body(REACH_H, "virtual bool ExecuteReach(Event& event)")
        self.assertLess(reach.index("PlayerCasterChaseHeld("), reach.index("MoveIntoRange("))
        self.assertIn("WaitForPlayerCaster(", reach)
        gap = body(REACH_H, "class CastReachTargetSpellAction")
        self.assertIn("PlayerCasterChaseHeld(", gap)
        wait = body(REACH, "bool ai::ReachTargetAction::WaitForPlayerCaster(")
        for needle in ('"attackers"', "GetSpellName()", "CanCastSpell(", "StandPullPointSees(", "launchGuard"):
            self.assertIn(needle, wait)

    def test_damage_feed_preserves_player_attacks_and_party_damage(self):
        feed = body(FEED, "void NotePlayerCasterContact(")
        for needle in ("attacker->ToPlayer()", "victim->ToPlayer()", "LiveGroupMembers(group)", "NotePlayerCasterContact("):
            self.assertIn(needle, feed)
        self.assertIn("NotePlayerCasterContact(attacker, victim)", body(FEED, "void NoteDamager("))
        follow = body(REACH, "Unit* ai::PlayerCasterPlayerTarget(")
        self.assertIn("leader->GetVictim(), ai->PlayerCasterPlayerAttack()", follow)
        self.assertIn("IsBossUnit(current)", follow)


if __name__ == "__main__":
    unittest.main()
