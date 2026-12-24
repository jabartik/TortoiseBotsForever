"""A ranged damage dealer walks until he sees his target, and a tank stays on a kill-first boss that is on him.

The rules and their cases are in tools/test_heal_sight_walk.cpp and tools/test_attacker_of_non_tank_policy.cpp; these
pins prove the host code asks them.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
AI = ROOT / "ai/playerbot"
REACH_H = (AI / "strategy/actions/ReachTargetActions.h").read_text()
REACH_CPP = (AI / "strategy/actions/ReachTargetActions.cpp").read_text()
TARGETS = (AI / "strategy/values/PossibleAttackTargetsValue.cpp").read_text()
TANK = (AI / "strategy/values/TankTargetValue.cpp").read_text()
TAUNT = (AI / "strategy/values/AttackerOfNonTankTargetValue.cpp").read_text()
WARRIOR = (AI / "strategy/warrior/WarriorActions.h").read_text()
CASTS = (AI / "PlayerbotAISpells.cpp").read_text()
ORDERS = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
TACTICS = (ROOT / "forever/src/slice/SliceBossTactics.cpp").read_text()
CONTEXT = (ROOT / "forever/src/slice/SliceAiObjectContext.cpp").read_text()


def body(text, start, end="\n}"):
    if start not in text:
        raise AssertionError("missing: " + start)
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class RangedSightWalkWiringTest(unittest.TestCase):
    def test_asked_every_engine_tick(self):
        self.assertIn("ai::RangedSightSupervise(ai, bot);", ORDERS)
        self.assertIn('creators["ranged sight walk"]', CONTEXT)

    def test_bot_led_dungeon_run_ranged_damage_dealers_only(self):
        fn = body(REACH_CPP, "void ai::RangedSightSupervise(PlayerbotAI* ai, Player* bot)")
        self.assertIn("!map->IsDungeon()", fn)
        self.assertIn("BotLedRunLead(bot).IsEmpty()", fn)
        self.assertIn("!PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot, true)", fn)
        self.assertIn('HasStrategy("stay"', fn)
        self.assertIn("HealSightPullNotArrived(bot)", fn)   # a sight pull's corner
        self.assertIn("RangedSightDue(lm.sightClock", fn)
        # Through the engine's queue, so a freeze or a listed cast's blast still holds the walk.
        self.assertIn('engine->QueueAction("ranged sight walk"', fn)
        self.assertNotIn("DoSpecificAction", fn)

    def test_the_sight_is_the_cast_s_too(self):
        fn = body(TARGETS, "bool PossibleAttackTargetsValue::SeenToCast(Player* bot, Unit* target)")
        self.assertIn("bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS)", fn)
        self.assertIn("target->IsWithinLOSInMap(bot, LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::M2)", fn)

    def test_the_walk_is_the_healer_s_with_its_own_limits(self):
        fn = body(REACH_H, "bool WalkIntoSight(Unit* target, bool hostile)", "\n        }\n")
        self.assertIn("wakeRadius + kRangedSightPackMarginYd", fn)
        self.assertIn("ApproachPointClearOfPack(to.x, to.y, front.x, front.y, pack)", fn)
        self.assertIn("hostile ? kRangedSightMaxWalkYd : kHealSightMaxWalkYd", fn)
        self.assertIn("HealSightDrop(from, to)", fn)
        self.assertIn("InsideAoeEffect(ring, to.x, to.y, to.z)", fn)

    def test_no_spot_sets_the_target_aside(self):
        action = body(REACH_H, "class RangedSightWalkAction", "\n    };\n")
        self.assertIn("if (sightNoSpot)", action)
        self.assertIn("sightAside.Put(", action)
        self.assertIn("if (ai && LeftUnseen(target, player))", TARGETS)
        self.assertIn("PossibleAttackTargetsValue::LeftUnseen(unit,bot)) continue;", TACTICS)

    def test_the_walk_ends_on_sight_and_a_cast_probe_does_not_stop_it(self):
        fn = body(REACH_CPP, "void ai::RangedReachWalkSupervise(PlayerbotAI* ai, Player* bot)")
        self.assertIn("if (lm.reachWalkSight && lm.reachWalkHostile)", fn)
        self.assertIn("if (!sightWalk && !HasActivePlayerMaster()", CASTS)


class HeldBossWiringTest(unittest.TestCase):
    def test_bot_led_and_the_boss_s_own_row(self):
        fn = body(TANK, "Unit* ai::HeldKillFirstBoss(PlayerbotAI* ai, Player* bot)")
        self.assertIn("BotLedRunLead(bot).IsEmpty()", fn)
        self.assertIn("unit->GetVictim() != bot", fn)
        self.assertIn("BossTacticKind::KillFirst && TacticSubjectEntry(row) == unit->GetEntry()", fn)

    def test_every_way_off_the_boss_asks(self):
        self.assertIn("if (heldBoss && !::ai::HeldBossLetsTankTake(ai, bot, heldBoss, attacker)) return;", TANK)
        self.assertIn("if (rti && !HeldBossLetsTankTake(ai, bot, heldBoss, rti))", TANK)
        self.assertIn("if (!HeldBossLetsTankTake(ai, bot, heldBoss, unit))", TAUNT)
        self.assertIn("HeldBossLetsTankTake(ai, bot, HeldKillFirstBoss(ai, bot), GetTarget())", WARRIOR)


if __name__ == "__main__":
    unittest.main()
