"""A run's tank takes a pull target inside his shot's dead zone where he stands, instead of backing out for the shot.

The rule and its cases are in tools/test_dead_zone_pull.cpp; these pins prove the host code asks it.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
REACH = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.h").read_text()
STRATEGY = (ROOT / "ai/playerbot/strategy/generic/PullStrategy.cpp").read_text()


def body(text, start, end="\n}"):
    if start not in text:
        raise AssertionError("missing: " + start)
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class DeadZonePullWiringTest(unittest.TestCase):
    def test_only_a_sleeping_pack_blocks_the_step(self):
        # The stand pull's own filter: a critter, a neutral or a sheeped unit is no pack.
        reach_cpp = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
        fn = body(reach_cpp, "bool ai::DeadZoneStepClear(")
        self.assertIn("StandPullIdlePackRadius(ai, bot, guid)", fn)
        self.assertIn("DeadZoneStepClear(ai, bot, target, stepX, stepY)", STRATEGY)

    def test_the_run_hears_of_a_cancelled_pull(self):
        facts = (ROOT / "forever/src/host/run/TbRunFacts.cpp").read_text()
        self.assertIn("f.pullDeadZoneCancelled = true;", facts)
        reach = body(REACH, "class ReachPullAction", "\n    };")
        self.assertIn("strategy->CancelDeadZonePull();", reach)

    def test_the_facts_come_from_the_run_and_the_weapon(self):
        fn = body(STRATEGY, "DeadZonePull PullStrategy::GetDeadZonePull(Unit* target) const")
        self.assertIn('pullActionName != "shoot"', fn)
        self.assertIn("!PlayerbotAI::IsTank(bot, true)", fn)
        self.assertIn("!TortoiseBots::run::BotInLiveRun(bot)", fn)
        self.assertIn("GetRangedBlocker(bot->GetDistance(target)) == PullRangedBlocker::TooClose", fn)
        self.assertIn("TortoiseBots::run::StandLeashOfMember(bot, leash,", fn)
        self.assertIn("TortoiseBots::run::HoldLeashOfTank(bot, hold)", fn)
        self.assertIn("facts.inMelee = bot->IsWithinMeleeRange(target);", fn)
        self.assertIn("return DecideDeadZonePull(facts);", fn)

    def test_a_pull_taken_here_is_in_range_of_the_pull_action(self):
        fn = body(STRATEGY, "float PullStrategy::GetRange() const")
        self.assertIn("if (deadZone == DeadZonePull::Here)", fn)

    def test_the_reach_does_not_walk_away(self):
        reach = body(REACH, "class ReachPullAction", "\n    };")
        useful = body(reach, "bool isUseful() override", "\n        }\n")
        self.assertIn("if (deadZone == DeadZonePull::Here)\n                    return false;", useful)
        self.assertIn("return false;", useful)
        move = body(reach, "bool MoveIntoRange(Unit* target, float distance) override", "\n            bool const inLos")
        self.assertIn("if (deadZone == DeadZonePull::Here)\n                    return true;", move)

    def test_every_body_pull_of_a_runs_tank_chases_to_melee(self):
        # No ammo or a broken bow keeps the bow's range on the reach: the chase must not use it, whatever the blocker.
        reach = body(REACH, "class ReachPullAction", "\n    };")
        move = body(reach, "bool MoveIntoRange(Unit* target, float distance) override", "\n            bool const inLos")
        self.assertIn("bool const runTank = PlayerbotAI::IsTank(bot, true) && TortoiseBots::run::BotInLiveRun(bot);", move)
        self.assertIn("ChaseTo(target, runTank ? 0.0f : distance,", move)

    def test_a_cancelled_pull_is_not_opened(self):
        reach = body(REACH, "class ReachPullAction", "\n    };")
        execute = body(reach, "bool ExecuteReach(Event& event) override", "return ReachTargetAction::ExecuteReach(event);")
        self.assertIn("if (deadZone == DeadZonePull::Cancel)", execute)
        self.assertIn("strategy->CancelDeadZonePull();", execute[execute.index("DeadZonePull::Cancel"):])
        self.assertIn("return 0.0f;", body(STRATEGY, "float PullStrategy::GetRange() const"))


class UnansweredPullWiringTest(unittest.TestCase):
    def test_the_swing_is_the_leads_own_in_melee_reach_and_sight(self):
        facts = (ROOT / "forever/src/host/run/TbRunFacts.cpp").read_text()
        block = facts[facts.index("// The lead bot's swing at the unit of its pull"):]
        block = block[:block.index("!lead->IsValidAttackTarget(unit);") + 40]
        self.assertIn("DungeonRun::Phase::AwaitPull", block)
        self.assertIn("lead->GetVictim()", block)
        self.assertIn("c.H(unit->GetGUID()) == c.rec->run.pullGuid", block)
        self.assertIn("lead->IsWithinMeleeRange(unit)", block)
        self.assertIn("!creature->IsInEvadeMode()", block)
        self.assertIn("lead->IsWithinLOSInMap(unit", block)
        self.assertIn("!lead->IsValidAttackTarget(unit)", block)


if __name__ == "__main__":
    unittest.main()
