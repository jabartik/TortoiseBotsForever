#!/usr/bin/env python3
"""Wiring pins: a run that ends while something still attacks the party tells nobody to stay and drops no fight until the fight is over.

The rule itself is tested in forever/tools/test_run_stop_policy.cpp (TestEndInAFight).

Run: python3 -m unittest forever/tools/test_run_end_fight_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
RUN = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
ORDERS = (ROOT / "forever/src/host/TbOrders.cpp").read_text()


def func(signature, end_signature):
    begin = RUN.index(signature)
    return RUN[begin:RUN.index(end_signature, begin)]


class RunEndInAFight(unittest.TestCase):
    def test_only_a_natural_end_that_is_attacked_waits(self):
        finish = func("uint32 Finish(RunRec& rec,", "uint32 EndEarly(")
        self.assertIn("rec.endFight = !stopped && !deferRelease && !rec.corrupt && !DungeonRun::CombatLetGo(rec.run) && PartyAttacked(rec);",
                      finish)
        self.assertIn("if (deferRelease || rec.endFight)", finish)
        self.assertLess(finish.index("rec.endFight ="), finish.index("ApplyStopCombatDrops(rec, nowMs)"))

    def test_attacked_means_something_attacks_a_living_member_of_the_party(self):
        body = func("bool PartyAttacked(RunRec const& rec)", "\n}\n")
        self.assertIn("PartyAsItStands(rec)", body)
        self.assertIn("group->GetMemberSlots()", func("std::set<ObjectGuid> PartyAsItStands(RunRec const& rec)", "\n}\n"))
        self.assertIn("member->IsAlive() && UnderAttack(member)", body)

    def test_the_end_drops_nothing_while_the_fight_is_on_and_lets_go_at_the_release(self):
        drops = func("void ApplyStopCombatDrops(RunRec& rec, uint32 nowMs)", "// G8 (review)")
        self.assertLess(drops.index("if (rec.endFight)"), drops.index("CombatStopWithPets"))
        release = func("uint32 ReleaseParty(RunRec& rec, uint32 nowMs, bool skipStay)\n{", "uint32 Finish(RunRec& rec,")
        self.assertIn("rec.endFight = false;", release)
        self.assertLess(release.index("ApplyStopCombatDrops(rec, nowMs)"), release.index("StayParty(rec, skipStay)"))

    def test_the_release_of_a_fought_end_uses_its_own_rule(self):
        update = RUN[RUN.index("void Update(uint32 diffMs)"):]
        self.assertIn("stoppolicy::DecideEndRelease(inCombat, rec->endQuietSinceMs, rec->releasePendingSinceMs, nowMs, handOrder)", update)
        self.assertIn("endFight ? PartyAttacked(*rec) : PartyInCombat(*rec)", update)

    def test_a_held_bot_reads_the_end_fight_as_a_live_run(self):
        lift = ORDERS[ORDERS.index("void LiftRunHoldInFight(Player* bot, PlayerbotAI* ai)"):]
        lift = lift[:lift.index("\n}\n")]
        retry = ORDERS[ORDERS.index("void RetryLiftedLeadEngagement(Player* bot, PlayerbotAI* ai)"):]
        retry = retry[:retry.index("\n}\n")]
        for body in (lift, retry):
            self.assertIn("run::RunHoldRunLive(run::Ended(*runRec), runRec->stopped,", body)
            self.assertIn("runRec->endFight)", body)

    def test_deaths_and_a_wipe_in_the_end_fight_are_counted(self):
        look = func("void CountEndFight(RunRec& rec, uint32 nowMs)", "\n}\n")
        self.assertIn("stoppolicy::LookAtEndFight(rec.seenDead, inWorld)", look)
        self.assertIn("++rec.deaths;", look)
        self.assertIn("NoteDeath(rec, nowMs, current, name);", look)
        self.assertIn('Note(rec, nowMs, "wipe", current', look)
        update = RUN[RUN.index("void Update(uint32 diffMs)"):]
        self.assertLess(update.index("CountEndFight(*rec, nowMs);"), update.index("stoppolicy::DecideEndRelease("))
        self.assertIn("the party wiped in the fight after the end", update)


if __name__ == "__main__":
    unittest.main()
