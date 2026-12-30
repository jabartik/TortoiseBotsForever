"""The host code asks the two rules of tools/test_ranged_sight_walk.py and tools/test_tank_holds_boss.py.

Those compile the real functions; these pins cover what they cannot: the call sites, the keys and their default.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
AI = ROOT / "ai/playerbot"
REACH_H = (AI / "strategy/actions/ReachTargetActions.h").read_text()
REACH_CPP = (AI / "strategy/actions/ReachTargetActions.cpp").read_text()
TANK = (AI / "strategy/values/TankTargetValue.cpp").read_text()
TAUNT = (AI / "strategy/values/AttackerOfNonTankTargetValue.cpp").read_text()
WARRIOR = (AI / "strategy/warrior/WarriorActions.h").read_text()
CASTS = (AI / "PlayerbotAISpells.cpp").read_text()
ORDERS = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
CONTEXT = (ROOT / "forever/src/slice/SliceAiObjectContext.cpp").read_text()
TUNING = (ROOT / "forever/src/host/run/TbRunTuning.cpp").read_text()


def body(text, start, end="\n}"):
    if start not in text:
        raise AssertionError("missing: " + start)
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class RangedSightWalkWiringTest(unittest.TestCase):
    def test_both_keys_are_off_by_default(self):
        for key in ("RangedWalkForSight", "TankHoldsKillFirstBoss"):
            self.assertIn(f'GetBoolDefault("TortoiseBots.Run.{key}", false, true)', TUNING)

    def test_asked_every_engine_tick_and_queued(self):
        self.assertIn("ai::RangedSightSupervise(ai, bot);", ORDERS)
        self.assertIn('creators["ranged sight walk"]', CONTEXT)
        fn = body(REACH_CPP, "void ai::RangedSightSupervise(PlayerbotAI* ai, Player* bot)")
        # Through the engine's queue, so a freeze or a listed cast's blast still holds the walk.
        self.assertIn('engine->QueueAction("ranged sight walk"', fn)
        self.assertNotIn("DoSpecificAction", fn)

    def test_the_walk_keeps_its_limits(self):
        fn = body(REACH_H, "bool WalkIntoSight(Unit* target, bool hostile,", "\n        }\n")
        self.assertIn("wakeRadius + kRangedSightPackMarginYd", fn)
        self.assertIn("if (fence.closed)\n                return false;", fn)
        self.assertIn("hostile ? kRangedSightMaxWalkYd : kHealSightMaxWalkYd", fn)
        self.assertIn("HealSightDrop(from, to)", fn)
        self.assertIn("InsideAoeEffect(ring, to.x, to.y, to.z)", fn)

    def test_the_queued_walk_is_bound_to_its_target_and_rechecked(self):
        fn = body(REACH_CPP, "void ai::RangedSightSupervise(PlayerbotAI* ai, Player* bot)")
        self.assertIn('Event("ranged sight", std::to_string(', fn)
        act = REACH_H[REACH_H.index("class RangedSightWalkAction"):]
        act = act[:act.index("    };")]
        self.assertIn("RangedWalkForSightOn()", act)
        self.assertIn("event.getParam()", act)
        self.assertIn("GuidKeyCompat(target->GetGUID()) != bound", act)
        self.assertIn("RangedSightDue(lm.sightClock, bound", act)

    def test_the_walk_ends_on_sight_and_a_cast_probe_does_not_stop_it(self):
        fn = body(REACH_CPP, "void ai::RangedReachWalkSupervise(PlayerbotAI* ai, Player* bot)")
        self.assertIn("if (lm.reachWalkSight)", fn)
        self.assertIn("hostile ? SightCastSees(bot, target)", fn)
        self.assertIn("HealSightWalkEnds(!urgent && pick != target, needs, inView, left)", fn)
        self.assertLess(CASTS.index("if (rangedSight || ledgeSight)"),
                        CASTS.index("LastMovement const& walk ="))
        self.assertIn("walk.reachWalkLedge ? ledgeSight : rangedSight", CASTS)
        self.assertIn("if (!sightWalk && !HasActivePlayerMaster()", CASTS)


class HeldBossWiringTest(unittest.TestCase):
    def test_every_way_off_the_boss_asks(self):
        self.assertIn("if (heldBoss && !::ai::HeldBossLetsTankTake(ai, bot, heldBoss, attacker)) return;", TANK)
        self.assertIn("if (rti && !HeldBossLetsTankTake(ai, bot, heldBoss, rti))", TANK)
        self.assertIn("if (!HeldBossLetsTankTake(ai, bot, heldBoss, unit))", TAUNT)
        self.assertIn("HeldBossLetsTankTake(ai, bot, HeldKillFirstBoss(ai, bot), GetTarget())", WARRIOR)


if __name__ == "__main__":
    unittest.main()
