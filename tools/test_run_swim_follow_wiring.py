"""Check the bot-led swim recovery's host, follow and bring entry points."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_water_reach_wiring import FOLLOW, MOVE, ROOT, body


class RunSwimFollowWiring(unittest.TestCase):
    def test_swim_uses_the_free_exit_latch_guard(self):
        swim = body(MOVE, "bool MovementAction::SwimStalledRunFollow(")
        self.assertTrue("ai::ExitLatchBlocks(ai, bot)" in swim, "swim must call the free exit-latch guard")

    def test_gather_check_is_exported_to_the_host(self):
        policy = (ROOT / "runtime/DungeonRunPolicy.h").read_text()
        api = (ROOT / "runtime/DungeonRunApi.gen.h").read_text()
        self.assertTrue("TB_RUN_FN bool OutOfGather(const MemberFact& m)" in policy, "missing policy export")
        self.assertTrue("bool OutOfGather(const MemberFact& m);" in api, "missing split-build declaration")

    def test_swimmer_can_follow_inside_the_flat_formation_dead_zone(self):
        triggers = (ROOT / "ai/playerbot/strategy/triggers/RangeTriggers.h").read_text()
        update = body(triggers, "class UpdateFollowTrigger")
        self.assertLess(update.index("BotRunSwimFollowDue("), update.index("if (!NotNearMasterTrigger::IsActive()"))

    def test_swim_runs_before_ordinary_follow_and_formation(self):
        for signature in ("bool FollowAction::ExecuteFollow(", "bool FormationStationAction::Execute("):
            action = body(FOLLOW, signature)
            self.assertLess(action.index("SwimStalledRunFollow("), action.index("FollowClimbOut("))
        swim = body(MOVE, "bool MovementAction::SwimStalledRunFollow(")
        self.assertIn("follow-run-swim-track", swim)
        self.assertIn("RunSwimFollowRoute(", swim)
        self.assertIn("&route, false, false, nullptr, true, true", swim)
        self.assertNotIn("getPathStepFrom(", swim)
        self.assertNotIn("Teleport", swim)

    def test_swim_has_its_own_samples_and_a_bring_window(self):
        host = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
        record = body(host, "static void NoteStalledFollowTrail(")
        self.assertIn("rec.stalledFollowTrail.NoteFoot(", record)
        swim = body(host, "static void NoteStalledSwimTrail(")
        for guard in ("IsNonRaidDungeon()", "IsPlayerLed(", "IsBeingTeleported()", "InSwimmableWater("):
            self.assertIn(guard, swim)
        facts = (ROOT / "forever/src/host/run/TbRunFacts.cpp").read_text()
        watch = body(facts, "void ReadRunSwimFollowers(")
        for guard in ("f.anyInCombat", "isRaidGroup()", "IsPlayerLed(", "OutOfGather(", "HoldBring("):
            self.assertIn(guard, watch)
        policy = (ROOT / "runtime/DungeonRunPolicy.h").read_text()
        bring = body(policy, "inline bool FarBringTick(")
        self.assertLess(bring.index("if (m.swimFollowWindow)"), bring.index('order = "bring "'))
        self.assertIn("return waitingForSwimFollow;", bring)


if __name__ == "__main__":
    unittest.main()
