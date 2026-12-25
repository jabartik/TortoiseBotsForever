#!/usr/bin/env python3
"""A unit that a fighting enemy summoned is no sleeping pack (Scholomance 12-25: the Illusionary Tutor's projections 11263
held a rogue behind a doorway). Every read of a sleeping pack asks the one shared function."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
REACH_CPP = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
REACH_H = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.h").read_text()
MOVE_CPP = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
RUN_CPP = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()


def body(source, head):
    start = source.index(head)
    return source[start:source.index("\n}", start)]


class SummonedPackWiringTest(unittest.TestCase):
    def test_the_leash_read_leaves_a_fighting_summon_out(self):
        fn = body(REACH_CPP, "static float StandPullIdlePackRadius(")
        self.assertIn("ai::StandLeashSummonInFight(bot, creature)", fn)
        # the cheap reads of the unit itself come first
        self.assertLess(fn.index("unit->IsInCombat()"), fn.index("ai::StandLeashSummonInFight(bot, creature)"))

    def test_the_other_sleeping_pack_reads_ask_the_same_function(self):
        self.assertIn("ai::StandLeashSummonInFight(tank, creature)", body(RUN_CPP, "bool StandPullBlockerStill("))
        self.assertIn("StandLeashSummonInFight(bot, creature)", body(MOVE_CPP, "void AvoidAoeAction::PackSleepers("))
        walk = REACH_H[REACH_H.index("std::vector<ApproachIdlePack> idlePacks;"):REACH_H.index("kRangedSightPackMarginYd });")]
        self.assertIn("ai::StandLeashSummonInFight(bot, creature)", walk)

    def test_the_read_is_the_summoner_or_creator_fighting_this_party(self):
        fn = body(REACH_CPP, "bool ai::StandLeashSummonInFight(")
        self.assertIn("summon->GetSummonerGUID()", fn)
        self.assertIn("creature->GetCreatorGUID()", fn)
        self.assertIn("ObjectAccessor::GetUnit(*creature,", fn)
        self.assertIn("GetCombatManager().GetPvECombatRefs()", fn)
        self.assertIn("player->IsInSameRaidWith(member)", fn)
        # no scan of its own: two lookups by guid
        for scan in ("possible targets", "GetCreatureListWithEntryInGrid", "Cell::Visit"):
            self.assertNotIn(scan, fn)


if __name__ == "__main__":
    unittest.main()
